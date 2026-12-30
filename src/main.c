#include <libdragon.h>
#include <math.h>
#include <t3d/t3d.h>
#include <t3d/t3dmath.h>
#include <t3d/t3dmodel.h>

#include "camera.h"
#include "car.h"
#include "fire.h"
#include "firetruck.h"
#include "game.h"
#include "globals.h"
#include "hud.h"
#include "hydropump.h"
#include "input.h"
#include "roadblock.h"
#include "title.h"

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
  display_set_fps_limit(display_get_refresh_rate() / 2);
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
  hud_init();

  title_run();

  Camera cam;
  camera_init(&cam);

  Truck truck;
  truck_reset(&truck);

  game_reset();

  bool lights = true;
  bool snap = true;
  float time = 0.0f;

  // --- Game play loop

  for (;;) {
    float elapsed = fminf(0.10f, display_get_delta_time());
    time += elapsed;

    // --- Input (1x frame)

    Input in = input_read();
    if (in.toggle_lights) lights = !lights;
    if (in.start) {
      time = 0.0f;
      truck_reset(&truck);
      fires_reset();
      cars_reset();
      roadblocks_reset();
      water_reset();
      game_reset();
      snap = true;
    }

    // steps have to fill the whole frame, a leftover would make it jitter
    int steps = (int)fmaxf(1.0f, roundf(elapsed * 60.0f));
    float dt = elapsed / steps;

    for (int i = 0; i < steps && game_state() == GAME_PLAYING; i++) {
      truck_step(&truck, in.truck, dt);
      cars_update(dt);
      if (cars_collide(&truck, dt)) game_car_crash();
      roadblocks_update(&truck, dt);
      fires_update(dt, truck.x, truck.z);
      water_update(&truck, in.spray, dt);
      water_refill(&truck, in.refill, dt);
      game_update(dt);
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
    if (game_state() == GAME_PLAYING) water_draw(time);
    hud_draw(time);
    rdpq_detach_show();
  }

  return 0;
}