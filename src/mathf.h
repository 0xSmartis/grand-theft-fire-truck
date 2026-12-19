#pragma once
#include <stdlib.h>

// whats better then one pie? 2PI
#define TAU 6.2831853f

static inline float clampf(float v, float lo, float hi) {
  return v < lo ? lo : v > hi ? hi : v;
}

static inline float randf(float lo, float hi) {
  return lo + (hi - lo) * ((float)rand() / (float)RAND_MAX);
}