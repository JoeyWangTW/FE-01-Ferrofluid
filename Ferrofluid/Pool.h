#pragma once
#include "Fluid.h"
#include "Motion.h"

// A shallow reservoir with one pair of free tips per spectral band.
// A rising pole pulls material out of the middle. Neighboring poles
// exchange displacement, and a stretched tip can outrun its neck.
class Pool {
  struct Lobe {
    Spring length, bend, fullness, bias, tip, roll, drift;
    float mass=0, flux=0, previous=0, impulse=0, width=1, lean=0, split=0, timer=0;
  } l[10];
  struct Bead {
    int pole=0, sign=1;
    float height=0, speed=0, x=0, vx=0, r=0, age=0;
    bool joined=true;
  } drops[2];
  // A transverse surface wave travels independently of the slower
  // band-to-band transport. The end caps reflect incoming waves.
  static constexpr int count=33;
  float displacement[count]={}, velocity[count]={};
  void kick(float x,float impulse) {
    int j=int(cap((x-31.5f)/8+.5f,1,count-2));
    velocity[j]+=impulse;
    velocity[j-1]+=.55f*impulse;
    velocity[j+1]+=.55f*impulse;
  }
  void waves(float dt) {
    int steps=1+int(dt*160);
    float h=dt/steps;
    while(steps--) {
      for(int j=0;j<count;j++) {
        float u=displacement[j];
        float curvature=displacement[j?j-1:1]+displacement[j+1<count?j+1:j-1]-2*u;
        velocity[j]+=h*(1750*curvature-110*u-8*velocity[j]);
      }
      for(int j=0;j<count;j++) displacement[j]=cap(displacement[j]+h*velocity[j],-9,9);
    }
  }
  float surface(float x) const {
    float u=cap((x-31.5f)/8,0,count-1);
    int j=int(u);
    return displacement[j]+(u-j)*(displacement[j+1<count?j+1:j]-displacement[j]);
  }
  Dice rng;
  float cooldown=0, idle=2;
  int previousCount=0;
  bool sleeping=false;
  static float cap(float x,float low=0,float high=1) {
    return fminf(high,fmaxf(low,x));
  }
  static float X(int i,int n) { return 159.5f+(i-(n-1)*.5f)*(n==3?92:28); }
  void strand(Fluid &f,int i,int n,int sign,float h,float skew,float fullness,float taper) {
    float x=X(i,n)+l[i].drift.pos, bend=l[i].bend.pos;
    float base=surface(x), lag=l[i].tip.pos-bend;
    if(h<2) return;
    // Reduce cross section under stretch. Smoothly blend the neck and
    // the terminal bulb so a falling tip returns to the same pool.
    float girth=(n==3?1.52f:1)*fullness*sqrtf(67/(h+24));
    float root=cap(43*girth,25,58), neck=cap(18*girth,11,35);
    float bulb=cap(neck*(.35f+taper*.86f),5,26);
    float strength=cap((h-2)/20);
    for(float d=0;;) {
      float u=d/h, v=1-u;
      float wave=u*(bend+sign*skew*(1.5f-u))+v*u*2*skew+u*u*lag;
      // Under lateral acceleration, the heavier end trails its base.
      wave=cap(wave,20-x,299-x);
      float w=neck+(root-neck)*v*v+(bulb-neck)*u*u*u*u;
      float xx=x+wave, yy=119.5f+sign*d+base*(1-u*.68f);
      f.dab(xx,yy,w,int(1470*strength));
      if(d>=h) {
        f.dab(xx,yy,bulb,int((720+2450*taper)*strength));
        break;
      }
      d=fminf(h,d+.32f*w);
    }
  }
public:
  void begin(uint32_t seed) { rng.state=seed?seed:1; }
  void wake() {
    for(auto &p:l) p={};
    for(auto &d:drops) d={};
    memset(displacement,0,sizeof(displacement));
    memset(velocity,0,sizeof(velocity));
    cooldown=0; idle=2; sleeping=false;
  }
  bool step(Fluid &f,float dt,const Sound &s,bool usb) {
    dt=cap(dt,.001f,.06f);
    float input[]={s.bass,s.mids,s.treble}, energy[10]={};
    int n=usb?3:10, candidate=-1;
    if(previousCount!=n) { wake(); previousCount=n; }
    float best=.24f,total=0;
    for(int i=0;i<n;i++) {
      float a=cap(((usb?input[i]:s.bands[i])-.065f)/.935f);
      energy[i]=a*(.23f+.77f*a);
      total+=energy[i];
    }
    idle=total>.001f?0:idle+dt;
    if(sleeping && idle>1) return false;
    sleeping=idle>1;
    if(sleeping) {
      wake();
      sleeping=true;
      f.clear();
      for(int j=-16;j<=16;j++) f.dab(159.5f+8*j,119.5f,31,1340);
      return true;
    }
    cooldown-=dt;
    for(int i=0;i<n;i++) {
      auto &p=l[i];
      float a=energy[i], rise=fmaxf(0,a-p.previous);
      float left=i?energy[i-1]:0,right=i+1<n?energy[i+1]:0;
      float balance=right-left;
      p.previous=a;
      p.timer-=dt;
      if(p.timer<=0 || rise>.32f) {
        p.timer=rng.range(.23f,1.1f);
        p.width=rng.range(.60f,1.55f);
        p.lean=rng.range(-1,1);
        p.split=rng.range(-1,1);
      }
      float excitement=cap(2*rise+.32f*s.hit*a);
      if(rise>.1f) kick(X(i,n),-100*p.split*rise);
      p.impulse=fmaxf(excitement,p.impulse*(1-8*dt));
      float score=(rise+.08f*s.hit)*(.7f+.3f*a)*rng.range(.72f,1.25f);
      if(a>.42f && score>best) { best=score;candidate=i; }
      float neighbors=(left+right)*.5f;
      // Nearby peaks attract each other. Both sides of an edge use the
      // same pressure difference, so a distinct local maximum wins.
      float attraction=0,competition=0;
      for(int j=-1;j<=1;j+=2) if(i+j>=0 && i+j<n) {
        float b=energy[i+j], contact=fminf(a,b);
        float drive=cap(2.4f*(b-a)+.92f*(l[i+j].mass-p.mass),-1,1);
        float coherence=1-fabsf(a-b);
        attraction+=j*contact*(coherence+drive);
        competition+=contact*drive;
      }
      p.drift.follow(cap(10*attraction,-9,9),dt,170,19);
      p.roll.follow(p.lean,dt,110,15);
      float target=cap(.91f*a+.09f*neighbors+.13f*p.impulse);
      // Redistribute height where two bands compete for the same liquid.
      target*=cap(1+neighbors*(.37f*p.split-.15f)-.28f*competition,.42f,1.21f);

      float freq=float(i)/(n-1);
      // The larger low-frequency lobes accelerate and settle more slowly.
      p.length.follow(target,dt,target>p.length.pos?650+510*freq:290+180*freq,24+6*freq);
      p.bias.follow(p.split*(.27f*a+.62f*p.impulse+.38f*neighbors),dt,132,13);
      p.bend.follow((n==3?1.6f:1)*(balance*12+p.lean*(1.5f*a+8*p.impulse+8*neighbors)),dt,145,14);
      p.tip.follow(p.bend.pos,dt,340,23);
      p.fullness.follow((p.width-1)*a+.28f*neighbors-.13f*p.impulse,dt,116,13);
    }
    // Integrate the lateral flow between bands. Each edge stores the
    // velocity of material leaving its left cell. Equal/opposite flux
    // conserves the reservoir, and drag damps the wave after a strike.
    int steps=1+int(120*dt);
    float step=dt/steps;
    for(int k=0;k<steps;k++) {
      for(int i=0;i<n-1;i++) {
        auto &a=l[i], &b=l[i+1];
        float suction=(b.length.pos-a.length.pos)*.44f+
                      (b.impulse-a.impulse)*.42f;
        a.flux+=step*(158*(a.mass-b.mass+suction)-11*a.flux);
      }
      for(int i=0;i<n;i++) l[i].mass+=step*((i?l[i-1].flux:0)-l[i].flux);
    }
    // One impulse releases at most one bulb. Keep its momentum while
    // the parent recoils. Gravity here points back toward the center.
    if(candidate>=0 && cooldown<=0) for(auto &d:drops) if(!d.r) {
      auto &p=l[candidate];
      d.pole=candidate; d.sign=p.split<0?-1:1;
      d.height=cap(90*p.length.pos,15,77);
      d.joined=true;
      d.speed=cap(235+8*p.length.speed+36*best,270,354);
      d.x=cap(X(candidate,n)+p.drift.pos+p.tip.pos,22,297);
      d.vx=24*p.lean+.18f*p.bend.speed;
      d.r=cap(13.5f+3*p.fullness.pos+3*best,12,18); d.age=0;
      cooldown=rng.range(.58f,1.18f);
      break;
    }
    for(auto &d:drops) if(d.r) {
      d.age+=dt;
      float home=X(d.pole,n)+l[d.pole].drift.pos;
      for(int k=0;k<steps;k++) {
        // Smooth magnetic return at the travel limit avoids bouncing
        // off an invisible wall at the top or bottom of the display.
        d.speed-=step*(890+5*d.height+1.9f*d.speed+190*fmaxf(0,d.height-81));
        d.height+=step*d.speed;
        d.vx+=step*(58*(home-d.x)-5*d.vx);
        d.x+=step*d.vx;
      }
      float contact=16+d.r*.29f+surface(d.x)*d.sign;
      if(d.speed<0 && (d.height<contact || d.age>.85f)) {
        kick(d.x,d.sign*d.speed*.61f);
        l[d.pole].bias.speed-=d.sign*2.8f;
        d.r=0;
      }
    }
    // A finite supply prevents a broadband hit from inflating every
    // lobe at once. Low demand leaves isolated notes at full height.
    float demand=0;
    for(int i=0;i<n;i++) demand+=cap(l[i].length.pos);
    float drawdown=cap((demand-1)/(n-1));
    float supply=1-(usb?.26f:.45f)*drawdown;
    waves(dt);
    f.clear();
    for(int j=-16;j<=16;j++) {
      float u=cap((j*8.f)/(n==3?92:28)+(n-1)*.5f,0,n-1);
      int i=int(u); float t=u-i;
      const auto &a=l[i], &b=l[i+1<n?i+1:i];
      float drain=(1-t)*a.length.pos+t*b.length.pos;
      float lift=(1-t)*a.bias.pos+t*b.bias.pos;
      float swell=cap((1-t)*a.mass+t*b.mass,-.6f,.6f);
      f.dab(159.5f+8*j,119.5f+displacement[j+16]+4*lift,31-9*drain+10*swell-3*drawdown,1340);
    }
    for(int i=0;i<n;i++) {
      auto &p=l[i];
      for(int sign=-1;sign<=1;sign+=2) {
        float stretch=cap(p.length.pos);
        float h=cap((90-12*drawdown)*stretch+sign*(18*p.bias.pos+surface(X(i,n))),0,94);
        // Unequal pressure on opposite sides of a changing band shifts
        // fluid across the centerline. Root width lags the rising crest.
        float width=supply*cap(1+p.fullness.pos-sign*.26f*p.bias.pos+.52f*p.mass,.48f,1.8f);
        float roundness=cap(.31f+.51f*p.roll.pos-.036f*p.length.speed+.45f*sign*p.bias.pos);
        for(auto &d:drops) if(d.r && d.pole==i && d.sign==sign) {
          float pull=cap(d.age*16)*cap((d.height-19)/30);
          h*=1-.54f*pull;
          width*=1-.25f*pull;
          roundness*=1-pull;
        }
        float skew=p.bias.pos*7+cap(1.4f*p.flux,-5,5);
        strand(f,i,n,sign,h,skew,width,roundness);
        for(auto &d:drops) if(d.r && d.joined && d.pole==i && d.sign==sign) {
          // A ligament narrows as the bead stretches away from the
          // moving tip. Once it breaks it cannot reappear in flight.
          float x0=cap(X(i,n)+p.drift.pos+p.tip.pos+.5f*sign*skew,20,299);
          float y0=sign*h+.32f*surface(X(i,n));
          float dx=d.x-x0, dy=sign*d.height-y0;
          float gap=sqrtf(dx*dx+dy*dy);
          if(gap>2.2f*d.r || d.speed<0) d.joined=false;
          else if(gap>d.r*.55f && dy*sign>0) {
            float neck=cap(1-gap/(2.2f*d.r));
            for(float z=0;z<gap;z+=3) {
              float t=z/gap;
              f.dab(x0+t*dx,119.5f+y0+t*dy,5+9*neck+14*(t-.5f)*(t-.5f),int(1950*neck));
            }
          }
        }
      }
    }
    for(auto &d:drops) if(d.r) {
      float y=119.5f+d.sign*d.height;
      f.dab(d.x,y,d.r,4850);
      f.dab(d.x,y-d.sign*cap(d.speed*.042f,-7,9),d.r*.79f,2030);
    }
    return true;
  }
};
