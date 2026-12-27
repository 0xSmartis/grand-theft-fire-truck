#pragma once

#include <stdbool.h>

#include "firetruck.h"

typedef struct {
  TruckInput truck;
  bool spray;  // hold
  bool toggle_lights;
  bool start;
  bool refill; 
} Input;

void input_init(void);   // just a joypad_init(); wrapper
Input input_read(void);  // call once per frame