#pragma once
#include "real-frame-wire.h"
#include <cstdlib>
#include <memory>
namespace rt { class GameLoop; }
namespace m2packet { class Builder; }
namespace daytona::vulkan {
// Owns malloc-backed packet bytes until a future synchronous consumer takes ownership.
// The caller owns GameLoop and Builder; no engine advancement or GPU work here.
struct CapturedFrame {
 RealPin pin{};
 std::unique_ptr<uint8_t, decltype(&std::free)> bytes{nullptr, &std::free};
};
CapturedFrame capture_frame(rt::GameLoop&, m2packet::Builder&);
}
extern "C" int daytona_live_packet_fingerprints_enabled(void);
