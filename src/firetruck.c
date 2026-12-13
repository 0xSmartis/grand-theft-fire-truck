#include "firetruck.h"

#include <libdragon.h>
#include <math.h>
#include <string.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>

#include "globals.h"

#define TRUCK_SCALE 2.0f
#define BEACON_FRAMES 8
#define BEACON_FPS 16

static rspq_block_t* block;
static T3DMat4FP* matrices;  // one per framebuffer
static unsigned frameIdx;
static sprite_t* beacon[2][BEACON_FRAMES];

// todo: move to something like mathf.c
static float clampf(float v, float lo, float hi) {
  return v < lo ? lo : v > hi ? hi : v;
}

// --- Physics

void truck_reset(Truck* t) { *t = (Truck){0}; }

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
  t->yaw = remainderf(
      t->yaw - clampf(in.steer, -1, 1) * rate * TRUCK_STEP_SECONDS, TAU);

  float d = t->speed * TRUCK_STEP_SECONDS;
  t->x = clampf(t->x + sinf(t->yaw) * d, -WORLD_LIMIT, WORLD_LIMIT);
  t->z = clampf(t->z + cosf(t->yaw) * d, -WORLD_LIMIT, WORLD_LIMIT);
}

// --- Rendering

static bool skip_open_parts(void* ud, const T3DObject* obj) {
  (void)ud;
  return !(obj->name &&
           strstr(obj->name, "Open"));  // hide "Firetruck Open Door"
}

static void beacon_tex_cb(void* ud, const T3DMaterial* mat, rdpq_texparms_t* tp,
                          rdpq_tile_t tile) {
  (void)ud;
  uint32_t ref = mat->textureA.texReference;
  if (tile != TILE0 || ref < 1 || ref > 2) return;
  surface_t ph = surface_make_placeholder_linear(
      ref, sprite_get_format(beacon[ref - 1][0]), mat->textureA.texWidth,
      mat->textureA.texHeight);
  rdpq_mode_tlut(TLUT_NONE);
  rdpq_tex_upload(tile, &ph, tp);
}

// --- Setup

void firetruck_init(void) {
  char path[80];
  for (int side = 0; side < 2; side++)
    for (int f = 0; f < BEACON_FRAMES; f++) {
      snprintf(path, sizeof path,
               "rom:/firetruck/firetruck_beacon_%c_f%02d_32x16_i4.sprite",
               side ? 'r' : 'l', f);
      beacon[side][f] = sprite_load(path);
    }

  T3DModel* model = t3d_model_load("rom:/firetruck.t3dm");
  rspq_block_begin();
  t3d_model_draw_custom(model,
                        (T3DModelDrawConf){.filterCb = skip_open_parts,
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

  int step =
      lights ? (int)(time * BEACON_FPS) % BEACON_FRAMES : 0;  // frame 0 = off
  for (int b = 0; b < 2; b++)
    rdpq_set_lookup_address(b + 1, sprite_get_pixels(beacon[b][step]).buffer);

  t3d_matrix_push(m);
  rspq_block_run(block);
  t3d_matrix_pop(1);
}
