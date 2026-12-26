// Host tests for the racing wheel: its mapping onto the cabinet's controls,
// the settings file, the menu page, and the wheel's thread against a fake
// libScePad and a fake USB device. No SDL or console needed: tests/run.sh.
#include "../demo/daytona_input.hpp"
#include "../demo/daytona_menu_bitmap.hpp"
#include "../platform/ps5_wheel.hpp"
#include "runtime/m2_board.h"
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>
static int failures=0;
#define CHECK(x) do{if(!(x)){++failures;std::printf("FAILED %s:%d %s\n",__FILE__,__LINE__,#x);}}while(0)

// ---- fake pad (SDL) ----
static struct {bool there=false;uint32_t held=0;int16_t axes[6]{};uint32_t ticks=0;} pad;
static SDL_GameController* const pad_handle=reinterpret_cast<SDL_GameController*>(8);
extern "C" {
int SDL_NumJoysticks(void){return pad.there;}
SDL_bool SDL_IsGameController(int){return SDL_TRUE;}
SDL_JoystickID SDL_JoystickGetDeviceInstanceID(int){return 1;}
SDL_GameController* SDL_GameControllerOpen(int){return pad_handle;}
void SDL_GameControllerClose(SDL_GameController*){}
SDL_Joystick* SDL_GameControllerGetJoystick(SDL_GameController*){return reinterpret_cast<SDL_Joystick*>(8);}
SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick*){return 1;}
SDL_bool SDL_GameControllerGetAttached(SDL_GameController*){return pad.there?SDL_TRUE:SDL_FALSE;}
Uint8 SDL_GameControllerGetButton(SDL_GameController*,SDL_GameControllerButton b){return (pad.held>>b)&1;}
Sint16 SDL_GameControllerGetAxis(SDL_GameController*,SDL_GameControllerAxis a){return pad.axes[a];}
Uint32 SDL_GetTicks(void){return pad.ticks;}
}
namespace ps5 {void update_input(){} bool next_event(SDL_Event&){return false;} bool input_initialized(){return true;}}

// ---- fake libScePad ----
static struct {std::mutex m;int cls=0,parsed=6;bool connected=false,stale=false,valid=true;float angle=0;uint16_t gas=65535,brake=65535;uint32_t buttons=0;int opens=0,closes=0;} con;
extern "C" {
int sceUserServiceGetLoginUserIdList(int ids[4]){ids[0]=0x1000;return 0;}
int scePadOpen(int,int type,int,const void*){std::lock_guard g(con.m);++con.opens;con.stale=false;return type==2?7:-1;}
int scePadGetHandle(int,int,int){return 7;}
int scePadClose(int){std::lock_guard g(con.m);++con.closes;return 0;}
int scePadGetControllerInformation(int,void* i){std::lock_guard g(con.m);std::memcpy(static_cast<char*>(i)+0x10,&con.cls,4);return 0;}
int scePadReadState(int,void* d){std::lock_guard g(con.m);std::memcpy(d,&con.buttons,4);static_cast<char*>(d)[0x4c]=con.connected&&!con.stale;return 0;}
int scePadDeviceClassParseData(int,const void*,void* o){std::lock_guard g(con.m);char* p=static_cast<char*>(o);p[0]=char(con.parsed);p[4]=con.valid;std::memcpy(p+8,&con.angle,4);std::memcpy(p+0xe,&con.gas,2);std::memcpy(p+0x10,&con.brake,2);return 0;}
}
// The fake USB device (fake/ps5_wheel_usb.hpp) records what it is sent.
static void nap(unsigned ms){usleep(ms*1000);}
static std::vector<std::pair<std::string,int>> sent(){std::lock_guard g(ps5::wheel_usb::fake.m);return ps5::wheel_usb::fake.sent;}
static int last(const char* what){int v=-999;for(auto& [w,n]:sent())if(w==what)v=n;return v;}

using namespace daytona_polish;
using rt::DriveBoard;

static void test_mapping(){
 using daytona_wheel::position;using daytona_wheel::pedal;
 CHECK(position(0,270)==0 && position(135,270)==1 && position(-135,270)==-1 && position(400,270)==1);
 CHECK(position(67.5f,270)==0.5f && position(450,900)==1);
 CHECK(pedal(0)==0 && pedal(0.02f)==0 && pedal(1)==1);
 daytona_wheel::Pedal p;CHECK(p.value(65535)==0);CHECK(p.value(0)==0);CHECK(p.value(65535)==1);
 daytona_input::Session s;daytona_wheel::State w;w.connected=true;
 pad.there=false;s.poll({});auto in=s.map<rt::Inputs>(100,8,270);
 CHECK(in.steer==0x80&&in.accel==0x20&&in.brake==0x20&&in.in0==0xff&&in.in1==0x8f); // nothing connected: neutral
 // the wheel alone, without a pad
 auto at=[&](float a){w.angle=a;s.poll(w);return s.map<rt::Inputs>(50,30,270);}; // the stick's settings don't apply
 CHECK(at(0).steer==0x80);CHECK(at(135).steer==0xe0);CHECK(at(-135).steer==0x20);CHECK(at(-900).steer==0x20);
 CHECK(at(2).steer==0x81); // no dead zone
 w.gas=1;w.brake=0.5f;in=at(0);CHECK(in.accel==0xe0);CHECK(in.brake>0x7a&&in.brake<0x80);w.gas=w.brake=0;
 w.buttons=daytona_wheel::buttons(0x4000);in=at(0);CHECK(!(in.in0&0x20));
 w.buttons=daytona_wheel::buttons(0x0008);in=at(0);CHECK(!(in.in0&0x10));
 // paddles: one gear a press (1st to 2nd is code 2 to 1)
 w.buttons=0;at(0);CHECK((s.map<rt::Inputs>(100).in1&0x70)==0x20);
 w.buttons=daytona_wheel::buttons(0x0800);CHECK((at(0).in1&0x70)==0x10);CHECK((at(0).in1&0x70)==0x10);
 w.buttons=0;at(0);w.buttons=daytona_wheel::buttons(0x0400);CHECK((at(0).in1&0x70)==0x20);w.buttons=0;at(0);
 // L3 opens the pause menu once; the D-pad moves in it
 w.buttons=daytona_wheel::buttons(0x0002);at(0);CHECK(s.pause_edge());at(0);CHECK(!s.pause_edge());
 w.buttons=daytona_wheel::buttons(0x0040);at(0);CHECK(s.menu_key()==Key::down);w.buttons=0;at(0);
 // a button held out of the menu does nothing until it is let go of
 w.buttons=daytona_wheel::buttons(0x4000);at(0);s.suppress_held();CHECK(at(0).in0&0x20);w.buttons=0;at(0);w.buttons=daytona_wheel::buttons(0x4000);CHECK(!(at(0).in0&0x20));w.buttons=0;
 // with a pad: drift doesn't steer, a real push does, turning the wheel takes it back
 pad.there=true;pad.axes[0]=9000;CHECK(at(0).steer==0x80);CHECK(s.wheel_steers());
 pad.axes[0]=32767;CHECK(at(0).steer>0xa0);CHECK(!s.wheel_steers());
 pad.axes[0]=0;CHECK(at(5).steer==0x80);CHECK(!s.wheel_steers());CHECK(at(-20).steer<0x80);CHECK(s.wheel_steers());
 pad.axes[SDL_CONTROLLER_AXIS_TRIGGERRIGHT]=32767;CHECK(at(0).accel==0xe0);
 // the wheel unplugged: the pad as before
 pad.axes[SDL_CONTROLLER_AXIS_TRIGGERRIGHT]=0;pad.axes[0]=32767;s.poll({});CHECK(s.map<rt::Inputs>(100).steer==0xe0);pad.there=false;pad.axes[0]=0;
}
static void test_motor(){
 using daytona_wheel::motor;using daytona_wheel::Motor;
 DriveBoard b;CHECK((motor(b,true,0,100,false)==Motor{20,0})); // motor off: resting
 b.command(0x07);b.command(0x35);
 CHECK(motor(b,true,1,100,false).spring==55&&motor(b,true,1,100,false).force==0);
 CHECK((motor(b,false,1,100,false)==Motor{20,0})); // paused
 CHECK((motor(b,true,1,0,false)==Motor{0,0}));
 b.command(0x57);CHECK((motor(b,true,0,100,false)==Motor{0,127}));CHECK(motor(b,true,0,100,true).force==-127);CHECK(motor(b,true,0,50,false).force==64);
 b.command(0x67);CHECK(motor(b,true,0,100,false).force==-127);
 b.command(0x47);CHECK(motor(b,true,-0.5f,100,false).force==-127);CHECK(motor(b,true,0.5f,100,false).force==127);
 b.command(0x23);CHECK((motor(b,true,0.5f,100,false)==Motor{0,0}));
 b.command(0x10);CHECK((motor(b,true,0.5f,100,false)==Motor{0,0}));
}
static void test_settings(){
 Settings s;s.wheel=0;s.wheel_range=900;s.wheel_force=100;s.wheel_invert=1;s.deadzone=30;Bytes b{};Settings r;
 CHECK(encode(s,b)&&decode(b.data(),b.size(),r)&&r==s);
 b[16]^=1;CHECK(!decode(b.data(),b.size(),r));
 // a 1.1.0 file (v6) keeps its values and gets the wheel's defaults
 uint8_t old[19]={'D','6','P','S',6,120,5,90,0,1,1,0,80,70,15};auto c=crc(old,15);for(int i=0;i<4;++i)old[15+i]=uint8_t(c>>(8*i));
 CHECK(decode(old,19,r)&&r.sensitivity==120&&r.deadzone==15&&r.music==80&&r.wheel==1&&r.wheel_range==270&&r.wheel_force==70&&r.wheel_invert==0);
 unsigned v=270;for(int i=0;i<20;++i)v=next_wheel_range(v,1);CHECK(v==900);for(int i=0;i<20;++i)v=next_wheel_range(v,-1);CHECK(v==180);
}
static void ppm(const char* path,const daytona_menu_bitmap::Pixels& p){
 auto* f=std::fopen(path,"wb");if(!f)return;std::fprintf(f,"P6 %u %u 255\n",daytona_menu_bitmap::width,daytona_menu_bitmap::height);
 for(auto c:p){const uint8_t q[3]={uint8_t(c>>16),uint8_t(c>>8),uint8_t(c)};std::fwrite(q,1,3,f);}std::fclose(f);
}
static void test_menu(const char* out){
 Settings s;Menu m;m.enter();auto k=[&](Key key){return m.key(key,s);};
 static daytona_menu_bitmap::Pixels p;
 auto shot=[&](const char* n){if(!out)return;daytona_menu_bitmap::draw(p,m,s,false,"WHEEL: CONNECTED","FORCE FEEDBACK: READY");ppm((std::string(out)+"/"+n).c_str(),p);};
 auto to=[&](unsigned row){for(int i=0;m.row()!=row&&i<10;++i)k(Key::down);CHECK(m.row()==row);};
 m.set_display_caps(15,3,true);
 shot("pause.ppm");to(1);k(Key::accept);CHECK(m.page()==Page::settings&&m.row()==0);shot("settings.ppm");
 // Graphics
 k(Key::accept);CHECK(m.page()==Page::graphics);shot("graphics.ppm");
 k(Key::left);CHECK(!s.widescreen_3d);to(1);k(Key::accept);CHECK(!s.wide_background_2d);to(2);k(Key::right);CHECK(s.stretch_to_fill);
 to(3);k(Key::left);CHECK(s.scale==4);to(4);k(Key::right);CHECK(s.output==1);to(5);k(Key::right);CHECK(s.linear==1);
 to(6);k(Key::accept);CHECK(m.page()==Page::settings&&m.row()==0);
 // Sound
 to(1);k(Key::accept);CHECK(m.page()==Page::sound);
 k(Key::left);CHECK(s.volume==90);to(1);k(Key::left);CHECK(s.music==90);to(2);k(Key::left);k(Key::left);CHECK(s.effects==80);to(3);k(Key::accept);CHECK(s.muted==1);shot("sound.ppm");
 k(Key::cancel);CHECK(m.page()==Page::settings&&m.row()==1);
 // Controls
 to(2);k(Key::accept);CHECK(m.page()==Page::controls);
 k(Key::left);CHECK(s.sensitivity==90);to(1);k(Key::right);CHECK(s.deadzone==10);
 to(2);k(Key::left);CHECK(s.wheel==0);k(Key::accept);CHECK(s.wheel==1);
 to(3);k(Key::right);CHECK(s.wheel_range==300);k(Key::accept);CHECK(s.wheel_range==300);
 to(4);k(Key::left);CHECK(s.wheel_force==60);shot("controls.ppm");
 to(5);k(Key::accept);CHECK(s.wheel_invert==1);to(6);k(Key::accept);CHECK(m.page()==Page::settings&&m.row()==2);
 // Reset, and the way out
 to(3);k(Key::accept);CHECK(m.page()==Page::reset_confirm);k(Key::cancel);CHECK(s.wheel_invert==1&&m.row()==3);
 k(Key::accept);CHECK(k(Key::accept)==Action::changed&&s==Settings{}&&m.page()==Page::settings);
 to(4);k(Key::accept);CHECK(m.page()==Page::pause&&m.row()==1);
 to(2);k(Key::accept);CHECK(m.page()==Page::credits);k(Key::cancel);CHECK(m.row()==2);
 to(3);k(Key::accept);CHECK(m.page()==Page::exit_confirm);k(Key::cancel);CHECK(m.row()==3);
 k(Key::down);CHECK(m.row()==0);k(Key::up);CHECK(m.row()==3);CHECK(k(Key::cancel)==Action::resume);CHECK(m.page()==Page::closed);
}
static void test_thread(){
 auto& fake=ps5::wheel_usb::fake;
 ps5::wheel::Wheel w;w.configure(true,270,100,false);w.start();
 nap(100);CHECK(!w.state().connected);{std::lock_guard g(con.m);CHECK(con.opens==1&&con.closes==0);con.cls=6;con.connected=true;}
 nap(700);CHECK(w.state().connected);CHECK(w.state().gas==0); // class 0 first, then 6; pedals not live yet
 CHECK(w.force()==ps5::wheel::Force::ready);CHECK(last("leds")==5);CHECK(last("spring")==20);
 {std::lock_guard g(con.m);con.gas=65535/2;con.brake=0;con.angle=-90;con.buttons=0x80000000u|0x4000;}
 nap(50);auto s=w.state();CHECK(s.angle==-90&&s.gas>0.49f&&s.gas<0.51f&&s.brake==0&&s.buttons==daytona_wheel::btn_a);
 DriveBoard b;b.command(0x07);b.command(0x57);
 for(int i=0;i<10;++i){w.drive(b);nap(16);}CHECK(last("force")==127);CHECK(last("spring")==0);
 nap(400);CHECK(last("force")==0);CHECK(last("spring")==20); // the game stopped feeding it
 nap(700);CHECK(last("leds")==0);
 {std::lock_guard g(con.m);con.connected=false;}nap(50);CHECK(!w.state().connected);CHECK(w.force()==ps5::wheel::Force::off);
 {std::lock_guard g(con.m);con.connected=true;}nap(50);CHECK(w.state().connected);CHECK(w.force()==ps5::wheel::Force::ready);
 w.configure(true,270,0,false);nap(50);CHECK(w.force()==ps5::wheel::Force::off); // force feedback off lets go of the USB device
 w.configure(true,270,100,false);for(int i=0;i<10;++i){w.drive(b);nap(16);}CHECK(last("force")==127);
 {std::lock_guard g(fake.m);fake.fail=true;}b.command(0x67);for(int i=0;i<20;++i){w.drive(b);nap(16);}
 CHECK(w.force()==ps5::wheel::Force::failed);CHECK(w.state().connected); // steering goes on
 {std::lock_guard g(fake.m);fake.fail=false;}
 w.configure(false,270,100,false);nap(2300);CHECK(!w.state().connected);
 w.configure(true,270,100,false);nap(200);for(int i=0;i<10;++i){w.drive(b);nap(16);}CHECK(last("force")==-127);
 // Unplugged, then back: seen only on a port opened afresh, and with the class only in the parsed data.
 {std::lock_guard g(con.m);con.connected=false;con.cls=0;}nap(8000);CHECK(!w.state().connected);
 {std::lock_guard g(con.m);con.connected=con.stale=true;}nap(300);CHECK(!w.state().connected);
 nap(11000);CHECK(w.state().connected);
 // Another device on the port is not a wheel.
 {std::lock_guard g(con.m);con.connected=false;}nap(8000);{std::lock_guard g(con.m);con.connected=true;con.cls=con.parsed=8;}
 nap(1000);CHECK(!w.state().connected);{std::lock_guard g(con.m);con.cls=6;}nap(1200);CHECK(w.state().connected);
 // Signed in but not turned yet: the port is kept until there is data.
 int opens;{std::lock_guard g(con.m);con.valid=false;opens=con.opens;}nap(6500);CHECK(!w.state().connected&&w.state().waiting);
 {std::lock_guard g(con.m);CHECK(con.opens==opens);con.valid=true;}nap(50);CHECK(w.state().connected&&!w.state().waiting);
 for(int i=0;i<10;++i){w.drive(b);nap(16);}
 w.stop();{std::lock_guard g(con.m);CHECK(con.opens==con.closes);}CHECK(!ps5::wheel::shared.running);CHECK(last("force")==0);CHECK(last("spring")==20);{std::lock_guard g(fake.m);CHECK(!fake.open);}
}
int main(int argc,char** argv){
 test_mapping();test_motor();test_settings();test_menu(argc>1?argv[1]:nullptr);test_thread();
 std::printf("%s\n",failures?"FAILED":"all wheel tests passed");return failures!=0;
}
