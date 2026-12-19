#include "Instrument.h"
#include "Spectrum.h"
#include <cstdio>
static Instrument scene;
static uint16_t page[320*240];
static uint16_t frame[Fluid::width * Fluid::height];

// An original eight-second test loop. Feed the same samples to the
// firmware's analyzer and the preview soundtrack, scaled for listening.
static float groove(float t) {
  if (t<0 || t>=8) return 0;
  const float tau = 6.2831853f;
  static const float roots[] = {55, 65.406f, 49, 41.203f};
  static const float notes[] = {4, 6, 9, 12, 6, 8, 9, 6};
  float root = roots[int(t/2)];
  float kick = fmodf(t,0.5f), hat = fmodf(t,0.25f), clap = fmodf(t+0.5f,1);
  float p = fmodf(t,0.25f);
  static uint32_t random = 7;
  random = random*1664525u+1013904223u;
  float noise = float(random>>8)/8388608.f-1;
  float beat = 390*sinf(tau*(52*kick+1.85f*(1-expf(-48*kick))))*expf(-16*kick);
  float brass = 88*noise*expf(-48*hat) + 145*noise*expf(-23*clap);
  float note = tau*p*root*notes[int(t*4)%8];
  float keys = (sinf(note)+0.35f*sinf(2*note))*80*expf(-12*p)*(1-expf(-270*p));
  float bass = sinf(tau*root*kick)*115*sinf(tau*kick);
  return (beat+brass+keys+bass)*fminf(1, (8-t)*4);
}

int main(int argc, char **argv) {
  bool compare=argc==3 && strcmp(argv[2],"--compare")==0;
  bool flow=argc==3 && strcmp(argv[2],"--flow")==0;
  compare|=flow;
  if (argc!=2 && !compare) return 1;
  static Instrument views[4];
  static uint16_t grid[480][640];
  if(compare) for(int i=0;i<4;i++) {
    views[i].begin(page,42);
    views[i].view=flow?Instrument::FlowArt:i;
    if(flow)views[i].pattern=Flow::Tide+i;
  }
  FILE *audio = fopen(argv[1],"wb");
  if (!audio) return 1;
  scene.begin(page,42);
  scene.angle=1;
  views[0].angle=1;
  Spectrum meter;
  Analyzer analyzer;
  Sound sound;
  for (int n=0; n<(compare?2375:4750); ++n) {
    int16_t block[Analyzer::frames*2]={};
    for (int i=0; i<Analyzer::frames; ++i) {
      float t = float(n*Analyzer::frames+i)/Analyzer::rate;
      block[2*i] = int16_t(t>=1 && t<(compare?17:35) ? groove(fmodf(t-1,8)) : 0);
      int16_t pcm = block[2*i]*42;
      if (fwrite(&pcm,2,1,audio)!=1) return 1;
    }
    sound=analyzer.process(block);
    meter.process(block,1,sound.bands);
    if (n%5==4) {
      int f=n/5;
      if(compare) {
        for(int i=0;i<4;i++) {
          if(i==0 && f==225) views[i].angle=2;
          if(!flow && i==3 && (f==160 || f==295)) {
            views[i].pattern++;
          }
          views[i].frame(.04f,sound,0,0);
          views[i].render(0,Fluid::height,frame);
          for(int x=0;x<320;x++) for(int y=0;y<240;y++)
            grid[y+240*(i/2)][x+320*(i%2)]=frame[x*240+239-y];
        }
        if(fwrite(grid,sizeof(grid),1,stdout)!=1) return 1;
        continue;
      }
      // Use the same control path as the board, including opening settings.
      int x=150,y=100;
      bool touch=false;
      for(int mode=1;mode<=4;mode++) {
        int start=mode==1?204:mode==2?374:mode==3?500:786;
        if(f==start) touch=true;
        if(f==start+23) { touch=true; x=45+74*(mode%4);y=80; }
        if(f==start+36) { touch=true; x=260;y=18; }
      }
      if(f>=105 && f<111) {touch=true; x=300-32*(f-105);y=116;}
      for(int start=610;start<=690;start+=80) {
        if(f>=start && f<start+6) { touch=true; x=300-32*(f-start); y=116; }
      }
      scene.gesture(.04f,touch,x,y);
      scene.frame(.04f,sound,x,y);
      scene.render(0, Fluid::height, frame);
      if (fwrite(frame,sizeof(frame),1,stdout)!=1) return 1;
    }
  }
  fclose(audio);
}
