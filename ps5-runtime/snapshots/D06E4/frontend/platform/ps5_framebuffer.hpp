#pragma once

#include <SDL.h>
#include "ps5_fastblit.hpp"
#include <cstddef>
#include <sys/types.h>

namespace ps5
{
    enum class BlitMode { automatic, sdl_only };
    enum class BlitBackend { none, fastblit, sdl };

    class Framebuffer
    {
    public:
        Framebuffer() = default;

        ~Framebuffer();

        Framebuffer(const Framebuffer&) = delete;

        Framebuffer& operator=(
            const Framebuffer&) = delete;

        bool create(
            int width,
            int height,
            Uint32 format
        );

        void release();

        // Borrowed surface. Invalidated by release(),
        // destruction or successful framebuffer replacement.
        SDL_Surface* surface() const
        {
            return surface_;
        }

        bool blit_to(
            SDL_Surface* destination,
            bool stretch = false
        ) const;

        // Application-thread only. The last backend describes the most
        // recent successful blit, or none after failure/release.
        void set_blit_mode(BlitMode mode) { blit_mode_ = mode; }
        BlitMode blit_mode() const { return blit_mode_; }
        BlitBackend last_blit_backend() const { return last_backend_; }

        // Viewport must be fully inside destination. Letterboxing is local.
        bool blit_to_viewport(SDL_Surface* destination,
                              const SDL_Rect& viewport,
                              bool stretch = false) const;

    private:
        BlitMode blit_mode_ = BlitMode::automatic;
        mutable BlitBackend last_backend_ = BlitBackend::none;
        mutable fastblit::Plan fast_plan_;
        SDL_Surface* surface_ = nullptr;

        void* memory_ = nullptr;

        off_t physical_ = 0;

        std::size_t allocation_size_ = 0;
    };
}
