#pragma once
#include "Analyzer.h"
#include "Spectrum.h"

// Full-speed USB stereo PCM, 48 kHz -> the same 16 kHz analysis as the mic.
// Two cascaded moving sums before decimation attenuate ultrasonic content.
// Only the meter uses mono. The independent stereo router precedes this step.
class UsbMeter {
  Analyzer analyzer;
  Spectrum spectrum;
  int16_t samples[Analyzer::frames*2]={};
  int n=0, phase=0, prev1=0,prev2=0,sum1=0,sum2=0;
public:
  Sound levels;
  bool push(const int16_t *stereo,int frames) {
    bool updated=false;
    for(int i=0;i<frames;++i) {
      int mono=(int(stereo[2*i])+stereo[2*i+1])/2;
      int sum=mono+prev1+prev2;
      prev2=prev1; prev1=mono;
      if(++phase==3){
        phase=0;
        samples[2*n++]=int16_t((sum+sum1+sum2)/9);
        if(n==Analyzer::frames){
          n=0;
          levels=analyzer.process(samples);
          spectrum.process(samples,1,levels.bands);
          updated=true;
        }
      }
      sum2=sum1; sum1=sum;
    }
    return updated;
  }
};
