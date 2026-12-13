#pragma once
#include <cstdint>
#include <algorithm>
namespace ps5::audio {
// All counts are output PCM frames, not bytes or source frames.
struct Limits {
    std::uint32_t low=512, target=4608, high=12000;
    constexpr bool valid() const noexcept { return low>0 && low<target && target<=high; }
};
struct Decision { std::uint32_t accept=0, recover=0, drop=0; bool underrun=false; };
class QueuePolicy {
    Limits limits_{};
    bool running_=false, primed_=false, low_episode_=false;
public:
    bool configure(Limits l) noexcept { if(running_ || !l.valid()) return false; limits_=l; return true; }
    void start() noexcept { running_=true; primed_=false; low_episode_=false; }
    void stop() noexcept { running_=primed_=low_episode_=false; }
    Limits limits() const noexcept { return limits_; }
    bool primed() const noexcept { return primed_; }
    // Call with observed device queue depth and available converted output.
    // Recovery is silence to insert AFTER accepting real PCM; never exceed high.
    Decision plan(std::uint32_t queued, std::uint32_t available) noexcept {
        Decision d{};
        if(!running_) { d.drop=available; return d; }
        const auto space=queued>=limits_.high ? 0u : limits_.high-queued;
        d.accept=std::min(space,available); d.drop=available-d.accept;
        const auto depth=static_cast<std::uint64_t>(queued)+d.accept;
        if(primed_ && queued<limits_.low) {
            d.underrun=!low_episode_; low_episode_=true;
            if(depth<limits_.low) d.recover=limits_.low-static_cast<std::uint32_t>(depth);
        } else if(queued>=limits_.low) low_episode_=false;
        return d;
    }
    // Commit only after successful queue writes; initial playback waits for target.
    void observe_committed(std::uint32_t queued) noexcept { if(running_ && queued>=limits_.target) primed_=true; }
};
// Saturating signed PCM gain, 0..100 percent. No floating point required.
constexpr std::int16_t gain(std::int16_t sample, unsigned percent) noexcept {
    return static_cast<std::int16_t>(static_cast<std::int32_t>(sample)*static_cast<std::int32_t>(std::min(percent,100u))/100);
}
}
