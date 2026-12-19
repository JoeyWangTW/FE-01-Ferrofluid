#pragma once
#include <atomic>
#include <stdint.h>
#include <cstring>

namespace Stereo {
enum class Feed : uint8_t { Off, Line, Host };
enum class Output : uint8_t { Off, Jack, Record, Both, Duplex };
struct Paths { Feed jack,record; };
constexpr Paths paths(Feed input,Output out) {
  using F=Feed;
  if(input==F::Off)return {F::Off,F::Off}; // Onboard microphone stays local.
  switch(out) {
    case Output::Jack: return {input,F::Off};
    case Output::Record: return {F::Off,input};
    case Output::Both: return {input,input};
    case Output::Duplex: return {F::Host,F::Line};
    default: return {F::Off,F::Off};
  }
}
constexpr int block=48; // 1 ms at 48 kHz
// One producer and one consumer per direction. USB and I2S run from
// independent clocks. Adjust the read rate slowly around a 5 ms cushion.
// Only the consumer owns the read position, including during flush.
class Bridge {
  static constexpr uint32_t size=1024;
  int16_t data[2*size]{};
  std::atomic<uint32_t> writeAt{0},readAt{0};
  uint32_t fraction=0;
  int32_t drift=0;
  bool started=false;
public:
  std::atomic<uint32_t> over{0},under{0};
  void reset(){
    readAt.store(writeAt.load());
    started=false; fraction=0; drift=0;
  }
  void push(const int16_t *p,uint32_t frames){
    uint32_t w=writeAt.load();
    if(frames>size-(w-readAt.load())){++over;return;}
    for(uint32_t i=0;i<frames;i++){
      uint32_t j=2*((w+i)&(size-1));
      data[j]=p[2*i]; data[j+1]=p[2*i+1];
    }
    writeAt.store(w+frames);
  }
  bool pull(int16_t *p){
    uint32_t r=readAt.load(),n=writeAt.load()-r;
    if(n<(started?block+2:5*block)){
      if(started){++under;reset();}
      memset(p,0,block*4);
      return false;
    }
    started=true;
    // Filter USB scheduling jitter. Limit compensation to about 0.2%.
    int error=int(n)-5*block;
    drift+=(error*1024-drift)/128;
    int adjustment=drift/512;
    uint32_t step=65536+(adjustment>128?128:adjustment< -128?-128:adjustment);
    for(int i=0;i<block;i++){
      uint32_t a=2*(r&(size-1)),b=2*((r+1)&(size-1));
      for(int c=0;c<2;c++){
        int32_t x=data[a+c],y=data[b+c];
        *p++=int16_t((x*(65536-int32_t(fraction))+y*int32_t(fraction))>>16);
      }
      fraction+=step; r+=fraction>>16; fraction&=65535;
    }
    readAt.store(r);
    return true;
  }
};
inline void route(Paths active,const int16_t *host,const int16_t *line,int32_t *dac,int16_t *rec){
  const auto get=[&](Feed f,int i)->int16_t{
    return f==Feed::Line?line[i]:f==Feed::Host?host[i]:0;
  };
  for(int i=0;i<2*block;i++){
    dac[i]=int32_t(get(active.jack,i))*32768; // -6 dBFS initially on analog monitor
    rec[i]=get(active.record,i);
  }
}
}
