#include "roadblock.h"

#include <libdragon.h>
#include <math.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>

#include "globals.h"
#include "mathf.h"
#include "waypoints.h"

// --- Settings

// must match the model: Blender size * CITY_SCALE
#define HALF_X 0.92f
#define HALF_Y 0.92f
#define HALF_Z 1.42f

// must match road.h
#define TRUCK_HALF_W 1.25f
#define TRUCK_HALF_L 3.10f
#define TRUCK_HEIGHT 2.5f

#define HIT_RADIUS 0.90f
#define HIT_SPACING 0.52f

#define GRAVITY 18.0f
#define KICK_MIN 2.0f
#define KICK_FORWARD 1.2f
#define KICK_UP 0.45f
#define KICK_SPIN 0.35f
#define TRUCK_SLOWDOWN 0.85f

#define BOUNCE 0.3f
#define FRICTION 0.5f
#define INERTIA 0.8f
#define SLEEP_SPEED 0.8f
#define SLEEP_TIME 0.4f

typedef struct {
  T3DVec3 pos;  // the center, because that's what it tumbles around
  T3DVec3 vel;
  T3DVec3 spin;
  T3DQuat rot;
  float calm;
  bool awake;
} Roadblock;

static Roadblock signs[ROADBLOCK_COUNT];
static rspq_block_t* block;
static T3DMat4FP* matrices;
static unsigned frame_idx;

// --- Math

static void add_scaled(T3DVec3* v, T3DVec3 d, float s) {
  for (int i = 0; i < 3; i++) v->v[i] += d.v[i] * s;
}

static T3DVec3 rotate(const T3DQuat* q, T3DVec3 v) {
  T3DVec3 axis = {{q->v[0], q->v[1], q->v[2]}}, t, u;
  t3d_vec3_cross(&t, &axis, &v);
  t3d_vec3_scale(&t, &t, 2.0f);
  t3d_vec3_cross(&u, &axis, &t);
  add_scaled(&v, t, q->v[3]);
  add_scaled(&v, u, 1.0f);
  return v;
}

// --- Physics

void roadblocks_reset(void) {
  for (int i = 0; i < ROADBLOCK_COUNT; i++) {
    signs[i] = (Roadblock){.pos = {{roadblocks[i].x, HALF_Y, roadblocks[i].z}}};
    t3d_quat_from_rotation(&signs[i].rot, (float[3]){0, 1, 0},
                           roadblocks[i].yaw);
  }
}

static void push_corner(Roadblock* r, T3DVec3 arm, T3DVec3 dir, float power) {
  T3DVec3 torque;
  t3d_vec3_cross(&torque, &arm, &dir);
  add_scaled(&r->vel, dir, power);
  add_scaled(&r->spin, torque, power / INERTIA);
}

static float corner_weight(T3DVec3 arm, T3DVec3 dir) {
  T3DVec3 torque;
  t3d_vec3_cross(&torque, &arm, &dir);
  return 1.0f / (1.0f + t3d_vec3_len2(&torque) / INERTIA);
}

static T3DVec3 corner_speed(const Roadblock* r, T3DVec3 arm) {
  T3DVec3 v;
  t3d_vec3_cross(&v, &r->spin, &arm);
  add_scaled(&v, r->vel, 1.0f);
  return v;
}

static int hit_ground(Roadblock* r) {
  const T3DVec3 up = {{0, 1, 0}};
  float deepest = 0.0f;
  int touching = 0;

  for (int i = 0; i < 8; i++) {
    T3DVec3 arm = rotate(
        &r->rot, (T3DVec3){{i & 1 ? HALF_X : -HALF_X, i & 2 ? HALF_Y : -HALF_Y,
                            i & 4 ? HALF_Z : -HALF_Z}});
    float height = r->pos.v[1] + arm.v[1];
    if (height < 0.05f) touching++;
    if (height >= 0.0f) continue;
    deepest = fminf(deepest, height);

    T3DVec3 v = corner_speed(r, arm);
    if (v.v[1] >= 0.0f) continue;

    // gravity causes tiny hits every step, bouncing those would never settle
    float bounce = v.v[1] < -1.0f ? BOUNCE : 0.0f;
    float power = -v.v[1] * (1.0f + bounce) * corner_weight(arm, up);
    push_corner(r, arm, up, power);

    v = corner_speed(r, arm);
    T3DVec3 slide = {{v.v[0], 0, v.v[2]}};
    float speed = t3d_vec3_len(&slide);
    if (speed < 0.001f) continue;
    t3d_vec3_scale(&slide, &slide, 1.0f / speed);
    float grip = fminf(speed * corner_weight(arm, slide), power * FRICTION);
    push_corner(r, arm, slide, -grip);
  }
  r->pos.v[1] -= deepest;
  return touching;
}

static void move(Roadblock* r, float dt) {
  r->vel.v[1] -= GRAVITY * dt;
  add_scaled(&r->pos, r->vel, dt);

  r->pos.v[0] = clampf(r->pos.v[0], -WORLD_HALF_SIZE, WORLD_HALF_SIZE);
  r->pos.v[2] = clampf(r->pos.v[2], -WORLD_HALF_SIZE, WORLD_HALF_SIZE);

  float rate = t3d_vec3_len(&r->spin);
  if (rate > 0.001f) {
    T3DVec3 axis = r->spin;
    t3d_vec3_scale(&axis, &axis, 1.0f / rate);
    T3DQuat turn, old = r->rot;
    t3d_quat_from_rotation(&turn, axis.v, rate * dt);
    t3d_quat_mul(&r->rot, &turn, &old);
    t3d_quat_normalize(&r->rot);
  }

  int touching = hit_ground(r);

  // with fewer than 3 corners it could freeze while balancing on an edge
  bool resting = touching >= 3 && t3d_vec3_len(&r->vel) + rate < SLEEP_SPEED;
  r->calm = resting ? r->calm + dt : 0.0f;
  if (r->calm > SLEEP_TIME) r->awake = false;
}

static void hit_truck(Roadblock* r, Truck* t) {
  if (r->pos.v[1] - HALF_Y > TRUCK_HEIGHT) return;

  float s = sinf(t->yaw), c = cosf(t->yaw);
  T3DVec3 along = rotate(&r->rot, (T3DVec3){{0, 0, 1}});

  for (int i = -1; i <= 1; i++) {
    float dx = r->pos.v[0] + along.v[0] * HIT_SPACING * i - t->x;
    float dz = r->pos.v[2] + along.v[2] * HIT_SPACING * i - t->z;

    float side = clampf(dx * c - dz * s, -TRUCK_HALF_W, TRUCK_HALF_W);
    float front = clampf(dx * s + dz * c, -TRUCK_HALF_L, TRUCK_HALF_L);
    dx -= side * c + front * s;
    dz -= -side * s + front * c;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist >= HIT_RADIUS) continue;

    // dist is 0 when the sign lands inside the truck, and dividing by it
    // would crash the N64
    float dir = t->speed < 0.0f ? -1.0f : 1.0f;
    T3DVec3 away = {{s * dir, 0, c * dir}};
    if (dist > 0.001f) away = (T3DVec3){{dx / dist, 0, dz / dist}};
    add_scaled(&r->pos, away, HIT_RADIUS - dist);
    r->awake = true;
    r->calm = 0.0f;

    float truck_speed = (s * away.v[0] + c * away.v[2]) * t->speed;
    float impact = truck_speed - t3d_vec3_dot(&r->vel, &away);
    if (impact <= 0.0f) continue;
    if (impact < KICK_MIN) {
      add_scaled(&r->vel, away, impact);
      continue;
    }

    add_scaled(&r->vel, away, impact * KICK_FORWARD);
    r->vel.v[1] += impact * KICK_UP;
    // up x away, so it tumbles away from the truck and not towards it
    r->spin =
        (T3DVec3){{away.v[2] * impact * KICK_SPIN, randf(-0.2f, 0.2f) * impact,
                   -away.v[0] * impact * KICK_SPIN}};
    t->speed *= TRUCK_SLOWDOWN;
  }
}

void roadblocks_update(Truck* truck, float dt) {
  for (int i = 0; i < ROADBLOCK_COUNT; i++) {
    hit_truck(&signs[i], truck);
    if (signs[i].awake) move(&signs[i], dt);
  }
}

// --- Rendering

void roadblocks_init(void) {
  T3DModel* model = t3d_model_load("rom:/roadblocksign.t3dm");
  rspq_block_begin();
  t3d_model_draw(model);
  block = rspq_block_end();

  matrices = malloc_uncached(sizeof(T3DMat4FP) * ROADBLOCK_COUNT * FB_COUNT);
  roadblocks_reset();
}

void roadblocks_draw(void) {
  T3DMat4FP* frame = &matrices[frame_idx * ROADBLOCK_COUNT];
  frame_idx = (frame_idx + 1) % FB_COUNT;

  const float s = CITY_SCALE * MODEL_SCALE;
  rdpq_set_prim_color(RGBA32(255, 255, 255, 255));

  for (int i = 0; i < ROADBLOCK_COUNT; i++) {
    const Roadblock* r = &signs[i];
    // the model's origin is at its feet, but pos is the center
    T3DVec3 feet = rotate(&r->rot, (T3DVec3){{0, -HALF_Y, 0}});
    add_scaled(&feet, r->pos, 1.0f);

    t3d_mat4fp_from_srt(&frame[i], (float[3]){s, s, s}, r->rot.v, feet.v);
    t3d_matrix_push(&frame[i]);
    rspq_block_run(block);
    t3d_matrix_pop(1);
  }
}