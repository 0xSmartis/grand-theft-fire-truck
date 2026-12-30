#include "game.h"

#include <math.h>

#include "fire.h"

#define SHIFT_SECONDS 120.0f

#define CRASH_STARS 2
#define CRASH_COOLDOWN 2.0f

static GameState state;
static float time_left;
static int stars;
static float crash_timer;

void game_reset(void) {
  state = GAME_PLAYING;
  time_left = SHIFT_SECONDS;
  stars = 0;
  crash_timer = 0.0f;
}

void game_update(float dt) {
  if (state != GAME_PLAYING) return;

  time_left = fmaxf(0.0f, time_left - dt);
  crash_timer = fmaxf(0.0f, crash_timer - dt);

  if (fires_overrun())
    state = GAME_OVERRUN;
  else if (time_left <= 0.0f)
    state = GAME_SHIFT_DONE;
}

GameState game_state(void) { return state; }

float game_time_left(void) { return time_left; }

void game_car_crash(void) {
  if (state != GAME_PLAYING) return;
  if (crash_timer <= 0.0f && stars < CRASH_STARS) stars++;
  crash_timer = CRASH_COOLDOWN;
}

int game_stars(void) { return stars; }