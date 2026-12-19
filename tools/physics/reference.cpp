// Three-dimensional free-surface marker particles on a staggered MAC grid.
// Dimensionless units. This is a fluid solver under a prescribed field,
// not a Maxwell solve. The symmetry plane is a slip wall at z=0.
#include <cmath>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <random>
using namespace std;
constexpr int N=52,S=N*N,L=S*30;
constexpr float dt=1.f/200,R=12, spacing=.63f, rho=1/(spacing*spacing*spacing);
struct V{
 float x,y,z;
 V operator+(V b) const{return {x+b.x,y+b.y,z+b.z};}
 V operator-(V b) const{return {x-b.x,y-b.y,z-b.z};}
 V operator*(float f)const{return {x*f,y*f,z*f};}
 float dot(V b)const{return x*b.x+y*b.y+z*b.z;}
 float len()const{return sqrtf(dot(*this));}
};
struct Particle{V pos,vel;};
struct Grid{
 float data[L];
 void clear(){fill(data,data+L,0.f);}
 template<bool deposit>
 float interp(V p,float val=0,Grid *weight=nullptr){
   int i=int(p.x),j=int(p.y),k=int(p.z);
   float x=p.x-i,y=p.y-j,z=p.z-k,result=0;
   for(int a=0;a<2;a++)for(int b=0;b<2;b++)for(int c=0;c<2;c++){
     int idx=i+a+(j+b)*N+(k+c)*S;
     float f=(a?x:1-x)*(b?y:1-y)*(c?z:1-z);
     if(deposit){data[idx]+=val*f;if(weight)weight->data[idx]+=f;}
     else result+=data[idx]*f;
   }
   return result;
 }
};
Grid vel[3],weight[3],before[3],density;
float pressure[L],divg[L],mag[3][L];
bool wet[L];
const int st[]={1,N,S};
const V offset[]={{.5f,0,0},{0,.5f,0},{0,0,.5f}};
constexpr V origin={25.5f,25.5f,1.5f};
vector<Particle> particles;
vector<int> cells;
vector<V> poles;
void init(int variant){
 mt19937 rnd(272+variant);
 uniform_real_distribution<float> noise(-1,1);
 for(float z=.5f*spacing;z<R;z+=spacing)
 for(float y=-R;y<=R;y+=spacing)for(float x=-R;x<=R;x+=spacing){
   V q={x+noise(rnd)*.03f,y+noise(rnd)*.03f,z};
   if(q.len()<R)particles.push_back({q+origin,{}});
 }
 // A stylized coil array represents the field potential. Locations are
 // fixed in the tank. No particle is constrained to a pole or a ray.
 for(int r=0;r<3;r++){
   int count=r==0?1:r==1?6:12;
   for(int i=0;i<count;i++){
     float t=(r==0?0:r==1?.56f:1.15f)+noise(rnd)*.038f+(r==2?.112f*cosf(2.618f*i+variant):0.f);
     float a=6.283185f*(i+.5f*(r==2))/count+.04f*noise(rnd);
     V d={sinf(t)*cosf(a),sinf(t)*sinf(a),cosf(t)};
     poles.push_back(d*((r==0?1.23f:r==1?1.06f:.91f)+.10f*noise(rnd)));
   }
 }
 for(int k=2;k<29;k++)for(int j=1;j<N-1;j++)for(int i=1;i<N-1;i++){
   int idx=i+j*N+k*S;
   for(int a=0;a<3;a++){
     V pos=V{float(i),float(j),float(k)}-origin-offset[a];
     V force={};
     for(auto pole:poles){
       float amp=pole.len();
       V dir=pole*(1/amp);
       float along=dir.dot(pos);
       if(along<3)continue;
       V lateral=pos-dir*along;
       // The force is the gradient of a Gaussian potential well.
       float h=along-19.5f;
       float w=expf(-.5f*(lateral.dot(lateral)/5.2f+h*h/64.f));
       force=force+(dir*(-h/64.f)-lateral*(1/5.2f))*(amp*15000*w);
     }
     mag[a][idx]=a==0?force.x:a==1?force.y:force.z;
   }
 }
}
void step(float drive){
 density.clear();
 for(int a=0;a<3;a++){vel[a].clear();weight[a].clear();}
 for(auto &q:particles){
   density.interp<true>(q.pos,1);
   for(int a=0;a<3;a++)vel[a].interp<true>(q.pos+offset[a],a==0?q.vel.x:a==1?q.vel.y:q.vel.z,weight+a);
 }
 cells.clear();
 for(int idx=2*S;idx<L-S;idx++){
   if((wet[idx]=density.data[idx]>.38f*rho))cells.push_back(idx);
   for(int a=0;a<3;a++){
     float w=weight[a].data[idx];
     if(w<=.0001f)continue;
     float &v=vel[a].data[idx];
     v/=w;
     // Central attraction restores the pooled rest state. Weak downward
     // gravity and velocity dissipation act throughout the liquid volume.
     float pos=a==0?idx%N-26.f:a==1?(idx/N)%N-26.f:idx/S-2.f;
     v+=dt*(drive*mag[a][idx]-46.f*pos-(a==2?108:0)-2.4f*v);
   }
 }
 for(int a=0;a<3;a++)before[a]=vel[a];
 fill(vel[2].data+2*S,vel[2].data+3*S,0);
 fill(pressure,pressure+L,0);
 // Air is held at zero gauge pressure. Compensate slow PIC particle drift.
 for(int idx:cells){
   float d=0;
   for(int a=0;a<3;a++)d+=vel[a].data[idx+st[a]]-vel[a].data[idx];
   divg[idx]=d-min(15.f,max(0.f,density.data[idx]/rho-1.03f)*36.f);
 }
 for(int it=0;it<32;it++)for(int p:cells){
   bool wall=p<3*S;
   float sum=pressure[p-1]+pressure[p+1]+pressure[p-N]+pressure[p+N]+pressure[p-S]+pressure[p+S];
   pressure[p]+=1.67f*((sum-divg[p])/(wall?5:6)-pressure[p]);
 }
 for(int p:cells)for(int a=0;a<3;a++){
    if(a!=2 || p>=3*S)vel[a].data[p]-=pressure[p]-pressure[p-st[a]];
    if(!wet[p+st[a]])vel[a].data[p+st[a]]+=pressure[p];
 }
 for(auto &q:particles){
   float v[3];
   for(int a=0;a<3;a++){
     V f=q.pos+offset[a];
     float pic=vel[a].interp<false>(f);
     float old=before[a].interp<false>(f);
     // Blend the projected velocity with a less dissipative FLIP update.
     // External acceleration is included in both terms via the face grid.
     float w=weight[a].interp<false>(f);
     float orig=a==0?q.vel.x:a==1?q.vel.y:q.vel.z;
     float pos=a==0?q.pos.x-25.5f:a==1?q.pos.y-25.5f:q.pos.z-1.5f;
     int p=int(f.x+.5f)+N*int(f.y+.5f)+S*int(f.z+.5f);
     float flip=orig+dt*(drive*mag[a][p]-46*pos-(a==2?108:0)-2.4f*orig)+pic-old;
     v[a]=pic+min(.48f,w*.18f)*(flip-pic);
   }
   q.vel={v[0],v[1],v[2]};
   q.pos=q.pos+q.vel*dt;
   if(q.pos.z<1.57f){q.pos.z=1.57f;q.vel.z=max(0.f,q.vel.z);}
   if((q.pos-origin).len()>23) {fprintf(stderr,"escaped particle\n");exit(2);}
 }
}
int main(int argc,char**argv){
 if(argc<3)return 1;
 init(atoi(argv[2]));
 float amplitude=argc>3?atof(argv[3]):1;
 FILE *out=fopen(argv[1],"wb");if(!out)return 1;
 int n=particles.size();fwrite(&n,4,1,out);
 for(int i=-50;i<=240;i++){
   if(i>=0 && i%4==0){
     float z=0,r=0;
     for(auto q:particles){
       V pos=q.pos-origin;
       fwrite(&pos,sizeof(pos),1,out);
       z=max(z,pos.z);r=max(r,hypotf(pos.x,pos.y));
     }
     if(i%20==0)printf("%d ms | z %.2f | r %.2f | %zu cells | %d particles\n",5*i,z,r,cells.size(),n);
   }
   step(i>=0 && i<64?amplitude:0);
 }
 fclose(out);
}
