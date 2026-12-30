#pragma once

typedef enum {
  GAME_PLAYING,
  GAME_SHIFT_DONE,  // survived until 0:00
  GAME_OVERRUN,     // too many fires
} GameState;

void game_reset(void);
void game_update(float dt);

GameState game_state(void);
float game_time_left(void);

void game_car_crash(void);
int game_stars(void);