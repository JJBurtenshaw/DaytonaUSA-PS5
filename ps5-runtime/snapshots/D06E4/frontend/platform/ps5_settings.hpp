#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace ps5::settings {
struct Settings {
    uint8_t mode=0, stretch=0, alternate_colour=0, volume=100, muted=0, fps=0;
    uint8_t frame_rate=60, vibration=40, deadzone=15;
    bool operator==(const Settings&) const = default;
};
inline constexpr bool valid(const Settings& s) {
    return s.mode<=2 && s.stretch<=1 && s.alternate_colour<=1 && s.volume<=100 &&
        s.muted<=1 && s.fps<=1 && (s.frame_rate==0 || s.frame_rate==30 || s.frame_rate==60) &&
        s.vibration<=100 && s.deadzone<=50;
}
inline constexpr uint32_t crc32(const uint8_t* p, std::size_t n) {
    uint32_t crc=0xffffffffu;
    for(std::size_t i=0;i<n;++i){crc^=p[i]; for(int b=0;b<8;++b) crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);}
    return ~crc;
}
inline constexpr std::size_t encoded_size=18;
using Bytes=std::array<uint8_t,encoded_size>;
inline constexpr bool encode(const Settings& s, Bytes& out) {
    if(!valid(s)) return false;
    Bytes b={'P','S','5','S',3,s.mode,s.stretch,s.alternate_colour,s.volume,s.muted,s.fps,s.frame_rate,s.vibration,s.deadzone};
    const uint32_t c=crc32(b.data(),14);
    for(unsigned i=0;i<4;++i) b[14+i]=static_cast<uint8_t>(c>>(8*i));
    out=b; return true;
}
enum class Load { invalid, legacy, current };
// Reject unknown versions, trailing bytes and invalid values; leave output unchanged on failure.
inline constexpr Load decode(const uint8_t* b,std::size_t n,Settings& out) {
    if(!b || n<5 || b[0]!='P'||b[1]!='S'||b[2]!='5'||b[3]!='S') return Load::invalid;
    const unsigned v=b[4];
    if(!((v==1&&n==10)||(v==2&&n==11)||(v==3&&n==encoded_size))) return Load::invalid;
    if(v==3){uint32_t c=0; for(unsigned i=0;i<4;++i)c|=uint32_t(b[14+i])<<(8*i); if(c!=crc32(b,14))return Load::invalid;}
    Settings s; s.mode=b[5]; s.stretch=b[6]; s.alternate_colour=b[7]; s.volume=b[8]; s.muted=b[9];
    if(v>=2)s.fps=b[10];
    if(v==3){s.frame_rate=b[11];s.vibration=b[12];s.deadzone=b[13];}
    if(!valid(s))return Load::invalid;
    out=s;return v==3?Load::current:Load::legacy;
}
}
