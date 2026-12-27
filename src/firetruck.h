#pragma once

typedef struct {
  float steer;
  bool throttle, brake;
} TruckInput;
typedef struct {
  float x, z, yaw, speed;
} Truck;

void truck_reset(Truck* t);
void truck_step(Truck* t, TruckInput in, float dt);

void firetruck_init(void);  // loads rom:/firetruck.t3dm
void firetruck_draw(const Truck* t, float time, bool lights);