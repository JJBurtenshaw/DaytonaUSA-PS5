#include "daytona_fp.hpp"
#include <pthread.h>
#include <time.h>
#include <cerrno>
#include <cstring>
#include <cstdint>
namespace fp_probe {
Stats stats;
State read_state(){ unsigned mx=0; unsigned short cw=0; __asm__ volatile("stmxcsr %0":"=m"(mx)); __asm__ volatile("fnstcw %0":"=m"(cw)); return {mx,cw}; }
void normalize(){ const unsigned mx=0x1f80; const unsigned short cw=0x037f; __asm__ volatile("fnclex; fldcw %0; ldmxcsr %1"::"m"(cw),"m"(mx):"memory"); }
namespace {
constexpr std::uint64_t period=17384000ULL; // 656*424 pixels / 16 MHz, exactly in ns
static_assert(656ULL*424*1000000000ULL/16000000ULL==period);
template<class T,class U> T bits(U v){static_assert(sizeof(T)==sizeof(U));T out;std::memcpy(&out,&v,sizeof out);return out;}
template<class T> [[gnu::noinline]] T mul(T a,T b){return a*b;}
template<class T> [[gnu::noinline]] T add(T a,T b){return a+b;}
[[gnu::noinline]] float separate(float a,float b,float c){return a*b+c;}
bool ieee(){auto s=read_state();return (s.mxcsr&0xffc0)==0x1f80 && (s.x87&0x0f3f)==0x033f;}
bool float_denorm(){volatile float sub=bits<float>(std::uint32_t{1}), min=bits<float>(std::uint32_t{0x00800000});return bits<std::uint32_t>(add(float(sub),float(sub)))==2 && bits<std::uint32_t>(mul(float(min),0.5f))==0x00400000;}
bool double_denorm(){volatile double sub=bits<double>(std::uint64_t{1}),min=bits<double>(std::uint64_t{0x0010000000000000ULL});return bits<std::uint64_t>(add(double(sub),double(sub)))==2 && bits<std::uint64_t>(mul(double(min),0.5))==0x0008000000000000ULL;}
bool rounding(){volatile float half=0x1p-24f;volatile double dh=0x1p-53;return bits<std::uint32_t>(add(1.f,float(half)))==0x3f800000 && bits<std::uint64_t>(add(1.,double(dh)))==0x3ff0000000000000ULL;}
bool non_fused(){volatile float a=0x1.000002p0f,b=0x1.fffffcp-1f,c=-1.f;return bits<std::uint32_t>(separate(a,b,c))==0;}
bool specials(){volatile float n=bits<float>(std::uint32_t{0x80000000}),q=bits<float>(std::uint32_t{0x7fc12345});return bits<std::uint32_t>(mul(float(n),1.f))==0x80000000 && q!=q;}
void* worker(void* p){stats.worker=read_state();normalize();*static_cast<bool*>(p)=ieee()&&float_denorm()&&double_denorm()&&rounding()&&non_fused()&&specials();return nullptr;}
bool worker_test(){bool ok=false;pthread_t t{};if(pthread_create(&t,nullptr,worker,&ok))return false;if(pthread_join(t,nullptr)) __builtin_trap();return ok&&ieee();}
bool virtual_cadence(){std::uint64_t prev=0,pending=0;unsigned ticks=0;for(unsigned i=1;i<=6000;++i){const auto now=std::uint64_t(i)*1000000000ULL/60;pending+=now-prev;prev=now;while(pending>=period){pending-=period;++ticks;}}stats.virtual_ticks=ticks;return ticks==5752 && pending==100000000000ULL%period;}
bool now(std::uint64_t& out){timespec t{};if(clock_gettime(CLOCK_MONOTONIC,&t)||t.tv_sec<0||t.tv_nsec<0||t.tv_nsec>=1000000000)return false;out=std::uint64_t(t.tv_sec)*1000000000ULL+std::uint64_t(t.tv_nsec);return true;}
bool live_cadence(){std::uint64_t start=0,cur=0,prev=0,worst=0;stats.live_ticks=0;if(!now(start))return false;prev=start;
 for(unsigned i=1;i<=576;++i){auto deadline=start+period*i;unsigned spins=0;do{if(!now(cur)||cur<prev)return false;prev=cur;if(cur>=deadline)break;if(++spins>2000)return false;auto wait=deadline-cur;if(wait>1000000)wait=1000000;timespec req{0,static_cast<long>(wait)};if(nanosleep(&req,nullptr)&&errno!=EINTR)return false;}while(true);auto late=cur-deadline;if(late>worst)worst=late;stats.live_ticks=i;}
 stats.elapsed_ms=(cur-start)/1000000;stats.worst_us=worst/1000;return worst<=100000000ULL;}
}
const Test tests[8]={{"IEEE STATE",ieee},{"FLOAT SUBNORMAL",float_denorm},{"DOUBLE SUBNORMAL",double_denorm},{"ROUNDING AND NONFUSED",[](){return rounding()&&non_fused();}},{"SIGNED ZERO AND NAN",specials},{"WORKER IEEE STATE",worker_test},{"VIRTUAL 60HZ CADENCE",virtual_cadence},{"LIVE ARCADE CADENCE",live_cadence}};
}
