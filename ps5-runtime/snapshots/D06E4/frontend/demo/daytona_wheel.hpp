#pragma once
// A racing wheel's part of the controls, without any system calls: what the
// wheel reports, how it becomes the cabinet's steering, pedals and buttons,
// and what the drive board's state asks of the wheel's motor.
// The thread that talks to the wheel is platform/ps5_wheel.hpp.
#include "runtime/drive_board.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace daytona_wheel {
// SDL game controller buttons, so the wheel's can be merged with a pad's.
enum : uint32_t { btn_a=1u<<0, btn_b=1u<<1, btn_x=1u<<2, btn_y=1u<<3, btn_back=1u<<4, btn_start=1u<<6,
 btn_l1=1u<<9, btn_r1=1u<<10, btn_up=1u<<11, btn_down=1u<<12, btn_left=1u<<13, btn_right=1u<<14 };
// libScePad reports the wheel's buttons in the DualSense's bits. L3 and R3 open
// the pause menu: a G29 has no touchpad, and Options is the cabinet's START.
inline uint32_t buttons(uint32_t raw){
 constexpr struct{uint32_t bit,sdl;} map[]={{0x4000,btn_a},{0x2000,btn_b},{0x8000,btn_x},{0x1000,btn_y},
  {0x0400,btn_l1},{0x0800,btn_r1},{0x0008,btn_start},{0x0002,btn_back},{0x0004,btn_back},
  {0x0010,btn_up},{0x0020,btn_right},{0x0040,btn_down},{0x0080,btn_left}};
 uint32_t out=0;for(const auto& m:map)if(raw&m.bit)out|=m.sdl;return out;
}
constexpr uint32_t raw_l2=0x0100, raw_r2=0x0200; // the wheel's own L2 and R2 floor the brake and the gas
struct State {
 bool connected=false;
 bool waiting=false;     // on the console, but no data yet: it may want turning first
 float angle=0;          // degrees, left negative
 float gas=0, brake=0;   // 0..1
 uint32_t buttons=0;     // btn_*
};
// A pedal reads 65535 until the wheel's first report: 0 until it is seen below that.
struct Pedal {
 bool live=false;
 float value(uint16_t raw){if(raw<0xff00)live=true;return live?float(raw)/65535.0f:0.0f;}
};
// Steering position, -1..1, for a lock-to-lock range in degrees.
inline float position(float angle,unsigned range){return std::isfinite(angle)?std::clamp(angle/(float(range)*0.5f),-1.0f,1.0f):0.0f;}
// The pedals' first 2% is ignored, so a foot resting on one doesn't press it.
inline float pedal(float v){return v<=0.02f?0.0f:std::min((v-0.02f)/0.98f,1.0f);}
// Which of the wheel and the pad's stick steers while both are there. The wheel
// does, until the stick is pushed more than half way (stick drift never gets
// there), and again once the wheel is turned 10 degrees from where it then was.
class Arbiter {
 bool stick_=false;float at_=0;
public:
 bool wheel(const State& w,int stick_raw){
  if(!w.connected){stick_=false;return false;}
  if(std::abs(stick_raw)>16384){stick_=true;at_=w.angle;}
  else if(stick_ && std::fabs(w.angle-at_)>10.0f)stick_=false;
  return !stick_;
 }
};
// What the motor should do: the wheel's own centring spring in percent, and a
// constant force, -127 (left) to 127 (right).
struct Motor { unsigned spring=0; int force=0; bool operator==(const Motor&) const = default; };
constexpr unsigned rest_spring=20; // outside the game and while the board's motor is off
// `live` is false while the game is paused or not running. The board's springs
// use the wheel's spring, which doesn't shake as one worked out here could over
// USB; uncentring and the constant force use the constant force. The board's
// resistance (a brake) has no command known to work on this wheel: no force.
inline Motor motor(const rt::DriveBoard& board,bool live,float x,unsigned strength,bool invert){
 using Effect=rt::DriveBoard::Effect;
 const float k=float(std::min(strength,100u))/100.0f;
 if(!live||!board.motor_on)return {rest_spring,0};
 Motor m{};
 const float centre=std::max(board.level(Effect::Centre),board.level(Effect::CentreDeadZone));
 m.spring=unsigned(std::lround(centre*k*20.0f))*5u; // 5% steps
 const float push=board.effect==Effect::Uncentre||board.effect==Effect::Force?board.motor(x):0.0f;
 m.force=std::clamp(int(std::lround(push*k*127.0f)),-127,127);
 if(std::abs(m.force)<3)m.force=0;
 if(invert)m.force=-m.force;
 return m;
}
}
