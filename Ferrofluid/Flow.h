#pragma once
#include "Fluid.h"
#include "Motion.h"
#include "Pool.h"

// Build all the views from the same reflective surface. A tapered chain
// of overlapping kernels pulls a peak from a much wider meniscus.
class Flow {
  static constexpr float tau=6.2831853f;
  Pool pool;
  Spring bass, edge, beat, offsetX, offsetY, stretch, transfer, turn;
  float pull=0, share=0, spin=0, lastHit=0, wait=0;
  Dice dice;
  float phase=0, sway=0, drift=0, quiet=2;
  bool asleep=false;
  static void peak(Fluid &f,float x,float y,float dx,float dy,float len,float width,int weight=1550) {
    if (len<2) return;
    float d=0;
    while(true) {
      float t=d/len;
      float r=5+(width-5)*(1-t)*(1-t*.42f);
      f.dab(x+dx*d,y+dy*d,r,weight);
      if(d>=len) break;
      d=fminf(len,d+0.30f*r);
    }
  }
  // The gap at which a liquid bridge breaks is wider than the gap
  // at which contact resumes. Release the stored tension into both ends.
  Spring gap, neck, recoil;
  bool linked=true;
  void twins(Fluid &f,float x,float y,float dt,float b,float k,float a) {
    float angle=.4f*sinf(phase)+.4f*turn.pos;
    float u=cosf(angle),v=sinf(angle);
    float target=44+11*sinf(phase*1.6f)+9*b+14*k+14*stretch.pos;
    float d=fminf(72,fmaxf(24,gap.follow(target,dt,182,15)));
    bool contact=linked?d<61:d<47;
    if(contact!=linked) {
      linked=contact;
      recoil.speed+=contact?-136:165;
      gap.speed+=contact?-32:36;
    }
    float squeeze=recoil.follow(0,dt,350,13);
    float bridge=neck.follow(contact?fminf(1,(64-d)*.048f):0,dt,1050,47);
    float shift=.19f*transfer.pos+.055f*sinf(.71f*phase);
    for(int sign=-1;sign<=1;sign+=2) {
      float X=x+(sign-shift)*d*u,Y=y+(sign-shift)*d*v;
      float rad=(69+3*b-4*bridge)*sqrtf(1+sign*1.5f*shift);
      f.dab(X,Y,rad,6100);
      f.dab(X-sign*(18+squeeze)*u,Y-sign*(18+squeeze)*v,rad*.62f,2350);
      for(int i=-2;i<=2;i++) {
        float theta=angle+(.54f+.08f*stretch.pos)*i+.13f*sign*turn.pos;
        float dx=sign*cosf(theta),dy=sign*sinf(theta);
        float len=10+(12*k+8*a+7*b)*(1-.18f*abs(i))+squeeze+5*sinf(phase*2+i);
        peak(f,X+.43f*rad*dx,Y+.43f*rad*dy,dx,dy,len,24);
      }
    }
    if(bridge>.04f) for(int i=-6;i<=6;i++) {
      float t=i/6.f;
      float arm=(.68f*t-shift)*d, sag=(1-t*t)*turn.pos*5;
      float size=6+23*bridge+14*t*t;
      f.dab(x+arm*u-sag*v,y+arm*v+sag*u,size,int(2600*bridge));
    }
  }

  // A periodic spring chain carries a pulse around the ring in both
  // directions. Acceleration is evaluated before updating any positions.
  static constexpr int nodes=48;
  float wave[nodes]={}, speed[nodes]={}, phaseX[nodes], phaseY[nodes];
  void ring(Fluid &f,float x,float y,float dt,float b,float k,float a,float hit) {
    if(hit>.08f) {
      int lead=dice.next()%nodes;
      for(int j=-2;j<=2;j++) {
        int i=(lead+j+nodes)%nodes;
        float push=hit*235*(1-.32f*abs(j));
        speed[i]+=push;
        speed[(i+nodes/2)%nodes]-=push*.63f;
      }
    }
    int steps=1+int(dt*150);
    float h=dt/steps;
    for(int it=0;it<steps;it++) {
      for(int i=0;i<nodes;i++) {
        float curvature=wave[(i+1)%nodes]+wave[(i+nodes-1)%nodes]-2*wave[i];
        speed[i]+=h*(2300*curvature-153*wave[i]-5.8f*speed[i]);
      }
      for(int i=0;i<nodes;i++) wave[i]=fmaxf(-12,fminf(12,wave[i]+h*speed[i]));
    }
    float U=cosf(phase*.37f),V=sinf(phase*.37f);
    for(int i=0;i<nodes;i++) {
      float t=tau*i/nodes;
      float u=phaseX[i]*U-phaseY[i]*V,v=phaseX[i]*V+phaseY[i]*U;
      float fold=sinf(3*t-phase)+.5f*sinf(5*t+phase*.7f);
      float r=54+5*b+(4+3*a)*fold+7*stretch.pos+wave[i];
      float pinch=transfer.pos*cosf(t-1.7f*phase-turn.pos);
      float X=x+r*u,Y=y+r*v;
      float size=fmaxf(12,33+4*b+4*fold+16*pinch-.64f*wave[i]);
      f.dab(X,Y,size,1780);
      if(i%3==0) {
        float length=9+(11+11*k+5*a)*(.5f+.5f*sinf(4*t-2*phase))+7*pinch+.72f*wave[i];
        peak(f,X+6*u,Y+6*v,u,v,length,19);
      }
    }
  }

  // Viscous wakes: each moving head drags a chain of parcels. Each
  // segment follows the previous one and is pulled inward as it cools.
  struct Parcel { float x=0,y=0; } tail[3][16];
  bool fresh=true;
  void orbit(Fluid &f,float x,float y,float dt,float b,float k,float a) {
    float follow=1-expf(-dt*(30+5*a-8*turn.pos));
    for(int i=0;i<3;i++) {
      float t=phase+tau*i/3+.43f*turn.pos*cosf(phase+i*2.1f);
      float size=transfer.pos*sinf(t+.7f*phase);
      float r=51+8*sinf(1.4f*phase+i*tau/3)+8*b+9*k+9*stretch.pos;
      auto *q=tail[i];
      q[0]={r*cosf(t),r*sinf(t)};
      for(int j=15;j>0;j--) {
        float z=j/15.f;
        float inward=1-(.12f-.05f*stretch.pos)*z;
        if(fresh) {
          float d=r*(1-.71f*z*z);
          q[j]={d*cosf(t-z),d*sinf(t-z)};
        } else {
          q[j].x+=follow*(q[j-1].x*inward-q[j].x);
          q[j].y+=follow*(q[j-1].y*inward-q[j].y);
        }
      }
      for(int j=0;j<16;j++) {
        float z=j/15.f;
        float width=(52-32*z+4*b)*(1+.25f*size);
        int steps=1;
        if(j) {
          float dx=q[j].x-q[j-1].x,dy=q[j].y-q[j-1].y;
          steps=1+int(2.5f*sqrtf(dx*dx+dy*dy)/width);
        }
        for(int m=0;m<steps;m++) {
          float w=float(m)/steps;
          auto &prev=q[j?j-1:j];
          f.dab(x+q[j].x+w*(prev.x-q[j].x),y+q[j].y+w*(prev.y-q[j].y),
                width,j==0?3900:1240);
        }
      }
    }
    fresh=false;
  }

public:
  enum { Twins, Ring, Orbit, Count };
  void begin(uint32_t seed) {
    dice.state=seed?seed:1; pool.begin(seed);
    for(int i=0;i<nodes;i++) {
      phaseX[i]=cosf(tau*i/nodes); phaseY[i]=sinf(tau*i/nodes);
    }
    wake();
  }
  void wake() {
    pool.wake();
    memset(wave,0,sizeof(wave)); memset(speed,0,sizeof(speed));
    fresh=linked=true;
    gap={44,0}; neck={1,0}; recoil={};
    bass=edge=beat=offsetX=offsetY={};
    stretch=transfer=turn={};
    lastHit=wait=sway=0;
    quiet=2; asleep=false;
  }
  bool spectrum(Fluid &f,float dt,const Sound &s,bool usb) {
    return pool.step(f,dt,s,usb);
  }
  bool draw(Fluid &f,float dt,const Sound &s,int pattern,bool drag,int x,int y) {
    dt=fminf(.06f,fmaxf(.001f,dt));
    bool active=drag || s.bass>.28f || s.mids>.155f || s.treble>.19f || s.hit>.18f;
    quiet=active?0:quiet+dt;
    if(quiet>1.25f && asleep) return false;
    asleep=quiet>1.25f;
    float gain=fminf(1,fmaxf(0,1.3f-quiet*2));
    float b=bass.follow(gain*s.bass,dt,220,19);
    float a=edge.follow(gain*(.55f*s.mids+.45f*s.treble),dt,320,22);
    float k=beat.follow(gain*s.hit,dt,680,30);
    // Vary magnet spacing, balance and twist on musical accents.
    // Springs keep the field continuous when a new target is chosen.
    wait-=dt*gain;
    if(gain>0 && (wait<=0 || (s.hit-lastHit>.25f && wait<.7f))) {
      wait=dice.range(.65f,1.8f);
      pull=dice.range(-1,1); share=dice.range(-1,1); spin=dice.range(-1,1);
    }
    float hit=fmaxf(0,s.hit-lastHit);
    lastHit=s.hit;
    stretch.follow(gain*pull,dt,54,9);
    transfer.follow(gain*share,dt,42,8);
    turn.follow(gain*spin,dt,26,7);
    sway-=dt*gain;
    if(sway<=0) { drift=dice.range(.3f,.95f); sway=dice.range(1.1f,3.1f); }
    phase+=dt*(gain*drift+.6f*b+.85f*a+.9f*k);
    if(phase>tau*100) phase-=tau*100;
    float dx=offsetX.follow(drag?(x-160)*.25f:0,dt,140,18);
    float dy=offsetY.follow(drag?(y-120)*.25f:0,dt,140,18);
    float X=159.5f+dx,Y=119.5f+dy;
    f.clear();
    if(pattern==Ring) ring(f,X,Y,dt,b,k,a,hit);
    else if(pattern==Orbit) orbit(f,X,Y,dt,b,k,a);
    else twins(f,X,Y,dt,b,k,a);
    return true;
  }
};
