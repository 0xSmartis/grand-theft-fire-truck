#pragma once
#include <stdbool.h>
#include <t3d/t3dmodel.h>

#define BEACON_FRAMES 8

typedef struct {
  sprite_t* frames[2][BEACON_FRAMES];  // [0] = left light, [1] = right light
} Beacon;

// prefix: e.g. "rom:/cars/car" loads rom:/cars/car_beacon_l_f00_32x16_i4.sprite
void beacon_load(Beacon* b, const char* prefix);

// pass as .dynTextureCb when recording the model, with the Beacon as .userData
void beacon_tex_cb(void* beacon, const T3DMaterial* mat, rdpq_texparms_t* tp,
                   rdpq_tile_t tile);

// picks the current frame, call right before running the recorded block
void beacon_show(const Beacon* b, float time, bool on);