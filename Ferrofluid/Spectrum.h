#pragma once
#include <math.h>
#include <stdint.h>

// Parallel constant-Q bandpass filters. One common reference preserves
// relative levels between bands. Results are visual levels, not dB SPL.
class Spectrum {
  struct Bandpass {
    float a=0,b=0,c=0,z1=0,z2=0,level=0;
    void init(float hz) {
      float w=6.28318531f*hz/16000.f, alpha=sinf(w)/(2*1.85f);
      a=alpha/(1+alpha);
      b=2*cosf(w)/(1+alpha);
      c=(1-alpha)/(1+alpha);
    }
  } filters[10];
  float reference=96;
public:
  static constexpr float frequencies[10]={50,90,160,280,500,900,1600,2800,4500,6500};
  Spectrum() {
    for(int i=0;i<10;i++) filters[i].init(frequencies[i]);
  }
  void process(const int16_t *samples, float gain,float *out) {
    reference=fmaxf(96,0.995f*reference);
    for(int i=0;i<10;i++) {
      auto &f=filters[i];
      float sum=0;
      for(int n=0;n<128;n++) {
        float x=samples[2*n];
        float y=f.a*x+f.z1;
        f.z1=f.b*y+f.z2;
        f.z2=-f.a*x-f.c*y;
        sum+=y*y;
      }
      float m=fmaxf(0,sqrtf(sum/128)*gain-(i<2?14:3));
      f.level+=(m>f.level?0.52f:0.085f)*(m-f.level);
      reference=fmaxf(reference,f.level);
    }
    for(int i=0;i<10;i++)
      out[i]=fmaxf(0,1+0.5f*log10f(fmaxf(0.01f,filters[i].level/reference)));
  }
};
