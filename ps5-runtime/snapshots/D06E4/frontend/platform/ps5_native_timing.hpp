#pragma once
#include <SDL.h>
#include "ps5_frame_timing.hpp"
namespace ps5::timing {
// One instance per application loop; initialize after SDL timer startup.
class NativeTiming {
    Tick frequency_=0, origin_=0, last_=0, start_=0;
    Pacer pacer_;
    SimulationClock simulation_;
    Profiler<> profiler_;
public:
    bool initialize(unsigned hz=60) noexcept {
        frequency_=SDL_GetPerformanceFrequency();
        if(!frequency_ || !pacer_.configure(hz)) return false;
        origin_=SDL_GetPerformanceCounter(); last_=0; reset(); return true;
    }
    Tick now() noexcept {
        if(!frequency_) return last_;
        const Tick counter=SDL_GetPerformanceCounter();
        if(counter<origin_) return last_;
        const Tick elapsed=counter-origin_;
        const Tick whole=elapsed/frequency_;
        if(whole>std::numeric_limits<Tick>::max()/second)
            return last_=std::numeric_limits<Tick>::max();
        // 128-bit intermediate avoids overflow in fractional tick conversion.
        const Tick fraction=static_cast<Tick>(static_cast<__uint128_t>(elapsed%frequency_)*second/frequency_);
        return last_=std::max(last_,add(whole*second,fraction));
    }
    bool configure(unsigned hz) noexcept {
        if(!frequency_ || !pacer_.configure(hz)) return false;
        reset(); return true;
    }
    void reset() noexcept {
        const auto t=now(); pacer_.reset(t); simulation_.reset(t); profiler_.clear(); start_=t;
    }
    Tick begin(Tick cap=250000000ULL) noexcept { start_=now(); return simulation_.sample(start_,cap); }
    Tick start() const noexcept { return start_; }
    // Coarse sleep followed by a short spin. Bound spin duration in normal operation.
    void finish(Tick update, Tick render, Tick present) noexcept {
        const Tick wait_start=now();
        for(Tick left=pacer_.remaining(now()); left; left=pacer_.remaining(now())) {
            if(left>2000000ULL) SDL_Delay(static_cast<Uint32>((left-1000000ULL)/1000000ULL));
        }
        const Tick end=now();
        pacer_.finish(end);
        profiler_.push({end-start_,update,render,present,end-wait_start});
    }
    const Profiler<>& profile() const noexcept { return profiler_; }
};
}
