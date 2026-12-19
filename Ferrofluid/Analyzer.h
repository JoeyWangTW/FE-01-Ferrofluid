#pragma once
#include <stdint.h>
#include <math.h>

struct Sound {
  float bass = 0, mids = 0, treble = 0, hit = 0;
  float rms = 0;
  float bands[10] = {};
};

// Each envelope follows local peaks, with a lower bound on the gain
// denominator so the mic's noise floor can't grow into a full-scale beat.
class Band {
  float peak = 0, mean = 0, level = 0, floor = 0;
public:
  float onset = 0;
  float update(float energy, float threshold) {
    float raw = sqrtf(energy);
    // Track persistent low-level noise conservatively. Keep the estimate
    // bounded so sustained music can never ratchet the gate up indefinitely.
    floor += (raw < floor ? 0.085f : 0.002f)*(fminf(raw,threshold*1.65f)-floor);
    float x = fmaxf(0, raw - fmaxf(0.78f*threshold,1.12f*floor));
    // Release more quickly following a loud passage or a bumped mic.
    peak = fmaxf(x, peak * (x < peak*0.22f ? 0.977f : 0.995f));
    float norm = x / fmaxf(peak, threshold * 6);
    onset = fminf(1, fmaxf(0, (norm - 1.32f * mean - 0.08f) * 1.65f));
    mean += 0.075f * (norm - mean);
    level += (norm > level ? 0.62f : 0.085f) * (norm - level);
    return level;
  }
};

class Analyzer {
  Band low, mid, high;
  float mid1 = 0, mid2 = 0;
  float dc = 0, lo1 = 0, lo2 = 0, hi1 = 0, hi2 = 0;
  float pulse = 0;
  int hold = 0;
public:
  static constexpr int rate = 16000, frames = 128;
  // Stereo slots, ES8311 drives the left one. One update every 8 ms.
  Sound process(const int16_t *samples, float gain=1) {
    float bass = 0, body = 0, air = 0, sum = 0;
    for (int i = 0; i < frames; ++i) {
      float value = samples[2*i];
      dc += 0.012f * (value - dc);
      float x = value - dc;
      // Cascaded one-pole crossovers near 200 Hz and 2 kHz.
      lo1 += 0.076f * (x - lo1);
      lo2 += 0.076f * (lo1 - lo2);
      hi1 += 0.544f * (x - hi1);
      hi2 += 0.544f * (hi1 - hi2);
      mid1 += 0.544f * (x - 2*lo1 + lo2 - mid1);
      mid2 += 0.544f * (mid1 - mid2);
      float m = mid2;
      float h = x - 2*hi1 + hi2;
      bass += lo2 * lo2;
      body += m*m;
      air += h*h;
      sum += x*x;
    }
    Sound s;
    s.rms = sqrtf(sum / frames);
    float scale=gain*gain/frames;
    s.bass = low.update(bass * scale, 20);
    s.mids = mid.update(body * scale, 5.6f);
    s.treble = high.update(air * scale, 2);
    pulse *= 0.926f;
    float attack = fmaxf(low.onset, 0.65f * mid.onset);
    if (hold > 0) {
      --hold;
      // Follow the first 24 ms of the attack before locking out retriggers.
      if (hold >= 11) pulse = fmaxf(pulse, attack);
    }
    if (attack > 0.25f && !hold) {
      pulse = attack;
      hold = 14;
    }
    s.hit = pulse;
    return s;
  }
};
