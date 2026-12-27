#pragma once

#include <math.h>
#include <stdbool.h>

#include "globals.h"

/* The city is on purpose grid-based, for faking the collision colliders.
 */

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

typedef struct {
  float x, z;
} Push;

static inline Push road_push(float x, float z, float s, float c) {
  // Firetruck half width and half length
  const float w = 1.25f;
  const float l = 3.10f;

  // without a little tolerance, rounding errors would count as touching
  const float skin = 0.001f;

  float a = fabsf(s);
  float b = fabsf(c);

  float ex = w * b + l * a;
  float ez = w * a + l * b;

  float edge = 9.0f * CITY_SCALE;

  float out_x = fabsf(x) + ex - edge;
  float out_z = fabsf(z) + ez - edge;
  if (out_x > skin) return (Push){-copysignf(out_x, x), 0};
  if (out_z > skin) return (Push){0, -copysignf(out_z, z)};

  for (unsigned i = 0; i < sizeof blocks / sizeof blocks[0]; i++) {
    float dx = x - blocks[i].x * CITY_SCALE;
    float dz = z - blocks[i].z * CITY_SCALE;

    float bw = blocks[i].w * CITY_SCALE;
    float bd = blocks[i].d * CITY_SCALE;

    float side = dx * c - dz * s;
    float front = dx * s + dz * c;

    float deep_x = bw + ex - fabsf(dx);
    float deep_z = bd + ez - fabsf(dz);
    float deep_side = w + bw * b + bd * a - fabsf(side);
    float deep_front = l + bw * a + bd * b - fabsf(front);

    // the shallowest direction is the wall it came through
    float deep = fminf(fminf(deep_x, deep_z), fminf(deep_side, deep_front));
    if (deep <= skin) continue;

    if (deep == deep_x) return (Push){copysignf(deep, dx), 0};
    if (deep == deep_z) return (Push){0, copysignf(deep, dz)};
    if (deep == deep_side) {
      deep = copysignf(deep, side);
      return (Push){c * deep, -s * deep};
    }
    deep = copysignf(deep, front);
    return (Push){s * deep, c * deep};
  }

  return (Push){0, 0};
}
