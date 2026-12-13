#pragma once

// framebuffers; also the number of per-frame matrices/viewports
#define FB_COUNT 3

#define TARGET_FPS 30

// gltf_to_t3d default: 1 m in Blender = 64 model units
#define VERTEX_SCALE 64.0f

#define MODEL_SCALE (1.0f / VERTEX_SCALE)

// whats better then one pie? 2PI
#define TAU 6.2831853f

// --- testing ground.glb

// ground plane is 200 x 200 m
#define WORLD_HALF_SIZE 100.0f

// how far the truck may drive for now (testing)
#define WORLD_LIMIT (WORLD_HALF_SIZE - 5.0f)