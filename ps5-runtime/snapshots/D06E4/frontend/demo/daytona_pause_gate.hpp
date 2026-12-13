#pragma once
#include <cstdint>
namespace daytona_polish {
// Suppress menu buttons until physical release after leaving menu.
class ReleaseGate {
 uint32_t blocked_=0;
public:
 void block(uint32_t held){blocked_|=held;}
 uint32_t filter(uint32_t held){blocked_ &= held;return held & ~blocked_;}
 uint32_t edges(uint32_t pressed)const{return pressed & ~blocked_;}
};
}
