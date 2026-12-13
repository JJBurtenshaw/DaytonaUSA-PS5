#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
namespace ps5::input {
// OutRunners v1.0.0 behavior reference: 02f10819b83ef59a0508462b76ac0955bad6b7b4.
// Bounded requests, refreshed at half their duration; no arcade code copied.
struct RumblePolicy {
    static constexpr uint32_t duration_ms=100, refresh_ms=50;
    uint16_t low=0, high=0;
    uint64_t end=0, last=0;
    bool sustained=false, active=false, sent=false;
    static uint16_t motor(int percent) { return uint16_t(65535u*unsigned(std::clamp(percent,0,100))/100u); }
    void start(int l,int h,uint64_t now,uint32_t ms,bool continuous=false) {
        low=motor(l); high=motor(h); end=now+ms; sustained=continuous;
        active=(low||high)&&(continuous||ms); sent=false;
    }
    bool due(uint64_t now) const { return active && (!sent || now-last>=refresh_ms); }
    bool expired(uint64_t now) const { return active&&!sustained&&now>=end; }
    uint32_t request_ms(uint64_t now) const { return sustained?duration_ms:now>=end?0:uint32_t(std::min<uint64_t>(duration_ms,end-now)); }
    void mark(uint64_t now) { last=now; sent=true; }
    void stop() { *this=RumblePolicy{}; }
};
}
