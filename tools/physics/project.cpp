// Exercise the actual embedded rasterizer on the calibrated input pulse.
#include "Relief.h"
#include <cstdio>
static Relief r;
static uint16_t pixels[320*240];
int main(){
  r.begin(42);
  for(int run=0;run<3;run++)for(int i=0;i<=60;i++)for(int top=0;top<=1;top++){
    r.projection(pixels,top,i*.5f,run,0,160,top?122:149);
    fwrite(pixels,sizeof(pixels),1,stdout);
  }
}
