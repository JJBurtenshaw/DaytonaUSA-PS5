#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
namespace ps5::timing {
using Tick = std::uint64_t; // monotonic nanoseconds, supplied by caller
constexpr Tick second = 1000000000ULL;
constexpr Tick add(Tick a, Tick b) noexcept {
    return b > std::numeric_limits<Tick>::max()-a ? std::numeric_limits<Tick>::max() : a+b;
}
class Pacer {
    unsigned hz_=60, fraction_=0;
    Tick deadline_=0;
    bool active_=false;
    void advance() noexcept {
        if (!hz_) return;
        deadline_=add(deadline_, second/hz_);
        fraction_+=static_cast<unsigned>(second%hz_);
        if(fraction_>=hz_) { deadline_=add(deadline_,1); fraction_-=hz_; }
    }
public:
    bool configure(unsigned hz) noexcept {
        if(hz!=0 && hz!=30 && hz!=60) return false;
        hz_=hz; active_=false; fraction_=0; return true;
    }
    void reset(Tick now) noexcept { deadline_=now; fraction_=0; active_=true; advance(); }
    Tick deadline() const noexcept { return deadline_; }
    Tick remaining(Tick now) const noexcept { return active_ && hz_ && now<deadline_ ? deadline_-now : 0; }
    // Call once after rendering and any wait. Skip missed slots; rebase after a long stall.
    void finish(Tick now) noexcept {
        if(!active_ || !hz_) { reset(now); return; }
        if(now<deadline_) return;
        if(now-deadline_>=second || deadline_==std::numeric_limits<Tick>::max()) { reset(now); return; }
        do { advance(); } while(deadline_<=now && deadline_!=std::numeric_limits<Tick>::max());
    }
};
class SimulationClock {
    Tick last_=0; bool active_=false;
public:
    void reset(Tick now) noexcept { last_=now; active_=true; }
    Tick sample(Tick now, Tick cap=250000000ULL) noexcept {
        Tick delta=active_ && now>=last_ ? now-last_ : 0;
        reset(now); return std::min(delta,cap);
    }
};
struct FrameSample { Tick frame=0, update=0, render=0, present=0, wait=0; };
struct Statistics { std::size_t count=0; double mean_ns=0, fps=0; Tick p50=0,p90=0,p99=0,maximum=0; };
template<std::size_t Capacity=600> class Profiler {
    static_assert(Capacity>0);
    std::array<FrameSample,Capacity> data_{};
    std::size_t count_=0,next_=0;
public:
    void clear() noexcept { count_=next_=0; }
    void push(FrameSample s) noexcept { data_[next_]=s; next_=(next_+1)%Capacity; count_=std::min(count_+1,Capacity); }
    Statistics stats(Tick FrameSample::*metric=&FrameSample::frame) const noexcept {
        Statistics s{}; s.count=count_; if(!count_) return s;
        std::array<Tick,Capacity> sorted{}; long double sum=0;
        for(std::size_t i=0;i<count_;++i) { sorted[i]=data_[i].*metric; sum+=sorted[i]; }
        std::sort(sorted.begin(),sorted.begin()+count_);
        s.mean_ns=static_cast<double>(sum/count_);
        if(metric==&FrameSample::frame && s.mean_ns>0) s.fps=second/s.mean_ns;
        auto percentile=[&](std::size_t p){return sorted[(count_/100*p+(count_%100*p+99)/100)-1];};
        s.p50=percentile(50); s.p90=percentile(90); s.p99=percentile(99); s.maximum=sorted[count_-1]; return s;
    }
};
}
