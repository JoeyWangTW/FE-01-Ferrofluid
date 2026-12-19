#pragma once
#include "Analyzer.h"

// Seeded once per boot. Preview and tests pass a fixed seed for reproducibility.
struct Dice {
  uint32_t state = 53163;
  uint32_t next() {
    state ^= state<<13;
    state ^= state>>17;
    state ^= state<<5;
    return state;
  }
  float range(float a, float b) {
    return a+(b-a)*float(next()>>8)/16777216.f;
  }
};

// Integrate short time steps even when a large frame was transferred.
struct Spring {
  float pos=0, speed=0;
  float follow(float target,float dt,float stiffness,float damping) {
    int count=1+int(dt*120);
    float h=dt/count;
    for(int i=0;i<count;++i) {
      speed+=h*(stiffness*(target-pos)-damping*speed);
      pos+=h*speed;
    }
    return pos;
  }
};
