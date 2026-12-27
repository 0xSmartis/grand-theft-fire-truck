#pragma once

// framebuffers; also the number of per-frame matrices/viewports
#define FB_COUNT 3

#define TARGET_FPS 30

// gltf_to_t3d default: 1 m in Blender = 64 model units
#define VERTEX_SCALE 64.0f

#define MODEL_SCALE (1.0f / VERTEX_SCALE)

#define CITY_SCALE 7.5f
#define WORLD_HALF_SIZE (10.0f * CITY_SCALE)
#define WORLD_LIMIT (WORLD_HALF_SIZE - 5.0f)