#pragma once
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
namespace daytona_nv {
using Bytes=std::array<uint8_t,128>;
// Private user-supplied default; existing saved EEPROM always takes precedence.
inline constexpr Bytes default_seed={0x53, 0x45, 0x47, 0x41, 0x40, 0x82, 0x01, 0x00, 0x0b, 0x54, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0x1a, 0x01, 0x01, 0x01, 0x01, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x02, 0x14, 0x1c, 0x00, 0x01, 0x00, 0x01, 0x04, 0x01, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x05, 0x00, 0x00, 0x00};
inline bool load(const std::string& path, Bytes& target) {
    errno=0;
    auto* f=std::fopen(path.c_str(),"rb");
    if(!f) { if(errno==ENOENT) return false; throw std::runtime_error("EEPROM OPEN FAILED"); }
    Bytes tmp{};
    const auto count=std::fread(tmp.data(),1,tmp.size(),f);
    const auto extra=std::fgetc(f);
    const bool ok=count==tmp.size() && extra==EOF && !std::ferror(f);
    const int closed=std::fclose(f);
    if(!ok || closed!=0) throw std::runtime_error("EEPROM MUST BE EXACTLY 128 BYTES");
    target=tmp; return true;
}
inline void save(const std::string& path,const Bytes& data) {
    const auto tmp=path+".tmp";
    auto* f=std::fopen(tmp.c_str(),"wb");
    if(!f) throw std::runtime_error("EEPROM TEMP OPEN FAILED");
    const auto count=std::fwrite(data.data(),1,data.size(),f);
    const int flush=std::fflush(f);
    const int closed=std::fclose(f);
    if(count!=data.size() || flush!=0 || closed!=0) {
        std::remove(tmp.c_str()); throw std::runtime_error("EEPROM TEMP WRITE FAILED");
    }
    Bytes check{};
    if(!load(tmp,check) || check!=data) { std::remove(tmp.c_str()); throw std::runtime_error("EEPROM TEMP VERIFY FAILED"); }
    if(std::rename(tmp.c_str(),path.c_str())!=0) {
        std::remove(tmp.c_str()); throw std::runtime_error("EEPROM RENAME FAILED");
    }
    if(!load(path,check) || check!=data) throw std::runtime_error("EEPROM FINAL VERIFY FAILED");
}
// Returns true only if an existing file was loaded; false means newly seeded.
inline bool load_or_seed(const std::string& path,Bytes& target){
    if(load(path,target))return true;
    target=default_seed;save(path,target);return false;
}
}
