#include "Fluid.h"
#include "Sidechain.h"
#include "UsbMeter.h"
#include "Instrument.h"
#include "Spectrum.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

static Sound tone(int hz, int amplitude) {
  Analyzer analyzer;
  int16_t samples[Analyzer::frames*2] = {};
  Sound s;
  float hit=0;
  for (int n=0; n<60; ++n) {
    for (int i=0; i<Analyzer::frames; ++i) {
      float t = float(n*Analyzer::frames+i)/Analyzer::rate;
      samples[2*i] = int16_t(amplitude*sinf(t*6.2831853f*hz));
      samples[2*i+1] = 25000; // inactive slot
    }
    s=analyzer.process(samples);
    hit=fmaxf(hit,s.hit);
  }
  printf("%d Hz  bass %.2f  mid %.2f  treble %.2f  attack %.2f\n",
         hz,s.bass,s.mids,s.treble,hit);
  if (hz == 75) assert(hit > 0.6f && s.hit < 0.1f);
  memset(samples,0,sizeof(samples));
  for (int i=0; i<125; ++i) {
    Sound release=analyzer.process(samples);
    if (i==124) assert(release.bass+release.mids+release.treble+release.hit<0.001f);
  }
  return s;
}


static uint16_t frame[Fluid::width * Fluid::height];

static bool ink(int x,int y) {
  return (__builtin_bswap16(frame[x*240+239-y])>>11)<24;
}
static void centered() {
  double mx=0,my=0,n=0;
  for(int x=0;x<320;x++) for(int y=0;y<240;y++) if(ink(x,y)) {
    mx+=x; my+=y; n++;
  }
  assert(n>5000 && fabs(mx/n-159.5)<1.5 && fabs(my/n-119.5)<1.5);
}

static void motionTests() {
  static Instrument m;
  static uint16_t page[320*240];
  m.begin(page,173);
  auto draw=[&](const Sound &s) {
    m.frame(.04f,s,0,0);
    m.render(0,320,frame);
  };
  m.view=Instrument::Circle;
  draw({});
  centered();
  assert(ink(210,120) && !ink(217,120));
  draw({.85f,.55f,.34f,1});
  centered();
  assert(ink(246,120) && !ink(239,136)); // tip and trough
  for(int i=0;i<8;i++) draw({});
  assert(ink(210,120) && !ink(217,120));

  m.view=Instrument::Equalizer;
  for(int usb=0;usb<=1;usb++) {
    m.source=usb?Instrument::USB:Instrument::MicIn;
    for(int i=0;i<10;i++) {
      Sound s;
      if(!usb) s.bands[i]=1;
      else if(i==0) s.bass=1;
      else if(i==1) s.mids=1;
      else if(i==2) s.treble=1;
      else break;
      for(int j=0;j<15;j++) draw(s);
      for(int k=0;k<(usb?3:10);k++) {
        int x=usb?68+92*k:34+28*k;
        int above=0, below=0;
        for(int y=35;y<78;y++) for(int dx=-3;dx<=3;dx++) {
          above+=ink(x+dx,y);
          below+=ink(x+dx,239-y);
        }
        assert((above>100)==(i==k) && (below>100)==(i==k));
      }
      // Specular reflections are as bright as the paper in places.
      for(int x=33;x<=286;x++) {
        int depth=0;
        for(int y=105;y<=134;y++) depth+=ink(x,y);
        assert(depth>12);
      }
    }
  }
  for(int i=0;i<50;i++) draw({});
  assert(!m.frame(.04f,{},0,0));
  m.view=Instrument::FlowArt;
  auto swipe=[&](int dx,int dy) {
    for(int i=0;i<=6;i++) {
      int x=(dx<0?300:20)+dx*i/6,y=120+dy*i/6;
      m.gesture(.04f,true,x,y);
      m.frame(.04f,{},x,y);
    }
    m.gesture(.04f,false,0,239);
    draw({});
    assert(!m.menu);
  };
  swipe(-110,3); assert(m.saved && m.pattern==Flow::Ring);
  swipe(-110,3); assert(m.saved && m.pattern==Flow::Orbit);
  for(int i=0;i<1300;i++) m.frame(.04f,{.5f,.6f,.2f,.2f},0,0);
  assert(m.pattern==Flow::Orbit);
  for(int pattern=Flow::Tide;pattern<Flow::Count;pattern++){
    swipe(-110,3); assert(m.saved && m.pattern==pattern);
  }
  swipe(-110,3); assert(m.saved && m.pattern==Flow::Twins);
  swipe(115,0); assert(m.saved && m.pattern==Flow::Count-1);
  swipe(10,94); assert(!m.saved && m.pattern==Flow::Count-1);
  for(int i=0;i<60;i++) draw({});
  assert(!m.frame(.04f,{},0,0));
  puts("Passed Pulse attack and release, EQ frequency placement, idle, swipe direction, wrap, hold and drag.");
}

static void usbAudioTests(){
  for(int ch=0;ch<2;ch++){
    for(int band:{0,4,8}){
      UsbMeter m;
      int16_t samples[2*49]={};
      int t=0,blocks=0;
      for(int packet=0;packet<400;++packet){
        int length=packet%2?49:47;
        for(int i=0;i<length;++i)
          samples[i*2+ch]=int16_t(900*sinf(6.2831853f*Spectrum::frequencies[band]*(t++)/48000.f));
        if(m.push(samples,length))++blocks;
      }
      assert(t==19200 && blocks==50 && m.levels.rms>120);
      for(int j=0;j<10;j++)if(j!=band)assert(m.levels.bands[j]<m.levels.bands[band]);
      memset(samples,0,sizeof(samples));
      for(int i=0;i<1200;i++)m.push(samples,48);
      assert(!m.levels.rms && m.levels.bass<.01f && m.levels.mids<.01f && m.levels.treble<.01f);
    }
  }
  puts("Passed USB stereo channel isolation, packet boundaries, 10-band analysis and decay.");
}
static void signalTests() {
  uint8_t bytes[Sidechain::size];
  Sidechain link;
  Sidechain::encode(Sound{1,0.5f,0,0.25f},bytes);
  bytes[6]^=1;
  for (auto b:bytes) link.push(b,0);
  assert(!link.live(50));
  bytes[6]^=1;
  for (auto b:bytes) link.push(b,UINT32_MAX-200);
  assert(link.live(100) && link.levels.bass==1 && fabsf(link.levels.mids-.5f)<.003f);
  assert(!link.live(300));

  Analyzer analyzer;
  int16_t samples[Analyzer::frames*2]={};
  Sound level;
  for (int n=0;n<320;n++) {
    int amplitude=n<40?6000:28;
    for (int i=0;i<Analyzer::frames;i++)
      samples[i*2]=int16_t(amplitude*sinf(i*6.2831853f*5/128));
    level=analyzer.process(samples);
  }
  assert(level.mids>0.22f);
  Analyzer quiet,loud;
  Sound a,b;
  for (int i=0;i<40;i++) {
    a=quiet.process(samples,0.25f);
    b=loud.process(samples,4);
  }
  assert(b.mids>a.mids+.5f);
  puts("Passed USB checksum, timeout, gain range and recovery after a loud passage.");
}

static void variationTests() {
  static Instrument first,second,repeat;
  static uint16_t pages[320*240];
  first.begin(pages,73); second.begin(pages,91); repeat.begin(pages,73);
  static uint16_t a[Fluid::width*Fluid::height],b[Fluid::width*Fluid::height];
  for (int i=0;i<600;i++) {
    Sound music{.51f,.27f,.34f,i%12==0?1.f:0.f};
    for (auto f:{&first,&second,&repeat}) f->frame(.04f,music,0,0);
    if (i%30!=29) continue;
    first.render(0,320,a);
    second.render(0,320,b);
    repeat.render(0,320,frame);
    assert(memcmp(a,frame,sizeof(a))==0);
    assert(memcmp(a,b,sizeof(a))!=0);
  }
  puts("Passed repeatable preview and different motion for different boot seeds.");
}

void standaloneTests() {
  for(int k=0;k<10;k++) {
    Spectrum spec;
    int16_t stereo[256]={};
    float v[10]={};
    for(int b=0;b<50;b++) {
      for(int n=0;n<128;n++)
        stereo[n*2]=int16_t(800*sinf(6.2831853f*Spectrum::frequencies[k]*(128*b+n)/16000));
      spec.process(stereo,1,v);
    }
    for (float val:v) assert(v[k]>=val);
  }
  static Instrument monitor;
  static uint16_t pages[320*240],still[320*240];
  monitor.begin(pages,4);
  assert(monitor.frame(.04f,{},0,0));
  monitor.render(0,320,still);
  assert(!monitor.frame(.04f,{},0,0));
  for(int i=0;i<160;i++) {
    Sound s={.8f,.35f,.3f,i%11?0.f:1.f};
    assert(monitor.frame(.04f,s,0,0));
    monitor.render(0,320,frame);
    int dark=0;
    for(auto c:frame) if((__builtin_bswap16(c)>>11)<18) dark++;
    centered();
    assert(dark>10000 && dark<17000);
  }
  for(int i=0;i<55;i++) monitor.frame(.04f,{},0,0);
  monitor.render(0,320,frame);
  assert(memcmp(frame,still,sizeof(frame))==0);
  auto tap=[&](int x,int y) {
    for(bool down:{true,false}) {
      monitor.gesture(.04f,down,x,y);
      monitor.frame(.04f,{},x,y);
      monitor.render(0,320,frame);
    }
  };
  for(int i=0;i<12;i++) {
    tap(150,100);
    assert(monitor.menu);
    tap(45+74*(i%4),82);
    const int input=Instrument::lineOption ? i%3 : (i%2?Instrument::USB:Instrument::MicIn);
    tap(Instrument::lineOption ? 50+99*input : (input==Instrument::USB?234:86),141);
    tap(24+68*(i%5),208);
    tap(255,18);
    assert(monitor.saved && !monitor.menu && monitor.view==i%4);
    assert(monitor.source==input && monitor.gain[input]==i%5);
    monitor.available=false;
    monitor.frame(.04f,{},0,0);
    monitor.available=true;
    monitor.frame(.04f,{},0,0);
  }
  puts("Passed 10 center tones, projected area, rest, four views, enabled inputs, gain and touch.");
}

// Count full-size regions of the rendered silhouette. Ignore isolated
// highlight pixels and antialiasing along the rim.
static int regions() {
  static int queue[320*240];
  static bool occupied[320*240];
  for(int x=0;x<320;x++) for(int y=0;y<240;y++)
    occupied[x*240+y]=ink(x,y);
  int count=0;
  for(int j=0;j<320*240;j++) if(occupied[j]) {
    int size=1;
    queue[0]=j; occupied[j]=false;
    for(int k=0;k<size;k++) {
      int v=queue[k];
      for(int w:{v-240,v+240,v-1,v+1})
        if(w>=0 && w<320*240 && occupied[w] && abs(v%240-w%240)<=1) {
          queue[size++]=w; occupied[w]=false;
        }
    }
    if(size>90) count++;
  }
  return count;
}
static void fluidityTests() {
  static Instrument scene;
  static uint16_t pages[320*240], first[320*240];
  scene.begin(pages,42);
  scene.view=Instrument::Equalizer;
  bool detached=false, returned=false;
  int different=0;
  for(int i=0;i<100;i++) {
    Sound s;
    if(i<60 && i%24<5) { s.bands[4]=1; s.hit=i%24==0; }
    scene.frame(.04f,s,0,0);
    scene.render(0,320,frame);
    int parts=regions();
    assert(parts>=1 && parts<=3);
    if(parts==2) detached=true;
    if(detached && parts==1) returned=true;
    if(i==4) memcpy(first,frame,sizeof(first));
    if(i==28) for(int j=0;j<320*240;j++)
      different+=((__builtin_bswap16(first[j])>>11)<24)!=((__builtin_bswap16(frame[j])>>11)<24);
  }
  printf("EQ breakup %d, rejoin %d, changed pixels %d\n",detached,returned,different);
  assert(detached && returned && different>100 && regions()==1);
  scene.view=Instrument::Circle;
  for(int i=0;i<30;i++) {
    Sound s;
    if(i%15==0) s=Sound{.8f,.6f,.3f,1};
    scene.frame(.04f,s,0,0);scene.render(0,320,frame);
    centered();
    if(i==0) memcpy(first,frame,sizeof(first));
    if(i==15) assert(memcmp(first,frame,sizeof(first))!=0);
    if(i%15==14) assert(ink(210,120) && !ink(217,120));
  }
  puts("Passed EQ separation and return, varied Pulse crowns and centering.");
}
// Exercise the time steps seen on hardware, including occasional long frames.
static void variableTimingTests() {
  static uint16_t page[320*240];
  const float dt[]={.018f,.044f,.038f,.060f,.041f};
  constexpr int usbPass=3+Flow::Count;
  for(int pass=0;pass<=usbPass;pass++) {
    Instrument scene;
    scene.begin(page,73);
    scene.view=pass<3?pass:pass==usbPass?Instrument::Equalizer:Instrument::FlowArt;
    scene.source=pass==usbPass?Instrument::USB:Instrument::MicIn;
    if(scene.view==Instrument::FlowArt) scene.pattern=pass-3;
    bool split=false,rejoined=false;
    for(int i=0;i<200;i++) {
      Sound s{};
      if(i%40<20) {
        s=Sound{1,.7f,.5f,i%10<3?1.f:0.f};
        for(float &v:s.bands) v=1;
      }
      scene.frame(dt[i%5],s,0,0);
      scene.render(0,320,frame);
      for(int x=0;x<320;x++) assert(!ink(x,0) && !ink(x,239));
      for(int y=0;y<240;y++) assert(!ink(0,y) && !ink(319,y));
      if(scene.view==Instrument::FlowArt && (scene.pattern==Flow::Twins || scene.pattern==Flow::Fall)) {
        int parts=regions(),rest=scene.pattern==Flow::Twins?1:2;
        if(parts==rest+1) split=true;
        if(split && parts==rest) rejoined=true;
      }
    }
    if(scene.view==Instrument::FlowArt && (scene.pattern==Flow::Twins || scene.pattern==Flow::Fall))
      assert(split && rejoined);
    for(int i=0;i<50;i++) scene.frame(dt[i%5],{},0,0);
    assert(!scene.frame(.04f,{},0,0));
  }
  puts("Passed variable frame timing, display bounds, Twins and Fall separation and return, and idle.");
}
static void projectionTests(){
  static Instrument m;
  static uint16_t page[320*240], before[320*240];
  m.begin(page,73);
  m.view=Instrument::Liquid;
  auto swipe=[&](int d) {
    for(int i=0;i<5;i++){
      int x=(d<0?300:20)+i*d;
      m.gesture(.04f,true,x,120);
      m.frame(.04f,{},x,120);
    }
    m.gesture(.04f,false,0,239);
    assert(m.saved && !m.menu);
  };
  swipe(-20);assert(m.angle==1);
  for(int pass=1;pass<=2;pass++){
    for(int i=0;i<160;i++){
      Sound s{};
      if(i%30<15)s={.96f,.6f,.52f,i%30==0?1.f:.1f};
      m.frame(.018f+(i%6)*.008f,s,160,120);
      m.render(0,320,frame);
      int dark=0;
      for(auto p:frame)dark+=(__builtin_bswap16(p)>>11)<15;
      assert(dark>7000 && dark<35000);
      for(int x=0;x<320;x++)assert(!ink(x,0)&&!ink(x,239));
      for(int y=0;y<240;y++)assert(!ink(0,y)&&!ink(319,y));
      if(i==5)memcpy(before,frame,sizeof(frame));
      if(i==25)assert(memcmp(before,frame,sizeof(frame)));
    }
    for(int i=0;i<50;i++)m.frame(.04f,{},0,0);
    assert(!m.frame(.04f,{},0,0));
    swipe(-20);assert(m.angle==(pass+1)%3);
  }
  swipe(20);assert(m.angle==2);
  puts("Passed perspective, overhead, recoil, sleep, bounds and Fluid angle swipes.");
}
static void partialDisplayTests(){
  static Relief r;
  static uint16_t pixels[320*240],last[320*240];
  r.begin(27);
  for(int i=0;i<360;i++){
    bool top=(i/90)%2;
    int x=i%45==0?140:160,y=(top?122:149)+(i%37==0?9:0);
    r.projection(pixels,top,(i%60)*.5f,(i%21)*.1f,i*.13f,x,y);
    auto box=r.activeBox;
    assert(box.x0>=0 && box.x1<=240 && box.y0>=0 && box.y1<=320);
    assert(box.x1>box.x0 && box.y1>box.y0 && !(box.x0&1) && !(box.x1&1));
    for(int k=box.y0;k<box.y1;k++){
      int j=k*240+box.x0;
      memcpy(last+j,pixels+j,(box.x1-box.x0)*sizeof(uint16_t));
    }
    assert(!memcmp(pixels,last,sizeof(last)));
  }
  puts("Passed 360 partial display updates including drag, view changes and large peaks.");
}
static void pageTests(){
  static Instrument m;
  static uint16_t a[320*240],b[320*240],screen[320*240];
  m.begin(a,53);
  uint16_t *next=b;
  int partial=0;
  for(int i=0;i<660;i++){
    if(i%60==0){
      m.gesture(.04f,true,150,100);
      m.gesture(.04f,false,150,100);
    }
    if(i%60==1){
      int x=45+74*((i/60)%4);
      m.gesture(.04f,true,x,80);
      m.gesture(.04f,false,x,80);
      m.angle=i/240;
    }
    if(i%60==2){
      m.gesture(.04f,true,260,18);
      m.gesture(.04f,false,260,18);
    }
    Sound s={.65f,.45f,.3f,i%10==3?1.f:0.f};
    s.bands[(i/4)%10]=1;
    if(!m.frame(.04f,s,0,0))continue;
    m.render(0,320,frame);
    auto box=m.preparePage();
    assert(box.x0>=0 && box.x1<=240 && box.y0>=0 && box.y1<=320);
    assert(box.x1>box.x0 && box.y1>box.y0 && !(box.x0&1) && !(box.x1&1));
    next=m.exchangePage(next);
    for(int k=box.y0;k<box.y1;k++){
      int j=k*240+box.x0;
      memcpy(screen+j,next+j,(box.x1-box.x0)*sizeof(uint16_t));
    }
    partial+=box.x1-box.x0<240 || box.y1-box.y0<320;
    assert(!memcmp(frame,screen,sizeof(frame)));
  }
  assert(partial>500);
  puts("Passed full-frame comparison across all modes, menus and both pages.");
}
static void gestureOwnershipTests() {
  static uint16_t page[320*240];
  for(int k=0;k<3+Flow::Count;k++) {
    Instrument m;
    m.begin(page,52);
    m.view=k<3?Instrument::Liquid:Instrument::FlowArt;
    m.angle=k%3; m.pattern=k<3?0:k-3;
    int choices=k<3?3:Flow::Count;
    auto touch=[&](bool down,int x,int y){
      m.gesture(.02f,down,x,y);
      return m.frame(.02f,{},x,y);
    };
    auto settle=[&]{
      for(int i=0;i<80;i++)touch(false,0,239);
      assert(!touch(false,0,239));
    };
    auto choice=[&]{return k<3?m.angle:m.pattern;};
    settle();
    for(int dir:{-1,1}){
      // A broad sideways pull must move the fluid and keep its mode,
      // including when the finger travels into the opposite edge.
      int start=choice();
      touch(true,160,120);
      for(int i=1;i<=7;i++)assert(touch(true,160+dir*i*21,120));
      touch(false,0,239);
      assert(!m.menu && !m.saved && choice()==start);
      settle();
      int x=dir>0?18:301;
      // Canceled and diagonal margin gestures leave the idle frame alone.
      assert(!touch(true,x,60));
      assert(!touch(true,x+dir*30,60));
      assert(!touch(false,0,239));
      assert(!m.menu && !m.saved && choice()==start);
      assert(!touch(true,x,60));
      assert(!touch(true,x+dir*70,170));
      assert(!touch(false,0,239));
      assert(!m.menu && !m.saved && choice()==start);
      // Cross the whole droplet. Only the release can change the view.
      for(int i=0;i<=15;i++){
        assert(!touch(true,x+dir*i*17,120));
        assert(choice()==start && !m.saved);
      }
      touch(false,0,239);
      assert(!m.menu && m.saved && choice()==(start+(dir>0?choices-1:1))%choices);
      int end=choice();
      touch(false,0,239);
      assert(!m.saved && choice()==end);
      settle();
    }
    touch(true,16,80); touch(false,0,239);
    assert(m.menu);
    touch(true,280,208); touch(false,0,239);
    assert(m.menu && m.gain[m.source]==4);
  }
  puts("Passed drag and edge swipe separation in all Fluid and Flow views.");
}
static void inputMenuTests() {
  if(Instrument::lineOption)return;
  static Instrument m;
  static uint16_t page[320*240];
  m.begin(page,7);
  assert(Instrument::restoredSource(1)==Instrument::MicIn);
  assert(Instrument::restoredSource(2)==Instrument::USB);
  assert(Instrument::restoredSource(255)==Instrument::MicIn);
  auto tap=[&](int x,int y){
    m.gesture(.02f,true,x,y);
    m.gesture(.02f,false,0,239);
  };
  tap(150,80);
  assert(m.menu && m.source==Instrument::MicIn);
  for(int x=14;x<306;x++){
    tap(x,141);
    assert(m.source==(x<162?Instrument::MicIn:Instrument::USB));
  }
  m.available=false;
  tap(285,207);
  assert(m.gain[Instrument::USB]==4 && m.gain[Instrument::MicIn]==2);
  tap(260,20);
  assert(!m.menu && m.saved && m.frame(.02f,{},0,0));
  tap(215,180);
  assert(m.menu && m.source==Instrument::USB);
  tap(260,20);
  m.gesture(.02f,true,90,180);
  m.available=true;
  m.gesture(.02f,false,0,239);
  assert(!m.menu && m.source==Instrument::USB);
  m.available=false;
  tap(90,180);
  assert(!m.menu && m.saved && m.source==Instrument::MicIn);
  m.available=true;
  assert(m.frame(.02f,{},0,0));
  puts("Passed MIC and USB selection, legacy input restore, independent gains and one-tap MIC recovery.");
}
int main() {
  usbAudioTests();
  inputMenuTests();
  gestureOwnershipTests();
  pageTests();
  partialDisplayTests();
  projectionTests();
  variableTimingTests();
  fluidityTests();
  standaloneTests();
  signalTests();
  variationTests();
  Sound quiet=tone(0,0);
  assert(quiet.rms==0 && quiet.hit==0);
  Sound low=tone(75,180), mid=tone(625,85), high=tone(5000,65);
  assert(low.bass > low.mids && low.bass > low.treble);
  assert(mid.mids > mid.bass && mid.mids > mid.treble);
  assert(high.treble > high.bass && high.treble > high.mids);
  static Instrument fluid;
  static uint16_t page[320*240];
  fluid.begin(page,92);
  motionTests();
  for (int i=0; i<600; ++i) {
    Sound s = (i/30)%2 ? Sound{1,1,1,1} : quiet;
    int x=(i&64)?319:0, y=(i&128)?239:0;
    fluid.view=i/150;
    fluid.gesture(.04f,i%70<40,x,y);
    fluid.frame(.04f,s,x,y);
    for (int y=0; y<Fluid::height; y+=16)
      fluid.render(y,16,frame+y*Fluid::width);
    int dark=0;
    for (auto c : frame) if ((__builtin_bswap16(c)>>11)<12) ++dark;
    assert(dark > 1000 && dark < 60000);
  }
  puts("Passed silence, band response, decay and 600 frames of full-scale and corner-touch tests.");
}
