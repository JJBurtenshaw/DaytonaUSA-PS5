#pragma once
#include "daytona_polish.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
namespace daytona_menu_bitmap {
// Glyph table reused from Starter v2 ps5_debug_text.hpp; see project LICENSE.
inline const char* glyph(char c)
        {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            switch (c)
            {
                case '0': return "111101101101111";
                case '1': return "010110010010111";
                case '2': return "111001111100111";
                case '3': return "111001111001111";
                case '4': return "101101111001001";
                case '5': return "111100111001111";
                case '6': return "111100111101111";
                case '7': return "111001001001001";
                case '8': return "111101111101111";
                case '9': return "111101111001111";

                case 'F': return "111100110100100";
                case 'P': return "110101110100100";
                case 'S': return "111100111001111";
                case 'M': return "101111111101101";

                // Full alphabet adapted from OutRunners-PS5 v1.0.0 (02f10819b83ef59a0508462b76ac0955bad6b7b4).
                // Modified 2026-11-25 for Starter v2; see project LICENSE.
                case 'A': return "010101111101101";
                case 'B': return "110101110101110";
                case 'C': return "111100100100111";
                case 'D': return "110101101101110";
                case 'E': return "111100110100111";
                case 'G': return "111100101101111";
                case 'H': return "101101111101101";
                case 'I': return "111010010010111";
                case 'J': return "001001001101111";
                case 'K': return "101101110101101";
                case 'L': return "100100100100111";
                case 'N': return "101111111111101";
                case 'O': return "111101101101111";
                case 'Q': return "111101101111001";
                case 'R': return "110101110101101";
                case 'T': return "111010010010010";
                case 'U': return "101101101101111";
                case 'V': return "101101101101010";
                case 'W': return "101101111111101";
                case 'X': return "101101010101101";
                case 'Y': return "101101010010010";
                case 'Z': return "111001010100111";

                case '.': return "000000000000010";
                case '-': return "000000111000000";

                case ' ': return "000000000000000";
                case ':': return "000010000010000";
                case '?': return "111001011000010";
                case '!': return "010010010000010";
                case '/': return "001001010100100";
                case '%': return "101001010100101";
                case '+': return "000010111010000";
                case '_': return "000000000000111";
                case '=': return "000111000111000";
                case '(': return "010100100100010";
                case ')': return "010001001001010";
                default: return "111001011000010";
            }
        }
constexpr unsigned width=496,height=384;
using Pixels=std::array<uint32_t,width*height>;
inline void rect(Pixels& p,unsigned x,unsigned y,unsigned w,unsigned h,uint32_t color){
 for(unsigned j=y;j<height && j-y<h;++j)for(unsigned i=x;i<width && i-x<w;++i)p[j*width+i]=color;
}
inline void text(Pixels& p,unsigned x,unsigned y,const char* s,unsigned scale,uint32_t color){
 for(;*s && x<width;++s,x+=4*scale){const char* b=glyph(*s);for(unsigned r=0;r<5;++r)for(unsigned c=0;c<3;++c)if(b[r*3+c]=='1')rect(p,x+c*scale,y+r*scale,scale,scale,color);}
}
// Rounded native bitmap switch, rendered independently of gameplay resolution.
inline void toggle_switch(Pixels& p,unsigned x,unsigned y,bool on){
 constexpr unsigned w=48,h=18,r=9;const uint32_t track=on?0xff279c68u:0xff666b73u;
 for(unsigned j=0;j<h;++j)for(unsigned i=0;i<w;++i){
  int cx=i<r?int(r)-1:i>=w-r?int(w-r):int(i), dx=int(i)-cx,dy=int(j)-8;
  if(dx*dx+dy*dy<=r*r)rect(p,x+i,y+j,1,1,track);
 }
 const int cx=on?38:9;
 for(int j=1;j<17;++j)for(int i=cx-7;i<=cx+7;++i){int dx=i-cx,dy=j-9;if(dx*dx+dy*dy<=49)rect(p,x+unsigned(i),y+unsigned(j),1,1,0xfff2f5fau);}
}
// Volume level: a 80x7 track filled in proportion to 0..100.
inline void level_bar(Pixels& p,unsigned x,unsigned y,unsigned percent){
 constexpr unsigned w=80,h=7;const unsigned fill=std::min(percent,100u)*w/100;
 rect(p,x,y,w,h,0xff666b73u);rect(p,x,y,fill,h,0xff279c68u);
}
inline void draw(Pixels& p,const daytona_polish::Menu& m,const daytona_polish::Settings& s,bool load_warning,const char* wheel_status="",const char* force_status=""){
 using daytona_polish::Page;constexpr uint32_t bg=0xff101b2d,white=0xfff2f5fa,accent=0xff245e9d,dim=0xffadbfda;
 p.fill(bg);rect(p,0,0,width,7,0xffe12e38);text(p,32,24,"DAYTONA USA",5,white);
 // One row of a list, with a switch or a level bar at the right.
 struct Row{char label[40]="";int on=-1,level=-1;};
 Row rows[7];const unsigned count=daytona_polish::Menu::rows(m.page());
 const bool section=m.page()==Page::graphics||m.page()==Page::sound||m.page()==Page::controls;
 auto row=[&](unsigned i,const char* format,auto... args)->Row&{
  if constexpr(sizeof...(args)==0)std::snprintf(rows[i].label,sizeof rows[i].label,"%s",format);
  else std::snprintf(rows[i].label,sizeof rows[i].label,format,args...);
  return rows[i];
 };
 if(m.page()==Page::pause){text(p,32,65,"PAUSED",3,dim);row(0,"RESUME GAME");row(1,"SETTINGS");row(2,"CREDITS");row(3,"EXIT GAME");}
 else if(m.page()==Page::settings){text(p,32,65,"SETTINGS",3,dim);row(0,"GRAPHICS");row(1,"SOUND");row(2,"CONTROLS");row(3,"RESET DEFAULTS");row(4,"BACK");}
 else if(m.page()==Page::graphics){
  text(p,32,65,"GRAPHICS",3,dim);
  row(0,"WIDESCREEN (3D)").on=s.widescreen_3d;row(1,"WIDE BACKGROUND (2D)").on=s.wide_background_2d;row(2,"STRETCH TO FILL SCREEN").on=s.stretch_to_fill;
  row(3,"INTERNAL RESOLUTION: %uX",s.scale);
  row(4,"OUTPUT NEXT: %s%s",daytona_polish::output_name(s.output),(m.output_mask()&(1u<<s.output))?"":" (N/A)");
  row(5,"FILTER: %s%s",s.linear&&m.linear_available()?"LINEAR":"NEAREST",!m.linear_available()?" (LINEAR N/A)":"");
  row(6,"BACK");
  char active[48];std::snprintf(active,sizeof active,"ACTIVE OUTPUT: %s / RESTART TO APPLY",daytona_polish::output_name(m.active_output()));text(p,32,292,active,2,dim);
 }
 else if(m.page()==Page::sound){
  text(p,32,65,"SOUND",3,dim);
  row(0,"MAIN VOLUME: %u%%",s.volume).level=int(s.volume);row(1,"MUSIC: %u%%",s.music).level=int(s.music);row(2,"SOUND FX: %u%%",s.effects).level=int(s.effects);
  row(3,"MUTE").on=s.muted!=0;row(4,"BACK");
 }
 else if(m.page()==Page::controls){
  text(p,32,65,"CONTROLS",3,dim);
  row(0,"STICK SENSITIVITY: %u%%",s.sensitivity);row(1,"STICK DEAD ZONE: %u%%",s.deadzone);
  row(2,"USE STEERING WHEEL").on=s.wheel!=0;row(3,"WHEEL ROTATION: %u DEGREES",s.wheel_range);
  (s.wheel_force?row(4,"FORCE FEEDBACK: %u%%",s.wheel_force):row(4,"FORCE FEEDBACK: OFF")).level=int(s.wheel_force);
  row(5,"REVERSE FORCE").on=s.wheel_invert!=0;row(6,"BACK");
  text(p,32,278,wheel_status,2,dim);text(p,32,292,force_status,2,dim);
  text(p,32,308,"X O SQUARE TRIANGLE: VIEWS / PADDLES: GEARS",2,dim);text(p,32,322,"OPTIONS: START / L3 OR R3: PAUSE MENU",2,dim);
 }
 else if(m.page()==Page::credits){
  text(p,32,65,"CREDITS",3,dim);
  text(p,32,101,"ORIGINAL ARCADE GAME",2,dim);text(p,32,119,"SEGA / AM2",3,white);
  text(p,32,150,"UPSTREAM RECOMPILATION",2,dim);text(p,32,168,"BEN TEMPLEMAN AND CONTRIBUTORS",3,white);
  text(p,32,199,"PLAYSTATION 5 PORT",2,dim);text(p,32,217,"JJBURTENSHAW",3,white);
  text(p,32,250,"YMFM / SDL / PS5 PAYLOAD SDK / MESA",2,white);
  text(p,32,278,"THANKS TO THE HOMEBREW COMMUNITY",2,white);
  text(p,32,307,"INDEPENDENT HOMEBREW PROJECT",2,dim);
 }
 else {text(p,32,65,m.page()==Page::exit_confirm?"EXIT GAME?":"RESET SETTINGS?",3,dim);text(p,32,140,"X CONFIRM / O CANCEL",3,white);}
 for(unsigned i=0;i<count;++i){
  const unsigned y=95+i*(section?25:36);
  if(i==m.row())rect(p,24,y-5,448,25,accent);
  text(p,32,y,rows[i].label,3,white);
  if(rows[i].on>=0)toggle_switch(p,412,y-2,rows[i].on!=0);
  if(rows[i].level>=0)level_bar(p,380,y+4,unsigned(rows[i].level));
 }
 if(load_warning)text(p,32,336,"SETTINGS INVALID - USING DEFAULTS",2,0xffffc060);
 text(p,32,352,m.page()==Page::credits?"X / O BACK":"DPAD MOVE / X SELECT / O BACK",2,dim);
}
}
