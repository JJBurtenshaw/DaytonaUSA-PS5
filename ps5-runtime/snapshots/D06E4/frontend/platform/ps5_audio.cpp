#include "ps5_audio.hpp"

#include <algorithm>

namespace ps5
{
    Audio::~Audio()
    {
        shutdown();
    }

    bool Audio::initialize()
    {
        if (ready())
            return true;

        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
            return false;

        subsystem_ = true;

        SDL_AudioSpec desired{};
        SDL_AudioSpec obtained{};

        desired.freq = 48000;
        desired.format = AUDIO_S16SYS;
        desired.channels = 2;
        desired.samples = 512;
        desired.callback = nullptr;

        device_ = SDL_OpenAudioDevice(
            nullptr,
            0,
            &desired,
            &obtained,
            0
        );

        if (!device_)
        {
            shutdown();
            return false;
        }

        if (obtained.freq != 48000 ||
            obtained.format != AUDIO_S16SYS ||
            obtained.channels != 2)
        {
            shutdown();

            SDL_SetError(
                "Unexpected PCM audio format");

            return false;
        }

        SDL_PauseAudioDevice(device_, 0);

        return true;
    }

    void Audio::shutdown()
    {
        if (device_)
        {
            SDL_PauseAudioDevice(device_, 1);
            SDL_ClearQueuedAudio(device_);
            SDL_CloseAudioDevice(device_);

            device_ = 0;
        }

        if (subsystem_)
        {
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            subsystem_ = false;
        }
    }

    bool Audio::queue(
        const Sint16* samples,
        std::size_t frames)
    {
        if (!ready())
            return false;

        if (frames == 0)
            return true;

        if (!samples)
            return false;

        // Limit queued playback to approximately
        // 250ms to avoid unbounded memory growth.
        constexpr Uint32 maximum_frames = 12000;

        const Uint32 pending = queued_frames();

        if (pending > maximum_frames ||
            frames > maximum_frames - pending)
        {
            return SDL_SetError(
                "Audio queue capacity exceeded") == 0;
        }

        const int gain = muted_ ? 0 : volume_;

        while (frames)
        {
            const std::size_t count =
                std::min(
                    frames,
                    static_cast<std::size_t>(1024)
                );

            const std::size_t sample_count =
                count * 2;

            for (std::size_t i = 0;
                 i < sample_count;
                 ++i)
            {
                scratch_[i] =
                    static_cast<Sint16>(
                        static_cast<int>(samples[i]) *
                        gain / 100
                    );
            }

            if (SDL_QueueAudio(
                    device_,
                    scratch_,
                    static_cast<Uint32>(
                        sample_count *
                        sizeof(Sint16)
                    )) != 0)
                return false;

            samples += sample_count;
            frames -= count;
        }

        return true;
    }

    Uint32 Audio::queued_frames() const
    {
        if (!ready())
            return 0;

        return SDL_GetQueuedAudioSize(device_) /
            (2 * sizeof(Sint16));
    }

    void Audio::clear()
    {
        if (ready())
            SDL_ClearQueuedAudio(device_);
    }

    void Audio::set_volume(int percent)
    {
        volume_ = std::clamp(percent, 0, 100);
        clear();
    }

    void Audio::set_muted(bool muted)
    {
        muted_ = muted;
        clear();
    }
}


#include "ps5_native_audio.hpp"
#include "../daytona_audio_probe.h"
#include <algorithm>
namespace ps5::audio {
NativeStream::~NativeStream() { shutdown(); }
bool NativeStream::fail() noexcept {
    ++stats_.errors;
    // Fail closed: a partially converted or queued block is not replayed.
    shutdown(); return false;
}
bool NativeStream::initialize(int rate, int channels, Limits limits) noexcept {
    if(ready()) return SDL_SetError("Audio stream already initialized")==0;
    if(rate<8000 || rate>192000 || (channels!=1 && channels!=2) ||
       limits.high>48000 || !policy_.configure(limits))
        return SDL_SetError("Invalid audio stream configuration")==0;
    stats_={};
    if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) return fail();
    subsystem_=true;
    SDL_AudioSpec want{}, got{};
    want.freq=48000; want.format=AUDIO_S16SYS; want.channels=2; want.samples=512;
    device_=SDL_OpenAudioDevice(nullptr,0,&want,&got,0);
    if(!device_) return fail();
    if(got.freq!=48000 || got.format!=AUDIO_S16SYS || got.channels!=2 || got.samples!=512) {
        SDL_SetError("Unexpected native audio format"); return fail();
    }
    stream_=SDL_NewAudioStream(AUDIO_S16SYS,static_cast<Uint8>(channels),rate,AUDIO_S16SYS,2,48000);
    if(!stream_) return fail();
    channels_=channels; resume(); return true;
}
void NativeStream::shutdown() noexcept {
    if(device_) { SDL_PauseAudioDevice(device_,1); SDL_ClearQueuedAudio(device_); SDL_CloseAudioDevice(device_); device_=0; }
    if(stream_) { SDL_FreeAudioStream(stream_); stream_=nullptr; }
    if(subsystem_) { SDL_QuitSubSystem(SDL_INIT_AUDIO); subsystem_=false; }
    policy_.stop(); paused_=true; started_=false; channels_=0;
}
std::uint32_t NativeStream::queued_frames() const noexcept {
    return device_ ? SDL_GetQueuedAudioSize(device_)/4u : 0u;
}
void NativeStream::reset_queue() noexcept {
    if(!ready()) return;
    SDL_PauseAudioDevice(device_,1); SDL_ClearQueuedAudio(device_); SDL_AudioStreamClear(stream_);
    policy_.stop(); started_=false;
}
void NativeStream::pause() noexcept { reset_queue(); paused_=true; }
void NativeStream::resume() noexcept { if(!ready()) return; reset_queue(); paused_=false; policy_.start(); }
void NativeStream::set_volume(unsigned percent) noexcept {
    const auto v=std::min(percent,100u); if(v==volume_) return; volume_=v;
    if(ready() && !paused_) resume();
}
void NativeStream::set_muted(bool muted) noexcept {
    if(muted==muted_) return;
    muted_=muted; if(ready() && !paused_) resume();
}
bool NativeStream::write(const Sint16* pcm, std::uint32_t frames, bool silence) noexcept {
    if(!frames) return true;
    daytona_probe_mark_write(1);
    const int queue_rc=SDL_QueueAudio(device_,pcm,frames*4u);
    daytona_probe_mark_write(0);
    if(queue_rc!=0) return fail();
    if(silence) stats_.silence+=frames; else stats_.accepted+=frames;
    // The device can only consume concurrently; this is an observed lower bound.
    const auto depth=queued_frames(); stats_.peak_queue=std::max(stats_.peak_queue,depth);
    policy_.observe_committed(depth);
    return true;
}
bool NativeStream::drain() noexcept {
    if(!ready() || paused_) return false;
    // Drain all currently converted output, including dropped frames. Do not let
    // conversion output accumulate while the playback queue is full.
    for(;;) {
        const int available=SDL_AudioStreamAvailable(stream_);
        if(available<0 || available%4) return fail();
        if(!available) break;
        const int request=std::min(available,static_cast<int>(sizeof scratch_));
        const int got=SDL_AudioStreamGet(stream_,scratch_,request);
        if(got<=0 || got>request || got%4) return fail();
        const auto frames=static_cast<std::uint32_t>(got/4);
        const auto d=policy_.plan(queued_frames(),frames);
        if(d.underrun) ++stats_.underruns;
        stats_.dropped+=d.drop;
        for(std::uint32_t i=0;i<d.accept*2u;++i) scratch_[i]=gain(scratch_[i],muted_?0u:volume_);
        if(!write(scratch_,d.accept,false)) return false;
    }
    // Recover only after draining all real PCM, so silence never displaces it.
    const auto d=policy_.plan(queued_frames(),0);
    if(d.underrun) ++stats_.underruns;
    std::fill_n(scratch_,2048,static_cast<Sint16>(0));
    for(auto left=d.recover;left;) {
        const auto n=std::min(left,1024u);
        if(!write(scratch_,n,true)) return false;
        left-=n;
    }
    if(policy_.primed() && !started_) { SDL_PauseAudioDevice(device_,0); started_=true; }
    return true;
}
bool NativeStream::service() noexcept { return ready() && !paused_ && drain(); }
bool NativeStream::submit(const Sint16* pcm, std::size_t frames) noexcept {
    if(!ready() || paused_ || (!pcm && frames)) return false;
    // At most one bounded source chunk before draining converted output.
    // Reject oversized calls to bound processing time as well as memory.
    if(frames>65536) return SDL_SetError("Audio submission too large")==0;
    while(frames) {
        const auto n=std::min<std::size_t>(frames,512);
        if(SDL_AudioStreamPut(stream_,pcm,static_cast<int>(n*channels_*sizeof(Sint16)))!=0) return fail();
        if(!drain()) return false;
        pcm+=n*channels_; frames-=n;
    }
    return drain();
}
}
