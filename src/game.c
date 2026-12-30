#include "game.h"

#include <math.h>

#include "fire.h"

#define SHIFT_SECONDS 120.0f

static GameState state;
static float time_left;

void game_reset(void) {
  state = GAME_PLAYING;
  time_left = SHIFT_SECONDS;
}

void game_update(float dt) {
  if (state != GAME_PLAYING) return;

  time_left = fmaxf(0.0f, time_left - dt);

  if (fires_overrun())
    state = GAME_OVERRUN;
  else if (time_left <= 0.0f)
    state = GAME_SHIFT_DONE;
}

GameState game_state(void) { return state; }

float game_time_left(void) { return time_left; }