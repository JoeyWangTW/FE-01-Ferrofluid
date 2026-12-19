#pragma once
#include "Analyzer.h"
#include "Spectrum.h"
#include "Line.h"
#include <Wire.h>
#include <atomic>
#include <driver/i2s_std.h>

namespace Mic {
constexpr uint8_t address = 0x18;
i2s_chan_handle_t rx;
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Sound latest;
std::atomic<int> trim{2};
constexpr float gains[]={0.25f,0.5f,1,2,4};
uint32_t blocks = 0;

Sound read(uint32_t &count) {
  portENTER_CRITICAL(&lock);
  Sound s = latest;
  count = blocks;
  portEXIT_CRITICAL(&lock);
  return s;
}

void capture(void *) {
  Analyzer analyzer;
  Spectrum spectrum;
  bool line=false;
  int warm=8;
  int16_t buffer[2 * Analyzer::frames];
  while (true) {
    if (line!=Line::enabled.load()) {
      line=!line;
      Line::biased=false;
      if (line) {
        if (adc_continuous_start(Line::adc)!=ESP_OK) {
          Line::enabled=false;
          line=false;
        }
      } else adc_continuous_stop(Line::adc);
      analyzer=Analyzer{};
      spectrum=Spectrum{};
      warm=10;
    }
    size_t bytes=0;
    bool valid=line ? Line::read(buffer) :
        (i2s_channel_read(rx,buffer,sizeof(buffer),&bytes,250)==ESP_OK && bytes==sizeof(buffer));
    if (!valid) {
      vTaskDelay(1);
      continue;
    }
    if (warm>0) { --warm; continue; }
    float gain=gains[trim.load()];
    Sound s=analyzer.process(buffer,gain);
    spectrum.process(buffer,gain,s.bands);
    portENTER_CRITICAL(&lock);
    latest = s;
    ++blocks;
    portEXIT_CRITICAL(&lock);
  }
}

bool begin() {
  pinMode(1, OUTPUT);
  digitalWrite(1, HIGH); // Keep the active-low speaker amplifier off.
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.dma_frame_num = Analyzer::frames;
  i2s_std_config_t cfg = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(Analyzer::rate),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = GPIO_NUM_4, .bclk = GPIO_NUM_5, .ws = GPIO_NUM_7,
      .dout = I2S_GPIO_UNUSED, .din = GPIO_NUM_6, .invert_flags = {}
    }
  };
  if (i2s_new_channel(&channel, nullptr, &rx) != ESP_OK ||
      i2s_channel_init_std_mode(rx, &cfg) != ESP_OK ||
      i2s_channel_enable(rx) != ESP_OK) return false;

  // ES8311, analog mic, 4.096 MHz MCLK. Clocks must run before reset.
  // Register reference: github.com/phodara/ESC28P_MIC_SPEC
  constexpr uint8_t setup[][2] = {
    {0x00,0x1f}, {0x00,0x00}, {0x01,0x3f}, {0x02,0x08},
    {0x03,0x10}, {0x04,0x10}, {0x05,0x00}, {0x06,0x03},
    {0x07,0x00}, {0x08,0xff}, {0x09,0x0c}, {0x0a,0x0c},
    {0x0b,0x00}, {0x0c,0x00}, {0x0d,0x01}, {0x0e,0x02},
    {0x12,0x00}, {0x13,0x10}, {0x14,0x1a}, {0x15,0x00},
    {0x16,0x24}, {0x17,0xc8}, {0x1b,0x0a}, {0x1c,0x6a},
    {0x31,0x60}, {0x37,0x08}, {0x00,0x80}
  };
  for (const auto &pair : setup) {
    Wire.beginTransmission(address);
    Wire.write(pair, 2);
    if (Wire.endTransmission() != 0) return false;
    if (pair[0] == 0) delay(10);
  }
  return xTaskCreatePinnedToCore(capture, "audio", 7168, nullptr, 4,
                                 nullptr, 0) == pdPASS;
}
}
