#pragma once
#include "ps5_controller_state.hpp"
#include <SDL.h>
namespace ps5::input {
class ControllerManager {
    Slots slots_;
    std::array<SDL_GameController*,Slots::capacity> pads_{};
    static uint32_t buttons(SDL_GameController* p) {
        uint32_t result=0;
        for(int b=0;b<SDL_CONTROLLER_BUTTON_MAX && b<32;++b)
            if(SDL_GameControllerGetButton(p,static_cast<SDL_GameControllerButton>(b))) result|=uint32_t(1)<<b;
        return result;
    }
public:
    ControllerManager()=default;
    ControllerManager(const ControllerManager&)=delete;
    ControllerManager& operator=(const ControllerManager&)=delete;
    // Call shutdown before SDL_Quit. Main-thread ownership only.
    void shutdown() { for(std::size_t i=0;i<pads_.size();++i) { if(pads_[i]) SDL_GameControllerClose(pads_[i]); pads_[i]=nullptr; slots_.detach(i); } }
    void refresh() {
        for(std::size_t i=0;i<pads_.size();++i) if(pads_[i] && !SDL_GameControllerGetAttached(pads_[i])) {
            SDL_GameControllerClose(pads_[i]); pads_[i]=nullptr; slots_.detach(i);
        }
        for(int d=0;d<SDL_NumJoysticks();++d) {
            bool free=false; for(auto* p:pads_) if(!p) free=true;
            if(!free) break;
            if(!SDL_IsGameController(d)) continue;
            const auto id=SDL_JoystickGetDeviceInstanceID(d);
            if(id<0 || slots_.find(id)>=0) continue;
            auto* p=SDL_GameControllerOpen(d); if(!p) continue;
            auto* joy=SDL_GameControllerGetJoystick(p);
            if(!joy || !SDL_GameControllerGetAttached(p) || SDL_JoystickInstanceID(joy)!=id) { SDL_GameControllerClose(p); continue; }
            const int i=slots_.attach(id,buttons(p));
            if(i<0) SDL_GameControllerClose(p); else pads_[i]=p;
        }
    }
    void sample() {
        for(std::size_t i=0;i<pads_.size();++i) if(pads_[i] && SDL_GameControllerGetAttached(pads_[i])) {
            std::array<int16_t,6> axes{};
            for(int a=0;a<6;++a) axes[a]=SDL_GameControllerGetAxis(pads_[i],static_cast<SDL_GameControllerAxis>(a));
            slots_.sample(i,buttons(pads_[i]),axes);
        }
    }
    const PadState& state(std::size_t i) const { return slots_.state(i); }
    SDL_GameController* handle(std::size_t i) const { return i<pads_.size()?pads_[i]:nullptr; }
    int player(SDL_JoystickID id) const { return slots_.find(id); }
};
}
