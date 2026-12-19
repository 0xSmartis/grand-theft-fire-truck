#include "car.h"

#include <libdragon.h>
#include <math.h>
#include <string.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>

#include "beacon.h"
#include "globals.h"
#include "mathf.h"
#include "waypoints.h"

// --- Settings

#define CAR_SCALE 2.0f
#define CAR_SPEED 9.0f
#define CAR_TURN_RATE 2.0f  // turning circle = speed / rate = 4.5 m
// must be bigger than the turning circle, or a car can orbit a waypoint forever
#define CAR_REACH 5.0f

#define TRUCK_RADIUS 1.1f
#define TRUCK_SPACING 1.9f
#define CAR_RADIUS 1.05f
#define CAR_SPACING 1.6f
#define CRASH_STOP 1.0f
#define CRASH_DRAG 2.0f

// --- Colors

static const color_t paints[] = {
    {0xC8, 0x28, 0x20, 0xFF},  // red
    {0x28, 0x60, 0xC8, 0xFF},  // blue
    {0xE8, 0xB0, 0x20, 0xFF},  // yellow
    {0xE8, 0xE8, 0xE0, 0xFF},  // white
    {0x30, 0x88, 0x48, 0xFF},  // green
};
#define PAINT_COUNT (int)(sizeof paints / sizeof paints[0])

static const color_t police_paint = {0x20, 0x24, 0x2D, 0xFF};

static Car cars[CAR_COUNT];
static rspq_block_t* car_block;  // body + wheels
static rspq_block_t* police_block;
static Beacon beacon;
static T3DMat4FP* matrices;
static unsigned frame_idx;

// --- Logic

// the yaw that looks from the car to its target waypoint
static float yaw_to_target(const Car* c) {
  return atan2f(waypoints[c->target].x - c->x, waypoints[c->target].z - c->z);
}

void cars_reset(void) {
  for (int i = 0; i < CAR_COUNT; i++) {
    Car* c = &cars[i];
    *c = (Car){
        .x = waypoints[i].x,
        .z = waypoints[i].z,
        .target = (i + 1) % WAYPOINT_COUNT,
        .paint = i % PAINT_COUNT,
        .police = i == CAR_COUNT - 1,  // the last one is the police car
    };
    c->yaw = yaw_to_target(c);
  }
}

void cars_update(float dt) {
  for (int i = 0; i < CAR_COUNT; i++) {
    Car* c = &cars[i];
    if (c->stopped > 0.0f) {
      c->stopped -= dt;
      continue;
    }

    float dx = waypoints[c->target].x - c->x;
    float dz = waypoints[c->target].z - c->z;
    if (dx * dx + dz * dz < CAR_REACH * CAR_REACH)
      c->target = (c->target + 1) % WAYPOINT_COUNT;

    // steer towards it in little steps so corners become curves
    float turn = remainderf(yaw_to_target(c) - c->yaw, TAU);
    float max_turn = CAR_TURN_RATE * dt;
    c->yaw = remainderf(c->yaw + clampf(turn, -max_turn, max_turn), TAU);

    c->x += sinf(c->yaw) * CAR_SPEED * dt;
    c->z += cosf(c->yaw) * CAR_SPEED * dt;
  }
}

static bool push_car(Car* c, const Truck* t, float* hit_x, float* hit_z) {
  const float reach = TRUCK_RADIUS + CAR_RADIUS;
  float truck_sin = sinf(t->yaw), truck_cos = cosf(t->yaw);
  float car_sin = sinf(c->yaw), car_cos = cosf(c->yaw);
  bool hit = false;

  for (int i = -1; i <= 1; i++) {
    for (int j = -1; j <= 1; j++) {
      // from the truck's circle to the car's circle
      float dx = (c->x + car_sin * CAR_SPACING * j) -
                 (t->x + truck_sin * TRUCK_SPACING * i);
      float dz = (c->z + car_cos * CAR_SPACING * j) -
                 (t->z + truck_cos * TRUCK_SPACING * i);
      float dist = sqrtf(dx * dx + dz * dz);
      if (dist >= reach || dist < 0.001f) continue;

      *hit_x = dx / dist;
      *hit_z = dz / dist;
      c->x += *hit_x * (reach - dist);
      c->z += *hit_z * (reach - dist);
      hit = true;
    }
  }
  return hit;
}

void cars_collide(Truck* truck, float dt) {
  for (int i = 0; i < CAR_COUNT; i++) {
    float hit_x, hit_z;
    if (!push_car(&cars[i], truck, &hit_x, &hit_z)) continue;
    cars[i].stopped = CRASH_STOP;

    // only slow down when the truck drives towards the car
    float towards = sinf(truck->yaw) * hit_x + cosf(truck->yaw) * hit_z;
    if (towards * truck->speed > 0.0f)
      truck->speed -= truck->speed * CRASH_DRAG * dt;
  }
}

const Car* cars_get(int index) { return &cars[index]; }

// --- Rendering

static bool is_car_part(void* ud, const T3DObject* obj) {
  (void)ud;
  return strcmp(obj->name, "Bluelight") != 0 &&
         strcmp(obj->name, "Police_Markings") != 0;
}

// static bool is_marking(void* ud, const T3DObject* obj) {
//   (void)ud;
//   return strcmp(obj->name, "Police_Markings") == 0;
// }

static bool is_police_part(void* ud, const T3DObject* obj) {
  return !is_car_part(ud, obj);
}

void cars_init(void) {
  T3DModel* model = t3d_model_load("rom:/cars.t3dm");
  beacon_load(&beacon, "rom:/cars/car");
  T3DModelIter it = t3d_model_iter_create(model, T3D_CHUNK_TYPE_MATERIAL);
  while (t3d_model_iter_next(&it)) {
    if (strncmp(it.material->name, "police_", 7) != 0)
      it.material->setColorFlags &= ~0b001;  // bit 0 = primitive color
  }

  rspq_block_begin();
  t3d_model_draw_custom(model, (T3DModelDrawConf){.filterCb = is_car_part});
  car_block = rspq_block_end();

  rspq_block_begin();
  t3d_model_draw_custom(model,
                        (T3DModelDrawConf){.userData = &beacon,
                                           .filterCb = is_police_part,
                                           .dynTextureCb = beacon_tex_cb});
  police_block = rspq_block_end();

  matrices = malloc_uncached(sizeof(T3DMat4FP) * CAR_COUNT * FB_COUNT);
  cars_reset();
}

void cars_draw(float time) {
  T3DMat4FP* frame = &matrices[frame_idx * CAR_COUNT];
  frame_idx = (frame_idx + 1) % FB_COUNT;

  const float s = CAR_SCALE * MODEL_SCALE;
  for (int i = 0; i < CAR_COUNT; i++) {
    const Car* c = &cars[i];
    t3d_mat4fp_from_srt_euler(&frame[i], (float[3]){s, s, s},
                              (float[3]){0, -c->yaw, 0},
                              (float[3]){c->x, 0.1f, c->z});

    rdpq_set_prim_color(c->police ? police_paint : paints[c->paint]);
    t3d_matrix_push(&frame[i]);
    rspq_block_run(car_block);
    if (c->police) {
      beacon_show(&beacon, time, true);
      rspq_block_run(police_block);
    }
    t3d_matrix_pop(1);
  }
}