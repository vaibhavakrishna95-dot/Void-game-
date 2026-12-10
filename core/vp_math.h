/*
 * VoidPulse OLED-01 — 3D Perspective Math & Deterministic PRNG (Pure C11)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_MATH_H
#define VP_MATH_H

#include "vp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VP_PI 3.14159265358979323846f

typedef struct vp_vec3_s {
    float x;
    float y;
    float z;
} vp_vec3_t;

typedef struct vp_proj_s {
    float sx;
    float sy;
    float scale;
    bool  visible;
} vp_proj_t;

typedef struct vp_rng_s {
    uint32_t state;
} vp_rng_t;

/* PRNG */
void     vp_rng_seed(vp_rng_t* rng, uint32_t seed);
uint32_t vp_rng_next_u32(vp_rng_t* rng);
float    vp_rng_float01(vp_rng_t* rng);
float    vp_rng_range(vp_rng_t* rng, float min_v, float max_v);
int32_t  vp_rng_int(vp_rng_t* rng, int32_t min_v, int32_t max_v);

/* Scalar & Vector helpers */
float     vp_clampf(float v, float lo, float hi);
float     vp_lerpf(float a, float b, float t);
vp_vec3_t vp_vec3(float x, float y, float z);
vp_vec3_t vp_vec3_add(vp_vec3_t a, vp_vec3_t b);
vp_vec3_t vp_vec3_sub(vp_vec3_t a, vp_vec3_t b);
vp_vec3_t vp_vec3_scale(vp_vec3_t v, float s);
vp_vec3_t vp_vec3_rotate_xyz(vp_vec3_t v, float rx, float ry, float rz);

/* Perspective projection onto the 256x144 OLED canvas */
vp_proj_t vp_project_point(vp_vec3_t world_pt, float cam_x, float cam_y, float fov);

/* Near-plane segment clip in 3D before 2D projection (z >= near_z) */
bool vp_clip_segment_near(vp_vec3_t* a, vp_vec3_t* b, float near_z);

#ifdef __cplusplus
}
#endif

#endif /* VP_MATH_H */
