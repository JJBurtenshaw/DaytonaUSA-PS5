#pragma once
#include "daytona_input_mapping.hpp"
#include "daytona_runtime.hpp"
#include "daytona_pause_gate.hpp"
#include "daytona_polish.hpp"
#include "daytona_wheel.hpp"
#include "../platform/ps5_controller_manager.hpp"
#include "../platform/ps5_platform.hpp"
namespace daytona_input {
class Session {
    ps5::input::ControllerManager manager_;
    Mapping mapping_;
    daytona_runtime::ExitHold exit_hold_;
    daytona_runtime::TestHold test_hold_;
    bool quit_=false, connected_=false;
    ps5::input::PadState pad_{};
    daytona_polish::ReleaseGate release_;
    daytona_wheel::State wheel_{};
    daytona_wheel::Arbiter arbiter_;
    bool wheel_steers_=false;
    static bool bit(uint32_t mask,SDL_GameControllerButton b) {
        return (mask&(uint32_t(1)<<static_cast<unsigned>(b)))!=0;
    }
public:
    ~Session() { if(ps5::input_initialized()) manager_.shutdown(); }
    bool quit_requested() const { return quit_; }
    // `wheel` is the racing wheel's latest state. It is player 1's controller as well
    // as the pad, so its buttons are merged into the pad's; it also works on its own.
    void poll(const daytona_wheel::State& wheel={}) {
        ps5::update_input(); // qualified PS5 path: never SDL_PollEvent/PumpEvents
        SDL_Event event{};
        for(unsigned i=0;i<256 && ps5::next_event(event);++i) {
            if(event.type==SDL_QUIT || event.type==SDL_APP_TERMINATING) quit_=true;
        } // bounded queue drain
        manager_.refresh();
        manager_.sample();
        const auto& p=manager_.state(0); // single arcade cabinet / P1 only
        pad_=p;
        connected_=p.connected && manager_.handle(0) && SDL_GameControllerGetAttached(manager_.handle(0));
        if(!connected_){pad_={};test_hold_.reset();}
        const bool both=connected_ && bit(p.held,SDL_CONTROLLER_BUTTON_LEFTSTICK)
            && bit(p.held,SDL_CONTROLLER_BUTTON_RIGHTSTICK);
        if(exit_hold_.sample(both,SDL_GetTicks())) quit_=true;
        if(wheel.connected) {
            // a button already down as the wheel connects is not a press
            const uint32_t before=wheel_.connected?wheel_.buttons:wheel.buttons;
            pad_.held|=wheel.buttons; pad_.pressed|=wheel.buttons&~before; connected_=true;
        }
        wheel_=wheel;
        wheel_steers_=arbiter_.wheel(wheel_,pad_.axes[SDL_CONTROLLER_AXIS_LEFTX]);
    }
    bool wheel_steers() const {return wheel_steers_;} // false: there is none, or the pad's stick has taken over
    bool pause_edge() const {return connected_ && (bit(pad_.pressed,SDL_CONTROLLER_BUTTON_TOUCHPAD)||bit(pad_.pressed,SDL_CONTROLLER_BUTTON_BACK));}
    daytona_polish::Key menu_key() const {
        using K=daytona_polish::Key;
        if(!connected_)return K::none;
        const auto b=pad_.pressed;
        if(bit(b,SDL_CONTROLLER_BUTTON_B)||pause_edge())return K::cancel;
        if(bit(b,SDL_CONTROLLER_BUTTON_A))return K::accept;
        if(bit(b,SDL_CONTROLLER_BUTTON_DPAD_UP))return K::up;
        if(bit(b,SDL_CONTROLLER_BUTTON_DPAD_DOWN))return K::down;
        if(bit(b,SDL_CONTROLLER_BUTTON_DPAD_LEFT))return K::left;
        if(bit(b,SDL_CONTROLLER_BUTTON_DPAD_RIGHT))return K::right;
        return K::none;
    }
    void suppress_held(){release_.block(pad_.held);test_hold_.reset();}
    template<class Inputs> Inputs map(unsigned sensitivity, unsigned deadzone=8, unsigned wheel_range=270) {
        Sample s{};s.connected=connected_;
        if(quit_ || !s.connected){test_hold_.reset();release_.filter(0);return mapping_.map<Inputs>(Sample{},sensitivity,deadzone);}
        const auto& p=pad_;
        const uint32_t held=release_.filter(p.held),pressed=release_.edges(p.pressed);
        s.steer=p.axes[SDL_CONTROLLER_AXIS_LEFTX];
        s.accel=p.axes[SDL_CONTROLLER_AXIS_TRIGGERRIGHT];
        s.brake=p.axes[SDL_CONTROLLER_AXIS_TRIGGERLEFT];
        s.wheel=wheel_steers_;s.wheel_x=daytona_wheel::position(wheel_.angle,wheel_range);
        s.wheel_gas=daytona_wheel::pedal(wheel_.gas);s.wheel_brake=daytona_wheel::pedal(wheel_.brake);
        s.test=test_hold_.sample(bit(held,SDL_CONTROLLER_BUTTON_DPAD_UP),SDL_GetTicks());
        s.service=bit(held,SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        s.start=bit(held,SDL_CONTROLLER_BUTTON_START);
        s.view1=bit(held,SDL_CONTROLLER_BUTTON_A);
        s.view2=bit(held,SDL_CONTROLLER_BUTTON_B);
        s.view3=bit(held,SDL_CONTROLLER_BUTTON_X);
        s.view4=bit(held,SDL_CONTROLLER_BUTTON_Y);
        s.up_edge=bit(pressed,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        s.down_edge=bit(pressed,SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        return mapping_.map<Inputs>(s,sensitivity,deadzone);
    }
};
}
