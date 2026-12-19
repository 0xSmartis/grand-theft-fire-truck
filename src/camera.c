#include "camera.h"

#include <libdragon.h>
#include <math.h>
#include <t3d/t3dmath.h>

#include "globals.h"
#include "mathf.h"

void camera_init(Camera* c) {
  *c = (Camera){0};
  c->viewport = t3d_viewport_create_buffered(3);
}

void camera_follow(Camera* c, float x, float z, float yaw, float elapsed,
                   bool snap) {
  float follow = snap ? 1.0f : 1.0f - expf(-9.0f * elapsed);
  c->yaw += remainderf(yaw - c->yaw, TAU) * follow;
  float fx = sinf(c->yaw), fz = cosf(c->yaw);
  c->x += (x - fx * 13.0f - c->x) * follow;
  c->z += (z - fz * 13.0f - c->z) * follow;

  T3DVec3 eye = {{c->x, 11.6f, c->z}};
  T3DVec3 target = {{x + fx * 6.7f, 0.9f, z + fz * 6.7f}};
  t3d_viewport_set_projection(&c->viewport, T3D_DEG_TO_RAD(61.0f), 1.0f,
                              250.0f);
  t3d_viewport_look_at(&c->viewport, &eye, &target, &(T3DVec3){{0, 1, 0}});
}

void camera_attach(Camera* c) { t3d_viewport_attach(&c->viewport); }