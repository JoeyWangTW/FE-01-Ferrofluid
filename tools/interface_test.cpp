#include "AudioDescriptor.h"
#include "Stereo.h"
#include "Instrument.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace Stereo;
static void descriptor(){
  using namespace AudioDescriptor;
  uint8_t d[iad+function]={};
  assert(build(d,2,3,0x83,8)==sizeof(d));
  assert(d[3]==3 && d[iad+9+5]==ac);
  int count=0,formats=0;
  for(unsigned i=0;i<sizeof(d);i+=d[i]){
    assert(d[i]>=2 && i+d[i]<=sizeof(d));
    if(d[i+1]==4)count++;
    if(d[i+1]==5){
      bool in=d[i+2]&128;
      assert(i==iad+(in?recordEp:playbackEp));
      assert(d[i+2]==(in?0x83:3) && d[i+4]==(in?192:196));
      assert(d[i+3]==(in?13:9) && d[i+6]==1);
    }
    if(d[i+1]==0x24 && d[i]==11){
      assert(d[i+4]==2 && d[i+6]==16 && d[i+8]+256*d[i+9]==48000);
      formats++;
    }
  }
  assert(count==5 && formats==2);
  puts("Passed UAC1 descriptors, alternate settings, packet sizes and stereo formats.");
}
static void router(){
  int16_t line[96],host[96],rec[96]; int32_t dac[96];
  for(int i=0;i<96;i++){
    line[i]=i%2?-2314:235;
    host[i]=i%2?32767:-32768;
  }
  for(int i=0;i<3;i++)for(int j=0;j<5;j++){
    auto p=paths(Feed(i),Output(j));
    route(p,host,line,dac,rec);
    for(int k=0;k<96;k++){
      int selected=i==1?line[k]:host[k];
      assert(dac[k]==(!i?0:j==4?host[k]:j==1||j==3?selected:0)*32768);
      assert(rec[k]==(!i?0:j==4?line[k]:j==2||j==3?selected:0));
    }
  }
  puts("Passed all 15 routing combinations including mic isolation and duplex separation.");
}
static void fifo(){
  int16_t frame[98],out[96];
  for(int i=0;i<98;i++)frame[i]=i%2?32767:-32768;
  for(int skew:{-1,0,1}){
    Bridge b;
    for(int i=0;i<4;i++){b.push(frame,48);assert(!b.pull(out));}
    for(int i=0;i<120000;i++){
      b.push(frame,48+(i%50==49?skew:0));
      assert(b.pull(out));
      assert(!memcmp(frame,out,sizeof(out)));
    }
    assert(!b.under && !b.over);
    for(int i=0;i<30;i++)b.pull(out);
    assert(b.under==1);
    for(int i:out)assert(!i);
    for(int i=0;i<30;i++)b.push(frame,48);
    assert(b.over>0);
    b.reset();
    assert(!b.pull(out));
  }
  Bridge b;
  for(int i=0;i<5000;i++){
    for(int k=0;k<96;k++)frame[k]=int16_t(96*i+k);
    b.push(frame,48);
    if(i>=4){
      assert(b.pull(out));
      for(int k=0;k<96;k++)assert(out[k]==int16_t(96*(i-4)+k));
    }
  }
  puts("Passed stereo FIFO wrap, drift in both directions, stalls, reset and overrun.");
}
static void menu(){
  static Instrument m;
  static uint16_t page[320*240];
  m.begin(page,72);
  auto tap=[&](int x,int y){
    m.gesture(.02,true,x,y);m.gesture(.02,false,0,239);
    m.frame(.02,{},x,y);
  };
  assert(m.output==Output::Off && Instrument::restoredSource(1)==Instrument::LineIn);
  tap(120,90);tap(150,22);tap(240,132);
  assert(m.routing && m.output==Output::Off);
  tap(150,22);tap(247,140);tap(150,22);
  for(int i=0;i<5;i++){
    tap(77+(i%2)*150,80+i/2*43);
    assert(m.routing && m.output==Output(i) && m.source==Instrument::USB);
  }
  tap(270,20);assert(!m.routing && !m.menu && m.output==Output::Duplex);
  tap(170,70);tap(145,140);assert(m.source==Instrument::LineIn && m.output==Output::Off);
  tap(150,22);tap(67,127);assert(m.output==Output::Record);
  tap(150,22);tap(50,140);assert(m.output==Output::Off && m.source==Instrument::MicIn);
  puts("Passed routing menu, boot mute, source changes and microphone isolation.");
}
int main(){descriptor();router();fifo();menu();}
