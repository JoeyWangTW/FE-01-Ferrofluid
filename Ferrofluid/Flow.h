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

  // TIDE. Push a low, wide pool at a moving point. Reflect the pulse
  // back from each bank. Reuse the ring's state while it is off-screen.
  void tide(Fluid &f,float x,float y,float dt,float b,float k,float a,float hit) {
    float locus=14*sinf(phase*.89f)+4*turn.pos;
    int lead=int(23.5f+locus);
    if(hit>.06f) for(int j=-4;j<=4;j++)
      speed[lead+j]+=hit*(450-90*abs(j));
    int steps=1+int(dt*180);
    float h=dt/steps;
    while(steps--){
      for(int i=0;i<nodes;i++) {
        float bend=wave[i?i-1:1]+wave[i+1<nodes?i+1:i-1]-2*wave[i];
        speed[i]+=h*(3900*bend-60*wave[i]-5*speed[i]);
      }
      for(int i=0;i<nodes;i++)
        wave[i]=fmaxf(-22,fminf(31,wave[i]+speed[i]*h));
    }
    float lean=cosf(phase*.89f);
    for(int i=0;i<nodes;i++){
      float t=i-23.5f,d=(t-locus)*.17f;
      float crest=1/(1+d*d),taper=1-t*t*.00166f;
      float rise=taper*(wave[i]+(21+24*b+9*k)*crest+8*sinf(t*.27f+phase));
      float X=x+t*4.45f,Y=y+17-rise*.68f;
      float size=14+taper*(20+5*b)+crest*7;
      f.dab(X,y+23+3*sinf(.19f*t+phase),size,1170);
      f.dab(X+lean*rise*.19f,Y,size,1790);
      if(i%4==2) {
        float len=fminf(53,taper*(6+8*a+9*k+crest*(19+15*b)+.5f*wave[i]));
        float slope=.53f*lean+.23f*turn.pos;
        peak(f,X+lean*rise*.19f,Y-8,slope,-.96f,len,21+8*crest);
      }
    }
  }

  // FALL. Grow a pendant drop, then release it with its horizontal
  // momentum. Its landing gives the lower meniscus a damped impulse.
  float load=0,fallY=0,fallX=0,fallV=0,fallU=0,impactX=0;
  bool falling=false;
  Spring splashSpring;
  void fall(Fluid &f,float x,float y,float dt,float b,float k,float a,float hit) {
    float lip=44*sinf(phase*.91f)+10*turn.pos;
    if(!falling) {
      if(quiet>.18f)load=fmaxf(0,load-dt*1.85f);
      load=fminf(1,load+dt*(.95f*b+1.2f*a+.65f*k)+.22f*hit);
      fallX=lip; fallY=-57+33*load;
      if(load>=1){
        falling=true; fallV=30+52*k;
        fallU=42*cosf(phase*.91f)+18*transfer.pos;
        recoil.speed-=85;
      }
    } else {
      fallX+=dt*fallU;
      fallY+=dt*(fallV+dt*316); fallV+=dt*632;
      if(fallY>=53) {
        impactX=fallX; splashSpring.speed+=fallV*2.1f;
        load=0;falling=false;
      }
    }
    float splash=splashSpring.follow(0,dt,188,10);
    float bounce=recoil.follow(0,dt,265,12);
    for(int i=-12;i<=12;i++){
      float z=i/12.f,w=1-z*z;
      float X=i*7.5f,d=(X-impactX)/22;
      float response=splash*(d*d-.36f)/(1+.48f*d*d*d*d);
      f.dab(x+X*.84f,y-71+6*w+3*cosf(z*4+phase),15+24*w,2080);
      f.dab(x+X,y+68-w*response,13+30*w+3*b,2360);
      if(i%3==0)peak(f,x+X,y+59-w*response,.17f*d,-1,
                    w*(9+10*a+fmaxf(0,response)*.76f),22);
    }
    // Throw two curling tips out of the impact crater.
    if(splash>1)for(int sign=-1;sign<=1;sign+=2){
      float u=sign*.42f+.13f*turn.pos;
      peak(f,x+impactX+sign*19,y+49-.32f*splash,u,-1,1.16f*splash,20);
    }
    f.dab(x+lip,y-58+bounce,32+5*b,3200);
    if(load>.02f) {
      if(!falling){
        for(int i=1;i<=6;i++){
          float t=i/7.f;
          f.dab(x+lip,y-56+t*(fallY+56),9+13*(1-load)+19*(t-.5f)*(t-.5f),1490);
        }
      }
      float r=9+19*sqrtf(load);
      f.dab(x+fallX,y+fallY,r,5200);
      f.dab(x+fallX,y+fallY-9,r*.73f,2050);
    }
  }

  // BLOOM. Six mobile poles compete for the same core. An accent
  // frees one lobe first, then the others follow at different rates.
  void bloom(Fluid &f,float x,float y,float dt,float b,float k,float a,float hit) {
    if(hit>.1f) {
      int i=dice.next()%6;
      speed[i]+=hit*200; speed[(i+3)%6]+=hit*127;
    }
    float sum=0;
    for(int i=0;i<6;i++){
      float force=b*21+k*9+a*8+(7+5*b)*sinf(phase*1.6f+i*2.3f)
                  +10*transfer.pos*phaseY[i*8];
      Spring radial{wave[i],speed[i]};
      wave[i]=radial.follow(force,dt,96+14*i,10+i);
      speed[i]=radial.speed;
      sum+=wave[i];
    }
    float core=fmaxf(39,69-sum*.118f);
    f.dab(x,y,core,6450);
    for(int i=0;i<6;i++) {
      float t=tau*i/6+.26f*phase+.27f*turn.pos+.115f*sinf(i*2+phase);
      float u=cosf(t),v=sinf(t);
      float r=fminf(76,fmaxf(30,41+wave[i]));
      float X=x+u*r,Y=y+v*r;
      float rad=34+6*sinf(phase*.83f+i*1.8f)+3*b;
      float join=fminf(1,fmaxf(0,(70-r)*.063f));
      f.dab(x+.61f*r*u,y+.61f*r*v,18+join*20,int(2450*join));
      f.dab(X,Y,rad,4900);
      for(int j=-1;j<=1;j++){
        float du=u-j*.79f*v,dv=v+j*.79f*u;
        float reach=fminf(108-r,(j?17:26)+a*11+k*7);
        peak(f,X+du*8,Y+dv*8,du,dv,reach-6,18);
      }
    }
  }

  // BRAID. A pair of elastic strands carry opposite traveling waves.
  // Their junctions thicken as the strands pass through one another.
  void braid(Fluid &f,float x,float y,float dt,float b,float k,float a) {
    for(int i=0;i<nodes;i++){
      float t=(i-23.5f)/23.5f,w=1-t*t;
      float cycle=(5.3f+.9f*stretch.pos)*t-2.15f*phase;
      float bow=(18+10*w+15*b+8*k)*sinf(cycle);
      if(fresh)wave[i]=bow;
      Spring strand{wave[i],speed[i]};
      wave[i]=strand.follow(bow,dt,235,18); speed[i]=strand.speed;
      float center=y+12*sinf(phase+t*3)+t*18*turn.pos;
      for(int side=-1;side<=1;side+=2){
        float along=t*108+side*7*cosf(cycle);
        float width=21+5*w+side*(6*cosf(cycle)+4*transfer.pos);
        float Y=center+side*wave[i];
        f.dab(x+along,Y,width,2040);
        if(i==0 || i==nodes-1)f.dab(x+along,Y,30+6*b,3500);
        if(i%6==3){
          float crest=side*sinf(cycle);
          peak(f,x+along,Y,.37f*cosf(cycle),side,(6+16*a+8*k)*crest,15);
        }
      }
    }
    fresh=false;
  }

public:
  enum { Twins, Ring, Orbit, Tide, Fall, Bloom, Braid, Count };
  static const char *name(int id) {
    static const char *const names[]={"TWINS","RING","ORBIT","TIDE","FALL","BLOOM","BRAID"};
    static_assert(sizeof(names)/sizeof(*names)==Count);
    return names[id];
  }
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
    gap={44,0}; splashSpring={};
    load=fallY=fallX=fallV=fallU=impactX=0; falling=false; neck={1,0}; recoil={};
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
    else if(pattern==Tide) tide(f,X,Y,dt,b,k,a,hit);
    else if(pattern==Fall) fall(f,X,Y,dt,b,k,a,hit);
    else if(pattern==Bloom) bloom(f,X,Y,dt,b,k,a,hit);
    else if(pattern==Braid) braid(f,X,Y,dt,b,k,a);
    else twins(f,X,Y,dt,b,k,a);
    return true;
  }
};
