#include "beacon.h"

#include <libdragon.h>

#define BEACON_FPS 16

void beacon_load(Beacon* b, const char* prefix) {
  char path[80];
  for (int side = 0; side < 2; side++)
    for (int f = 0; f < BEACON_FRAMES; f++) {
      snprintf(path, sizeof path, "%s_beacon_%c_f%02d_32x16_i4.sprite", prefix,
               side ? 'r' : 'l', f);
      b->frames[side][f] = sprite_load(path);
    }
}

void beacon_tex_cb(void* beacon, const T3DMaterial* mat, rdpq_texparms_t* tp,
                   rdpq_tile_t tile) {
  const Beacon* b = beacon;
  uint32_t ref = mat->textureA.texReference;  // 1 = left, 2 = right
  if (tile != TILE0 || ref < 1 || ref > 2) return;
  surface_t ph = surface_make_placeholder_linear(
      ref, sprite_get_format(b->frames[ref - 1][0]), mat->textureA.texWidth,
      mat->textureA.texHeight);
  rdpq_mode_tlut(TLUT_NONE);
  rdpq_tex_upload(tile, &ph, tp);
}

void beacon_show(const Beacon* b, float time, bool on) {
  int f = on ? (int)(time * BEACON_FPS) % BEACON_FRAMES : 0;  // frame 0 = off
  for (int side = 0; side < 2; side++)
    rdpq_set_lookup_address(side + 1,
                            sprite_get_pixels(b->frames[side][f]).buffer);
}