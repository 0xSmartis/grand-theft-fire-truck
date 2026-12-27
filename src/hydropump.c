#include "hydropump.h"

#include <libdragon.h>
#include <math.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>

#include "fire.h"
#include "globals.h"

// --- Settings

// how far the cannon reaches
#define WATER_RANGE 14.0f
// strength  per second
#define WATER_POWER 0.6f
// height of the cannon tip (firetruck is drawn 2x)
#define WATER_MUZZLE_Y 2.7f
// cannon position along the truck (+= towards the front)
#define WATER_MUZZLE_FWD 0.0f
// where the stream hits the flame
#define WATER_IMPACT_Y 0.6f
// how much the stream bends upwards (peak lift = ARC / 4 m)
#define WATER_ARC 2.0f

// --- Drawing

#define WATER_SECTIONS 4
#define WATER_VERTS (WATER_SECTIONS * 4 * 3)

typedef struct {
  float x, y, z;
} Point;

static bool spraying;
static Point start, end;
static T3DVertPacked* vert_buffers;
static T3DMat4FP* world_matrix;
static unsigned frame_idx;
static T3DVertPacked* verts;
static int vert_count;

// --- Logic

void water_update(const Truck* truck, bool spray, float dt) {
  spraying = false;
  start =
      (Point){truck->x + sinf(truck->yaw) * WATER_MUZZLE_FWD, WATER_MUZZLE_Y,
              truck->z + cosf(truck->yaw) * WATER_MUZZLE_FWD};
  if (!spray) return;

  int target = fires_nearest(start.x, start.z, WATER_RANGE);
  if (target < 0) return;  // nothing in range

  const Fire* f = fires_get(target);
  end = (Point){f->x, f->y + WATER_IMPACT_Y, f->z};
  spraying = true;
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
  vert_buffers =
      malloc_uncached(sizeof(T3DVertPacked) * (WATER_VERTS / 2) * FB_COUNT);
  world_matrix = malloc_uncached(sizeof(T3DMat4FP));
  assert(vert_buffers && world_matrix);
  t3d_mat4fp_from_srt_euler(world_matrix,
                            (float[3]){MODEL_SCALE, MODEL_SCALE, MODEL_SCALE},
                            (float[3]){0, 0, 0}, (float[3]){0, 0, 0});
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