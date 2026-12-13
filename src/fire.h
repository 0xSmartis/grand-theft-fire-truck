#pragma once

#define FIRE_MAX 8

typedef struct {
  float x, z;
  float strength;  // 0..1, grows while it burns
  float age;       // seconds burning
  bool active;
} Fire;

void fires_init(void);
void fires_reset(void);
void fires_update(float dt, float truck_x,
                  float truck_z);  // call in the fixed physics step
void fires_draw(float camera_yaw, float time);

int fires_active_count(void);
const Fire* fires_get(int index);  // 0 .. FIRE_MAX-1, check ->active