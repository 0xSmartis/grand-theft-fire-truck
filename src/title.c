#include "title.h"

#include <libdragon.h>

#include "input.h"

#define FONT_TITLE 1
#define BLINK_SECONDS 0.5f

void title_run(void) {
  sprite_t* image = sprite_load("rom:/images/titlescreen_ci4.sprite");
  rdpq_font_t* font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);
  rdpq_text_register_font(FONT_TITLE, font);

  float time = 0.0f;

  while (!input_read().start) {
    time += display_get_delta_time();

    rdpq_attach(display_get(), NULL);

    rdpq_set_mode_copy(false);
    rdpq_sprite_blit(image, 0, 0, NULL);

    if ((int)(time / BLINK_SECONDS) % 2 == 0) {
      rdpq_text_print(NULL, FONT_TITLE, 24, 220, "PRESS START");
    }

    rdpq_detach_show();
  }

  // the RDP may still be reading from the image and font
  rspq_wait();
  rdpq_text_unregister_font(FONT_TITLE);
  rdpq_font_free(font);
  sprite_free(image);
}