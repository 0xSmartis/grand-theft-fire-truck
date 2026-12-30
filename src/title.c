#include "title.h"

#include <libdragon.h>

#include "input.h"

#define FONT_TITLE 1
#define STYLE_GOAL 1
#define BLINK_SECONDS 0.5f

// Each tile in the controller sheet is 16 x 16.
static void draw_button(sprite_t* buttons, int col, int row, int x, int y) {
  rdpq_sprite_blit(
      buttons, x, y,
      &(rdpq_blitparms_t){
          .s0 = col * 16, .t0 = row * 16, .width = 16, .height = 16});
}

static void draw_instructions(sprite_t* buttons) {
  const int left = 24, right = 164;

  rdpq_set_mode_copy(true);
  draw_button(buttons, 2, 1, left, 32);   // Stick
  draw_button(buttons, 0, 0, left, 50);   // A
  draw_button(buttons, 1, 0, left, 68);   // B
  draw_button(buttons, 3, 0, right, 32);  // Z
  draw_button(buttons, 0, 1, right, 50);  // R

  rdpq_text_print(
      &(rdpq_textparms_t){
          .style_id = STYLE_GOAL, .width = 320, .align = ALIGN_CENTER},
      FONT_TITLE, 0, 24, "PUT OUT AS MANY FIRES AS YOU CAN!");

  rdpq_text_print(NULL, FONT_TITLE, left + 20, 44, "STEER");
  rdpq_text_print(NULL, FONT_TITLE, left + 20, 62, "ACCELERATE");
  rdpq_text_print(NULL, FONT_TITLE, left + 20, 80, "BRAKE/REVERSE");
  rdpq_text_print(NULL, FONT_TITLE, right + 20, 44, "HOLD TO SPRAY");
  rdpq_text_print(NULL, FONT_TITLE, right + 20, 62, "HOLD TO REFILL");
  rdpq_text_print(NULL, FONT_TITLE, right + 20, 80, "AT THE HYDRANT");
}

void title_run(void) {
  sprite_t* image = sprite_load("rom:/images/titlescreen_ci4.sprite");
  sprite_t* buttons = sprite_load("rom:/ui/buttons_64x32_ci8.sprite");
  rdpq_font_t* font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);
  rdpq_font_style(font, STYLE_GOAL,
                  &(rdpq_fontstyle_t){.color = RGBA32(255, 223, 104, 255)});
  rdpq_text_register_font(FONT_TITLE, font);

  float time = 0.0f;

  while (!input_read().start) {
    time += display_get_delta_time();

    rdpq_attach(display_get(), NULL);

    rdpq_set_mode_copy(false);
    rdpq_sprite_blit(image, 0, 0, NULL);
    draw_instructions(buttons);

    if ((int)(time / BLINK_SECONDS) % 2 == 0) {
      rdpq_text_print(NULL, FONT_TITLE, 24, 220, "PRESS START");
    }

    rdpq_detach_show();
  }

  // The RDP may still be reading from the sprites and font.
  rspq_wait();
  rdpq_text_unregister_font(FONT_TITLE);
  rdpq_font_free(font);
  sprite_free(buttons);
  sprite_free(image);
}
