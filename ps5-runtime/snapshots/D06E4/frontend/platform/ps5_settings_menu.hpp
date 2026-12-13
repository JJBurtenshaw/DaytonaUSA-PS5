#pragma once
#include "ps5_settings.hpp"
#include <algorithm>
namespace ps5::menu {
enum class SettingsKey { none, up, down, left, right, accept, cancel };
enum class SettingsAction { none, changed, back };
class SettingsMenu {
 unsigned row_=0; bool confirm_=false;
public:
 unsigned selected() const { return row_; }
 bool confirming() const { return confirm_; }
 void enter(){row_=0;confirm_=false;}
 SettingsAction key(SettingsKey k,settings::Settings& s) {
  using A=SettingsAction; using K=SettingsKey;
  if(confirm_){ if(k==K::cancel) confirm_=false; else if(k==K::accept){confirm_=false;s=settings::Settings{};return A::changed;} return A::none; }
  if(k==K::cancel)return A::back;
  if(k==K::up)row_=(row_+9)%10;
  if(k==K::down)row_=(row_+1)%10;
  if(k!=K::left&&k!=K::right&&k!=K::accept)return A::none;
  if(row_==9)return k==K::accept?A::back:A::none;
  if(row_==8){if(k==K::accept)confirm_=true;return A::none;}
  const int d=k==K::left?-1:1; const auto old=s;
  switch(row_){
   case 0:s.mode=(s.mode+3+d)%3;break;
   case 1:s.stretch=!s.stretch;break;
   case 2:{constexpr unsigned rates[]={30,60,0};int i=s.frame_rate==30?0:s.frame_rate==60?1:2;s.frame_rate=rates[(i+3+d)%3];break;}
   case 3:s.fps=!s.fps;break;
   case 4:s.volume=std::clamp(int(s.volume)+d*10,0,100);break;
   case 5:s.muted=!s.muted;break;
   case 6:s.vibration=std::clamp(int(s.vibration)+d*10,0,100);break;
   case 7:s.deadzone=std::clamp(int(s.deadzone)+d*5,0,50);break;
  }
  return s==old?A::none:A::changed;
 }
};
}
