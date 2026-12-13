#pragma once
#include <SDL.h>
#include <cstddef>
#include "ps5_audio_queue.hpp"
namespace ps5::audio {
struct StreamStats {
    std::uint64_t accepted=0, dropped=0, silence=0, underruns=0, errors=0;
    std::uint32_t peak_queue=0;
};
// Single producer, application thread only. Initialize after video startup.
class NativeStream {
    SDL_AudioDeviceID device_=0;
    SDL_AudioStream* stream_=nullptr;
    QueuePolicy policy_;
    StreamStats stats_{};
    bool subsystem_=false, paused_=true, started_=false;
    int channels_=0;
    unsigned volume_=100;
    bool muted_=false;
    Sint16 scratch_[2048]{};
    bool fail() noexcept;
    bool drain() noexcept;
    bool write(const Sint16*, std::uint32_t, bool) noexcept;
    void reset_queue() noexcept;
public:
    NativeStream()=default;
    ~NativeStream();
    NativeStream(const NativeStream&)=delete;
    NativeStream& operator=(const NativeStream&)=delete;
    bool initialize(int source_rate, int channels, Limits limits={}) noexcept;
    void shutdown() noexcept;
    bool ready() const noexcept { return device_ && stream_; }
    bool submit(const Sint16* pcm, std::size_t frames) noexcept;
    bool service() noexcept;
    void pause() noexcept;
    void resume() noexcept;
    void set_volume(unsigned percent) noexcept;
    void set_muted(bool muted) noexcept;
    std::uint32_t queued_frames() const noexcept;
    const StreamStats& stats() const noexcept { return stats_; }
};
}
