#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cerrno>
#include <string>
namespace daytona_polish {
struct Settings {
 unsigned sensitivity=100, display=0, volume=100, muted=0, scale=5, output=0, linear=0, music=100, effects=100, deadzone=8;
 // A racing wheel: used at all, lock to lock in degrees, force feedback strength in percent (0 is off).
 unsigned wheel=1, wheel_range=270, wheel_force=70, wheel_invert=0;
 // deadzone (0..30) is the steering stick's dead zone in percent; 8 is the 1.0 behaviour.
 // volume is the main volume. music and effects (0..100) scale the sound board's music and effects voices; both 100 is the arcade mix.
 bool widescreen_3d=true, wide_background_2d=true, stretch_to_fill=false;
 bool operator==(const Settings&) const = default;
};
inline bool valid(const Settings& s){return s.sensitivity>=50&&s.sensitivity<=150&&s.display==0&&s.volume<=100&&s.muted<=1&&s.scale>=1&&s.scale<=5&&s.output<=3&&s.linear<=1&&s.music<=100&&s.effects<=100&&s.deadzone<=30&&s.wheel<=1&&s.wheel_range>=180&&s.wheel_range<=900&&s.wheel_range%10==0&&s.wheel_force<=100&&s.wheel_invert<=1;}
// Steering dead zone steps for the menu. 8 is the default and sits between 5 and 10.
inline unsigned next_deadzone(unsigned v,int d){constexpr unsigned steps[]={0,5,8,10,15,20,25,30};int i=0;while(i<7&&steps[i]<v)++i;if(steps[i]==v||d<0)i+=d;return steps[std::clamp(i,0,7)];}
inline unsigned next_wheel_range(unsigned v,int d){constexpr unsigned steps[]={180,210,240,270,300,360,450,540,720,900};int i=0;while(i<9&&steps[i]<v)++i;if(steps[i]==v||d<0)i+=d;return steps[std::clamp(i,0,9)];}
using Bytes=std::array<uint8_t,22>; // v7; v1 files are 13 bytes, v2-v4 16, v5 18, v6 19
inline uint32_t crc(const uint8_t* p,size_t n){uint32_t c=0xffffffffu;for(size_t i=0;i<n;++i){c^=p[i];for(int j=0;j<8;++j)c=(c>>1)^((c&1)?0xedb88320u:0u);}return ~c;}
// v4 packs scale (bits 0..2), output (3..4), and presentation filter (5) in byte 6. Bits 6..7 reserved.
// v5 is v4 plus music (byte 12) and effects (byte 13) volumes; CRC over bytes 0..13.
// v6 is v5 plus the steering dead zone (byte 14); CRC over bytes 0..14. Older files load with deadzone 8.
// v7 is v6 plus the wheel: on (bit 0) and inverted force (bit 1) in byte 15, range / 10 in byte 16, force in byte 17; CRC over bytes 0..17. Older files load with its defaults.
inline bool encode(const Settings& s,Bytes& out){if(!valid(s))return false;Bytes b={'D','6','P','S',7,uint8_t(s.sensitivity),uint8_t(s.scale|(s.output<<3)|(s.linear<<5)),uint8_t(s.volume),uint8_t(s.muted),uint8_t(s.widescreen_3d),uint8_t(s.wide_background_2d),uint8_t(s.stretch_to_fill),uint8_t(s.music),uint8_t(s.effects),uint8_t(s.deadzone),uint8_t(s.wheel|(s.wheel_invert<<1)),uint8_t(s.wheel_range/10),uint8_t(s.wheel_force)};auto c=crc(b.data(),18);for(unsigned i=0;i<4;++i)b[18+i]=uint8_t(c>>(8*i));out=b;return true;}
inline bool decode(const uint8_t* b,size_t n,Settings& out){
 if(!b||(n!=13&&n!=16&&n!=18&&n!=19&&n!=22)||b[0]!='D'||b[1]!='6'||b[2]!='P'||b[3]!='S')return false;
 const bool legacy=n==13&&b[4]==1; const bool v3=n==16&&b[4]==3; const bool v7=n==22&&b[4]==7; const bool v6=(n==19&&b[4]==6)||v7; const bool v5=(n==18&&b[4]==5)||v6; const bool v4=(n==16&&b[4]==4)||v5; if(!legacy&&!v3&&!v4&&(n!=16||b[4]!=2))return false;
 const size_t payload=n-4;uint32_t c=0;for(unsigned i=0;i<4;++i)c|=uint32_t(b[payload+i])<<(8*i);
 if(c!=crc(b,payload)||(v4?((b[6]&192u)||(b[6]&7u)<1||(b[6]&7u)>5):v3?(b[6]<1||b[6]>5):b[6]>(legacy?2:0))||b[8]>1)return false;
 Settings s{};s.sensitivity=b[5];s.volume=b[7];s.muted=b[8];if(v3)s.scale=b[6];if(v4){s.scale=b[6]&7u;s.output=(b[6]>>3)&3u;s.linear=(b[6]>>5)&1u;}if(v5){s.music=b[12];s.effects=b[13];}if(v6)s.deadzone=b[14];if(v7){if(b[15]>3)return false;s.wheel=b[15]&1u;s.wheel_invert=b[15]>>1;s.wheel_range=b[16]*10u;s.wheel_force=b[17];}
 if(!legacy){if(b[9]>1||b[10]>1||b[11]>1)return false;s.widescreen_3d=b[9]!=0;s.wide_background_2d=b[10]!=0;s.stretch_to_fill=b[11]!=0;}
 if(!valid(s))return false;out=s;return true;
}
// Derived policy. In 4:3 mode the 2D option is retained but has no extra canvas to fill.
inline unsigned logical_width(const Settings& s){return s.widescreen_3d?662u:496u;}
inline bool effective_wide_background(const Settings& s){return s.widescreen_3d&&s.wide_background_2d;}
inline unsigned presentation_mode(const Settings& s){return s.stretch_to_fill||s.widescreen_3d?2u:0u;}
inline unsigned next_output(unsigned current,int delta,unsigned mask){
 mask|=1u; if(current>3 || !(mask&(1u<<current)))return 0;
 for(int i=int(current)+delta;i>=0&&i<=3;i+=delta)if(mask&(1u<<i))return unsigned(i);
 return current;
}
inline const char* output_name(unsigned output){switch(output){case 1:return "1080P";case 2:return "1440P";case 3:return "2160P";default:return "AUTO";}}
enum class Load { missing, invalid, io_error, ok };
inline Load load(const std::string& path,Settings& out){errno=0;auto* f=std::fopen(path.c_str(),"rb");if(!f)return errno==ENOENT?Load::missing:Load::io_error;Bytes b{};auto n=std::fread(b.data(),1,b.size(),f);int extra=std::fgetc(f);bool err=std::ferror(f);int close=std::fclose(f);if(err||close)return Load::io_error;if(extra!=EOF||!decode(b.data(),n,out))return Load::invalid;return Load::ok;}
// Single application-thread writer, same-directory replacement; no power-loss durability claim.
inline bool save(const std::string& path,const Settings& s){Bytes b{};if(!encode(s,b))return false;auto tmp=path+".tmp";auto* f=std::fopen(tmp.c_str(),"wb");if(!f)return false;auto n=std::fwrite(b.data(),1,b.size(),f);int flush=std::fflush(f),close=std::fclose(f);Settings check{};if(n!=b.size()||flush||close||load(tmp,check)!=Load::ok||check!=s){std::remove(tmp.c_str());return false;}if(std::rename(tmp.c_str(),path.c_str())){std::remove(tmp.c_str());return false;}return load(path,check)==Load::ok&&check==s;}
enum class Key { none, up, down, left, right, accept, cancel };
enum class Page { closed, pause, settings, graphics, sound, controls, exit_confirm, reset_confirm, credits };
enum class Action { none, resume, exit, changed };
class Menu {
 Page page_=Page::closed; unsigned row_=0, output_mask_=1, active_output_=0; bool linear_available_=false;
 void go(Page page,unsigned row=0){page_=page;row_=row;}
public:
 // Rows on a page, 0 for the ones without a list.
 static unsigned rows(Page p){switch(p){case Page::pause:return 4;case Page::settings:case Page::sound:return 5;case Page::graphics:case Page::controls:return 7;default:return 0;}}
 Page page()const{return page_;} unsigned row()const{return row_;}
 void set_display_caps(unsigned mask,unsigned active,bool linear){output_mask_=(mask&15u)|1u;active_output_=active;linear_available_=linear;}
 unsigned output_mask()const{return output_mask_;} unsigned active_output()const{return active_output_;} bool linear_available()const{return linear_available_;}
 void enter(){if(page_==Page::closed){page_=Page::pause;row_=0;}}
 Action key(Key k,Settings& s){
  if(page_==Page::closed)return Action::none;
  if(page_==Page::exit_confirm){if(k==Key::cancel)go(Page::pause,3);else if(k==Key::accept){page_=Page::closed;return Action::exit;}return Action::none;}
  if(page_==Page::reset_confirm){if(k==Key::cancel)go(Page::settings,3);else if(k==Key::accept){go(Page::settings,3);auto old=s;s=Settings{};return old==s?Action::none:Action::changed;}return Action::none;}
  if(page_==Page::credits){if(k==Key::cancel||k==Key::accept)go(Page::pause,2);return Action::none;}
  const unsigned count=rows(page_);
  if(k==Key::up)row_=(row_+count-1)%count;
  if(k==Key::down)row_=(row_+1)%count;
  const bool accept=k==Key::accept;
  if(page_==Page::pause){
   if(k==Key::cancel||(accept&&row_==0)){page_=Page::closed;return Action::resume;}
   if(accept)switch(row_){case 1:go(Page::settings);break;case 2:go(Page::credits);break;default:go(Page::exit_confirm);break;}
   return Action::none;
  }
  // The last row of every settings page is BACK.
  const bool back=k==Key::cancel||(accept&&row_==count-1);
  if(page_==Page::settings){
   if(back)go(Page::pause,1);
   else if(accept)switch(row_){case 0:go(Page::graphics);break;case 1:go(Page::sound);break;case 2:go(Page::controls);break;default:go(Page::reset_confirm);break;}
   return Action::none;
  }
  if(back){go(Page::settings,page_==Page::graphics?0:page_==Page::sound?1:2);return Action::none;}
  if(k!=Key::left&&k!=Key::right&&!accept)return Action::none;
  const auto old=s;const int d=k==Key::left?-1:1;
  auto toggle=[&](bool v){return accept?!v:k==Key::right;};
  auto level=[&](unsigned& v){v=unsigned(std::clamp(int(v)+d*10,0,100));};
  if(page_==Page::graphics)switch(row_){
   case 0:s.widescreen_3d=toggle(s.widescreen_3d);break;
   case 1:s.wide_background_2d=toggle(s.wide_background_2d);break;
   case 2:s.stretch_to_fill=toggle(s.stretch_to_fill);break;
   case 3:s.scale=unsigned(std::clamp(int(s.scale)+d,1,5));break;
   case 4:s.output=next_output(s.output,d,output_mask_);break;
   case 5:s.linear=linear_available_?unsigned(std::clamp(int(s.linear)+d,0,1)):0;break;
  }
  else if(page_==Page::sound)switch(row_){
   case 0:level(s.volume);break;
   case 1:level(s.music);break;
   case 2:level(s.effects);break;
   case 3:s.muted=toggle(s.muted!=0);break;
  }
  else switch(row_){
   case 0:s.sensitivity=unsigned(std::clamp(int(s.sensitivity)+d*10,50,150));break;
   case 1:if(!accept)s.deadzone=next_deadzone(s.deadzone,d);break;
   case 2:s.wheel=toggle(s.wheel!=0);break;
   case 3:if(!accept)s.wheel_range=next_wheel_range(s.wheel_range,d);break;
   case 4:if(!accept)level(s.wheel_force);break;
   case 5:s.wheel_invert=toggle(s.wheel_invert!=0);break;
  }
  return old==s?Action::none:Action::changed;
 }
};
}
