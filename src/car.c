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
// a road is 2 Blender units wide, so this is the middle of the right half
#define LANE_OFFSET (0.5f * CITY_SCALE)

#define TRUCK_RADIUS 1.1f
#define TRUCK_SPACING 1.9f
#define CAR_RADIUS 1.05f
#define CAR_SPACING 1.6f
#define CRASH_STOP 1.0f
#define CRASH_DRAG 2.0f
#define CRASH_FRONT 0.7f
#define RAM_SPEED 4.0f

static struct {
  float x, z;
} lane[WAYPOINT_COUNT];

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

static void build_lane(void) {
  for (int i = 0; i < WAYPOINT_COUNT; i++) {
    int prev = (i + WAYPOINT_COUNT - 1) % WAYPOINT_COUNT;
    int next = (i + 1) % WAYPOINT_COUNT;

    float in_x = waypoints[i].x - waypoints[prev].x;
    float in_z = waypoints[i].z - waypoints[prev].z;
    float out_x = waypoints[next].x - waypoints[i].x;
    float out_z = waypoints[next].z - waypoints[i].z;
    float in_len = sqrtf(in_x * in_x + in_z * in_z);
    float out_len = sqrtf(out_x * out_x + out_z * out_z);

    // in a corner it has to be right of both roads
    float x = -in_z / in_len - out_z / out_len;
    float z = in_x / in_len + out_x / out_len;

    // a U-turn has no right side, and would divide by 0
    float len2 = fmaxf(x * x + z * z, 1.0f);
    lane[i].x = waypoints[i].x + x * 2.0f / len2 * LANE_OFFSET;
    lane[i].z = waypoints[i].z + z * 2.0f / len2 * LANE_OFFSET;
  }
}

// the yaw that looks from the car to its target waypoint
static float yaw_to_target(const Car* c) {
  return atan2f(lane[c->target].x - c->x, lane[c->target].z - c->z);
}

void cars_reset(void) {
  for (int i = 0; i < CAR_COUNT; i++) {
    Car* c = &cars[i];
    *c = (Car){
        .x = lane[i].x,
        .z = lane[i].z,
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

    float dx = lane[c->target].x - c->x;
    float dz = lane[c->target].z - c->z;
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

// anything a car can bump into: a row of three circles
typedef struct {
  float x, z, yaw, radius, spacing;
} Body;

static Body car_body(const Car* c) {
  return (Body){c->x, c->z, c->yaw, CAR_RADIUS, CAR_SPACING};
}

// pushes the car out of the other body, returns true if they touched
// share: 1 = all the way, 0.5 = half, the other one has to do the rest
static bool push_car(Car* c, Body o, float share, float* hit_x, float* hit_z) {
  const float reach = o.radius + CAR_RADIUS;
  float other_sin = sinf(o.yaw), other_cos = cosf(o.yaw);
  float car_sin = sinf(c->yaw), car_cos = cosf(c->yaw);
  bool hit = false;

  for (int i = -1; i <= 1; i++) {
    for (int j = -1; j <= 1; j++) {
      // from the other one's circle to the car's circle
      float dx = (c->x + car_sin * CAR_SPACING * j) -
                 (o.x + other_sin * o.spacing * i);
      float dz = (c->z + car_cos * CAR_SPACING * j) -
                 (o.z + other_cos * o.spacing * i);
      float dist = sqrtf(dx * dx + dz * dz);
      if (dist >= reach || dist < 0.001f) continue;

      *hit_x = dx / dist;
      *hit_z = dz / dist;
      c->x += *hit_x * (reach - dist) * share;
      c->z += *hit_z * (reach - dist) * share;
      hit = true;
    }
  }
  return hit;
}

static float facing(const Car* c, float x, float z) {
  return sinf(c->yaw) * x + cosf(c->yaw) * z;
}

static void collide_with_cars(void) {
  for (int i = 0; i < CAR_COUNT; i++) {
    for (int j = i + 1; j < CAR_COUNT; j++) {
      Car *a = &cars[i], *b = &cars[j];
      float hit_x, hit_z;  // points from a to b
      if (!push_car(b, car_body(a), 0.5f, &hit_x, &hit_z)) continue;

      // the one that hits with its front waits, scraping sides only pushes
      if (facing(a, hit_x, hit_z) > CRASH_FRONT)
        a->stopped = CRASH_STOP;
      else if (facing(b, -hit_x, -hit_z) > CRASH_FRONT)
        b->stopped = CRASH_STOP;

      push_car(a, car_body(b), 1.0f, &hit_x, &hit_z);
    }
  }
}

static bool collide_with_truck(Truck* truck, float dt) {
  Body body = {truck->x, truck->z, truck->yaw, TRUCK_RADIUS, TRUCK_SPACING};
  bool rammed = false;

  for (int i = 0; i < CAR_COUNT; i++) {
    float hit_x, hit_z;
    if (!push_car(&cars[i], body, 1.0f, &hit_x, &hit_z)) continue;
    cars[i].stopped = CRASH_STOP;

    // only slow down when the truck drives towards the car
    float towards = sinf(truck->yaw) * hit_x + cosf(truck->yaw) * hit_z;
    if (towards * truck->speed > RAM_SPEED) rammed = true;
    if (towards * truck->speed > 0.0f)
      truck->speed -= truck->speed * CRASH_DRAG * dt;
  }

  return rammed;
}

bool cars_collide(Truck* truck, float dt) {
  collide_with_cars();
  return collide_with_truck(truck, dt);
}

const Car* cars_get(int index) { return &cars[index]; }

// --- Rendering

static bool is_car_part(void* ud, const T3DObject* obj) {
  (void)ud;
  return strcmp(obj->name, "Bluelight") != 0 &&
         strcmp(obj->name, "Police_Markings") != 0;
}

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

  build_lane();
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