#include "ps5_framebuffer.hpp"

#include <sys/mman.h>
#include <cstring>

extern "C" int sceKernelAllocateMainDirectMemory(
    size_t length,
    size_t alignment,
    int memoryType,
    off_t* physical
);

extern "C" int sceKernelMapDirectMemory(
    void** address,
    size_t length,
    int protection,
    int flags,
    off_t physical,
    size_t alignment
);

extern "C" int sceKernelReleaseDirectMemory(
    off_t physical,
    size_t length
);

namespace ps5
{
    namespace
    {
        bool fast_format(const SDL_Surface* s, fastblit::Format& format)
        {
            if (s->format->format == SDL_PIXELFORMAT_RGBA32)
                format = fastblit::Format::rgba;
            else if (s->format->format == SDL_PIXELFORMAT_BGRA32)
                format = fastblit::Format::bgra;
            else return false;
            return s->format->BytesPerPixel == 4;
        }

        bool span_size(const SDL_Surface* s, std::size_t& bytes)
        {
            const auto pitch = static_cast<std::size_t>(s->pitch);
            const auto height = static_cast<std::size_t>(s->h);
            if (!pitch || !height || pitch >
                std::numeric_limits<std::size_t>::max() / height)
                return false;
            bytes = pitch * height;
            return true;
        }

        bool plain_copy(SDL_Surface* src, SDL_Surface* dst)
        {
            // Let SDL retain its normal semantics for clipping, locking,
            // blending, color keys and color/alpha modulation.
            if (SDL_MUSTLOCK(src) || SDL_MUSTLOCK(dst) || src->locked || dst->locked)
                return false;
            const SDL_Rect& clip = dst->clip_rect;
            if (clip.x != 0 || clip.y != 0 || clip.w != dst->w || clip.h != dst->h)
                return false;
            SDL_BlendMode blend;
            Uint8 r, g, b, a;
            return SDL_GetSurfaceBlendMode(src, &blend) == 0 &&
                blend == SDL_BLENDMODE_NONE &&
                SDL_HasColorKey(src) == SDL_FALSE &&
                SDL_GetSurfaceColorMod(src, &r, &g, &b) == 0 &&
                r == 255 && g == 255 && b == 255 &&
                SDL_GetSurfaceAlphaMod(src, &a) == 0 && a == 255;
        }
    }

    Framebuffer::~Framebuffer()
    {
        release();
    }

    bool Framebuffer::create(
        int width,
        int height,
        Uint32 format)
    {
        if (width <= 0 || height <= 0 ||
            width > 1920 || height > 1080)
        {
            SDL_SetError(
                "Unsupported framebuffer dimensions");
            return false;
        }

        if (SDL_ISPIXELFORMAT_FOURCC(format) ||
            SDL_BYTESPERPIXEL(format) != 4)
        {
            SDL_SetError(
                "Framebuffer requires 32-bit pixels");
            return false;
        }

        // Match the cached direct-memory parameters
        // used by the verified CannonBall renderer.

        constexpr size_t alignment = 0x20000;

        const size_t required =
            static_cast<size_t>(width) *
            static_cast<size_t>(height) * 4;

        const size_t allocation =
            (required + alignment - 1) &
            ~(alignment - 1);

        off_t physical = 0;

        if (sceKernelAllocateMainDirectMemory(
                allocation,
                alignment,
                12,
                &physical) != 0)
        {
            SDL_SetError(
                "Cached framebuffer allocation failed");

            return false;
        }

        void* memory = nullptr;

        if (sceKernelMapDirectMemory(
                &memory,
                allocation,
                0x33,
                0,
                physical,
                alignment) != 0 ||
            !memory)
        {
            sceKernelReleaseDirectMemory(
                physical, allocation);

            SDL_SetError(
                "Cached framebuffer mapping failed");

            return false;
        }

        std::memset(memory, 0, required);

        SDL_Surface* next =
            SDL_CreateRGBSurfaceWithFormatFrom(
                memory,
                width,
                height,
                32,
                width * 4,
                format
            );

        if (!next)
        {
            munmap(memory, allocation);

            sceKernelReleaseDirectMemory(
                physical, allocation);

            return false;
        }

        if (SDL_SetSurfaceBlendMode(
                next, SDL_BLENDMODE_NONE) != 0)
        {
            SDL_FreeSurface(next);
            munmap(memory, allocation);

            sceKernelReleaseDirectMemory(
                physical, allocation);

            return false;
        }

        // Replace the previous buffer only after
        // its replacement has been created.

        release();

        surface_ = next;
        memory_ = memory;
        physical_ = physical;
        allocation_size_ = allocation;

        return true;
    }

    void Framebuffer::release()
    {
        last_backend_ = BlitBackend::none;
        if (surface_)
        {
            SDL_FreeSurface(surface_);
            surface_ = nullptr;
        }

        if (memory_)
        {
            munmap(memory_, allocation_size_);

            sceKernelReleaseDirectMemory(
                physical_, allocation_size_);

            memory_ = nullptr;
        }

        physical_ = 0;
        allocation_size_ = 0;
    }

    bool Framebuffer::blit_to(
        SDL_Surface* destination,
        bool stretch) const
    {
        if (!destination)
        {
            last_backend_ = BlitBackend::none;
            SDL_SetError("Missing framebuffer destination");
            return false;
        }
        return blit_to_viewport(destination,
            SDL_Rect{0, 0, destination->w, destination->h}, stretch);
    }

    bool Framebuffer::blit_to_viewport(
        SDL_Surface* destination,
        const SDL_Rect& viewport,
        bool stretch) const
    {
        last_backend_ = BlitBackend::none;
        if (!surface_ || !destination)
        {
            SDL_SetError("Framebuffer blit requires valid surfaces");
            return false;
        }

        if (!surface_->pixels || !destination->pixels ||
            !surface_->format || !destination->format ||
            surface_->w <= 0 || surface_->h <= 0 ||
            destination->w <= 0 || destination->h <= 0 ||
            surface_->pitch <= 0 || destination->pitch <= 0)
        {
            SDL_SetError("Invalid framebuffer blit surface");
            return false;
        }

        if (surface_ == destination)
        {
            SDL_SetError("Framebuffer self-blit is unsupported");
            return false;
        }

        if (viewport.x < 0 || viewport.y < 0 ||
            viewport.w <= 0 || viewport.h <= 0 ||
            viewport.x > destination->w || viewport.y > destination->h ||
            viewport.w > destination->w - viewport.x ||
            viewport.h > destination->h - viewport.y)
        {
            SDL_SetError("Viewport outside destination");
            return false;
        }
        SDL_Rect target = viewport;

        if (!stretch)
        {
            const long long scaled_width =
                static_cast<long long>(surface_->w) *
                viewport.h / surface_->h;

            if (scaled_width <= viewport.w)
            {
                target.w =
                    static_cast<int>(scaled_width);
            }
            else
            {
                target.h =
                    static_cast<int>(
                        static_cast<long long>(
                            surface_->h) *
                        viewport.w /
                        surface_->w);
            }

            target.x =
                viewport.x + (viewport.w - target.w) / 2;

            target.y =
                viewport.y + (viewport.h - target.h) / 2;
        }

        if (target.w <= 0 || target.h <= 0)
        {
            SDL_SetError("Invalid framebuffer destination rectangle");
            return false;
        }

        SDL_Rect clear_area = viewport;
        // Clear letterboxing/pillarboxing if required.

        if (target.w != viewport.w ||
            target.h != viewport.h)
        {
            if (SDL_FillRect(
                    destination,
                    &clear_area,
                    SDL_MapRGB(
                        destination->format,
                        0, 0, 0)) != 0)
                return false;
        }

        if (blit_mode_ == BlitMode::automatic &&
            (surface_->w != target.w || surface_->h != target.h ||
             surface_->format->format != destination->format->format))
        {
            fastblit::Format sf{}, df{};
            std::size_t sb = 0, db = 0;
            if (fast_format(surface_, sf) && fast_format(destination, df) &&
                plain_copy(surface_, destination) &&
                span_size(surface_, sb) && span_size(destination, db) &&
                surface_->pixels == memory_ && sb <= allocation_size_ &&
                fast_plan_.configure(surface_->w, surface_->h, target.w, target.h))
            {
                const fastblit::Source src{
                    static_cast<const std::uint8_t*>(surface_->pixels), sb,
                    static_cast<std::size_t>(surface_->pitch),
                    static_cast<unsigned>(surface_->w),
                    static_cast<unsigned>(surface_->h), sf};
                const fastblit::Destination dst{
                    static_cast<std::uint8_t*>(destination->pixels), db,
                    static_cast<std::size_t>(destination->pitch),
                    static_cast<unsigned>(destination->w),
                    static_cast<unsigned>(destination->h), df};
                const fastblit::Viewport view{
                    static_cast<unsigned>(target.x), static_cast<unsigned>(target.y),
                    static_cast<unsigned>(target.w), static_cast<unsigned>(target.h)};
                const auto result = fast_plan_.render(src, dst, view);
                if (result == fastblit::Result::ok)
                {
                    last_backend_ = BlitBackend::fastblit;
                    return true;
                }
                if (result == fastblit::Result::overlap)
                {
                    SDL_SetError("Overlapping framebuffer buffers");
                    return false;
                }
            }
        }
        if (SDL_BlitScaled(surface_, nullptr, destination, &target) != 0)
            return false;
        last_backend_ = BlitBackend::sdl;
        return true;
    }
}
