#pragma once
#include "Motion.h"
#include "SurfaceData.h"
#include <string.h>

#if defined(ESP32) && defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize ("O3","no-math-errno")
#endif

// The workstation solver supplies the 3-D free surface. Audio determines
// excitation, release, interpolation between fields and the viewing angle.
class Relief {
  static constexpr int A=SurfaceData::columns,B=SurfaceData::rings;
  struct V {
    float x,y,z;
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V cross(V b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
  };

  V pos[3][A];
  // Rows stay immutable until both cores have finished their half.
  struct Packed {int16_t x,y;uint8_t z;int8_t u,v;};
  Packed row[B][A];
  int split=0;
#ifdef ESP32
  QueueHandle_t ready=nullptr;
  SemaphoreHandle_t joined=nullptr;
  uint16_t *destination=nullptr;
  static void rasterWorker(void *arg){
    auto *self=static_cast<Relief*>(arg);
    for(;;){
      int k;
      xQueueReceive(self->ready,&k,portMAX_DELAY);
      self->band(self->destination,k,0,self->split);
      if(k==B-1)xSemaphoreGive(self->joined);
    }
  }
#endif
  float cs[A],sn[A],horizontal[B],vertical[B];
  uint16_t gloss[128*128], paper[128];
#ifdef ESP32
  uint8_t *depth=nullptr;
  uint16_t *background=nullptr;
  int lastX=-1,lastY=-1;
  uint16_t *known[2]={};
  int clearBox[2][4]={};
  bool lastTop=false;
#else
  uint8_t depth[320*240];
#endif
  Spring dx,dy;
  float quiet=2,phase=0,angle=0,blend=0,target=0,prev=0,spin=0;
  bool asleep=false;
  Dice rng;
  static int clamp(int x,int m) {return x<0?0:x>m?m:x;}
  static float square(float a) {return a*a;}
  static uint16_t rgb(int r,int g,int b) {
    return __builtin_bswap16(((clamp(r,255)>>3)<<11)|((clamp(g,255)>>2)<<5)|(clamp(b,255)>>3));
  }
  static int min3(int x,int y,int z){return x<y?(x<z?x:z):(y<z?y:z);}
  static int max3(int x,int y,int z){return x>y?(x>z?x:z):(y>z?y:z);}
  // Quarter-pixel edge functions and interpolated camera-space normals.
  __attribute__((hot)) void triangle(uint16_t *out,const Packed &a,const Packed &b,const Packed &c,int left,int right) {
    if((a.x<left*4 && b.x<left*4 && c.x<left*4) ||
       (a.x>=right*4 && b.x>=right*4 && c.x>=right*4))return;
    int bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
    int area=bx*cy-by*cx;
    if(area<=0)return;
    int x0=clamp((min3(a.x,b.x,c.x)+3)>>2,319),x1=clamp(max3(a.x,b.x,c.x)>>2,319);
    if(x0<left)x0=left;
    if(x1>=right)x1=right-1;
    int y0=clamp((min3(a.y,b.y,c.y)+3)>>2,239),y1=clamp(max3(a.y,b.y,c.y)>>2,239);
    int bu=b.u-a.u,bv=b.v-a.v,cu=c.u-a.u,cv=c.v-a.v;
    for(int x=x0;x<=x1;x++){
      int u=(4*x-a.x)*cy-(4*y0-a.y)*cx;
      int v=(4*y0-a.y)*bx-(4*x-a.x)*by;
      for(int y=y0;y<=y1;y++,u-=4*cx,v+=4*bx){
        if((u|v|(area-u-v))<0)continue;
        int i=240*x+239-y;
        int z=a.z+((b.z-a.z)*u+(c.z-a.z)*v)/area;
        if(z<=depth[i])continue;
        depth[i]=z;
        int s=clamp(64+a.u+(bu*u+cu*v)/area,127);
        int t=clamp(64+a.v+(bv*u+cv*v)/area,127);
        out[i]=gloss[128*t+s];
      }
    }
  }
  void band(uint16_t *out,int k,int left,int right){
    auto *now=row[k],*old=row[k-1];
    for(int i=0;i<A;i++){
      int j=i+1==A?0:i+1;
      triangle(out,old[i],now[i],now[j],left,right);
      if(k>1)triangle(out,old[i],now[j],old[j],left,right);
    }
  }
  float rx[A],ry[A];
  void geometry(V *p,int k,float sample,float mix,float tilt,float up) {
    int f=clamp(int(sample),29),m=clamp(int(mix),1);
    float t=sample-f,w=mix-m;
    const auto &a=SurfaceData::radius[m],&b=SurfaceData::radius[m+1];
    for(int i=0;i<A;i++){
      float l=a[f][k][i]+t*(a[f+1][k][i]-a[f][k][i]);
      float r=b[f][k][i]+t*(b[f+1][k][i]-b[f][k][i]);
      float rad=(l+w*(r-l))*(6.f/12.f);
      float h=rad*horizontal[k],z=rad*vertical[k];
      float x=h*rx[i],y=h*ry[i];
      p[i]={x,tilt*y-up*z,up*y+tilt*z};
    }
  }
public:
  bool occupiedAt(int x,int y) const {return depth[x*240+239-y]!=0;}
  // Bounds in LCD scan order, with an exclusive end.
  struct Bounds {int x0,x1,y0,y1;};
  Bounds activeBox={0,240,0,320};
  void projection(uint16_t *out,bool top,float sample,float mix,float rotation,int ox,int oy){
    int x0=1280,x1=0,y0=960,y1=0;
    float tilt=top?.985f:.48f,up=sqrtf(1-tilt*tilt);
    float ca=cosf(rotation),sa=sinf(rotation);
    for(int i=0;i<A;i++){rx[i]=cs[i]*ca-sn[i]*sa;ry[i]=sn[i]*ca+cs[i]*sa;}
    memset(depth,0,76800);
#ifdef ESP32
    if(!background)background=(uint16_t*)ps_malloc(320*240*2);
    // Each back page still contains the image drawn into it two frames
    // ago. Erase just that footprint when the camera has not moved.
    int slot=known[0]==out?0:known[1]==out?1:known[0]?1:0;
    if(background && lastX==ox && lastY==oy && lastTop==top){
      if(known[slot]==out){
        int *b=clearBox[slot];
        for(int j=b[2];j<b[3];j++){
          int i=j*240+b[0];
          memcpy(out+i,background+i,2*(b[1]-b[0]));
        }
      }else memcpy(out,background,320*240*2);
    } else {
    known[0]=known[1]=nullptr;
    slot=0;
#endif
    for(int col=0;col<320;col++){
      int u=col-ox,xx=(u-8)*(u-8);
      auto *dst=out+240*col;
      for(int j=0;j<240;j++) {
        int v=239-j-oy-3;
        int d=xx+v*v*(top?1:4);
        int shadow=clamp((11700-d)>>6,142);
        int noise=((col*37+j*73)^(col*j))&7;
        dst[j]=paper[clamp(((shadow*shadow)>>8)+noise+((u*u+v*v)>>13),127)];
      }
    }
#ifdef ESP32
    if(background)memcpy(background,out,320*240*2);
    lastX=ox;lastY=oy;lastTop=top;
    }
#endif
#ifdef ESP32
    split=ready?ox+18:0;
    destination=out;
#elif defined(TEST_SPLIT)
    split=ox+18;
#endif
    geometry(pos[0],0,sample,mix,tilt,up);
    for(int k=0;k<B;k++){
      V *cur=pos[k%3],*next=pos[(k+1)%3],*last=pos[(k+2)%3];
      if(k<B-1) geometry(next,k+1,sample,mix,tilt,up);
      auto *now=row[k];
      for(int i=0;i<A;i++){
        V p=cur[i],n={0,-up,tilt};
        if(k){
          V dr=(k==B-1?p:next[i])-last[i];
          V da=cur[(i+1)%A]-cur[(i+A-1)%A];
          n=dr.cross(da);
        }
        float w=62.f/sqrtf(.00001f+n.x*n.x+n.y*n.y+n.z*n.z);
        int X=ox*4+int(4*p.x),Y=oy*4+int(4*p.y);
        now[i]={int16_t(X),int16_t(Y),uint8_t(128+int(p.z)),int8_t(n.x*w),int8_t(n.y*w)};
        if(X<x0)x0=X;
        if(X>x1)x1=X;
        if(Y<y0)y0=Y;
        if(Y>y1)y1=Y;
      }
      if(k){
#ifdef ESP32
        if(ready)xQueueSend(ready,&k,portMAX_DELAY);
#elif defined(TEST_SPLIT)
        band(out,k,0,split);
#endif
        band(out,k,split,320);
      }
    }
#ifdef ESP32
    if(ready)xSemaphoreTake(joined,portMAX_DELAY);
#endif
    Bounds current={clamp(237-y1/4,240)&~1,clamp(243-y0/4,240)&~1,
                    clamp(x0/4-1,320),clamp(x1/4+2,320)};
#ifdef ESP32
    known[slot]=out;
    int *clear=clearBox[slot];
    clear[0]=current.x0;clear[1]=current.x1;clear[2]=current.y0;clear[3]=current.y1;
#endif
    activeBox={current.x0<prior.x0?current.x0:prior.x0,current.x1>prior.x1?current.x1:prior.x1,
               current.y0<prior.y0?current.y0:prior.y0,current.y1>prior.y1?current.y1:prior.y1};
    if(ox!=px || oy!=py || top!=priorTop)activeBox={0,240,0,320};
    px=ox;py=oy;priorTop=top;prior=current;
  }
  Bounds prior={0,240,0,320};
  int px=-1,py=-1;
  bool priorTop=false;
  void begin(uint32_t seed,uint8_t *scratch=nullptr) {
#ifdef ESP32
    if(!ready){
      ready=xQueueCreate(B,sizeof(int));
      joined=xSemaphoreCreateBinary();
      if(!ready || !joined || xTaskCreatePinnedToCore(rasterWorker,"mesh",4096,this,1,nullptr,0)!=pdPASS){
        if(ready)vQueueDelete(ready);
        if(joined)vSemaphoreDelete(joined);
        ready=nullptr;
      }
    }
    depth=scratch;
    assert(depth);
#else
    (void)scratch;
#endif
    for(int i=0;i<A;i++){cs[i]=cosf(6.2831853f*i/A);sn[i]=sinf(6.2831853f*i/A);}
    for(int i=0;i<B;i++){horizontal[i]=sinf(1.5707963f*i/(B-1));vertical[i]=cosf(1.5707963f*i/(B-1));}
    rng.state=seed?seed:1;
    for(int i=0;i<128;i++)paper[i]=rgb(250-i,248-i,241-i);
    // The material is indexed by the camera-space normal. A narrow
    // strip, a larger softbox and a floor bounce define the curvature.
    for(int j=-64;j<64;j++) for(int i=-64;i<64;i++) {
      float x=i/62.f,y=j/62.f,z=sqrtf(fmaxf(0,1-x*x-y*y));
      float key=expf(-square((x+.43f+.19f*y)/.095f)-square((y+.28f)/.46f));
      float rim=expf(-square((x-.62f)/.068f)-square((y+.23f)/.39f));
      float sky=expf(-square((y+.69f)/.115f)-square((x+.09f)/.43f));
      float fine=expf(-square((x+.61f+.18f*y)/.028f)-square((y+.22f)/.34f));
      float floor=expf(-square((y-.66f)/.15f));
      float light=3+226*key+169*rim+120*sky+126*fine+55*floor+55*square(1-z)+14*fmaxf(0,-y);
      gloss[(j+64)*128+i+64]=rgb(light+5*floor,light+2,light+5+15*sky+10*rim-6*floor);
    }
  }
  void wake(){
    quiet=2;asleep=false;px=-1;
#ifdef ESP32
    known[0]=known[1]=nullptr;
#endif
  }
  bool draw(uint16_t *out,float dt,const Sound &s,bool top,bool touch,int x,int y){
    dt=fminf(.06f,fmaxf(.001f,dt));
    bool active=touch || s.bass>.28f || s.mids>.155f || s.treble>.19f || s.hit>.18f;
    quiet=active?0:quiet+dt;
    if(asleep && quiet>1.25f)return false;
    asleep=quiet>1.25f;
    float level=touch?1:fminf(1,.33f*s.bass+.29f*s.mids+.20f*s.treble+.65f*s.hit);
    if(s.hit-prev>.16f || (active && phase==0)){
      target=fminf(2,1.2f*s.treble+rng.range(0,1.4f));
      spin=rng.range(-.74f,.74f);
    }
    prev=s.hit;
    blend+=(target-blend)*fminf(1,dt*4);
    angle+=dt*spin*level;
    if(fabsf(angle)>6.2831853f)angle-=copysignf(6.2831853f,angle);
    if(active){
      if(phase>8)phase=fmaxf(0,12-phase);
      float wanted=7.6f*level;
      phase+=fmaxf(-dt*16,fminf(dt*(34+50*s.hit),wanted-phase));
    }else if(phase>0){
      if(phase<=8)phase=12-.5f*phase;
      phase+=dt*25;
      if(phase>=30)phase=0;
    }
    if(asleep)phase=0;
    int ox=160+int(dx.follow(touch?(x-160)*.17f:0,dt,145,19));
    int oy=(top?122:149)+int(dy.follow(touch?(y-120)*.10f:0,dt,145,19));
    projection(out,top,phase,blend,angle,ox,oy);
    return true;
  }
};

#if defined(ESP32) && defined(__GNUC__)
#pragma GCC pop_options
#endif
