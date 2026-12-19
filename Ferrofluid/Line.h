#pragma once
#include <esp_adc/adc_continuous.h>
#include <atomic>

// Analog monitor input on P3.1. The audio through path is passive hardware.
// Never drive this pin directly from the TRS jack. See hardware/README.md.
namespace Line {
adc_continuous_handle_t adc=nullptr;
std::atomic<bool> enabled{false}, biased{false};
bool begin() {
  adc_continuous_handle_cfg_t setup={};
  setup.max_store_buf_size=8192;
  setup.conv_frame_size=1024;
  if (adc_continuous_new_handle(&setup,&adc)!=ESP_OK) return false;
  adc_digi_pattern_config_t p={};
  p.atten=ADC_ATTEN_DB_12;
  p.channel=ADC_CHANNEL_1;
  p.unit=ADC_UNIT_1;
  p.bit_width=12;
  adc_continuous_config_t cfg={};
  cfg.sample_freq_hz=32000;
  cfg.conv_mode=ADC_CONV_SINGLE_UNIT_1;
  cfg.format=ADC_DIGI_OUTPUT_FORMAT_TYPE2;
  cfg.pattern_num=1;
  cfg.adc_pattern=&p;
  return adc_continuous_config(adc,&cfg)==ESP_OK;
}

// Called by the same audio task that reads I2S, so the visualizer only
// ever sees complete snapshots from a single source.
bool read(int16_t *samples) {
  static adc_digi_output_data_t raw[256];
  uint32_t bytes=0;
  if (adc_continuous_read(adc,(uint8_t*)raw,sizeof(raw),&bytes,100)!=ESP_OK ||
      bytes!=sizeof(raw)) return false;
  int sum=0;
  for(int i=0;i<128;i++) {
    int v=(raw[2*i].type2.data+raw[2*i+1].type2.data)/2;
    sum+=v;
    samples[2*i]=v;
  }
  int mean=sum/128;
  static float dc=0;
  if (!biased || fabsf(dc-mean)>700) dc=mean;
  // Reject an unconnected input sitting at ground or a rail.
  biased=mean>=1200 && mean<=3000;
  dc+=0.03f*(mean-dc);
  for(int i=0;i<128;i++) samples[2*i]=biased ? int16_t(samples[2*i]-dc) : 0;
  return true;
}
}
