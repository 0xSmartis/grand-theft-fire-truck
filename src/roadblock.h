#pragma once
#include "firetruck.h"

void roadblocks_init(void);
void roadblocks_reset(void);
void roadblocks_update(Truck* truck, float dt);
void roadblocks_draw(void);