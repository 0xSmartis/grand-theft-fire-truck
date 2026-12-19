#pragma once
#include <stdbool.h>

#define CAR_COUNT 3

typedef struct {
  float x, z, yaw;
  int target;
  int paint;
  bool police;
} Car;

void cars_init(void);
void cars_reset(void);
void cars_update(float dt);
void cars_draw(float time);

const Car* cars_get(int index);