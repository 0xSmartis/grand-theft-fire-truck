#include "hud.h"

#include <libdragon.h>
#include <math.h>

#include "fire.h"
#include "game.h"
#include "hydropump.h"

// --- Layout

#define HUD_LEFT 16
#define HUD_TOP 16
#define HUD_RIGHT 304

#define WANTED_MAX 6
#define TIMER_COLON 10

// 0 is reserved by rdk, 1 is the title screen
#define FONT_END 2

static sprite_t* digits;
static sprite_t* timer;
static sprite_t* flame;
static sprite_t* star;
static sprite_t* refill;
static sprite_t* drop;

void hud_init(void) {
  rdpq_text_register_font(FONT_END,
                          rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_VAR));

  digits = sprite_load("rom:/ui/hud_digits_160x16_ci4.sprite");
  timer = sprite_load("rom:/ui/hud_timer_176x16_ci4.sprite");
  flame = sprite_load("rom:/ui/hud_flame_24x16_ci4.sprite");
  star = sprite_load("rom:/ui/hud_star_32x16_ci4.sprite");
  refill = sprite_load("rom:/ui/hud_refill_52x16_ci4.sprite");
  drop = sprite_load("rom:/ui/hud_water_32x32_ci4.sprite");
}

// --- Drawing

static void draw_part(sprite_t* sheet, int from, int width, int x, int y) {
  rdpq_sprite_blit(sheet, x, y,
                   &(rdpq_blitparms_t){.s0 = from, .width = width});
}

// the first frame is lit, the second one is grey
static void draw_row(sprite_t* icon, int width, int step, int lit, int max,
                     int x, int y) {
  for (int i = 0; i < max; i++)
    draw_part(icon, i < lit ? 0 : width, width, x + i * step, y);
}

static void draw_number(int value, int x, int y) {
  int right = x + 7;
  for (int v = value; v > 9; v /= 10) right += 7;

  do {
    right -= 7;
    draw_part(digits, value % 10 * 16 + 4, 7, right, y);
    value /= 10;
  } while (value > 0);
}

static void draw_timer(int seconds, int x, int y) {
  draw_part(timer, seconds / 60 % 10 * 16 + 2, 12, x, y);
  draw_part(timer, TIMER_COLON * 16 + 6, 4, x + 13, y);
  draw_part(timer, seconds % 60 / 10 * 16 + 2, 12, x + 18, y);
  draw_part(timer, seconds % 10 * 16 + 2, 12, x + 31, y);
}

static void draw_end(const char* title, const char* reason, float time) {
  const rdpq_textparms_t center = {.width = 320, .align = ALIGN_CENTER};

  rdpq_set_mode_fill(RGBA32(0, 0, 0, 255));
  rdpq_fill_rectangle(72, 90, 248, 150);

  rdpq_text_print(&center, FONT_END, 0, 108, title);
  rdpq_text_print(&center, FONT_END, 0, 122, reason);
  if ((int)(time * 2.0f) % 2 == 0)
    rdpq_text_print(&center, FONT_END, 0, 140, "PRESS START");
}

void hud_draw(float time) {
  rdpq_set_mode_copy(true);

  rdpq_sprite_blit(drop, HUD_LEFT, HUD_TOP, NULL);

  draw_timer((int)ceilf(game_time_left()), HUD_LEFT + 36, HUD_TOP);

  switch (game_state()) {
    case GAME_PLAYING:
      if (water_at_hydrant() && water_left() < WATER_TANK)
        rdpq_sprite_blit(refill, 134, 204, NULL);
      break;
    case GAME_SHIFT_DONE:
      draw_end("SHIFT COMPLETE", "YOU SAVED THE CITY", time);
      break;
    case GAME_OVERRUN:
      draw_end("GAME OVER", "TOO MANY FIRES", time);
      break;
  }

  draw_number((int)ceilf(water_left()), HUD_LEFT + 38, HUD_TOP + 18);

  // todo: wanted level
  draw_row(star, 16, 16, 0, WANTED_MAX, HUD_LEFT, HUD_TOP + 34);
  // the flames are narrower, so 2 px in to line up with the stars
  draw_row(flame, 12, 16, fires_active_count(), FIRE_MAX, HUD_LEFT + 2,
           HUD_TOP + 50);

  if (water_at_hydrant() && water_left() < WATER_TANK)
    rdpq_sprite_blit(refill, 134, 204, NULL);
}