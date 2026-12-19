#pragma once
#include "Instrument.h"
#include <esp_lcd_panel_io.h>
#include <esp_lcd_io_spi.h>
#include <initializer_list>

namespace Panel {
constexpr int lines = 16, backlight = 45;
constexpr int bytes = Fluid::width * lines * sizeof(uint16_t);
static_assert(Fluid::height % lines == 0);
DMA_ATTR uint16_t buffers[2][Fluid::width * lines];
esp_lcd_panel_io_handle_t io;
uint8_t status[2];

void command(uint8_t op, std::initializer_list<uint8_t> data = {}) {
  ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, op, data.begin(), data.size()));
}

void begin() {
  pinMode(backlight, OUTPUT);
  digitalWrite(backlight, LOW);
  spi_bus_config_t bus = {};
  bus.sclk_io_num = 12;
  bus.mosi_io_num = 11;
  bus.miso_io_num = 13;
  bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = bytes;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
  esp_lcd_panel_io_spi_config_t config = {};
  config.cs_gpio_num = 10;
  config.dc_gpio_num = 46;
  config.pclk_hz = 40000000;
  config.trans_queue_depth = 2;
  config.lcd_cmd_bits = config.lcd_param_bits = 8;
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI2_HOST, &config, &io));

  // ILI9341V. Reset is tied to the board's EN pin.
  command(0x01);
  delay(150);
  command(0xcf, {0,0xc1,0x30});
  command(0xed, {0x64,3,0x12,0x81});
  command(0xe8, {0x85,0,0x78});
  command(0xcb, {0x39,0x2c,0,0x34,2});
  command(0xf7, {0x20});
  command(0xea, {0,0});
  command(0xc0, {0x23});
  command(0xc1, {0x10});
  command(0xc5, {0x3e,0x28});
  command(0xc7, {0x86});
  command(0x36, {0x48}); // Portrait, BGR
  command(0x3a, {0x55}); // RGB565
  command(0xb1, {0,0x13});
  command(0xb6, {8,0x82,0x27});
  command(0x26, {1});
  command(0x21); // IPS inversion
  command(0x11);
  delay(120);
  command(0x29);
  delay(20);
  esp_lcd_panel_io_rx_param(io, 0x0b, status, sizeof(status));
  command(0x2a, {0,0,0,239});
}

void transfer(const Instrument &scene) {
  // The next command waits for the previous DMA transaction. Render into
  // the alternate buffer while the current strip goes out over SPI.
  for (int y = 0; y < Fluid::height; y += lines) {
    auto stripe = buffers[(y/lines)&1];
    scene.render(y, lines, stripe);
    int end = y + lines - 1;
    command(0x2b, {uint8_t(y>>8),uint8_t(y),uint8_t(end>>8),uint8_t(end)});
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_color(io, 0x2c, stripe, bytes));
  }
  digitalWrite(backlight, HIGH);
}
}

// 3D draws a complete back page. Hand the finished page to the other
// core, where the audio capture task can preempt strip uploads. Only
// one task owns the SPI bus or a given page at a time.
namespace Panel {
struct Frame {uint16_t *pixels;Relief::Bounds box;};
volatile unsigned long uploadUs=0;
void region(Frame f){
  const auto r=f.box;
  int w=r.x1-r.x0;
  int span=(lines*Fluid::width)/w;
  command(0x2a,{uint8_t(r.x0>>8),uint8_t(r.x0),uint8_t((r.x1-1)>>8),uint8_t(r.x1-1)});
  for(int y=r.y0,n=0;y<r.y1;y+=span,n++){
    int end=y+span<r.y1?y+span:r.y1;
    uint16_t *stripe=buffers[n&1];
    for(int j=y;j<end;j++)memcpy(stripe+(j-y)*w,f.pixels+j*240+r.x0,2*w);
    command(0x2b,{uint8_t(y>>8),uint8_t(y),uint8_t((end-1)>>8),uint8_t(end-1)});
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_color(io,0x2c,stripe,2*w*(end-y)));
  }
  command(0x2a,{0,0,0,239});
  digitalWrite(backlight,HIGH);
}
QueueHandle_t pending=nullptr,freePage=nullptr;
void sender(void*) {
  Frame f;
  while(true) {
    xQueueReceive(pending,&f,portMAX_DELAY);
    uint32_t start=micros();
    region(f);
    uploadUs=micros()-start;
    xQueueSend(freePage,&f.pixels,portMAX_DELAY);
  }
}
void pipeline() {
  auto *spare=(uint16_t*)ps_malloc(320*240*sizeof(uint16_t));
  if(!spare)return;
  pending=xQueueCreate(1,sizeof(Frame));
  freePage=xQueueCreate(1,sizeof(spare));
  if(!pending || !freePage || xTaskCreatePinnedToCore(sender,"lcd",4096,nullptr,2,nullptr,0)!=pdPASS){
    if(pending)vQueueDelete(pending);
    if(freePage)vQueueDelete(freePage);
    freePage=nullptr;free(spare);
    return;
  }
  xQueueSend(freePage,&spare,portMAX_DELAY);
}
void draw(Instrument &scene){
  if(!freePage){transfer(scene);return;}
  auto box=scene.preparePage();
  uint16_t *next;
  xQueueReceive(freePage,&next,portMAX_DELAY);
  Frame ready={scene.exchangePage(next),box};
  xQueueSend(pending,&ready,portMAX_DELAY);
  delay(1);
}
}

namespace Touch {
constexpr uint8_t address = 0x38;
bool begin() {
  pinMode(18, OUTPUT);
  digitalWrite(18, LOW);
  delay(10);
  digitalWrite(18, HIGH);
  delay(200);
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

bool read(int &x, int &y) {
  Wire.beginTransmission(address);
  Wire.write(2);
  if (Wire.endTransmission(false) || Wire.requestFrom(address, size_t(5)) != 5)
    return false;
  uint8_t data[5];
  Wire.readBytes(data, 5);
  x = ((data[1]&15)<<8) | data[2];
  y = ((data[3]&15)<<8) | data[4];
  return (data[0]&15) && x < Fluid::width && y < Fluid::height;
}
}
