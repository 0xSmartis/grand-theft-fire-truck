#include "hydropump.h"

#include <libdragon.h>
#include <math.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>

#include "fire.h"
#include "globals.h"
#include "mathf.h"
#include "waypoints.h"

// --- Settings

// how far the cannon reaches
#define WATER_RANGE 14.0f
// strength  per second
#define WATER_POWER 0.6f
// must match TRUCK_SCALE
#define CANNON_SCALE 2.0f
// where the cannon sits on the truck
#define CANNON_Y 2.72f
#define CANNON_FWD -1.04f
// from the cannon's pivot to its tip
#define MUZZLE_Y 0.71f
#define MUZZLE_FWD 2.05f
#define CANNON_TURN_RATE 5.0f
// otherwise the water would leave the barrel sideways
#define CANNON_AIMED 0.15f
// where the stream hits the flame
#define WATER_IMPACT_Y 0.6f
// how much the stream bends upwards (peak lift = ARC / 4 m)
#define WATER_ARC 2.0f
// tank units per seconds
#define WATER_USE 15.0f
// tank units per second
#define WATER_REFILL 50.0f
// from the middle of the truck
#define HYDRANT_RANGE 6.0f

// --- Drawing

#define WATER_SECTIONS 4
#define WATER_VERTS (WATER_SECTIONS * 4 * 3)

typedef struct {
  float x, y, z;
} Point;

static Point cannon;
static float cannon_yaw;
static rspq_block_t* cannon_block;
static T3DMat4FP* cannon_matrices;
static unsigned cannon_frame;

static bool spraying;
static float water;
static Point start, end;
static T3DVertPacked* vert_buffers;
static T3DMat4FP* world_matrix;
static unsigned frame_idx;
static T3DVertPacked* verts;
static int vert_count;
static bool at_hydrant;

// --- Logic

void water_reset(void) {
  water = WATER_TANK;
  spraying = false;
}

float water_left(void) { return water; }

void water_refill(const Truck* truck, bool refill, float dt) {
  float dx = truck->x - HYDRANT_X;
  float dz = truck->z - HYDRANT_Z;
  at_hydrant = dx * dx + dz * dz < HYDRANT_RANGE * HYDRANT_RANGE;

  if (refill && at_hydrant)
    water = fminf(WATER_TANK, water + WATER_REFILL * dt);
}

bool water_at_hydrant(void) { return at_hydrant; }

void water_update(const Truck* truck, bool spray, float dt) {
  spraying = false;
  cannon = (Point){truck->x + sinf(truck->yaw) * CANNON_FWD, CANNON_Y,
                   truck->z + cosf(truck->yaw) * CANNON_FWD};

  int target = fires_nearest(cannon.x, cannon.z, WATER_RANGE);
  const Fire* f = target < 0 ? NULL : fires_get(target);

  float aim = f ? atan2f(f->x - cannon.x, f->z - cannon.z) : truck->yaw;
  float turn = remainderf(aim - cannon_yaw, TAU);
  float max_turn = CANNON_TURN_RATE * dt;
  cannon_yaw = remainderf(cannon_yaw + clampf(turn, -max_turn, max_turn), TAU);

  if (!spray || !f || fabsf(turn) > CANNON_AIMED) return;
  if (water <= 0.0f) return;

  start = (Point){cannon.x + sinf(cannon_yaw) * MUZZLE_FWD, cannon.y + MUZZLE_Y,
                  cannon.z + cosf(cannon_yaw) * MUZZLE_FWD};
  end = (Point){f->x, f->y + WATER_IMPACT_Y, f->z};
  spraying = true;
  water = fmaxf(0.0f, water - WATER_USE * dt);
  fires_extinguish(target, WATER_POWER * dt);
}

bool water_is_spraying(void) { return spraying; }

// --- Drawing

static void put_vertex(Point p, uint32_t color) {
  int16_t* pos = t3d_vertbuffer_get_pos(verts, vert_count);
  pos[0] = (int16_t)(p.x * VERTEX_SCALE);
  pos[1] = (int16_t)(p.y * VERTEX_SCALE);
  pos[2] = (int16_t)(p.z * VERTEX_SCALE);
  *t3d_vertbuffer_get_color(verts, vert_count) = color;
  vert_count++;
}

static void triangle(Point a, Point b, Point c, uint32_t bottom, uint32_t top) {
  put_vertex(a, bottom);
  put_vertex(b, bottom);
  put_vertex(c, top);
}

void water_init(void) {
  T3DModel* model = t3d_model_load("rom:/watercannon.t3dm");
  rspq_block_begin();
  t3d_model_draw(model);
  cannon_block = rspq_block_end();
  cannon_matrices = malloc_uncached(sizeof(T3DMat4FP) * FB_COUNT);
  vert_buffers =
      malloc_uncached(sizeof(T3DVertPacked) * (WATER_VERTS / 2) * FB_COUNT);
  world_matrix = malloc_uncached(sizeof(T3DMat4FP));
  assert(vert_buffers && world_matrix);
  t3d_mat4fp_from_srt_euler(world_matrix,
                            (float[3]){MODEL_SCALE, MODEL_SCALE, MODEL_SCALE},
                            (float[3]){0, 0, 0}, (float[3]){0, 0, 0});
  water_reset();
}

void cannon_draw(void) {
  T3DMat4FP* m = &cannon_matrices[cannon_frame];
  cannon_frame = (cannon_frame + 1) % FB_COUNT;

  const float s = CANNON_SCALE * MODEL_SCALE;
  // -yaw for the same reason as in firetruck_draw
  t3d_mat4fp_from_srt_euler(m, (float[3]){s, s, s},
                            (float[3]){0, -cannon_yaw, 0},
                            (float[3]){cannon.x, cannon.y, cannon.z});
  t3d_matrix_push(m);
  rspq_block_run(cannon_block);
  t3d_matrix_pop(1);
}

void water_draw(float time) {
  if (!spraying) return;
  float dx = end.x - start.x, dz = end.z - start.z;
  float len = sqrtf(dx * dx + dz * dz);
  if (len < 0.03f)
    return;  // edge-case: fire right under the cannon, nothing to draw

  verts = &vert_buffers[frame_idx * (WATER_VERTS / 2)];
  frame_idx = (frame_idx + 1) % FB_COUNT;
  vert_count = 0;

  // The stream is two ribbons along an arc, one lying flat (left/right edges)
  // and one standing up (high/low edges), so it looks solid from every side.
  Point last_l = {0}, last_r = {0}, last_hi = {0}, last_lo = {0};
  int flicker = (int)(time * 20.0f);

  /*
    cannon                                       fire
       s=0 ─── s=1 ───── s=2 ───── s=3 ────── s=4
        *        *         *         *          *
      (thin)        (arcs up in the middle)   (wide)
  */

  for (int s = 0; s <= WATER_SECTIONS; s++) {
    float p = (float)s / WATER_SECTIONS;  // 0 at the muzzle, 1 at the fire
    float r = 0.10f + 0.18f * p;          // the stream widens
    float y =
        start.y + (end.y - start.y) * p + WATER_ARC * p * (1.0f - p);  // arc
    float x = start.x + dx * p, z = start.z + dz * p;

    Point l = {x - dz / len * r, y, z + dx / len * r};
    Point rt = {x + dz / len * r, y, z - dx / len * r};
    Point hi = {x, y + r, z};
    Point lo = {x, y - r, z};

    if (s > 0) {
      // 💧 Water gun colors:
      // 0x56C8E8 -> darker blue
      // 0x99E9FA -> light blue
      // 0xBAF5FF -> pale blue
      // 0x4ABFEA -> blue
      // 0xECFCFF -> almost blueish white

      // Fake-flow: Every 3rd piece darker; the dark piece moves with time
      uint32_t ribbon = (flicker + s) % 3 == 0 ? 0x56C8E8FF : 0x99E9FAFF;

      triangle(last_l, last_r, l, ribbon, 0xBAF5FFFF);  // lying ribbon
      triangle(last_r, rt, l, ribbon, 0xBAF5FFFF);      // lying ribbon
      triangle(last_hi, last_lo, hi, 0x4ABFEAFF,
               0xECFCFFFF);                               // standing ribbon
      triangle(last_lo, lo, hi, 0x4ABFEAFF, 0xECFCFFFF);  // standing ribbon
    }

    last_l = l;
    last_r = rt;
    last_hi = hi;
    last_lo = lo;
  }

  rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
  t3d_state_set_drawflags(T3D_FLAG_SHADED | T3D_FLAG_DEPTH | T3D_FLAG_NO_LIGHT);
  t3d_matrix_push(world_matrix);
  t3d_vert_load(verts, 0, vert_count);  // 48 vertices fits in one load
  t3d_tri_draw_unindexed(0, vert_count / 3);
  t3d_tri_sync();
  t3d_matrix_pop(1);
}