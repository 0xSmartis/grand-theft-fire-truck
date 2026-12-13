#include <libdragon.h>

int main(void) {
  debug_init_isviewer();
  debug_init_usblog();
  joypad_init();
  display_init(RESOLUTION_320x240, DEPTH_16_BPP, 3, GAMMA_NONE,
               FILTERS_RESAMPLE);
  display_set_fps_limit(30);
  rdpq_init();

  return 0;
}