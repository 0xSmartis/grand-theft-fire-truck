#include "fire.h"

#include <libdragon.h>
#include <math.h>
#include <stdlib.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>

#include "globals.h"

// --- Tuning

#define FIRE_FIRST_SPAWN 3.0f    // seconds until the first fire
#define FIRE_SPAWN_EVERY 8.0f    // seconds between new fires
#define FIRE_GROW_TIME 20.0f     // seconds from spark to full size
#define FIRE_MIN_DISTANCE 20.0f  // never start a fire right next to the truck

// --- Drawing

#define FIRE_TRIS 3
#define FIRE_VERTS (FIRE_MAX * FIRE_TRIS * 3)  // 72, even
// vertices per load: multiple of 3, even, fits tiny3d's vertex cache
#define FIRE_BATCH 48

typedef struct {
  float x, y, z;
} Point;

static Fire fires[FIRE_MAX];
static float spawn_timer;

static T3DVertPacked* vert_buffers;  // FB_COUNT buffers, one per framebuffer
static T3DMat4FP* world_matrix;
static unsigned frame_idx;

// --- logic

static float randf(float lo, float hi) {
  return lo + (hi - lo) * ((float)rand() / (float)RAND_MAX);
}

void fires_reset(void) {
  memset(fires, 0, sizeof fires);
  spawn_timer = FIRE_FIRST_SPAWN;
}

static void start_fire(float truck_x, float truck_z) {
  for (int i = 0; i < FIRE_MAX; i++) {
    if (fires[i].active) continue;
    for (int tries = 0; tries < 10; tries++) {
      float x = randf(-WORLD_LIMIT, WORLD_LIMIT);
      float z = randf(-WORLD_LIMIT, WORLD_LIMIT);
      float dx = x - truck_x, dz = z - truck_z;
      if (dx * dx + dz * dz < FIRE_MIN_DISTANCE * FIRE_MIN_DISTANCE) continue;
      fires[i] = (Fire){.x = x, .z = z, .strength = 0.1f, .active = true};
      return;
    }
    return;  // no free spot found this time
  }
}

void fires_update(float dt, float truck_x, float truck_z) {
  spawn_timer -= dt;
  if (spawn_timer <= 0.0f) {
    start_fire(truck_x, truck_z);
    spawn_timer += FIRE_SPAWN_EVERY;
  }
  for (int i = 0; i < FIRE_MAX; i++) {
    Fire* f = &fires[i];
    if (!f->active) continue;
    f->age += dt;
    f->strength = fminf(1.0f, f->strength + dt / FIRE_GROW_TIME);
  }
}

int fires_active_count(void) {
  int n = 0;
  for (int i = 0; i < FIRE_MAX; i++) n += fires[i].active;
  return n;
}

const Fire* fires_get(int index) { return &fires[index]; }

int fires_nearest(float x, float z, float max_dist) {
  int best = -1;
  float best_sq = max_dist * max_dist;
  for (int i = 0; i < FIRE_MAX; i++) {
    if (!fires[i].active) continue;
    float dx = fires[i].x - x, dz = fires[i].z - z;
    float d_sq =
        dx * dx +
        dz * dz;  // already squared distance, no sqrtf needed to compare
    if (d_sq < best_sq) {
      best_sq = d_sq;
      best = i;
    }
  }
  return best;
}

bool fires_extinguish(int index, float amount) {
  Fire* f = &fires[index];
  if (!f->active) return false;
  f->strength -= amount;
  if (f->strength > 0.0f) return false;
  *f = (Fire){0};  // fire out: clear the slot so a new fire can use it
  return true;
}

// --- drawing

static T3DVertPacked* verts;
static int vert_count;
static float cam_sin, cam_cos;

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

// A point `across` to the side and `up` from the centre
// like in the plane facing the camera
// todo: moving?
static Point billboard(Point c, float across, float up) {
  return (Point){c.x - cam_cos * across, c.y + up, c.z + cam_sin * across};
}

static void add_flame(const Fire* f, int index, float time) {
  float phase = time * 13.0f + index * 1.7f;  // each fire flickers out of step
  float height = 0.9f + 2.4f * f->strength;
  float width = 0.36f + 0.75f * f->strength;
  float sway = sinf(phase) * 0.23f;

  Point base = {f->x, 0.12f, f->z};
  Point left = billboard(base, -width, 0);
  Point right = billboard(base, width, 0);
  Point mid = billboard(base, sway, height * 0.61f);

  // Drawing the triangles:
  /*
                T2 (right tip, tallest)
   T1        /|
   (left    / |
    tip)   /  |
     \    /   |
      \  /    |
       mid ---+
      /   \   |
     /     \  |
    /       \ |
  left ----- right
  */

  // 🔥🔥🔥
  // 0xD83616 -> dark orange-red
  // 0xFFAD2C -> orange-yellow
  // 0xF4571A -> orange
  // 0xFFBD37 -Y yellow
  // 0xE8461A -> red-orange
  // 0xFFD24A -> light yellow

  triangle(left, right, mid, 0xD83616FF, 0xFFAD2CFF);  // flame body
  triangle(left, mid, billboard(base, -width * 0.78f + sway, height * 0.87f),
           0xF4571AFF, 0xFFBD37FF);  // left tongue
  triangle(mid, right, billboard(base, width * 0.72f + sway * 1.3f, height),
           0xE8461AFF, 0xFFD24AFF);  // right tongue
}

void fires_init(void) {
  vert_buffers =
      malloc_uncached(sizeof(T3DVertPacked) * (FIRE_VERTS / 2) * FB_COUNT);
  world_matrix = malloc_uncached(sizeof(T3DMat4FP));
  assert(vert_buffers && world_matrix);
  t3d_mat4fp_from_srt_euler(world_matrix,
                            (float[3]){MODEL_SCALE, MODEL_SCALE, MODEL_SCALE},
                            (float[3]){0, 0, 0}, (float[3]){0, 0, 0});
  srand(TICKS_READ());
  fires_reset();
}

void fires_draw(float camera_yaw, float time) {
  // Own buffer per framebuffer, RSP maybe busy reading last frames vertices
  verts = &vert_buffers[frame_idx * (FIRE_VERTS / 2)];
  frame_idx = (frame_idx + 1) % FB_COUNT;
  vert_count = 0;
  cam_sin = sinf(camera_yaw);
  cam_cos = cosf(camera_yaw);

  for (int i = 0; i < FIRE_MAX; i++)
    if (fires[i].active) add_flame(&fires[i], i, time);
  if (vert_count == 0) return;

  rdpq_mode_combiner(
      RDPQ_COMBINER_SHADE);  // vertex colors only, no texture for now
  t3d_state_set_drawflags(
      T3D_FLAG_SHADED | T3D_FLAG_DEPTH |
      T3D_FLAG_NO_LIGHT);  // no culling, visible from both sides

  t3d_matrix_push(world_matrix);
  for (int base = 0; base < vert_count; base += FIRE_BATCH) {
    int n = vert_count - base < FIRE_BATCH ? vert_count - base : FIRE_BATCH;
    t3d_vert_load(&verts[base / 2], 0, (n + 1) & ~1);  // loads come in pairs
    t3d_tri_draw_unindexed(0, n / 3);
    t3d_tri_sync();
  }
  t3d_matrix_pop(1);
}