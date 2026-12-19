#pragma once
#include "UsbMeter.h"
#include "UsbSpeaker.h"
#include <driver/i2s_std.h>

namespace Interface {
using Stereo::Feed;
using Stereo::Output;
using Stereo::block;
static i2s_chan_handle_t rx,tx;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static Sound latest;
static uint32_t latestId=0;
static bool valid=false;
static std::atomic<uint32_t> faults{0};

// Encode source and destination together, so a menu edit cannot briefly
// route the wrong input. Increment the epoch even when returning to a preset.
void select(Feed src,Output out){
  uint32_t v=uint32_t(src)|(uint32_t(out)<<8),prev=Speaker::routeId.load();
  if((prev&65535)!=v)Speaker::routeId=((prev+65536)&0xffff0000u)|v;
}
bool read(Sound &s){
  portENTER_CRITICAL(&lock);
  bool ready=latestId==Speaker::routeId.load() && valid;
  if(ready)s=latest;
  portEXIT_CRITICAL(&lock);
  return ready;
}
void process(void*){
  int32_t adc[block*2],dac[block*2];
  int16_t host[block*2],line[block*2],rec[block*2];
  UsbMeter meter;
  uint32_t session=0,prev=0;
  bool live=false;
  while(true){
    size_t bytes=0;
    bool ok=i2s_channel_read(rx,adc,sizeof(adc),&bytes,20)==ESP_OK && bytes==sizeof(adc);
    uint32_t id=Speaker::routeId.load(),current=Speaker::playSession.load();
    Feed src=Feed(id&255);
    auto routes=Stereo::paths(src,Output((id>>8)&255));
    if(current!=session || !Speaker::playing.load()){
      Speaker::playback.reset(); session=current;
    }
    bool usb=Speaker::playing.load() && Speaker::playback.pull(host);
    if(!usb)memset(host,0,sizeof(host));
    if(!ok)++faults;
    for(int i=0;i<2*block;i++)line[i]=ok?int16_t(adc[i]>>16):0;
    Stereo::route(routes,host,line,dac,rec);
    Speaker::appliedId=id;
    if(Speaker::recording.load() && routes.record!=Feed::Off && id==Speaker::routeId.load())
      Speaker::capture.push(rec,block);
    if(i2s_channel_write(tx,dac,sizeof(dac),&bytes,20)!=ESP_OK || bytes!=sizeof(dac))++faults;
    bool active=src==Feed::Line?ok:src==Feed::Host && usb;
    if(id!=prev || active!=live){
      meter=UsbMeter{}; prev=id; live=active;
      portENTER_CRITICAL(&lock);
      valid=false;
      portEXIT_CRITICAL(&lock);
    }
    if(active && meter.push(src==Feed::Line?line:host,block)){
      portENTER_CRITICAL(&lock);
      latest=meter.levels; latestId=id; valid=true;
      portEXIT_CRITICAL(&lock);
    }
  }
}
bool begin(){
  // Shared clocks for the two converters. JP1 must be in SLV.
  i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1,I2S_ROLE_MASTER);
  channel.dma_frame_num=block;
  channel.dma_desc_num=4;
  channel.auto_clear=true;
  i2s_std_config_t cfg={
    .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(48000),
    .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO),
    .gpio_cfg={
      .mclk=GPIO_NUM_2,.bclk=GPIO_NUM_14,.ws=GPIO_NUM_21,
      .dout=GPIO_NUM_43,.din=GPIO_NUM_44,.invert_flags={}
    }
  };
  if(i2s_new_channel(&channel,&tx,&rx)!=ESP_OK ||
     i2s_channel_init_std_mode(tx,&cfg)!=ESP_OK ||
     i2s_channel_init_std_mode(rx,&cfg)!=ESP_OK ||
     i2s_channel_enable(tx)!=ESP_OK || i2s_channel_enable(rx)!=ESP_OK)return false;
  return xTaskCreatePinnedToCore(process,"stereo",6144,nullptr,6,nullptr,0)==pdPASS;
}
}
