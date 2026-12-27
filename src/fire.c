#include "fire.h"

#include <libdragon.h>
#include <math.h>
#include <stdlib.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>

#include "globals.h"
#include "mathf.h"
#include "road.h"

// --- Tuning

#define FIRE_FIRST_SPAWN 3.0f    // seconds until the first fire
#define FIRE_SPAWN_EVERY 8.0f    // seconds between new fires
#define FIRE_GROW_TIME 20.0f     // seconds from spark to full size
#define FIRE_MIN_DISTANCE 20.0f  // never start a fire right next to the truck

// --- Drawing

#define FIRE_TRIS (3 * 4)
#define FIRE_BATCH 48

#define STEAM_MAX 4
#define STEAM_TIME 0.5f
#define STEAM_VERTS (STEAM_MAX * 3 * 4 * 3)

#define SMOKE_PUFFS 3
#define SMOKE_TIME 2.4f
#define SMOKE_VERTS (FIRE_MAX * SMOKE_PUFFS * 4 * 3)
#define EMBER_COUNT 3
#define EMBER_VERTS (FIRE_MAX * EMBER_COUNT * 6 * 3)
#define FIRE_VERTS \
  (FIRE_MAX * FIRE_TRIS * 3 + STEAM_VERTS + SMOKE_VERTS + EMBER_VERTS)

typedef struct {
  float x, y, z;
} Point;

typedef struct {
  float x, y, z, life;
} SteamBurst;

static SteamBurst steam[STEAM_MAX];
static int next_steam;

static Fire fires[FIRE_MAX];
static float spawn_timer;

static T3DVertPacked* vert_buffers;  // FB_COUNT buffers, one per framebuffer
static T3DMat4FP* world_matrix;
static unsigned frame_idx;

// --- logic

void fires_reset(void) {
  memset(fires, 0, sizeof fires);
  memset(steam, 0, sizeof steam);
  next_steam = 0;
  spawn_timer = FIRE_FIRST_SPAWN;
}

static void start_fire(float truck_x, float truck_z) {
  const int count = sizeof blocks / sizeof blocks[0];
  const float corner = 5.0f;

  // Find a free slot
  int i = 0;
  while (i < FIRE_MAX && fires[i].active) i++;
  if (i == FIRE_MAX) return;

  for (int tries = 0; tries < 24; tries++) {
    // Four islands and the outer sidewalk
    int b = rand() % (count + 1);
    bool outer = b == count;

    float x = outer ? 0 : blocks[b].x * CITY_SCALE;
    float z = outer ? 0 : blocks[b].z * CITY_SCALE;

    float w = (outer ? 9 : blocks[b].w) * CITY_SCALE;
    float d = (outer ? 9 : blocks[b].d) * CITY_SCALE;

    // Keep a reasonable distance from the curb
    float pad = randf(2.5f, 3.5f);
    float offset = outer ? pad : -pad;

    // Coinflip
    float side = rand() % 2 ? 1.0f : -1.0f;

    if (randf(0, w + d - 2 * corner) < w - corner) {
      x += randf(-w + corner, w - corner);
      z += side * (d + offset);
    } else {
      x += side * (w + offset);
      z += randf(-d + corner, d - corner);
    }

    if (fabsf(x + 5.835f * CITY_SCALE) < 7.5f &&
        fabsf(z - 1.799f * CITY_SCALE) < 7.5f)
      continue;

    float dx = x - truck_x;
    float dz = z - truck_z;

    if (dx * dx + dz * dz < FIRE_MIN_DISTANCE * FIRE_MIN_DISTANCE) continue;

    // This town ain't big enough for two fires
    if (fires_nearest(x, z, 8.0f) >= 0) continue;

    // We didn't start the fire... we did
    fires[i] = (Fire){
        .x = x,
        .z = z,
        .y = (outer ? 0.2f : 0.1f) * CITY_SCALE,
        .strength = 0.1f,
        .active = true,
    };

    return;  // no free spot found this time
  }
}

void fires_update(float dt, float truck_x, float truck_z) {
  for (int i = 0; i < STEAM_MAX; i++) {
    if (steam[i].life > 0.0f) steam[i].life -= dt;
  }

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
  steam[next_steam] = (SteamBurst){
      .x = f->x,
      .y = f->y,
      .z = f->z,
      .life = STEAM_TIME,
  };
  next_steam = (next_steam + 1) % STEAM_MAX;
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

static void add_tongue(Point b, float w, float h, int index, float time) {
  Point a = billboard(b, -w, 0);
  Point c = billboard(b, w, 0);

  float phase = time * 8.0f + index * 1.7f;
  float bend = 0.12f * w * sinf(phase);
  float sway = 0.32f * w * sinf(phase - 0.8f);

  float rise = sinf(time * 11.0f + index * 2.3f);
  float flicker = sinf(time * 27.0f + index * 4.1f);

  float shoulder_h = h * (0.45f + 0.04f * rise);
  float tip_h = h * (1.0f + 0.12f * rise + 0.06f * flicker);

  Point d = billboard(b, bend - 0.72f * w, shoulder_h);
  Point e = billboard(b, bend + 0.72f * w, shoulder_h);
  Point tip = billboard(b, sway, tip_h);

  uint32_t green = (uint32_t)(225.0f + 25.0f * flicker);

  const uint32_t orange = 0xF4571AFF;
  const uint32_t core = 0xFF0073FF | (green << 16);
  const uint32_t red = 0xD83616FF;

  triangle(d, a, b, orange, core);
  triangle(e, d, b, orange, core);
  triangle(c, e, b, orange, core);
  triangle(d, e, tip, orange, red);
}

static void add_flame(const Fire* f, int index, float time) {
  float s = f->strength;
  float size = sqrtf(s);
  float h = 3.30f * size;
  float w = 1.11f * size;

  Point center = {f->x, f->y + 0.12f, f->z};
  Point left = {f->x - 0.80f * w, f->y + 0.12f, f->z + 0.30f * w};
  Point right = {f->x + 0.70f * w, f->y + 0.12f, f->z + 0.65f * w};

  int seed = index * 3;
  add_tongue(center, w, h, seed, time);

  if (s > 0.65f) {
    float scale = (s - 0.65f) / 0.35f;
    add_tongue(left, 0.70f * w * scale, 0.65f * h * scale, seed + 1,
               time * 1.30f);
  }

  if (s > 0.30f) {
    float scale = (s - 0.30f) / 0.70f;
    add_tongue(right, 0.75f * w * scale, 0.80f * h * scale, seed + 2,
               time * 0.85f);
  }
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

static void draw_vertices(int first, int end) {
  for (int base = first; base < end; base += FIRE_BATCH) {
    int n = end - base < FIRE_BATCH ? end - base : FIRE_BATCH;
    t3d_vert_load(&verts[base / 2], 0, n);
    t3d_tri_draw_unindexed(0, n / 3);
    t3d_tri_sync();
  }
}

static void add_puff(Point p, float r, uint32_t core) {
  Point left = billboard(p, -r, 0);
  Point bottom = billboard(p, 0, -r);
  Point right = billboard(p, r, 0);
  Point top = billboard(p, 0, r);

  uint32_t edge = core & 0xFFFFFF00u;

  triangle(left, bottom, p, edge, core);
  triangle(bottom, right, p, edge, core);
  triangle(right, top, p, edge, core);
  triangle(top, left, p, edge, core);
}

static void add_smoke(const Fire* f) {
  float size = sqrtf(f->strength);

  for (int i = 0; i < SMOKE_PUFFS; i++) {
    float t = f->age / SMOKE_TIME - (float)i / SMOKE_PUFFS;
    if (t < 0.0f) continue;
    t -= floorf(t);

    float fade = 4.0f * t * (1.0f - t);
    uint32_t alpha = (uint32_t)(150.0f * size * fade);

    float r = (0.75f + 1.35f * t) * (0.65f + 0.35f * size);
    float drift = t * (0.85f + 0.35f * sinf(f->age * 2.0f + i));

    Point p = {f->x + drift, f->y + 1.0f + 1.6f * size + 4.5f * t, f->z};
    add_puff(p, r, 0x48485000u | alpha);
  }
}

static void add_embers(const Fire* f, int index) {
  float heat = clampf((f->strength - 0.30f) / 0.35f, 0.0f, 1.0f);
  if (heat <= 0.0f) return;

  float height = 2.5f * sqrtf(f->strength);

  for (int i = 0; i < EMBER_COUNT; i++) {
    float cycle = f->age / (1.35f + 0.13f * i) + 0.37f * i + 0.17f * index;
    float t = cycle - floorf(cycle);
    if (t >= 0.65f) continue;
    t /= 0.65f;

    float phase = i * 2.4f + index * 1.7f;
    float drift = sinf(phase + f->age * 2.2f);

    Point p = {f->x + 0.65f * t + 0.55f * drift, f->y + height + 3.8f * t,
               f->z + 0.60f * sinf(phase + t)};

    float fade = fminf(1.0f, 8.0f * t) * (1.0f - t * t);
    uint32_t alpha = (uint32_t)(255.0f * heat * fade);
    float r = 0.14f - 0.06f * t;

    add_puff(p, 3.0f * r, 0xFF650000u | (alpha / 2));

    Point left = billboard(p, -r, 0);
    Point right = billboard(p, r, 0);
    Point top = billboard(p, 0, r);
    Point tail = billboard(p, 0, -2.0f * r);

    uint32_t hot = 0xFFF19A00u | alpha;
    triangle(left, right, top, hot, hot);
    triangle(right, left, tail, hot, 0xFF570000u);
  }
}

static void draw_puffs(void) {
  int first = vert_count;

  for (int i = 0; i < FIRE_MAX; i++) {
    if (fires[i].active) add_smoke(&fires[i]);
  }

  for (int i = 0; i < STEAM_MAX; i++) {
    SteamBurst* s = &steam[i];
    if (s->life <= 0.0f) continue;

    float t = 1.0f - s->life / STEAM_TIME;
    float r = 0.45f + 0.75f * t;
    float spread = 0.24f + 0.85f * t;
    uint32_t alpha = (uint32_t)(220.0f * (1.0f - t));
    uint32_t color = 0xE8F4FF00u | alpha;
    Point p = {s->x, s->y + 0.50f + 1.35f * t, s->z};

    add_puff(p, r, color);
    add_puff(billboard(p, -spread, -0.30f * t), 0.78f * r, color);
    add_puff(billboard(p, spread, -0.50f * t), 0.86f * r, color);
  }

  for (int i = 0; i < FIRE_MAX; i++) {
    if (fires[i].active) add_embers(&fires[i], i);
  }

  if (first == vert_count) return;

  rdpq_mode_push();
  rdpq_mode_alphacompare(0);
  rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
  rdpq_mode_zbuf(true, false);

  draw_vertices(first, vert_count);

  rdpq_mode_pop();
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

  rdpq_mode_combiner(
      RDPQ_COMBINER_SHADE);  // vertex colors only, no texture for now
  t3d_state_set_drawflags(
      T3D_FLAG_SHADED | T3D_FLAG_DEPTH |
      T3D_FLAG_NO_LIGHT);  // no culling, visible from both sides

  t3d_matrix_push(world_matrix);
  draw_vertices(0, vert_count);
  draw_puffs();
  t3d_matrix_pop(1);
}