#pragma once
#include "Analyzer.h"

// USB sends four 8-bit envelopes, not raw audio. The checksum lets the
// parser discard partial frames at startup or after a USB interruption.
struct Sidechain {
  static constexpr int size = 7;
  static uint8_t pack(float x) {
    return uint8_t(255*fminf(1,fmaxf(0,x))+0.5f);
  }
  static void encode(const Sound &s,uint8_t *p) {
    p[0]=0xfa; p[1]=0xce;
    p[2]=pack(s.bass); p[3]=pack(s.mids); p[4]=pack(s.treble); p[5]=pack(s.hit);
    p[6]=0x71^p[2]^p[3]^p[4]^p[5];
  }
  void push(uint8_t b,uint32_t now) {
    if (fill==0 && b!=0xfa) return;
    if (fill==1 && b!=0xce) { fill=b==0xfa; return; }
    data[fill++]=b;
    if (fill!=size) return;
    fill=0;
    if ((0x71^data[2]^data[3]^data[4]^data[5])!=b) return;
    levels={data[2]/255.f,data[3]/255.f,data[4]/255.f,data[5]/255.f};
    stamp=now;
    connected=true;
  }
  bool live(uint32_t now) {
    if (now-stamp>450) connected=false;
    return connected;
  }
  Sound levels;
private:
  uint8_t data[size]={};
  int fill=0;
  uint32_t stamp=0;
  bool connected=false;
};
