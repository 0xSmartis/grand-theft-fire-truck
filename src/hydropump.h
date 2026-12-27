#pragma once
#include <stdbool.h>

#include "firetruck.h"

void water_init(void);
void water_update(const Truck* truck, bool spray, float dt);  // fixed update
void water_draw(float time);
bool water_is_spraying(void);
void cannon_draw(void); 