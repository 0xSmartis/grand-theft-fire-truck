#include "firetruck.h"

#include <libdragon.h>
#include <math.h>
#include <string.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>

#include "beacon.h"
#include "globals.h"
#include "mathf.h"
#include "road.h"
#include "waypoints.h"

#define TRUCK_SCALE 2.0f

static rspq_block_t* block;
static T3DMat4FP* matrices;
static unsigned frameIdx;
static Beacon beacon;

// --- Physics

void truck_reset(Truck* t) {
  *t = (Truck){
      .x = CITY_START_X,
      .z = CITY_START_Z,
      .yaw = TAU * 0.25f,
      .speed = 0.0f,
  };
}

static bool try_move(Truck* t, float yaw, float distance) {
  float s = sinf(yaw);
  float c = cosf(yaw);

  float x = t->x + s * distance;
  float z = t->z + c * distance;

  if (!road_clear(x, z, s, c)) return false;

  t->x = x;
  t->z = z;
  t->yaw = yaw;

  return true;
}

void truck_step(Truck* t, TruckInput in) {
  float target = in.throttle ? 17.0f : 0.0f;
  float accel = in.throttle ? 12.0f : 8.0f;
  if (in.brake) {
    target = -6.5f;
    accel = t->speed > 0.0f ? 31.0f : 12.0f;
  }
  float s = accel * TRUCK_STEP_SECONDS;
  t->speed += clampf(target - t->speed, -s, s);

  float speed = fabsf(t->speed);
  float rate = clampf(speed / 5.0f, 0.25f, 1.0f) * 2.65f;
  rate *= 1.0f - 0.15f * clampf((speed - 5.0f) / 12.0f, 0.0f, 1.0f);
  if (t->speed < 0.0f) rate = -rate;
  float yaw = remainderf(
      t->yaw - clampf(in.steer, -1, 1) * rate * TRUCK_STEP_SECONDS, TAU);

  float d = t->speed * TRUCK_STEP_SECONDS;

  if (try_move(t, yaw, d)) return;

  if (yaw != t->yaw && try_move(t, t->yaw, d)) return;
  t->speed = 0.0f;

  try_move(t, yaw, 0.0f);
}

// --- Rendering

static bool skip_open_parts(void* ud, const T3DObject* obj) {
  (void)ud;
  return !(obj->name &&
           strstr(obj->name, "Open"));  // hide "Firetruck Open Door"
}

// --- Setup

void firetruck_init(void) {
  beacon_load(&beacon, "rom:/firetruck/firetruck");

  T3DModel* model = t3d_model_load("rom:/firetruck.t3dm");
  rspq_block_begin();
  t3d_model_draw_custom(model,
                        (T3DModelDrawConf){.userData = &beacon,
                                           .filterCb = skip_open_parts,
                                           .dynTextureCb = beacon_tex_cb});
  block = rspq_block_end();
  matrices = malloc_uncached(sizeof(T3DMat4FP) * FB_COUNT);
}

void firetruck_draw(const Truck* t, float time, bool lights) {
  T3DMat4FP* m = &matrices[frameIdx];
  frameIdx = (frameIdx + 1) % FB_COUNT;

  const float s = TRUCK_SCALE / VERTEX_SCALE;
  // tiny3d's Euler helper turns +Z toward -X for positive yaw, hence -yaw
  t3d_mat4fp_from_srt_euler(m, (float[3]){s, s, s}, (float[3]){0, -t->yaw, 0},
                            (float[3]){t->x, 0.02f, t->z});

  beacon_show(&beacon, time, lights);

  t3d_matrix_push(m);
  rspq_block_run(block);
  t3d_matrix_pop(1);
}
