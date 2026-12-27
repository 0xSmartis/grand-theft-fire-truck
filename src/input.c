#include "input.h"

#include <libdragon.h>
#include <math.h>
#include <stdlib.h>

#define PORT JOYPAD_PORT_1
#define DEAD_ZONE 9
#define MAX_STICK 80

void input_init(void) { joypad_init(); }

static float steer_from_stick(int stick_x) {
  int amount = abs(stick_x) - DEAD_ZONE;
  if (amount <= 0) return 0.0f;
  float strength = fminf(1.0f, (float)amount / (MAX_STICK - DEAD_ZONE));
  return stick_x < 0 ? -strength : strength;
}

Input input_read(void) {
  joypad_poll();
  joypad_inputs_t pad = joypad_get_inputs(PORT);
  joypad_buttons_t pressed = joypad_get_buttons_pressed(PORT);

  return (Input){
      .truck =
          {
              .steer = steer_from_stick(pad.stick_x),
              .throttle = pad.btn.a,
              .brake = pad.btn.b,
          },
      .toggle_lights = pressed.c_left,
      .start = pressed.start,
      .spray = pad.btn.z,
      .refill = pad.btn.r, 
  };
}