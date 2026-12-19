#include "Microphone.h"
#include "Panel.h"
#include "Sidechain.h"
#include <Preferences.h>
#include "UsbSpeaker.h"

USBCDC &console=Speaker::telemetry;

Instrument device;
Sidechain usbFeed;
Preferences prefs;
bool micReady, touchReady, adcReady;
uint32_t lastFrame, lastLog, frames;
const char *keys[]={"gMic","gLine","gUsb"};

void setup() {
  Speaker::begin();
  Wire.begin(16,15,400000);
  Wire.setTimeOut(10);
  touchReady=Touch::begin();
  Panel::begin();
  if (prefs.begin("fe01",false)) {
    device.view=prefs.getUChar("view",0)%4;
    device.angle=prefs.getUChar("angle",1)%3;
    if(!prefs.isKey("angle")) {
      // Show the new angle on first launch. Retain saved source and gain.
      device.view=Instrument::Liquid;
      prefs.putUChar("angle",1);
      prefs.putUChar("view",device.view);
    }
    device.pattern=prefs.getUChar("pattern",0)%Flow::Count;
    device.source=Instrument::restoredSource(prefs.getUChar("source",0));
    for(int i=0;i<3;i++) device.gain[i]=prefs.getUChar(keys[i],2)%5;
  }
  micReady=Mic::begin();
  adcReady=Instrument::lineOption && Line::begin();
  auto *pixels=(uint16_t*)ps_malloc(320*240*sizeof(uint16_t));
  assert(pixels);
  device.begin(pixels,esp_random());
  Panel::pipeline();
  lastFrame=micros();
  lastLog=millis();
}

void loop() {
  uint32_t now=micros(),ms=millis(),blocks;
  float dt=fminf(0.06f,(now-lastFrame)*1e-6f);
  lastFrame=now;
  int u=0,v=0;
  bool touch=touchReady && Touch::read(u,v);
  device.gesture(dt,touch,v,239-u);
  if (device.saved) {
    prefs.putUChar("view",device.view);
    prefs.putUChar("angle",device.angle);
    prefs.putUChar("pattern",device.pattern);
    prefs.putUChar("source",device.source);
    for(int i=0;i<3;i++) prefs.putUChar(keys[i],device.gain[i]);
  }
  for(int i=0;i<256 && console.available();++i) usbFeed.push(console.read(),ms);
  bool line=Instrument::lineOption && device.source==Instrument::LineIn, usb=device.source==Instrument::USB;
  Line::enabled=adcReady && line;
  Mic::trim=device.gain[device.source];
  Sound s=Mic::read(blocks);
  bool pcm=Speaker::read(ms);
  bool live=pcm || usbFeed.live(ms);
  device.nativeAudio=pcm;
  if(usb)s=pcm?Speaker::meter.levels:usbFeed.levels;
  device.available=usb?live:(line?adcReady && Line::biased.load():micReady);
  uint32_t start=micros();
  static uint32_t cpu=0;
  if (device.frame(dt,s,v,239-u)) {
    cpu=micros()-start;
    Panel::draw(device);
    ++frames;
  } else delay(16);
  uint32_t elapsed=millis()-lastLog;
  if (elapsed>=1000) {
    if (console)
      console.printf("fps=%.1f lcd=%02x%02x touch=%d mic=%d adc=%d blocks=%lu rms=%.1f "
                    "bass=%.2f mid=%.2f treble=%.2f beat=%.2f mode=%s src=%s trim=%d usb=%d ready=%d render_us=%lu lcd_us=%lu pcm=%d packets=%lu drops=%lu free=%lu stack=%lu\n",
                    frames*1000.f/elapsed,Panel::status[0],Panel::status[1],touchReady,micReady,
                    adcReady,(unsigned long)blocks,s.rms,s.bass,s.mids,s.treble,s.hit,
                    device.menu?"SET":device.viewName(),device.sourceName(),device.gain[device.source]+1,
                    live,device.available,(unsigned long)cpu,Panel::uploadUs,pcm,
                    (unsigned long)Speaker::packets.load(),(unsigned long)Speaker::dropped.load(),
                    (unsigned long)ESP.getMinFreeHeap(),(unsigned long)uxTaskGetStackHighWaterMark(nullptr));
    lastLog+=elapsed;
    frames=0;
  }
}
