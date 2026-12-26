#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
// Port-side adapter derived from the audited upstream controls.cpp and Vita
// controls.h conventions (de1fc57448b1165864a1000241414aca244d7a80).
// Keep the upstream license/third-party notices with the original engine.
namespace daytona_input {
struct Sample {
    bool connected=false;
    int steer=0, accel=0, brake=0;
    bool test=false, service=false, start=false, view1=false, view2=false, view3=false, view4=false;
    bool up_edge=false, down_edge=false;
    // A racing wheel, at its own resolution: when it steers, wheel_x (-1..1) replaces
    // steer, without the stick's dead zone and sensitivity. Its pedals add to the triggers.
    bool wheel=false;
    float wheel_x=0, wheel_gas=0, wheel_brake=0;
};
inline float magnitude(int raw, float deadzone=0.08f) {
    const float x=std::clamp(raw/32767.0f,0.0f,1.0f);
    return x<=deadzone?0.0f:(x-deadzone)/(1.0f-deadzone);
}
class Mapping {
    int gear_=1;
public:
    int gear() const { return gear_; }
    template<class Inputs> Inputs map(const Sample& p, unsigned sensitivity=100, unsigned deadzone=8) {
        Inputs in{};
        if(!p.connected) return in; // exact neutral baseline, including switches
        const float dz=std::min(deadzone,30u)/100.0f; // steering only; pedals keep 8%
        const float s=magnitude(p.steer,dz)-magnitude(-p.steer,dz);
        const float adjusted = p.wheel ? std::clamp(p.wheel_x,-1.0f,1.0f) : sensitivity==100 ? s : std::clamp(s*(std::clamp(sensitivity,50u,150u)/100.0f),-1.0f,1.0f);
        in.steer=static_cast<uint8_t>(std::lround(128.0f+96.0f*adjusted));
        in.accel=static_cast<uint8_t>(std::lround(32.0f+192.0f*std::max(magnitude(p.accel),std::clamp(p.wheel_gas,0.0f,1.0f))));
        in.brake=static_cast<uint8_t>(std::lround(32.0f+192.0f*std::max(magnitude(p.brake),std::clamp(p.wheel_brake,0.0f,1.0f))));
        gear_=std::clamp(gear_+int(p.up_edge)-int(p.down_edge),1,4);
        constexpr uint8_t gearcode[]={0,2,1,6,5};
        in.in1=static_cast<uint8_t>((in.in1&~0x70)|(gearcode[gear_]<<4));
        // Native arcade test/service switches. Coin bit stays inactive; use genuine Free Play.
        auto low=[](uint8_t& v,uint8_t mask,bool pressed){if(pressed)v=static_cast<uint8_t>(v&~mask);};
        low(in.in0,0x04,p.test); low(in.in0,0x08,p.service); low(in.in0,0x10,p.start);
        low(in.in0,0x20,p.view1); low(in.in0,0x40,p.view2);
        low(in.in0,0x80,p.view3); low(in.in1,0x01,p.view4);
        return in;
    }
};
}
