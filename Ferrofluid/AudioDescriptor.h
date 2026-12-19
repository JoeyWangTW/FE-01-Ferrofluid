#pragma once
#include <stdint.h>
#include <cstring>
namespace AudioDescriptor {
constexpr uint8_t maxOut=196, inSize=192;
constexpr uint16_t iad=8, ac=10+2*(12+9), stream=9+9+7+11+9+7;
constexpr uint16_t function=9+ac+2*stream;
constexpr uint16_t playbackEp=9+ac+stream-16,recordEp=playbackEp+stream;
// Audio Class 1.0. Both directions share a single full-speed USB host.
// Playback is adaptive, capture is resampled to 48 frames per USB frame.
inline uint16_t build(uint8_t *dst,uint8_t control,uint8_t out,uint8_t in,uint8_t label){
  const uint8_t play=control+1,rec=control+2;
  const uint8_t d[]={
    8,11,control,3,1,0,0,label,
    9,4,control,0,0,1,1,0,label,
    10,0x24,1,0,1,ac,0,2,play,rec,
    12,0x24,2,1,1,1,0,2,3,0,0,0,
    9,0x24,3,2,3,6,0,1,0,
    12,0x24,2,3,3,6,0,2,3,0,0,0,
    9,0x24,3,4,1,1,0,3,0,
    9,4,play,0,0,1,2,0,label,
    9,4,play,1,1,1,2,0,label,
    7,0x24,1,1,1,1,0,
    11,0x24,2,1,2,2,16,1,0x80,0xbb,0,
    9,5,out,0x09,maxOut,0,1,0,0,
    7,0x25,1,0,0,0,0,
    9,4,rec,0,0,1,2,0,label,
    9,4,rec,1,1,1,2,0,label,
    7,0x24,1,4,1,1,0,
    11,0x24,2,1,2,2,16,1,0x80,0xbb,0,
    9,5,in,0x0d,inSize,0,1,0,0,
    7,0x25,1,0,0,0,0
  };
  static_assert(sizeof(d)==iad+function);
  memcpy(dst,d,sizeof(d));
  return sizeof(d);
}
}
