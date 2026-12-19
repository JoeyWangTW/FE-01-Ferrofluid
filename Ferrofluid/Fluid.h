#pragma once
#include "Analyzer.h"
#include <string.h>

// A height field combines a pool, moving poles, tapered tips and curved arms.
// Build it at half resolution, then shade interpolated normals at LCD resolution.
class Fluid {
public:
  static constexpr int width = 240, height = 320;
private:
  static constexpr int stride = width/2+4, rows = height/2+4;
  static constexpr int iso = 1024, mapSize = 128;
  // The 3D depth page reuses the height field scratch space.
  // Other views keep the same grid stride.
  uint16_t field[320*240/2];
  uint16_t material[mapSize * mapSize];
  uint16_t backdrop[88][32];
  uint16_t kernel[1025];
  uint8_t slope[4096];
  static int limit(int n, int hi) { return n < 0 ? 0 : n > hi ? hi : n; }
  static float square(float x) { return x*x; }
  static uint16_t rgb(int r, int g, int b) {
    uint16_t c = ((limit(r,255) >> 3) << 11) | ((limit(g,255) >> 2) << 5) |
                 (limit(b,255) >> 3);
    return (c >> 8) | (c << 8);
  }

  // Compact support makes both merging and splitting local operations.
public:
  // Return the occupied portion of the height grid in LCD coordinates.
  // Include both sides of the normal and shadow stencils.
  void coverage(int &x0,int &x1,int &y0,int &y1)const{
    int l=stride,r=-1,t=rows,b=-1;
    for(int j=0;j<rows;j++){
      const uint16_t *p=field+j*stride;
      int i=0;
      while(i<stride && p[i]<32)++i;
      if(i==stride)continue;
      if(i<l)l=i;
      if(j<t)t=j;
      b=j;
      i=stride-1;
      while(p[i]<32)--i;
      if(i>r)r=i;
    }
    if(r<l){x0=y0=0;x1=width;y1=height;return;}
    x0=limit(2*l-10,width);x1=limit(2*r+4,width);
    y0=limit(2*t-10,height);y1=limit(2*b+4,height);
  }
  uint8_t *depthPage(){return reinterpret_cast<uint8_t*>(field);}
  bool occupiedAt(int x,int y) const {
    return field[(2+x/2)*stride+2+(239-y)/2]>=iso;
  }
  void clear() { memset(field,0,rows*stride*sizeof(*field)); }
  void dab(float screenX,float screenY,float radius,int weight) {
    float x=239-screenY, y=screenX;
    x = x*0.5f + 2;
    y = y*0.5f + 2;
    float r = radius*0.5f;
    int x0 = limit(int(x-r),stride-1), x1 = limit(int(x+r+1),stride-1);
    int y0 = limit(int(y-r),rows-1), y1 = limit(int(y+r+1),rows-1);
    float scale = 1024.f / (r*r);
    int dx2[stride];
    for (int i = x0; i <= x1; ++i) dx2[i] = int(square(i-x)*scale);
    for (int j = y0; j <= y1; ++j) {
      int dy2 = int(square(j-y)*scale);
      auto *row = field + stride*j;
      for (int i = x0; i <= x1; ++i) {
        int d = dx2[i]+dy2;
        if (d < 1024) row[i] = limit(row[i]+((kernel[d]*weight) >> 14),65535);
      }
    }
  }

  // Relax sharp curvature at kernel joins before calculating normals.
  // Two sliding rows keep the cross stencil symmetric in both directions.
  void relax() {
    uint16_t last[stride];
    memcpy(last,field,sizeof(last));
    for(int j=1;j<rows-1;j++) {
      uint16_t *p=field+j*stride;
      int left=p[0];
      for(int i=1;i<stride-1;i++) {
        int center=p[i];
        int sum=last[i]+left+p[i+1]+p[stride+i];
        last[i]=left=center;
        p[i]=(center*4+sum+4)>>3;
      }
    }
  }

  void begin() {
    for (int i=0; i<=1024; ++i) {
      float a = 1 - i/1024.f;
      kernel[i] = int(16384*a*a*a);
    }
    for (int i=0; i<4096; ++i) {
      slope[i] = limit(int(1000.f/sqrtf(fmaxf(1, 16*i - iso + 36))), 96);
    }
    // Precompute a dark, reflective surface lit by two studio strips.
    for (int j=0; j<mapSize; ++j) {
      for (int i=0; i<mapSize; ++i) {
        float x = (i-64)/28.f, y = (j-64)/28.f;
        float z = 1.f/sqrtf(1+x*x+y*y);
        x *= z;
        y *= z;
        float a = 0.883f*x - 0.47f*y;
        float b = 0.47f*x + 0.883f*y;
        float rim = square(1-z);
        float key = expf(-square((a+0.13f)/0.40f)-square((b+0.52f)/0.132f));
        float line = expf(-square((a+0.1f)/0.36f)-square((b+0.665f)/0.036f));
        float fill = expf(-square((a-0.6f)/0.090f)-square((b-0.14f)/0.37f));
        float sky = expf(-square((b+0.49f)/0.37f));
        // Narrow grazing reflection and a dim opposing softbox help the
        // neck and the far side read as a single curved, oily surface.
        float edge = expf(-square((z-.41f)/.064f))*fmaxf(0,.5f+.6f*b-.37f*a);
        float bounce = expf(-square((a+.44f)/.23f)-square((b-.51f)/.16f));
        float light = 2+19*sky+207*key+139*line+123*fill+64*rim+70*edge+42*bounce;
        material[j*mapSize+i] = rgb(light+7*bounce,light+2+14*key+18*fill,light+5+17*sky+30*fill);
      }
    }
    for (int i=0; i<88; ++i) {
      for (int j=0; j<32; ++j) {
        float white = 254 - i*0.33f - j*1.42f;
        backdrop[i][j] = rgb(white+2, white+1, white-6+i*0.12f);
      }
    }
  }

  template<class Model>
  bool simulate(Model &model, float dt, const Sound &s, bool circle, bool drag, int x, int y) {
    return model.step(dt,s,circle,drag,x,y,field,stride,rows);
  }

private:
  // Each pixel uses a pair of adjacent columns. Interpolate central
  // differences before the normal lookup to keep the highlights smooth.
  inline uint16_t shade(int value, int dx, int dy, int bg, int shadow) const {
    if (value < iso-240) return backdrop[bg][limit(shadow>>5,31)];
    int scale = slope[value>>4];
    int u = limit(64-((dx*scale)>>9),127);
    int v = limit(64-((dy*scale)>>9),127);
    uint16_t color = material[v*128+u];
    // Approximate one pixel of area coverage even at steep edges.
    int edge=64+limit((abs(dx)+abs(dy))>>3,176);
    if(value>=iso+edge) return color;
    if(value<=iso-edge) return backdrop[bg][limit(shadow>>5,31)];
    uint16_t paper = backdrop[bg][limit(shadow>>5,31)];
    int alpha=16+((value-iso)*16)/edge;
    uint32_t p = __builtin_bswap16(paper), c = __builtin_bswap16(color);
    p = (p | (p<<16)) & 0x07e0f81f;
    c = (c | (c<<16)) & 0x07e0f81f;
    uint32_t out = ((p*(32-alpha)+c*alpha)>>5)&0x07e0f81f;
    return __builtin_bswap16(out | (out>>16));
  }
public:
#ifdef ESP32
  __attribute__((optimize("O3")))
#endif
  void render(int top, int count, uint16_t *out) const {
    for (int y=top; y<top+count; ++y) {
      auto p = field+(2+y/2)*stride+2;
      int next = (y & 1) ? stride : 0;
      int dy = y-125;
      for (int x=0; x<width; x+=2, ++p) {
        int dx = x-100;
        // Ordered dithering keeps the subtle background smooth on RGB565.
        static constexpr uint8_t grain[4][4] = {
          {0,12,3,15}, {18,6,21,9}, {4,16,1,13}, {22,10,19,7}
        };
        int bg = ((dx*dx + dy*dy) >> 10) + grain[y&3][(x>>1)&3];
        int val = (p[0]+p[next])>>1;
        int right = (p[1]+p[1+next])>>1;
        int sh = p[-stride-1];
        if (val<iso-240 && right<iso-240) {
          *out++ = backdrop[bg][limit(sh>>5,31)];
          *out++ = backdrop[bg][limit(p[-stride]>>5,31)];
          continue;
        }
        int gx = right - ((p[-1]+p[next-1])>>1);
        int gy = (p[stride]+p[stride+next]-p[-stride]-p[next-stride])>>1;
        int gx2 = ((p[2]+p[next+2])>>1)-val;
        int gy2 = (p[stride+1]+p[stride+next+1]-p[1-stride]-p[next-stride+1])>>1;
        *out++ = shade(val,gx,gy,bg,sh);
        *out++ = shade((val+right)>>1,(gx+gx2)>>1,(gy+gy2)>>1,bg,p[-stride]);
      }
    }
  }
};
