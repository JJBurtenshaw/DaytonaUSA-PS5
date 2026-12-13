#pragma once
#include <cstdint>
namespace daytona_runtime {
// Extend SDL's wrapping millisecond clock by sampling at least once per wrap.
class Clock {
    std::uint32_t previous_;
    std::uint64_t elapsed_=0;
public:
    explicit Clock(std::uint32_t now):previous_(now) {}
    void discard(std::uint32_t now) { previous_=now; } // paused wall time is not arcade time
    std::uint64_t sample(std::uint32_t now) {
        elapsed_+=static_cast<std::uint32_t>(now-previous_);
        previous_=now; return elapsed_;
    }
};
// Exactly floor(n * 656 * 424 * 1000 / 16000000), without multiplying n.
class Pacing {
    std::uint64_t due_=0, remainder_=0;
public:
    std::uint64_t advance() {
        remainder_+=656ULL*424ULL*1000ULL;
        due_+=remainder_/16000000ULL;
        remainder_%=16000000ULL;
        return due_;
    }
};
// Arcade TEST is asserted only after a continuous one-second hold.
class TestHold {
    bool active_=false;
    std::uint32_t start_=0;
public:
    void reset(){active_=false;}
    bool sample(bool held,std::uint32_t now){
        if(!held){reset();return false;}
        if(!active_){active_=true;start_=now;return false;}
        return static_cast<std::uint32_t>(now-start_)>=1000u;
    }
};
// Development-only deliberate exit gesture. No arcade button is remapped.
class ExitHold {
    bool active_=false;
    std::uint32_t start_=0;
public:
    bool sample(bool both, std::uint32_t now) {
        if(!both) { active_=false; return false; }
        if(!active_) { active_=true; start_=now; return false; }
        return static_cast<std::uint32_t>(now-start_)>=2000u;
    }
};
}
