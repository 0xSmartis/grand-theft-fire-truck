#include <libdragon.h>
#include <math.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>

#include "camera.h"
#include "car.h"
#include "fire.h"
#include "firetruck.h"
#include "globals.h"
#include "hydropump.h"
#include "input.h"
#include "roadblock.h"

int main(void) {
  // --- Debug stuff

  debug_init_isviewer();
  debug_init_usblog();

  // --- System stuff

  dfs_init(DFS_DEFAULT_LOCATION);

  // For now keep LZ4 as compression.
  asset_init_compression(1);
  // if the rom size really exceeds check 2 or 3
  // asset_init_compression(2);

  input_init();
  display_init(RESOLUTION_320x240, DEPTH_16_BPP, FB_COUNT, GAMMA_NONE,
               FILTERS_RESAMPLE);
  display_set_fps_limit(30);
  rdpq_init();
  t3d_init((T3DInitParams){0});

  T3DModel* city = t3d_model_load("rom:/city.t3dm");

  rspq_block_begin();
  t3d_model_draw(city);
  rspq_block_t* cityBlock = rspq_block_end();

  T3DMat4FP* cityMat = malloc_uncached(sizeof(T3DMat4FP));

  const float s = CITY_SCALE * MODEL_SCALE;

  t3d_mat4fp_from_srt_euler(cityMat, (float[3]){s, s, s}, (float[3]){0, 0, 0},
                            (float[3]){0, 0, 0});

  firetruck_init();
  fires_init();
  water_init();
  cars_init();
  roadblocks_init();

  Camera cam;
  camera_init(&cam);

  Truck truck;
  truck_reset(&truck);

  bool lights = true;
  bool snap = true;
  float accumulator = 0.0f;
  float time = 0.0f;
  uint32_t previous = TICKS_READ();

  // --- Game play loop

  for (;;) {
    // --- Time

    uint32_t now = TICKS_READ();
    float elapsed =
        fminf(0.10f, (float)TICKS_DISTANCE(previous, now) / TICKS_PER_SECOND);
    previous = now;
    time += elapsed;

    // --- Input (1x frame)

    Input in = input_read();
    if (in.toggle_lights) lights = !lights;
    if (in.reset) {
      truck_reset(&truck);
      fires_reset();
      cars_reset();
      roadblocks_reset();
      snap = true;
    }

    // --- Physics

    accumulator += elapsed;
    while (accumulator >= TRUCK_STEP_SECONDS) {
      truck_step(&truck, in.truck);
      cars_update(TRUCK_STEP_SECONDS);
      cars_collide(&truck, TRUCK_STEP_SECONDS);
      roadblocks_update(&truck, TRUCK_STEP_SECONDS);
      fires_update(TRUCK_STEP_SECONDS, truck.x, truck.z);
      water_update(&truck, in.spray, TRUCK_STEP_SECONDS);
      accumulator -= TRUCK_STEP_SECONDS;
    }

    // --- Camera

    camera_follow(&cam, truck.x, truck.z, truck.yaw, elapsed, snap);
    snap = false;

    // --- Draw

    rdpq_attach(display_get(), display_get_zbuf());
    t3d_frame_start();
    camera_attach(&cam);

    t3d_screen_clear_color(RGBA32(143, 191, 207, 255));
    t3d_screen_clear_depth();
    t3d_light_set_ambient((uint8_t[4]){255, 255, 255, 255});
    t3d_light_set_count(0);
    rdpq_set_prim_color(RGBA32(255, 255, 255, 255));

    t3d_matrix_push(cityMat);
    rspq_block_run(cityBlock);
    t3d_matrix_pop(1);

    cars_draw(time);
    roadblocks_draw();
    firetruck_draw(&truck, time, lights);
    cannon_draw();
    fires_draw(cam.yaw, time);
    water_draw(time);

    rdpq_detach_show();
  }

  return 0;
}