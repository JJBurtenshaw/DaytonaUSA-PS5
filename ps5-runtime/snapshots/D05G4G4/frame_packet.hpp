// Isolated Model 2 packet adapter. Polygon body derived from frozen gpu_renderer.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <type_traits>
#include <vector>
#include <cstddef>
namespace m2packet {
static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559);
inline void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline uint16_t le16(const uint8_t *base,uint32_t i){return uint16_t(base[2*i]|base[2*i+1]<<8);}
struct PolyVertex {float x,y,depth,ooz,uoz,voz,r,g,b,a; uint32_t info[4],more[2];};
struct QuadVertex {float x,y,u,v;};
struct Rect {int32_t x,y,w,h;};
struct Batch {uint32_t first,count;Rect clip;};
static_assert(sizeof(PolyVertex)==64 && offsetof(PolyVertex,info)==40 && offsetof(PolyVertex,more)==56);
static_assert(sizeof(QuadVertex)==16 && sizeof(Batch)==24 && sizeof(Rect)==16);
struct Packet {
 std::vector<PolyVertex> vertices; std::vector<Batch> batches;
 std::array<float,4> screen{496.f,384.f,0.f,0.f};
 std::array<QuadVertex,6> quad{{{0,0,0,0},{496,0,1,0},{0,384,0,1},{496,0,1,0},{496,384,1,1},{0,384,0,1}}};
 std::vector<uint8_t> texture,luma;
 std::vector<uint32_t> xlat,tiledata;
 std::vector<uint16_t> tilepix;
};
class Builder {
 std::vector<PolyVertex> verts_;
 std::vector<Batch> batches_;
 std::vector<size_t> order_;
 std::array<uint8_t,256> gamma_{};
 public:
 Builder(){for(int i=0;i<256;++i)gamma_[i]=uint8_t(std::max((double(i)-64.0)*255.0/191.0,0.0));}
 private:
template<class Video> void build(const Video &video, int w, int h, int scale) {
    verts_.clear();
    batches_.clear();
    const auto &polys = video.gpu_polys();
    const auto &mem = video.gpu_mem();
    const int windows = video.gpu_windows();
    // widescreen: the screen is `margin` wider on each side; x shifts by it
    const int margin = (w - 496) / 2;
    const int crtc_x = video.crtc_x() + margin, crtc_y = video.crtc_y(), render_x = video.render_x() + margin,
              render_y = video.render_y();
    // HUD at the edges: the condition panel's own quads (its z, inside its box) move
    const int hud_dx = video.gpu_hud_shift();
    const float *hud_box = video.raster().hud_box();
    const uint16_t hud_z = video.raster().hud_z();
    if (polys.empty() || !mem.palram || !mem.colorxlat) return;
    // internal resolution: the mip level the rasterizer picks from z, less
    // log2(scale) (its levels are 128 units of fast_log2)
    const int lod_bias = int(std::lround(128.0 * std::log2(double(scale))));

    // Raster::render: windows from the last down to 0, low z first, newest first within z.
    order_.resize(polys.size());
    std::iota(order_.begin(), order_.end(), size_t(0));
    std::sort(order_.begin(), order_.end(), [&](size_t a, size_t b) {
        if (polys[a].window != polys[b].window) return polys[a].window > polys[b].window;
        if (polys[a].z != polys[b].z) return polys[a].z < polys[b].z;
        return a > b;
    });
    const float depth_step = 1.0f / float(order_.size() + 2);
    uint32_t drawn = 0;
    for (size_t i : order_) {
        const auto &poly = polys[i];
        if (poly.window > windows || poly.num_vertices < 3) continue;
        const int renderer = (poly.texheader[0] >> 13) & 3;
        if (renderer == 1) continue; // translucent solid: the rasterizer draws nothing

        // HUD overlay quad? (Raster::render_one's test, on the projected outline)
        int dx = 0;
        if (hud_dx && poly.z == hud_z) {
            float bx0 = 1e9f, bx1 = -1e9f, by0 = 1e9f, by1 = -1e9f;
            for (int k = 0; k < poly.num_vertices; k++) {
                const auto &g0 = poly.v[k];
                const float z = g0.p[0] + std::numeric_limits<float>::min();
                const float px = float(crtc_x + poly.center[0]) + g0.x / z - float(margin);
                const float py = float((384 - poly.center[1]) + crtc_y) - g0.y / z;
                bx0 = std::min(bx0, px), bx1 = std::max(bx1, px), by0 = std::min(by0, py), by1 = std::max(by1, py);
            }
            constexpr float kTol = 1.5f;
            if (bx0 >= hud_box[0] - kTol && bx1 <= hud_box[1] + kTol && by0 >= hud_box[2] - kTol && by1 <= hud_box[3] + kTol)
                dx = hud_dx;
        }
        // clip rectangle (Raster::render_one), in the renderer's offsets, within the screen;
        // a viewport spanning the screen extends into the widescreen margins
        const int wide = margin && poly.viewport[0] <= 0 && poly.viewport[2] >= 495 ? margin : 0;
        const int x0 = std::max(poly.viewport[0] - wide + render_x + dx, 0),
                  x1 = std::min(poly.viewport[2] + wide + render_x + dx, w - 1);
        const int y0 = std::max((384 - poly.viewport[3]) + render_y, 0), y1 = std::min((384 - poly.viewport[1]) + render_y, h - 1);
        if (x0 > x1 || y0 > y1) continue;
        const Rect clip{x0, y0, x1 - x0 + 1, y1 - y0 + 1};
        if (batches_.empty() || std::memcmp(&batches_.back().clip, &clip, sizeof clip) != 0)
            batches_.push_back({uint32_t(verts_.size()), 0, clip});

        // colour: the solid renderer's (palette entry, luma translation, gamma)
        const uint32_t colorbase = (poly.texheader[3] >> 6) & 0x3ff;
        const uint32_t luma = poly.luma >> 2;
        const uint32_t color = le16(mem.palram, colorbase + 0x1000);
        const float r = gamma_[le16(mem.colorxlat, 0x0000 / 2 + (((color >> 0) & 0x1f) << 8) + luma) & 0xff] / 255.0f;
        const float g = gamma_[le16(mem.colorxlat, 0x4000 / 2 + (((color >> 5) & 0x1f) << 8) + luma) & 0xff] / 255.0f;
        const float b = gamma_[le16(mem.colorxlat, 0x8000 / 2 + (((color >> 10) & 0x1f) << 8) + luma) & 0xff] / 255.0f;
        const float depth = float(++drawn) * depth_step;

        // texture state, decoded as render_one (m2.hlsl PolyIn)
        const uint32_t th0 = poly.texheader[0], th1 = poly.texheader[1], th2 = poly.texheader[2];
        const uint32_t mirx = (th0 >> 8) & 1, miry = (th0 >> 9) & 1;
        const uint32_t wlog = th0 & 7, hlog = (th0 >> 3) & 7;
        // the rasterizer's 30 - countl_zero(min(width, height)): log2(min) - 1, width = 32 << wlog
        const uint32_t max_level = 4 + std::min(wlog, hlog);
        uint32_t info[4], more[2];
        info[0] = uint32_t(renderer) | ((th0 >> 15) & 1) << 2 | (((th0 >> 6) & 1) & ~mirx) << 3 |
                  (((th0 >> 7) & 1) & ~miry) << 4 | mirx << 5 | miry << 6 | ((th0 >> 12) & 1) << 7 |
                  ((th0 >> 10) & 3) << 8 | ((th2 >> 12) & 1) << 10 | max_level << 12 | wlog << 17 | hlog << 20;
        info[1] = (32u * (th2 & 0x3f)) | (32u * ((th2 >> 6) & 0x1f)) << 16;
        info[2] = (((th2 >> 13) & 1) * 128) | (((th2 >> 14) & 3) * 128) << 16;
        info[3] = ((th1 & 0xff) << 7) | uint32_t(poly.luma) << 16;
        more[0] = uint32_t(poly.texlod + lod_bias);
        more[1] = le16(mem.palram, colorbase + 0x1000) & 0x7fff;

        // model2_3d_project, then a fan from vertex 0 (the polygon is convex)
        PolyVertex v[8];
        for (int k = 0; k < poly.num_vertices; k++) {
            const auto &g0 = poly.v[k];
            const float z = g0.p[0] + std::numeric_limits<float>::min();
            const float ooz = 1.0f / z; // render_one, textured: p[0] = 1/z, p[1..2] scaled by it / 8
            v[k] = {float(crtc_x + dx + poly.center[0]) + g0.x / z, float((384 - poly.center[1]) + crtc_y) - g0.y / z, depth,
                    ooz, g0.p[1] * ooz * (1.0f / 8.0f), g0.p[2] * ooz * (1.0f / 8.0f),
                    r, g, b, 1.0f, {info[0], info[1], info[2], info[3]}, {more[0], more[1]}};
        }
        for (int k = 1; k + 1 < poly.num_vertices; k++) {
            verts_.push_back(v[0]);
            verts_.push_back(v[k]);
            verts_.push_back(v[k + 1]);
        }
        batches_.back().count = uint32_t(verts_.size()) - batches_.back().first;
    }
}

 public:
 template<class Video> Packet capture(const Video& video){
  const int width=video.width();
  require(video.external_3d() && (width==496 || width==662) && video.margin()==(width-496)/2 && !video.cpu_front(),"Require completed native or wide external-3D desktop frame, no CPU HUD");
  const auto& mem=video.gpu_mem();
  require(mem.palram && mem.colorxlat && mem.lumaram && mem.tex0 && mem.tex1,"Missing frame memory");
  const auto& polys=video.gpu_polys();
  require(polys.size()<=1000000,"Polygon count exceeds diagnostic limit");
  for(const auto& p:polys) require(p.num_vertices<=8,"Invalid polygon vertex count");
  build(video,width,384,1);
  Packet p; p.vertices=std::move(verts_); p.batches=std::move(batches_);
  const float fw=float(width); p.screen={fw,384.f,0.f,0.f};
  p.quad={{{0,0,0,0},{fw,0,1,0},{0,384,0,1},{fw,0,1,0},{fw,384,1,1},{0,384,0,1}}};
  p.texture.resize(4194304); std::memcpy(p.texture.data(),mem.tex0,2097152); std::memcpy(p.texture.data()+2097152,mem.tex1,2097152);
  p.luma.assign(mem.lumaram,mem.lumaram+131072);
  p.xlat.resize(24576); for(uint32_t i=0;i<24576;++i)p.xlat[i]=gamma_[le16(mem.colorxlat,i)&255];
  p.tilepix.resize(4*512*512);
  for(int l=0;l<4;++l){const auto* pixels=video.system24_pixels(l);const auto* flags=video.system24_flags(l);require(pixels && flags,"Missing pixmap");for(size_t i=0;i<512*512;++i)p.tilepix[size_t(l)*512*512+i]=uint16_t(pixels[i]|(flags[i]&1)<<15);}
  p.tiledata.assign(10256,0); p.tiledata[0]=uint32_t(video.margin()); p.tiledata[1]=uint32_t(video.backdrop()); p.tiledata[2]=1;
  require(video.gpu_pens() && video.gpu_tile_words(),"Missing tile snapshot");
  std::memcpy(p.tiledata.data()+16,video.gpu_pens(),4096*4);
  std::memcpy(p.tiledata.data()+16+4096,video.gpu_tile_words(),12288*2);
  return p;
 }
};
inline void validate(const Packet& p){
 require(p.texture.size()==4194304 && p.luma.size()==131072 && p.xlat.size()==24576 && p.tilepix.size()==1048576 && p.tiledata.size()==10256,"Wrong fixed buffer size");
 require(p.screen[0]==496.f || p.screen[0]==662.f,"Invalid screen width");
 const int width=int(p.screen[0]); const float fw=float(width);
 const std::array<float,4> screen{fw,384.f,0.f,0.f};
 const std::array<QuadVertex,6> quad{{{0,0,0,0},{fw,0,1,0},{0,384,0,1},{fw,0,1,0},{fw,384,1,1},{0,384,0,1}}};
 require(p.screen==screen && std::memcmp(p.quad.data(),quad.data(),sizeof quad)==0,"Invalid screen or quad");
 require(p.vertices.size()<=18000000 && p.batches.size()<=1000000 && p.tiledata[0]==uint32_t((width-496)/2) && p.tiledata[1]<=2 && p.tiledata[2]==1,"Wrong packet header or diagnostic capacity");
 size_t at=0; for(const auto& b:p.batches){require(b.first==at && b.count && b.count%3==0 && b.count<=p.vertices.size()-at,"Noncontiguous or invalid batch");require(b.clip.x>=0 && b.clip.y>=0 && b.clip.w>0 && b.clip.h>0 && int64_t(b.clip.x)+b.clip.w<=width && int64_t(b.clip.y)+b.clip.h<=384,"Invalid scissor");at+=b.count;}
 require(at==p.vertices.size(),"Unbatched vertices");
 for(const auto& v:p.vertices)require(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.depth)&&std::isfinite(v.ooz)&&std::isfinite(v.uoz)&&std::isfinite(v.voz)&&std::isfinite(v.r)&&std::isfinite(v.g)&&std::isfinite(v.b)&&std::isfinite(v.a)&&v.depth>0&&v.depth<1,"Nonfinite vertex or invalid depth");
}
// Wire format v1: fixed little-endian scalars and arrays, no pointers, no ABI-dependent size_t.
inline void write(const Packet& p,const std::filesystem::path& path,uint64_t frame,uint64_t instructions){
 validate(p);require(frame>0,"Frame number must be nonzero");require(!std::filesystem::exists(path),"Refusing to replace packet");
 std::ofstream f(path,std::ios::binary|std::ios::out);require(bool(f),"Cannot create packet");
 auto bytes=[&](const void* ptr,size_t n){if(n)f.write(static_cast<const char*>(ptr),std::streamsize(n));};
 const uint32_t h[]={uint32_t(p.screen[0]),384,1,uint32_t(p.vertices.size()),uint32_t(p.batches.size()),0};
 const uint64_t ids[]={frame,instructions};bytes("M2PKT001",8);bytes(h,sizeof h);bytes(ids,sizeof ids);bytes(p.screen.data(),sizeof(float)*4);bytes(p.quad.data(),sizeof(QuadVertex)*6);
 auto vec=[&](const auto& v){bytes(v.data(),v.size()*sizeof(typename std::decay_t<decltype(v)>::value_type));};
 vec(p.vertices);vec(p.batches);vec(p.texture);vec(p.luma);vec(p.xlat);vec(p.tilepix);vec(p.tiledata);f.close();require(bool(f),"Packet write failed");
}
} // namespace m2packet
