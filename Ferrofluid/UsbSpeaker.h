#pragma once
#include "UsbMeter.h"
#include <USB.h>
#include <esp32-hal-tinyusb.h>
#include <device/usbd_pvt.h>
#include <atomic>

#if ARDUINO_USB_MODE || ARDUINO_USB_CDC_ON_BOOT
#error Select USB-OTG TinyUSB and disable CDC on boot. FE-01 starts its own CDC and audio interfaces together.
#endif

// USB Audio 1.0 playback-only function. Arduino's prebuilt TinyUSB has a
// CDC class but no audio class. Register one application class alongside it.
namespace Speaker {
USBCDC telemetry(0);
constexpr uint8_t maxBytes=196; // nominally 48 stereo pairs per millisecond
constexpr uint16_t iad=8, controlLength=9+12+9;
constexpr uint16_t functionLength=9+controlLength+9+9+7+11+9+7;
static uint8_t controlItf,streamItf,ep,alt;
static const tusb_desc_endpoint_t *endpoint;
struct Packet { int16_t pcm[maxBytes/2]; uint16_t frames; uint32_t generation; };
static Packet rx;
static QueueHandle_t queue;
static std::atomic<uint32_t> dropped{0},packets{0},generation{0};
static UsbMeter meter;
static uint32_t lastBlock=0,session=0;
static bool fresh=false;

uint16_t descriptor(uint8_t *dst,uint8_t *next) {
  controlItf=(*next)++; streamItf=(*next)++;
  ep=tinyusb_get_free_out_endpoint();
  if(!ep)return 0;
  uint8_t label=tinyusb_add_string_descriptor("FE-01");
  const uint8_t d[]={
    8,11,controlItf,2,1,0,0,label,
    9,4,controlItf,0,0,1,1,0,label,
    9,0x24,1,0,1,controlLength,0,1,streamItf,
    12,0x24,2,1,0x01,0x01,0,2,3,0,0,0, // USB streaming input, L + R
    9,0x24,3,2,0x01,0x03,0,1,0,         // speaker terminal linked to 1
    9,4,streamItf,0,0,1,2,0,label,       // zero bandwidth alternate
    9,4,streamItf,1,1,1,2,0,label,
    7,0x24,1,1,1,1,0,
    11,0x24,2,1,2,2,16,1,0x80,0xbb,0,  // fixed 48000 Hz PCM16
    9,5,ep,0x09,maxBytes,0,1,0,0,       // adaptive isochronous OUT
    7,0x25,1,0,0,0,0
  };
  static_assert(sizeof(d)==iad+functionLength);
  memcpy(dst,d,sizeof(d));
  return sizeof(d);
}
void init(){}
void reset(uint8_t){
  alt=0; endpoint=nullptr;
  ++generation;
}
uint16_t open(uint8_t port,const tusb_desc_interface_t *itf,uint16_t len) {
  if(itf->bInterfaceClass!=1 || itf->bInterfaceSubClass!=1 ||
     itf->bInterfaceNumber!=controlItf || len<functionLength)return 0;
  endpoint=reinterpret_cast<const tusb_desc_endpoint_t*>(
      reinterpret_cast<const uint8_t*>(itf)+functionLength-16);
  if(endpoint->bEndpointAddress!=ep || !usbd_edpt_iso_alloc(port,ep,maxBytes))return 0;
  return functionLength;
}
bool arm(uint8_t port) {
  return usbd_edpt_xfer(port,ep,reinterpret_cast<uint8_t*>(rx.pcm),maxBytes,false);
}
bool control(uint8_t port,uint8_t stage,const tusb_control_request_t *req) {
  if(stage!=CONTROL_STAGE_SETUP)return true;
  if(req->bmRequestType_bit.type!=TUSB_REQ_TYPE_STANDARD || req->bmRequestType_bit.recipient!=TUSB_REQ_RCPT_INTERFACE)return false;
  bool stream=req->wIndex==streamItf;
  if(!stream && req->wIndex!=controlItf)return false;
  if(req->bRequest==TUSB_REQ_GET_INTERFACE){
    static uint8_t reply;
    reply=stream?alt:0;
    return tud_control_xfer(port,req,&reply,1);
  }
  if(req->bRequest!=TUSB_REQ_SET_INTERFACE || req->wValue>(stream?1:0))return false;
  if(stream && req->wValue!=alt){
    ++generation;
    if(alt)usbd_edpt_close(port,ep);
    alt=0;
    if(req->wValue){
      if(!endpoint || !usbd_edpt_iso_activate(port,endpoint) || !arm(port))return false;
      alt=1;
    }
  }
  return tud_control_status(port,req);
}
bool received(uint8_t port,uint8_t addr,xfer_result_t result,uint32_t bytes){
  if(!alt || addr!=ep)return true;
  if(result==XFER_RESULT_SUCCESS && bytes>0 && bytes<=maxBytes && bytes%4==0){
    rx.frames=bytes/4;
    rx.generation=generation.load();
    if(xQueueSend(queue,&rx,0)!=pdTRUE)++dropped;
    ++packets;
  }else if(bytes || result!=XFER_RESULT_SUCCESS)++dropped;
  return arm(port);
}
const usbd_class_driver_t driver={"FE01 PCM",init,nullptr,reset,open,control,received,nullptr,nullptr};
void begin(){
  telemetry.begin(115200);
  telemetry.setTxTimeoutMs(10);
  queue=xQueueCreate(64,sizeof(Packet));
  if(queue)tinyusb_enable_interface(USB_INTERFACE_CUSTOM,iad+functionLength,descriptor);
  USB.productName("FE-01");
  USB.manufacturerName("FE-01");
  USB.usbAttributes(0);
  USB.usbPower(500);
  USB.begin();
}
// Bound loop work if a busy host has filled the queue. Expire stale packets
// even when a suspended host omits SET_INTERFACE(0).
bool read(uint32_t now){
  if(!queue)return false;
  const auto current=generation.load();
  if(current!=session || (fresh && now-lastBlock>150)){
    meter=UsbMeter{};
    session=current; fresh=false;
  }
  Packet p;
  for(int i=0;i<64 && xQueueReceive(queue,&p,0)==pdTRUE;i++){
    if(p.generation==current && meter.push(p.pcm,p.frames)){
      fresh=true; lastBlock=now;
    }
  }
  return fresh;
}
}
extern "C" usbd_class_driver_t const *usbd_app_driver_get_cb(uint8_t *count) {
  *count=1;
  return &Speaker::driver;
}
