// D05H3A: isolated C2E single-frame adapter; no production frontend changes.
#include "runtime/game_loop.h"
#include "frame_packet.hpp"
#include "daytona_fp.hpp"
#include "daytona_vulkan_capture.hpp"
#include <cstring>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
/* C2A-R2: the producer owns the build-time policy; the C consumer queries it. */
#ifndef DAYTONA_LIVE_PACKET_FINGERPRINTS
#define DAYTONA_LIVE_PACKET_FINGERPRINTS 1
#endif
static_assert(DAYTONA_LIVE_PACKET_FINGERPRINTS == 0 || DAYTONA_LIVE_PACKET_FINGERPRINTS == 1,
              "DAYTONA_LIVE_PACKET_FINGERPRINTS must be 0 or 1");
extern "C" int daytona_live_packet_fingerprints_enabled(void) {
 return DAYTONA_LIVE_PACKET_FINGERPRINTS;
}
namespace {
void require(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
bool ieee(){auto s=fp_probe::read_state();return (s.mxcsr&0xffc0)==0x1f80 && (s.x87&0x0f3f)==0x033f;}
}
namespace daytona::vulkan {
CapturedFrame capture_frame(rt::GameLoop& game,m2packet::Builder& builder){
 require(ieee(),"Capture requires IEEE state");
 require(game.frames()>0 && game.frames()<=std::numeric_limits<uint32_t>::max(),"Invalid wire frame number");
 const uint32_t i=static_cast<uint32_t>(game.frames());
   auto p=builder.capture(game.board().video());m2packet::validate(p);
   require(p.vertices.size()<=65536u,"Bounded vertex capacity exceeded");
   RealPin current{};RealPin* pin=&current;
  const uint64_t sz=6562016ull+64ull*p.vertices.size()+24ull*p.batches.size();require(sz<=128u*1024u*1024u,"Packet exceeds limit");
  std::unique_ptr<uint8_t,decltype(&std::free)> raw(static_cast<uint8_t*>(std::malloc(static_cast<size_t>(sz))),&std::free);require(bool(raw),"Packet allocation failed");
  size_t at=0;auto bytes=[&](const void* ptr,size_t n){require(n<=sz-at,"Packet overflow");if(n)std::memcpy(raw.get()+at,ptr,n);at+=n;};
  const uint32_t width=uint32_t(p.screen[0]);
  const uint32_t h[]={width,384,1,uint32_t(p.vertices.size()),uint32_t(p.batches.size()),0};const uint64_t ids[]={i,game.instructions()};
  bytes("M2PKT001",8);bytes(h,sizeof h);bytes(ids,sizeof ids);bytes(p.screen.data(),sizeof(float)*4);bytes(p.quad.data(),sizeof(m2packet::QuadVertex)*6);
  auto vec=[&](const auto& v){bytes(v.data(),v.size()*sizeof(typename std::decay_t<decltype(v)>::value_type));};
  vec(p.vertices);vec(p.batches);vec(p.texture);vec(p.luma);vec(p.xlat);vec(p.tilepix);vec(p.tiledata);require(at==sz,"Packet size mismatch");
  const int packet_fingerprints=daytona_live_packet_fingerprints_enabled();
  *pin=RealPin{i,uint32_t(p.vertices.size()),uint32_t(p.batches.size()),game.instructions(),sz,packet_fingerprints ? real_fnv(raw.get(),at) : UINT64_C(0)};
  RealView view{};require(real_parse_live_extent(raw.get(),at,pin,&view,width)==0,"Native packet parser rejected live frame");
 require(game.frames()==i,"Capture changed frame count");
 require(ieee(),"Capture changed IEEE state");
 return {current,std::move(raw)};
}
}
