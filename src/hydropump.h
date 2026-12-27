#pragma once
#include <stdbool.h>

#include "firetruck.h"

#define WATER_TANK 100.0f

void water_init(void);
void water_update(const Truck* truck, bool spray, float dt);  // fixed update
void water_draw(float time);
bool water_is_spraying(void);
void cannon_draw(void);
void water_reset(void);
float water_left(void);  // 0 .. WATER_TANK
void water_refill(const Truck* truck, bool refill, float dt);  // fixed update
bool water_at_hydrant(void);