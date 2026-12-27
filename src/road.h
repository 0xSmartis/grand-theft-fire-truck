#pragma once

#include <math.h>
#include <stdbool.h>

#include "globals.h"

/* The city is on purpose grid-based, for faking the collision colliders.
 */

static inline bool road_clear(float x, float z, float s, float c) {
  // Pavement blocks in Blender units
  // Center X, Center Z, Half Width, Half Depth
  static const struct {
    float x, z, w, d;
  } blocks[] = {
      {-4, -4, 3, 3},
      {4, -4, 3, 3},
      {-5, 3.5f, 2, 3.5f},
      {3, 4, 4, 3},
  };

  // Firetruck half width and half length
  const float w = 1.25f;
  const float l = 3.10f;

  float a = fabsf(s);
  float b = fabsf(c);

  float ex = w * b + l * a;
  float ez = w * a + l * b;

  float edge = 9.0f * CITY_SCALE;

  if (fabsf(x) + ex > edge || fabsf(z) + ez > edge) return false;

  for (unsigned i = 0; i < sizeof blocks / sizeof blocks[0]; i++) {
    float dx = x - blocks[i].x * CITY_SCALE;
    float dz = z - blocks[i].z * CITY_SCALE;

    float bw = blocks[i].w * CITY_SCALE;
    float bd = blocks[i].d * CITY_SCALE;

    if (fabsf(dx) >= bw + ex) continue;
    if (fabsf(dz) >= bd + ez) continue;

    if (fabsf(dx * c - dz * s) >= w + bw * b + bd * a) continue;

    if (fabsf(dx * s + dz * c) >= l + bw * a + bd * b) continue;

    // Bonk!
    return false;
  }

  return true;
}