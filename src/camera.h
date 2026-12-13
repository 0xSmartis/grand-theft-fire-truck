#pragma once
#include <t3d/t3d.h>

typedef struct {
  T3DViewport viewport;
  float x, z, yaw;
} Camera;

void camera_init(Camera* c);
void camera_follow(Camera* c, float x, float z, float yaw, float elapsed,
                   bool snap);
void camera_attach(Camera* c);