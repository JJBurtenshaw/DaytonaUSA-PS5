#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
namespace daytona_audio {
// Exact chip-clock / 48000 ratios. Continuous stereo, fixed-size storage,
// 32-tap Blackman-windowed low-pass, rational polyphase interpolation.
struct Stereo { float l=0,r=0; };
template<unsigned Num,unsigned Den> class Resampler {
 static constexpr unsigned taps=32, capacity=8192;
 std::array<std::array<float,taps>,Den> coeff_{};
 std::array<Stereo,64> history_{};
 std::array<Stereo,capacity> fifo_{};
 std::uint64_t input_=0,center_=0,read_=0,write_=0;
 unsigned phase_=0;
public:
 Resampler(){
  constexpr double pi=3.14159265358979323846;
  const double cutoff=0.90*std::min(1.0,double(Den)/Num);
  for(unsigned ph=0;ph<Den;++ph){
   double sum=0;std::array<double,taps> v{};
   for(unsigned k=0;k<taps;++k){
    double d=double(int(k)-15)-double(ph)/Den;
    double z=pi*cutoff*d;
    double w=0.42+0.5*std::cos(pi*d/16.0)+0.08*std::cos(2*pi*d/16.0);
    v[k]=cutoff*(std::abs(z)<1e-12?1.0:std::sin(z)/z)*w;sum+=v[k];
   }
   for(unsigned k=0;k<taps;++k)coeff_[ph][k]=float(v[k]/sum);
  }
 }
 std::uint64_t input()const{return input_;}
 unsigned available()const{return unsigned(write_-read_);}
 Stereo pop(){return fifo_[read_++%capacity];}
 bool push(const float* p,std::size_t frames){
  if(frames>4096||(!p&&frames))return false;
  for(std::size_t i=0;i<frames;++i){
   if(!std::isfinite(p[2*i])||!std::isfinite(p[2*i+1]))return false;
   history_[input_%64]={p[2*i],p[2*i+1]};++input_;
   while(center_+16<input_){
    if(available()==capacity)return false;
    float l=0,r=0;
    for(unsigned k=0;k<taps;++k){
     if(center_+k<15)continue; // zero padding before sound-board time zero
     auto x=history_[(center_+k-15)%64];float c=coeff_[phase_][k];l+=x.l*c;r+=x.r*c;
    }
    fifo_[write_++%capacity]={l,r};
    unsigned next=phase_+Num;center_+=next/Den;phase_=next%Den;
   }
  }
  return true;
 }
};
class Mixer {
 Resampler<125,108> fm_;  // 8 MHz / 144 / 48000
 Resampler<625,672> pcm_; // 10 MHz / 224 / 48000
 std::int16_t out_[1024]{};
public:
 std::uint64_t mixed=0,clipped=0,nonfinite=0;
 unsigned peak=0,peak_skew=0;
 std::uint64_t fm_in()const{return fm_.input();}
 std::uint64_t pcm_in()const{return pcm_.input();}
 template<class Sink> bool push(const float* fm,std::size_t fn,const float* pcm,std::size_t pn,Sink&& sink){
  if(!fm_.push(fm,fn)||!pcm_.push(pcm,pn))return false;
  unsigned fa=fm_.available(),pa=pcm_.available();
  peak_skew=std::max(peak_skew,fa>pa?fa-pa:pa-fa);
  while(fa&&pa){
   const unsigned n=std::min({fa,pa,512u});
   for(unsigned i=0;i<n;++i){
    auto a=fm_.pop(),b=pcm_.pop();float v[2]={(a.l+b.l)*0.8f,(a.r+b.r)*0.8f};
    for(unsigned ch=0;ch<2;++ch){
     if(!std::isfinite(v[ch])){++nonfinite;return false;}
     if(v[ch]>1.f||v[ch]< -1.f)++clipped;
     int q=std::clamp(int(std::clamp(v[ch],-1.f,1.f)*32768.f),-32768,32767);
     out_[i*2+ch]=static_cast<std::int16_t>(q);peak=std::max(peak,unsigned(std::abs(q)));
    }
   }
   if(!sink(out_,n))return false;
   mixed+=n;fa-=n;pa-=n;
  }
  return true;
 }
};
}
