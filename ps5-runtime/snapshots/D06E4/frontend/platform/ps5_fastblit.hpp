// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone nearest-neighbour scaler. No SDL or PS5 dependencies.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace ps5::fastblit {
// Names describe byte order in memory, not packed integer bit order.
enum class Format { rgba, bgra };
struct Source {
    const std::uint8_t* pixels;
    std::size_t bytes, pitch;
    unsigned width, height;
    Format format;
};
struct Destination {
    std::uint8_t* pixels;
    std::size_t bytes, pitch;
    unsigned width, height;
    Format format;
};
struct Viewport { unsigned x, y, width, height; };
enum class Result { ok, invalid_plan, invalid_buffer, invalid_viewport, overlap };

class Plan {
public:
    // The current framework targets a 1920x1080 output. Source dimensions
    // are not limited to arcade resolutions. No allocation during rendering.
    static constexpr unsigned max_width = 1920, max_height = 1080;
    bool configure(unsigned sw, unsigned sh, unsigned dw, unsigned dh) noexcept {
        if (!sw || !sh || !dw || !dh || dw > max_width || dh > max_height)
            return false; // Retain previous valid plan on failure.
        if (sw == sw_ && sh == sh_ && dw == dw_ && dh == dh_) return true;
        for (unsigned x=0; x<dw; ++x) x_[x]=static_cast<unsigned>(std::uint64_t(x)*sw/dw);
        for (unsigned y=0; y<dh; ++y) y_[y]=static_cast<unsigned>(std::uint64_t(y)*sh/dh);
        sw_=sw; sh_=sh; dw_=dw; dh_=dh;
        return true;
    }
    Result render(Source src, Destination dst, Viewport v) const noexcept {
        if (!dw_ || src.width!=sw_ || src.height!=sh_ || v.width!=dw_ || v.height!=dh_)
            return Result::invalid_plan;
        if (!valid(src) || !valid(dst)) return Result::invalid_buffer;
        if (v.x>dst.width || v.y>dst.height || v.width>dst.width-v.x || v.height>dst.height-v.y)
            return Result::invalid_viewport;
        // Conservatively reject overlapping declared buffer ranges, including padding.
        auto a=reinterpret_cast<std::uintptr_t>(src.pixels);
        auto b=reinterpret_cast<std::uintptr_t>(dst.pixels);
        constexpr auto max=std::numeric_limits<std::uintptr_t>::max();
        if (src.bytes>max-a || dst.bytes>max-b) return Result::invalid_buffer;
        if (a<b+dst.bytes && b<a+src.bytes) return Result::overlap;
        const std::size_t row_bytes=std::size_t(dw_)*4;
        auto* first=dst.pixels+std::size_t(v.y)*dst.pitch+std::size_t(v.x)*4;
        for (unsigned y=0; y<dh_; ++y) {
            auto* out=first+std::size_t(y)*dst.pitch;
            if (y && y_[y]==y_[y-1]) {
                std::memcpy(out,out-dst.pitch,row_bytes);
                continue;
            }
            const auto* in=src.pixels+std::size_t(y_[y])*src.pitch;
            if (src.format==dst.format && sw_==dw_) {
                std::memcpy(out,in,row_bytes);
            } else {
                for (unsigned x=0; x<dw_; ++x) {
                    const auto* p=in+std::size_t(x_[x])*4;
                    auto* q=out+std::size_t(x)*4;
                    if (src.format==dst.format) std::memcpy(q,p,4);
                    else { q[0]=p[2]; q[1]=p[1]; q[2]=p[0]; q[3]=p[3]; }
                }
            }
        }
        return Result::ok;
    }
private:
    template<class B> static bool valid(const B& b) noexcept {
        constexpr auto max=std::numeric_limits<std::size_t>::max();
        if (!b.pixels || !b.width || !b.height ||
            (b.format!=Format::rgba && b.format!=Format::bgra) || b.width>max/4) return false;
        const auto row=std::size_t(b.width)*4;
        if (b.pitch<row || b.bytes<row) return false;
        return std::size_t(b.height-1)<=(b.bytes-row)/b.pitch;
    }
    unsigned sw_=0, sh_=0, dw_=0, dh_=0;
    std::array<unsigned,max_width> x_{};
    std::array<unsigned,max_height> y_{};
};
} // namespace ps5::fastblit
