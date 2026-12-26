#pragma once
// A Logitech G29 racing wheel (switch on PS4/PS5), read through libScePad's special
// port on its own thread, with force feedback over USB (ps5_wheel_usb.hpp).
//
// How the console reports the wheel (the special port, the device class, the
// parsed data's offsets, the buttons in the DualSense's bits) comes from
// Shadow1363's WheelSupport (https://github.com/Shadow1363/WheelSupport,
// GPL-3.0-or-later) and thenayr's VIVR (https://github.com/thenayr/vivr,
// GPL-3.0), by way of Supermodel-PS5's PS5Wheel.cpp, which was confirmed on
// the console.
#include "../demo/daytona_wheel.hpp"
#include "ps5_wheel_usb.hpp"
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>
extern "C" {
int sceUserServiceGetLoginUserIdList(int ids[4]);
int scePadOpen(int user_id,int type,int index,const void* param);
int scePadGetHandle(int user_id,int type,int index);
int scePadClose(int handle);
int scePadReadState(int handle,void* data);
int scePadGetControllerInformation(int handle,void* info);
int scePadDeviceClassParseData(int handle,const void* data,void* out);
}
namespace ps5::wheel {
using daytona_wheel::State;
enum class Force : unsigned { off, ready, failed }; // failed: the wheel can't be written to

// The log: a few lines when something changes, so a wheel that isn't found or
// won't take force feedback can be told apart afterwards. Wheel thread only.
constexpr const char* log_path="/data/homebrew/PPSA98638/daytona-wheel-last.txt";
inline unsigned log_lines=0;
__attribute__((format(printf,1,2))) inline void log(const char* fmt,...){
 if(log_lines>=200)return;
 char b[256];va_list ap;va_start(ap,fmt);int n=std::vsnprintf(b,sizeof b-1,fmt,ap);va_end(ap);
 if(n<0)return;
 n=std::min(n,int(sizeof b)-2);b[n++]='\n';
 const int fd=::open(log_path,O_WRONLY|O_CREAT|(log_lines++?O_APPEND:O_TRUNC),0666);
 if(fd<0)return;
 const auto r=::write(fd,b,size_t(n));(void)r;::close(fd);
}
inline uint64_t now_ms(){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return uint64_t(t.tv_sec)*1000u+uint64_t(t.tv_nsec)/1000000u;}

// Everything the wheel's thread shares with the game. Static, never destroyed: a
// libScePad call that hangs must not hold up the game's exit, so stop() may leave
// the thread behind.
struct Shared {
 pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
 State state;                    // thread to game
 rt::DriveBoard board;           // game to thread, with when it was last set
 uint64_t fed_at=0;
 unsigned range=270,strength=70;
 bool invert=false;
 std::atomic<bool> enabled{false},stop{false},running{false};
 std::atomic<unsigned> force{unsigned(Force::off)};
};
inline Shared shared;
struct Guard {Guard(){pthread_mutex_lock(&shared.lock);} ~Guard(){pthread_mutex_unlock(&shared.lock);}};

// The wheel's motor and RPM lights.
class Feedback {
 bool tried_=false,ok_=false;
 daytona_wheel::Motor sent_{1000,0};
 unsigned errors_=0,in_a_row_=0;
 uint64_t lights_off_=0;
 bool check(int r,const char* what){
  if(r==0){in_a_row_=0;return true;}
  if(++errors_<=5)log("force feedback: %s error %d",what,r);
  if(++in_a_row_>=20){log("force feedback: 20 errors in a row, off");wheel_usb::close_device();ok_=false;shared.force=unsigned(Force::failed);}
  return false;
 }
public:
 void update(const daytona_wheel::Motor& want,bool on){
  if(!on){release();return;}
  if(!tried_){
   tried_=true;wheel_usb::g_log=&log;ok_=wheel_usb::open_device()==0;
   shared.force=unsigned(ok_?Force::ready:Force::failed);
   if(!ok_){log("force feedback: off, the wheel can't be written to");return;}
   // The RPM lights for a second: shows on the wheel itself that it takes commands.
   const int r=wheel_usb::leds(5);log("force feedback: ready, lights test %s (%d)",r?"failed":"sent",r);
   lights_off_=now_ms()+1000;
  }
  if(!ok_)return;
  if(lights_off_ && now_ms()>=lights_off_){lights_off_=0;if(!check(wheel_usb::leds(0),"lights")&&!ok_)return;}
  if(want.force!=sent_.force){if(check(wheel_usb::force(want.force),"force"))sent_.force=want.force;if(!ok_)return;}
  if(want.spring!=sent_.spring && check(wheel_usb::spring(want.spring),"spring"))sent_.spring=want.spring;
 }
 // Let go of the wheel: no force, the resting spring, the lights off.
 void release(){
  if(ok_){
   wheel_usb::force(0);wheel_usb::spring(daytona_wheel::rest_spring);wheel_usb::leds(0);wheel_usb::close_device();
   log("force feedback: let go of (%u errors)",errors_);
  }
  *this=Feedback();shared.force=unsigned(Force::off);
 }
};

inline void publish(const State& s){Guard g;shared.state=s;}
inline bool wanted(){return shared.enabled && !shared.stop;}
inline void wait_ms(unsigned ms){for(unsigned t=0;t<ms && !shared.stop;t+=20)usleep(20000);}

// Looks for the wheel on every signed-in user's special port. The console gives a
// user that port before there is a wheel on it (device class 0), and the wheel shows
// up there once its PS button is pressed, a user picked and the wheel turned a little. So the ports are kept
// open and read between looks, as VIVR does, and opened afresh now and then, which
// is how Supermodel-PS5 found the wheel.
class Finder {
 static constexpr int special_port=2,class_wheel=6;
 static constexpr unsigned already_open=0x80920004u,reopen_ms=10000;
 struct Seen {unsigned open=0,read=0,info=0;int cls=-1,connected=-1,parsed=-1;bool operator==(const Seen&) const=default;};
 struct Port {int user=-1,handle=-1;bool ours=false;uint64_t opened=0;Seen seen;} ports_[4];
 int users_error_=0;
 static void close(Port& p){if(p.handle>=0 && p.ours)scePadClose(p.handle);p.handle=-1;}
 static bool look(Port& p){
  Seen now;
  if(p.handle<0){
   p.ours=true;p.handle=scePadOpen(p.user,special_port,0,nullptr);
   if(unsigned(p.handle)==already_open){p.handle=scePadGetHandle(p.user,special_port,0);p.ours=false;}
   p.opened=now_ms();
  }
  bool wheel=false;
  if(p.handle<0)now.open=unsigned(p.handle);
  else{
   alignas(16) uint8_t info[0x100]{},data[0x400]{},parsed[0x40]{};
   now.read=unsigned(scePadReadState(p.handle,data));
   now.info=unsigned(scePadGetControllerInformation(p.handle,info));
   std::memcpy(&now.cls,info+0x10,sizeof now.cls);
   now.connected=now.read==0 && data[0x4c];
   // The parsed data has its own device class first.
   if(now.connected && scePadDeviceClassParseData(p.handle,data,parsed)==0)now.parsed=parsed[0];
   wheel=now.connected && ((now.info==0 && now.cls==class_wheel) || now.parsed==class_wheel);
  }
  if(now!=p.seen){ // changes only: this runs twice a second
   p.seen=now;
   if(now.open)log("no special port (0x%08x)",now.open);
   else log("special port: device class %d, connected %d, data class %d (read 0x%08x, information 0x%08x)%s",now.cls,now.connected,now.parsed,now.read,now.info,
            wheel?": the wheel":now.connected?": not a wheel":": nothing on it, press the wheel's PS button, pick the user and turn it a little");
  }
  if(!wheel && (p.handle<0 || now.read!=0 || (now.cls!=class_wheel && now_ms()-p.opened>=reopen_ms)))close(p);
  return wheel;
 }
public:
 void close_all(){for(auto& p:ports_)close(p);}
 // The wheel's handle, now the caller's to close, or -1 without a wheel.
 int find(){
  int ids[4]={-1,-1,-1,-1};const int err=sceUserServiceGetLoginUserIdList(ids);
  if(err!=users_error_){users_error_=err;log("signed-in users: 0x%08x",unsigned(err));}
  if(err!=0)return -1;
  for(int i=0;i<4;++i){
   Port& p=ports_[i];
   if(p.user!=ids[i]){close(p);p=Port();p.user=ids[i];}
   if(p.user==-1 || !look(p))continue;
   const int h=p.handle;p.handle=-1;close_all();return h;
  }
  return -1;
 }
};

inline void* run(void*){
 log("looking for a wheel");Finder finder;
 while(!shared.stop){
  if(!wanted()){finder.close_all();wait_ms(100);continue;}
  const int h=finder.find();
  if(h<0){wait_ms(500);continue;}
  daytona_wheel::Pedal gas,brake;Feedback feedback;bool was=false;int gear=-1;uint64_t seen_at=now_ms();
  while(wanted()){
   // ScePadData has the buttons first and "connected" at 0x4c. The parsed wheel
   // data has valid at 0x04, the angle in degrees at 0x08, then u16s: gas 0x0e
   // and brake 0x10 (0 at rest, 65535 floored), and a shifter's gear byte at 0x16.
   alignas(16) uint8_t data[0x400]{},parsed[0x40]{};
   const int err=scePadReadState(h,data);
   if(err!=0){log("reading the wheel failed (0x%08x), looking again",unsigned(err));break;}
   State s;const bool there=data[0x4c];s.connected=there && scePadDeviceClassParseData(h,data,parsed)==0 && parsed[4];
   if(s.connected!=was){was=s.connected;log("wheel %s",was?"connected":there?"has no data":"disconnected");}
   if(there)seen_at=now_ms();s.waiting=there && !s.connected;
   if(s.connected){
    uint32_t raw;uint16_t g,b;
    std::memcpy(&raw,data,sizeof raw);std::memcpy(&s.angle,parsed+8,sizeof s.angle);
    std::memcpy(&g,parsed+0x0e,sizeof g);std::memcpy(&b,parsed+0x10,sizeof b);
    if(!(s.angle>=-2000.0f && s.angle<=2000.0f))s.angle=0;
    s.gas=raw&daytona_wheel::raw_r2?1.0f:gas.value(g);
    s.brake=raw&daytona_wheel::raw_l2?1.0f:brake.value(b);
    s.buttons=daytona_wheel::buttons(raw);
    if(parsed[0x16]!=gear && gear!=-1)log("gear byte 0x%02x",parsed[0x16]); // for shifter support later
    gear=parsed[0x16];
   }else{
    gas.live=brake.live=false;
    if(now_ms()-seen_at>=5000){log("no wheel for 5 s, looking again");break;} // it may come back to another user
   }
   publish(s);
   if(s.connected){
    rt::DriveBoard board;bool live,invert;unsigned range,strength;
    {Guard g;board=shared.board;live=now_ms()-shared.fed_at<250;range=shared.range;strength=shared.strength;invert=shared.invert;}
    feedback.update(daytona_wheel::motor(board,live,daytona_wheel::position(s.angle,range),strength,invert),strength>0);
   }else feedback.release();
   usleep(4000);
  }
  publish(State{});feedback.release();scePadClose(h);wait_ms(2000);
 }
 finder.close_all();shared.running=false;return nullptr;
}

// Owned by the game session. The thread is made once the pads are up.
class Wheel {
public:
 Wheel()=default;
 Wheel(const Wheel&)=delete;
 Wheel& operator=(const Wheel&)=delete;
 ~Wheel(){stop();}
 // false: no thread, so no wheel. The game goes on without it.
 bool start(){
  pthread_attr_t a;pthread_t t;
  if(pthread_attr_init(&a)!=0)return false;
  pthread_attr_setstacksize(&a,256*1024);pthread_attr_setdetachstate(&a,PTHREAD_CREATE_DETACHED);
  shared.stop=false;shared.running=true;
  const bool ok=pthread_create(&t,&a,&run,nullptr)==0;pthread_attr_destroy(&a);
  if(!ok)shared.running=false;
  return ok;
 }
 // Lets go of the wheel, so no force is left on it. Waits up to a second.
 void stop(){shared.stop=true;for(int i=0;i<200 && shared.running;++i)usleep(5000);}
 void configure(bool enabled,unsigned range,unsigned strength,bool invert){
  {Guard g;shared.range=range;shared.strength=strength;shared.invert=invert;}
  shared.enabled=enabled;
 }
 State state() const {Guard g;return shared.enabled?shared.state:State{};}
 Force force() const {return Force(shared.force.load());}
 // Each frame, while the wheel steers. When this stops (pause, exit, a stall) the
 // force is off within a quarter of a second.
 void drive(const rt::DriveBoard& board){const auto now=now_ms();Guard g;shared.board=board;shared.fed_at=now;}
};
}
