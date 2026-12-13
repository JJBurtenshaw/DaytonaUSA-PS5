#pragma once
// Generalized from OutRunners v1.0.0 controller lifecycle behavior.
// Reference revision 02f10819b83ef59a0508462b76ac0955bad6b7b4.
// New implementation; no arcade engine code incorporated.
#include <array>
#include <cstdint>
#include <cstddef>
namespace ps5::input {
struct PadState {
    bool connected=false;
    int32_t id=-1;
    uint32_t held=0, pressed=0, released=0;
    std::array<int16_t,6> axes{};
};
class Slots {
    std::array<PadState,4> states_{};
    std::array<uint32_t,4> suppress_{};
public:
    static constexpr std::size_t capacity=4;
    int find(int32_t id) const {
        if(id>=0) for(std::size_t i=0;i<capacity;++i)
            if(states_[i].connected && states_[i].id==id) return int(i);
        return -1;
    }
    int attach(int32_t id,uint32_t raw) {
        if(id<0 || find(id)>=0) return -1;
        for(std::size_t i=0;i<capacity;++i) if(!states_[i].connected) {
            states_[i]=PadState{}; states_[i].connected=true; states_[i].id=id;
            suppress_[i]=raw; return int(i);
        }
        return -1;
    }
    void detach(std::size_t i) { if(i<capacity) { states_[i]=PadState{}; suppress_[i]=0; } }
    void sample(std::size_t i,uint32_t raw,const std::array<int16_t,6>& axes) {
        if(i>=capacity || !states_[i].connected) return;
        auto& s=states_[i]; suppress_[i]&=raw; const auto next=raw&~suppress_[i];
        s.pressed=next&~s.held; s.released=s.held&~next; s.held=next; s.axes=axes;
    }
    const PadState& state(std::size_t i) const { static const PadState empty{}; return i<capacity?states_[i]:empty; }
};
inline float axis_normalized(int16_t raw,float deadzone=0.15f) {
    const float v=raw<0?raw/32768.0f:raw/32767.0f;
    if(!(deadzone>=0 && deadzone<1)) deadzone=0.15f;
    return v>-deadzone && v<deadzone ? 0.0f:v;
}
}
