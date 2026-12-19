#pragma once
#include "Motion.h"
#include <string.h>

// Reduced free-surface model. Each sine/cosine pair tracks displacement
// and velocity of a circular surface mode. Time and length use display units.
class Droplet {
  static constexpr int sectors=128, modes=22;
  float cs[sectors], sn[sectors];
  float a[modes+1]={}, b[modes+1]={}, va[modes+1]={}, vb[modes+1]={};
  float radius[sectors+1], slow[sectors+1];
  static constexpr float centerX=159.5f, centerY=119.5f;
  float cx=centerX, cy=centerY, vx=0, vy=0, field=0, previous=0, pulse=0, spikes=0;
  // Pulse keeps a round body. Reconfigure the radial field between
  // strikes only, never while an extended crest is still visible.
  Spring crown, breath, ripple;
  int teeth=16;
  float impulseAge=1, impulsePower=0, axis=0, swirl=0, current=0;
  float lastAir=0, lastBody=0;
  int pole=0;
  float skew=0;
  float rotation=0, twist=0, accent=0;
  bool armed=true, first=true;
  float quiet=2, shear=0;
  bool sleeping=false;
  Dice random;
  uint16_t angles[257];

  static float bound(float x,float lo,float hi) { return fminf(hi,fmaxf(lo,x)); }
  // Express angle in sectors with eight fractional bits.
  int angle(int x,int y) const {
    int ax=abs(x),ay=abs(y);
    if (!(ax|ay)) return 0;
    int t=ax>=ay ? angles[(ay<<8)/ax] : 8192-angles[(ax<<8)/ay];
    if (x<0) t=16384-t;
    return (y<0 ? 32768-t : t)&32767;
  }
  void solve(float dt,float target,float tx,float ty,float strike,float treble,float flick) {
    // Local impulses excite a packet of adjacent harmonics with a
    // common phase. Low orders carry the bulk, treble displaces the rim.
    if(strike>.09f || flick>.10f) {
      pole=(pole+31+int(random.next()%69))&127;
      swirl=random.range(-1,1);
      for(int n=2;n<=modes;n++) {
        int j=(n*pole)&127;
        float z=(n-10-4*treble)*.24f;
        float v=(n<=4?94*strike:(30*strike+48*flick)/(1+z*z));
        va[n]+=v*cs[j]; vb[n]+=v*sn[j];
      }
    }
    current+=(swirl*target-current)*fminf(dt*5,1);
    axis+=dt*(current*.73f+shear*.36f);
    if(fabsf(axis)>6.2831853f) axis-=copysignf(6.2831853f,axis);
    if (strike>0.1f) {
      shear=random.range(-1.5f,1.5f)*strike;
      // Broadband impulse excites the free surface. Its subsequent motion
      // comes from the dispersion relation, damping and nonlinear feedback.
      for (int n=2;n<=modes;n++) {
        float j=strike*(n<=4 ? 45 : 15);
        va[n]+=j*random.range(-1,1);
        vb[n]+=j*random.range(-1,1);
      }
    }
    int steps=1+int(dt*235);
    float h=dt/steps;
    for (int it=0;it<steps;it++) {
      field+=h*(target>field ? 43:14)*(target-field);
      shear*=1-4*h;
      vx+=h*(126*(tx-cx)-13*vx);
      vy+=h*(126*(ty-cy)-12*vy);
      cx+=vx*h; cy+=vy*h;
      float energy=0;
      for(int n=5;n<=modes;n++) energy+=a[n]*a[n]+b[n]*b[n];
      float scale=9.0f+5.2f*treble;
      // Gravity k and capillarity k^3 restore the surface, magnetic
      // pressure opposes them at k^2. Saturation limits the peak height.
      float magnetic=2.92f*field/(1+energy/430);
      for(int n=2;n<=modes;n++) {
        float k=n/scale;
        float w2=1480*(k+k*k*k-magnetic*k*k);
        float drag=9.5f+5*k*k;
        float ax=-w2*a[n]-drag*va[n], ay=-w2*b[n]-drag*vb[n];
        if (n==2) {
          ax+=0.95f*(126*(ty-cy)-12*vy)-field*750;
          ay+=0.63f*(126*(tx-cx)-13*vx)+shear*950;
        }
        va[n]+=h*ax; vb[n]+=h*ay;
        a[n]=bound(a[n]+h*va[n],-13,13);
        b[n]=bound(b[n]+h*vb[n],-13,13);
      }
    }
  }

public:
  void begin(uint32_t seed) {
    random.state=seed?seed:1;
    for (int i=0;i<sectors;i++) {
      float t=i*6.2831853f/sectors;
      cs[i]=cosf(t); sn[i]=sinf(t);
    }
    for (int i=0;i<=256;i++) angles[i]=int(atanf(i/256.f)*5215.189f+0.5f);
  }
  void reset() {
    memset(a,0,sizeof(a)); memset(b,0,sizeof(b));
    memset(va,0,sizeof(va)); memset(vb,0,sizeof(vb));
    field=vx=vy=pulse=spikes=previous=shear=0;
    cx=centerX; cy=centerY;
    breath=crown=ripple={};
    lastAir=lastBody=swirl=current=axis=impulsePower=0; impulseAge=1;
    quiet=2; sleeping=false; armed=true;
  }
  bool step(float dt,const Sound &s,bool circle,bool drag,int x,int y,
            uint16_t *grid,int stride,int rows) {
    dt=bound(dt,0.001f,0.06f);
    float level=bound(0.55f*s.bass+0.72f*s.mids+0.44f*s.treble,0,1);
    bool awake=drag || s.hit>0.18f || s.bass>0.28f || s.mids>0.155f || s.treble>0.19f;
    quiet=awake?0:quiet+dt;
    if (quiet>1.25f && sleeping) return false;
    sleeping=quiet>1.25f;
    float gain=bound(1.4f-quiet*2.25f,0,1);
    float hit=fmaxf(0,s.hit-previous)*gain;
    previous=s.hit;
    float strength=gain*bound(0.09f+0.65f*level+0.80f*s.hit,0,1.17f);
    if (drag) strength=fmaxf(strength,0.9f);
    float tx=drag?bound(x,64,255):centerX;
    float ty=drag?bound(y,64,175):centerY;
    if(!circle) {
      float flick=gain*bound((s.treble-lastAir)*1.45f+(s.mids-lastBody)*.55f,0,1);
      lastAir=s.treble; lastBody=s.mids;
      solve(dt,strength,tx,ty,hit,s.treble,flick);
    }
    // Pulse follows the broad-band RMS when available and uses the
    // three transmitted envelopes on the legacy USB sidechain.
    float amplitude=s.rms>0 ? bound(0.5f*log10f(fmaxf(1,s.rms/12)),0,1) : level;
    float rise=fmaxf(0,amplitude-pulse);
    if(circle) {
      float levelTarget=gain*amplitude;
      pulse=bound(breath.follow(levelTarget,dt,levelTarget>pulse?1600:345,33),0,1);
    }
    // Let sharp attacks reach full height, then round off between beats
    // even when the track has a sustained bass note underneath.
    float drive=gain*bound(fmaxf(1.85f*s.hit-.50f,1.30f*rise-.14f),0,1);
    if(circle) {
      impulseAge+=dt;
      if(drive<.13f && spikes<.14f) armed=true;
      if(armed && drive>.17f) {
        armed=false;
        impulseAge=0;
        impulsePower=drive;
        ripple.speed+=28*drive;
        if(!first) {
          teeth=2*int(bound(4.4f+2*s.mids+3*s.treble+random.range(-1,2),4,9));
          rotation=random.range(0,6.2831853f);
          twist=random.range(-1.25f,1.25f);
          accent=random.range(.13f,.34f);
          skew=random.range(-1.2f,1.2f);
        }
        first=false;
      }
      rotation+=twist*dt*(1+3*spikes);
      if(fabsf(rotation)>6.2831853f) rotation-=copysignf(6.2831853f,rotation);
    }
    if(circle) {
      spikes=bound(crown.follow(drive,dt,drive>spikes?3000:790,52),0,1.04f);
      ripple.follow(0,dt,520,16);
    }
    if (spikes<.045f) spikes=0;
    if (sleeping) { reset(); sleeping=true; }
    float base=circle?52+19*pulse+4*spikes:66;
    float c=cosf(rotation), e=sinf(rotation);
    float area=0, mx=0, my=0;
    // Advect the surface by rotating pairs once per frame, independent
    // of the underlying wave velocity and without interpolating angles.
    float aa[modes+1], bb[modes+1];
    if(!circle && !sleeping) {
      float du=cosf(axis),dv=sinf(axis),u=du,v=dv;
      for(int n=2;n<=modes;n++) {
        float w=u*du-v*dv; v=v*du+u*dv; u=w;
        aa[n]=a[n]*u-b[n]*v; bb[n]=b[n]*u+a[n]*v;
      }
    }
    float front=impulseAge*4.7f;
    float wavePower=circle?impulsePower*bound(1.15f-front,0,1)*740:0;
    for(int i=0;i<sectors;i++) {
      float low=0, high=0;
      if (!circle && !sleeping) {
        for(int n=2;n<=modes;n++) {
          int j=i*n & 127;
          (n<5?low:high)+=aa[n]*cs[j]+bb[n]*sn[j];
        }
      }
      // The crest sharpens as the field increases. Troughs remain broad.
      float crest=high/sqrtf(1+high*high/490);
      float r=base+bound(low,-16,16)+crest+0.030f*crest*crest;
      if (circle && spikes>0) {
        int j=(teeth*i)&127;
        // The compression travels around the crown, slightly shifting
        // neighboring tips while opposite tips stay balanced.
        float shift=skew*sn[2*i&127]*(.28f+.65f*spikes);
        float carrier=c*cs[j]+e*sn[j], quadrature=c*sn[j]-e*cs[j];
        float tip=.5f+.5f*(carrier+shift*quadrature)/sqrtf(1+shift*shift);
        float crestWeight=1+accent*(cs[(2*i)&127]*c+sn[(4*i)&127]*e);
        // Leading edge forms a sharp crown. The tips broaden as
        // the rim retracts, with a shallow quadrupolar rebound.
        float sharp=bound(.52f+crown.speed*.032f,.05f,.95f);
        float comb=tip*tip*(1-sharp+sharp*tip)*crestWeight;
        r=base+spikes*(51*comb-13);
      }
      if(circle) {
        low=bound(3.4f*ripple.pos,-4,4)*(c*cs[2*i&127]+e*sn[2*i&127]);
        r+=low;
      }
      radius[i]=bound(r,34,111);
      slow[i]=bound(low,-16,16);
      float r2=radius[i]*radius[i];
      area+=r2;
      mx+=radius[i]*r2*cs[i];
      my+=radius[i]*r2*sn[i];
    }
    // Renormalize the projected area so peaks draw material from the pool.
    float normalization=base*sqrtf(sectors/area);
    for(int i=0;i<sectors;i++) radius[i]*=normalization;
    radius[sectors]=radius[0]; slow[sectors]=slow[0];
    // First moment of a polar area. Cancel the shift caused by uneven
    // spikes without suppressing the surface modes or finger displacement.
    float correction=2*normalization/(3*area);
    float u=roundf(2*(cx-mx*correction))*0.5f;
    float v=roundf(2*(cy-my*correction))*0.5f;
    memset(grid,0,rows*stride*sizeof(uint16_t));
    // Device is landscape with USB on the right. The LCD scans portrait.
    for(int row=0;row<rows;row++) {
      int dx=int(2*((row-2)*2-u));
      if(abs(dx)>230) continue;
      for(int col=0;col<stride;col++) {
        int dy=int(2*(239-(col-2)*2-v));
        float d2=(dx*dx+dy*dy)*0.25f;
        if (d2>12600) continue;
        int t=angle(dx,dy), i=t>>8;
        float f=(t&255)/256.f;
        float r=radius[i]+f*(radius[i+1]-radius[i]);
        if (d2>r*r+625) continue;
        float shape=slow[i]+f*(slow[i+1]-slow[i]);
        float q=fminf(1,d2/(r*r));
        float core=base*base;
        // Preserve positive depth inside long spikes. Shift the wave
        // crest toward the rim without creating holes in the body.
        float h=core-d2+(r*r-core)*q*(.54f+.46f*q);
        if(wavePower>0) {
          float delta=q-front;
          float wave=fmaxf(0,1-22*delta*delta);
          h+=wavePower*wave*wave*(1-q);
        }
        // The raised ridges are concentrated partway up the meniscus.
        float ridge=bound((r-base-shape)*0.085f,0,1);
        float w=fmaxf(0,1-10*(q-0.40f)*(q-0.40f));
        h+=ridge*ridge*1550*w*w*w;
        float value=1024+0.96f*(h+2.1f*base*shape*q*(1-q));
        grid[row*stride+col]=uint16_t(bound(value,0,25000));
      }
    }
    return true;
  }
};
