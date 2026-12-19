#pragma once
#include "Flow.h"
#include "Stereo.h"
#include "Droplet.h"
#include "Relief.h"
#include <stdio.h>

// Landscape front panel, with USB-C on the right. The ILI9341 and touch
// controller both keep their native portrait addressing.
class Instrument {
public:
  enum View { Liquid, Equalizer, Circle, FlowArt };
  enum Source { MicIn, LineIn, USB };
  // Keep the stored IDs and per-input gains compatible with earlier builds.
  static constexpr bool lineOption=true;
  Stereo::Output output=Stereo::Output::Off;
  bool routing=false;
  static constexpr Source restoredSource(int id) {
    return id==USB ? USB : (lineOption && id==LineIn ? LineIn : MicIn);
  }
  int angle=0, view=Liquid, pattern=Flow::Twins, source=MicIn, gain[3]={2,2,2};
  bool nativeAudio=false;
  bool menu=false, saved=false, available=true;
  const char *viewName() const {
    static const char *names[]={"FLUID","EQ","PULSE","FLOW"};
    if(view==Liquid && angle)return angle==1?"3D":"TOP";
    return names[view];
  }
  const char *sourceName() const {
    static const char *names[]={"MIC","LINE","USB"};
    return names[source];
  }

private:
  Fluid fluid;
  Relief relief;
  Droplet drop;
  Flow flow;
  uint16_t *page=nullptr;
  bool down=false,moved=false,slider=false,dirty=true,wasAvailable=true;
  bool edgeStart=false, micShortcut=false;
  int surfaceView=-1;
  int x0=0,y0=0,dx=0,dy=0;
  float held=0;
  // Choose one owner at touch-down. A moving tip in the margin still
  // belongs to the fluid, even if the finger later crosses the screen.
  bool swipeStart(int x,int y) const {
    if(menu || !available || (view!=Liquid && view!=FlowArt))return false;
    if(x>=40 && x<280)return false;
    if(surfaceView==view){
      for(int i=x-6;i<=x+6;i+=2)for(int j=y-6;j<=y+6;j+=2){
        if(i<0 || i>=320 || j<0 || j>=240)continue;
        if(usesMesh()?relief.occupiedAt(i,j):fluid.occupiedAt(i,j))return false;
      }
    }
    return true;
  }
  static constexpr uint16_t paper=0xef5c,ink=0x18e3,accent=0xfb00,
                            grey=0xc618,muted=0x632c;

  void box(int x,int y,int w,int h,uint16_t color) {
    uint16_t c=__builtin_bswap16(color);
    for(int i=x;i<x+w;++i) {
      auto p=page+i*240+240-y-h;
      for(int j=0;j<h;++j) p[j]=c;
    }
  }
  void text(int x,int y,const char *str,int scale=1,uint16_t c=ink) {
    // Five columns of seven pixels per glyph. Bit zero is the top row.
    static constexpr uint8_t alphabet[][5]={
      {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
      {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
      {65,65,127,65,65},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
      {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
      {62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
      {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
      {7,8,112,8,7},{97,81,73,69,67},
      {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
      {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
      {54,73,73,73,54},{6,73,73,41,30},{8,8,8,8,8},{8,8,62,8,8},
      {0,96,96,0,0},{64,32,8,2,1}
    };
    for(;*str;str++,x+=6*scale) {
      char ch=*str;
      int k=ch>='A'&&ch<='Z'?ch-'A':ch>='0'&&ch<='9'?26+ch-'0':
            ch=='-'?36:ch=='+'?37:ch=='.'?38:ch=='/'?39:-1;
      if (k<0) continue;
      for(int i=0;i<5;++i)
        for(int j=0;j<7;++j)
          if(alphabet[k][i]&(1<<j)) box(x+i*scale,y+j*scale,scale,scale,c);
    }
  }
  void button(int x,int y,int w,const char *label,bool selected) {
    box(x,y,w,36,selected?ink:grey);
    text(x+(w-int(strlen(label))*12+2)/2,y+11,label,2,selected?paper:ink);
    if (selected) box(x,y,w,3,accent);
  }
  void settings() {
    box(0,0,320,240,paper);
    text(14,14,"FE-01",2);
    box(87,14,7,14,accent);
    const char *choices[]={"MUTE","LINE OUT","USB OUT","BOTH","DUPLEX"};
    box(101,6,119,30,routing?ink:grey);
    text(108,12,"ROUTING",1,routing?paper:muted);
    text(108,23,source==MicIn?"MIC LOCAL":choices[int(output)],1,routing?paper:ink);
    box(231,6,76,30,accent);
    text(246,14,"DONE",2);
    box(14,41,292,1,ink);
    if(routing) {
      text(14,51,"VISUALIZE",1,muted); text(89,51,sourceName());
      if(source==MicIn){
        text(14,83,"MIC STAYS LOCAL",2);
        text(14,117,"TAP ROUTING AND CHOOSE LINE OR USB");
        return;
      }
      for(int i=0;i<4;i++)button(14+149*(i%2),67+43*(i/2),143,choices[i],int(output)==i);
      button(14,153,292,choices[4],int(output)==4);
      text(14,198,"DUPLEX   USB TO LINE AND LINE TO USB");
      text(14,216,source==USB?"USB OUT RETURNS PLAYBACK TO THE HOST":"USB OUT SENDS LINE TO THE HOST");
      return;
    }
    text(14,51,"DISPLAY",1,muted);
    if(view==Liquid) {
      text(88,51,"SWIPE FROM SIDE EDGE",1,muted);
      text(248,51,angle==1?"3D":angle==2?"TOP":"CLASSIC");
    }
    if(view==FlowArt) {
      const char *names[]={"TWINS","RING","ORBIT"};
      text(88,51,"SWIPE FROM SIDE EDGE",1,muted);
      text(271,51,names[pattern]);
    }
    const char *modes[]={"FLUID","EQ","PULSE","FLOW"};
    for(int i=0;i<4;i++) button(14+74*i,65,70,modes[i],view==i);
    text(14,113,"INPUT",1,muted);
    const char *hint=source==USB ? (available?"USB ACTIVE":"SELECT FE-01 INTERFACE") :
                     source==LineIn ? (available?"LINE INPUT":"CHECK I2S") :
                     (available?"BUILT IN MIC":"CHECK MICROPHONE");
    text(306-6*int(strlen(hint)),113,hint,1,muted);
    if(lineOption) {
      const char *inputs[]={"MIC","LINE","USB"};
      for(int i=0;i<3;i++) button(14+99*i,127,94,inputs[i],source==i);
    } else {
      button(14,127,144,"MIC",source==MicIn);
      button(162,127,144,"USB AUDIO",source==USB);
    }
    text(14,177,"SENSITIVITY",1,muted);
    const char *db[]={"-12 DB","-6 DB","0 DB","+6 DB","+12 DB"};
    text(236,171,db[gain[source]],2);
    box(24,207,272,3,ink);
    for(int i=0;i<5;i++) {
      int x=24+68*i;
      box(x-1,201,3,16,ink);
      if(i==gain[source]) { box(x-10,196,21,25,accent); box(x-1,201,3,15,ink); }
    }
    text(14,226,"LOUD",1,muted);
    text(277,226,"QUIET",1,muted);
  }
public:
  void begin(uint16_t *pixels,uint32_t seed) {
    page=pixels;
    fluid.begin();
    flow.begin(seed);
    drop.begin(seed);
    relief.begin(seed,fluid.depthPage());
  }
  void gesture(float dt,bool touched,int x,int y) {
    saved=false;
    if (touched && !down) {
      x0=x; y0=y; held=0; moved=false;
      micShortcut=!menu && !available && source==USB && x>=24 && x<156 && y>=162 && y<198;
      edgeStart=swipeStart(x,y);
      slider=menu && !routing && y>=190;
    }
    if (touched) {
      held+=dt;
      dx=x-x0; dy=y-y0;
      if (held>0.23f || dx*dx+dy*dy>81) moved=true;
      if (slider) {
        int g=(x+10)/68;
        if (gain[source]!=g) { gain[source]=g; dirty=true; }
      }
    } else if (down) {
      if (micShortcut) {
        if(!moved && !available && source==USB) {
          source=MicIn; output=Stereo::Output::Off;
          saved=dirty=true;
          drop.reset(); relief.wake(); flow.wake();
        }
      } else if (!menu && !moved) { menu=true; dirty=true; }
      else if (edgeStart && available && abs(dx)>=48 && abs(dx)*4>abs(dy)*5) {
        // Touch coordinates are invalid on release. Use the last held point.
        if(view==Liquid) {
          angle=(angle+(dx<0?1:2))%3;
          relief.wake(); drop.reset();
        } else pattern=(pattern+Flow::Count+(dx<0?1:-1))%Flow::Count;
        flow.wake();
        dirty=saved=true;
      }
      else if (menu && !slider) {
        if (x0>=220 && y0<44) {
          menu=routing=false; saved=true;
          drop.reset(); relief.wake();
          flow.wake();
        } else if(!moved && y0<44 && x0>=98 && x0<220) routing=!routing;
        else if(routing){
          if(!moved && source!=MicIn && x0>=14 && x0<306 && y0>=67 && y0<189){
            int row=(y0-67)/43;
            if((y0-67)%43<36 && (row==2 || x0<157 || x0>=163))
              output=Stereo::Output(row==2?4:2*row+(x0>=163));
          }
        } else if(y0>=60 && y0<=106 && x0>=14 && x0<310)
          view=(x0-14)/74;
        else if (y0>=122 && y0<=168 && x0>=14 && x0<306) {
          if(lineOption) {
            int next=(x0-14)/99;
            if(next!=source)output=Stereo::Output::Off;
            source=next;
          }
          else if(x0<158 || x0>=162) source=x0<158?MicIn:USB;
        }
        dirty=true;
      }
      moved=edgeStart=false;
    }
    down=touched;
  }
  bool frame(float dt,Sound s,int x,int y) {
    bool repaint=dirty || wasAvailable!=available;
    dirty=false; wasAvailable=available;
    if (menu) {
      if (repaint) settings();
      return repaint;
    }
    if (!available) {
      if (repaint) {
        box(0,0,320,240,paper);
        text(24,74,source==USB?"WAITING FOR USB":source==MicIn?"CHECK MICROPHONE":"CHECK LINE INPUT",2);
        box(24,104,270,3,accent);
        if(source==USB) {
          text(24,117,"SELECT FE-01 INTERFACE AS OUTPUT");
          text(24,133,"PLAY MUSIC ON THE CONNECTED DEVICE");
          button(24,162,132,"USE MIC",true);
          button(164,162,132,"SETTINGS",false);
        } else {
          text(24,125,source==MicIn?"RESTART DEVICE":"CHECK INTERFACE CLOCKS");
          text(24,175,"TAP FOR SETTINGS",1,muted);
        }
      }
      return repaint;
    }
    if (source==USB || source==LineIn) {
      float k=0.25f*(1<<gain[source]);
      s.bass=fminf(1,k*s.bass); s.mids=fminf(1,k*s.mids);
      s.treble=fminf(1,k*s.treble); s.hit=fminf(1,k*s.hit);
      if(nativeAudio) for(float &band:s.bands)band=fminf(1,k*band);
    }
    if (source!=USB || nativeAudio) s.rms*=0.25f*(1<<gain[source]);
    const bool drag=moved && !edgeStart;
    surfaceView=view;
    bool changed;
    if(view==Liquid && angle)
      return relief.draw(page,dt,s,angle==2,drag,x,y) || repaint;
    if(view==Equalizer) changed=flow.spectrum(fluid,dt,s,source==USB && !nativeAudio);
    else if(view==FlowArt) changed=flow.draw(fluid,dt,s,pattern,drag,x,y);
    else changed=fluid.simulate(drop,dt,s,view==Circle,drag,x,y);
    if(changed) fluid.relax();
    return changed || repaint;
  }
  Relief::Bounds lastField={0,240,0,320};
  Relief::Bounds preparePage(){
    if(usesMesh()) {
      lastField={0,240,0,320};
      return relief.activeBox;
    }
    if(menu || !available){
      lastField={0,240,0,320};
      return lastField;
    }
    Relief::Bounds b;
    fluid.coverage(b.x0,b.x1,b.y0,b.y1);
    auto old=lastField; lastField=b;
    if(old.x0<b.x0)b.x0=old.x0;
    if(old.y0<b.y0)b.y0=old.y0;
    if(old.x1>b.x1)b.x1=old.x1;
    if(old.y1>b.y1)b.y1=old.y1;
    fluid.render(b.y0,b.y1-b.y0,page+240*b.y0);
    return b;
  }
  bool usesMesh() const {return !menu && available && view==Liquid && angle;}
  uint16_t *exchangePage(uint16_t *next) {
    uint16_t *complete=page;
    page=next;
    return complete;
  }
  void render(int y,int lines,uint16_t *out) const {
    if(menu || !available || (view==Liquid && angle))
      memcpy(out,page+y*240,lines*240*sizeof(uint16_t));
    else fluid.render(y,lines,out);
  }
};
