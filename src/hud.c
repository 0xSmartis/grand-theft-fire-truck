#include "hud.h"

#include <libdragon.h>

#include "fire.h"
#include "hydropump.h"

// 0 is reserved by rdk, 1 is the title screen
#define FONT_DEBUG 2

void hud_init(void) {
  rdpq_text_register_font(FONT_DEBUG,
                          rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_VAR));
}

void hud_draw(float time) {
  int seconds = (int)time;

  rdpq_text_printf(NULL, FONT_DEBUG, 16, 24, "ACTIVE FIRES %d/%d",
                   fires_active_count(), FIRE_MAX);
  rdpq_text_printf(NULL, FONT_DEBUG, 16, 36, "TIME %d:%02d", seconds / 60,
                   seconds % 60);
  rdpq_text_printf(NULL, FONT_DEBUG, 16, 48, "POLICE STARS %d/%d", 0, 6);
  rdpq_text_printf(NULL, FONT_DEBUG, 16, 60, "WATER %d/%d",
                   (int)ceilf(water_left()), (int)WATER_TANK);

  if (water_at_hydrant() && water_left() < WATER_TANK)
    rdpq_text_print(NULL, FONT_DEBUG, 16, 72, "HOLD R TO REFILL");
}