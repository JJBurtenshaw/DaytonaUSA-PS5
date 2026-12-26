#pragma once
// Stands in for platform/ps5_wheel_usb.hpp in the host tests.
#include <mutex>
#include <string>
#include <utility>
#include <vector>
namespace ps5::wheel_usb {
using LogFn=void(*)(const char*,...);
inline LogFn g_log=nullptr;
struct Fake {std::mutex m;bool open=false,fail=false;std::vector<std::pair<std::string,int>> sent;};
inline Fake fake;
inline int send(const char* what,int v){std::lock_guard g(fake.m);if(!fake.open)return -19;if(fake.fail)return 5;fake.sent.emplace_back(what,v);return 0;}
inline int open_device(){std::lock_guard g(fake.m);fake.open=true;return 0;}
inline void close_device(){std::lock_guard g(fake.m);fake.open=false;}
inline int force(int v){return send("force",v);}
inline int spring(unsigned v){return send("spring",int(v));}
inline int leds(unsigned v){return send("leds",int(v));}
}
