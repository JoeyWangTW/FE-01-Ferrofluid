#pragma once
#include "Stereo.h"
#include "AudioDescriptor.h"
#include <USB.h>
#include <esp32-hal-tinyusb.h>
#include <device/usbd_pvt.h>

#if ARDUINO_USB_MODE || ARDUINO_USB_CDC_ON_BOOT
#error Select USB-OTG TinyUSB and disable CDC on boot.
#endif

namespace Speaker {
using namespace AudioDescriptor;
USBCDC telemetry(0);
static uint8_t controlItf,ep[2],alt[2];
static const tusb_desc_endpoint_t *endpoint[2];
alignas(4) static int16_t rx[maxOut/2],tx[inSize/2];
static Stereo::Bridge playback,capture;
static std::atomic<uint32_t> packets{0},dropped{0},playSession{0};
static std::atomic<bool> playing{false},recording{false};
static std::atomic<uint32_t> routeId{0},appliedId{0};
static uint32_t lastId=0;

uint16_t descriptor(uint8_t *dst,uint8_t *next) {
  controlItf=*next; *next+=3;
  uint8_t pair=tinyusb_get_free_duplex_endpoint();
  if(!pair)return 0;
  ep[0]=pair; ep[1]=0x80|pair;
  return build(dst,controlItf,ep[0],ep[1],tinyusb_add_string_descriptor("FE-01 Interface"));
}
void init(){}
void stop(int i){
  alt[i]=0;
  if(i){recording=false; capture.reset();}
  else {playing=false; ++playSession;}
}
void reset(uint8_t){
  for(int i=0;i<2;i++){stop(i);endpoint[i]=nullptr;}
}
uint16_t open(uint8_t port,const tusb_desc_interface_t *itf,uint16_t len) {
  if(itf->bInterfaceClass!=1 || itf->bInterfaceSubClass!=1 ||
     itf->bInterfaceNumber!=controlItf || len<function)return 0;
  auto *data=reinterpret_cast<const uint8_t*>(itf);
  for(int i=0;i<2;i++){
    endpoint[i]=reinterpret_cast<const tusb_desc_endpoint_t*>(data+(i?recordEp:playbackEp));
    if(endpoint[i]->bEndpointAddress!=ep[i] ||
       !usbd_edpt_iso_alloc(port,ep[i],i?inSize:maxOut))return 0;
  }
  return function;
}
bool arm(uint8_t port,int i) {
  if(!i)return usbd_edpt_xfer(port,ep[0],reinterpret_cast<uint8_t*>(rx),maxOut,false);
  uint32_t id=routeId.load();
  if(id!=lastId || id!=appliedId.load()){
    capture.reset(); lastId=id;
    memset(tx,0,sizeof(tx));
  } else capture.pull(tx);
  return usbd_edpt_xfer(port,ep[1],reinterpret_cast<uint8_t*>(tx),inSize,false);
}
bool control(uint8_t port,uint8_t stage,const tusb_control_request_t *req) {
  if(stage!=CONTROL_STAGE_SETUP)return true;
  if(req->bmRequestType_bit.type!=TUSB_REQ_TYPE_STANDARD ||
     req->bmRequestType_bit.recipient!=TUSB_REQ_RCPT_INTERFACE)return false;
  int i=int(req->wIndex)-controlItf-1;
  if(i< -1 || i>1)return false;
  if(req->bRequest==TUSB_REQ_GET_INTERFACE){
    static uint8_t reply;
    reply=i<0?0:alt[i];
    return tud_control_xfer(port,req,&reply,1);
  }
  if(req->bRequest!=TUSB_REQ_SET_INTERFACE || req->wValue>(i<0?0:1))return false;
  if(i>=0 && req->wValue!=alt[i]){
    if(alt[i]){stop(i);usbd_edpt_close(port,ep[i]);}
    if(req->wValue){
      if(!endpoint[i] || !usbd_edpt_iso_activate(port,endpoint[i]))return false;
      if(i)capture.reset();
      if(!arm(port,i)){usbd_edpt_close(port,ep[i]);return false;}
      alt[i]=1;
      if(i)recording=true;
      else {++playSession;playing=true;}
    }
  }
  return tud_control_status(port,req);
}
bool received(uint8_t port,uint8_t addr,xfer_result_t result,uint32_t bytes){
  int i=addr==ep[1]?1:0;
  if(!alt[i] || addr!=ep[i])return true;
  if(!i && result==XFER_RESULT_SUCCESS && bytes && bytes<=maxOut && bytes%4==0){
    playback.push(rx,bytes/4); ++packets;
  }else if(result!=XFER_RESULT_SUCCESS || (!i && bytes))++dropped;
  return arm(port,i);
}
const usbd_class_driver_t driver={"FE01 duplex",init,nullptr,reset,open,control,received,nullptr,nullptr};
void begin(){
  telemetry.begin(115200);
  telemetry.setTxTimeoutMs(10);
  tinyusb_enable_interface(USB_INTERFACE_CUSTOM,iad+function,descriptor);
  USB.productName("FE-01 Interface");
  USB.manufacturerName("FE-01");
  USB.usbAttributes(0);
  USB.usbPower(500);
  USB.begin();
}
}
extern "C" usbd_class_driver_t const *usbd_app_driver_get_cb(uint8_t *count) {
  *count=1;
  return &Speaker::driver;
}
