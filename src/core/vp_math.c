/*
 * VoidPulse OLED-01 — 3D Perspective Math & Deterministic PRNG (Pure C11)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#include "vp_math.h"
#include <math.h>

void vp_rng_seed(vp_rng_t* rng, uint32_t seed) {
    rng->state = (seed != 0u) ? seed : 0x6D2B79F5u;
}

uint32_t vp_rng_next_u32(vp_rng_t* rng) {
    uint32_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

float vp_rng_float01(vp_rng_t* rng) {
    return (float)(vp_rng_next_u32(rng) & 0x00FFFFFFu) / 16777216.0f;
}

float vp_rng_range(vp_rng_t* rng, float min_v, float max_v) {
    return min_v + (max_v - min_v) * vp_rng_float01(rng);
}

int32_t vp_rng_int(vp_rng_t* rng, int32_t min_v, int32_t max_v) {
    if (max_v <= min_v) {
        return min_v;
    }
    uint32_t span = (uint32_t)(max_v - min_v + 1);
    return min_v + (int32_t)(vp_rng_next_u32(rng) % span);
}

float vp_clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float vp_lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

vp_vec3_t vp_vec3(float x, float y, float z) {
    vp_vec3_t v = { x, y, z };
    return v;
}

vp_vec3_t vp_vec3_add(vp_vec3_t a, vp_vec3_t b) {
    return vp_vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

vp_vec3_t vp_vec3_sub(vp_vec3_t a, vp_vec3_t b) {
    return vp_vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

vp_vec3_t vp_vec3_scale(vp_vec3_t v, float s) {
    return vp_vec3(v.x * s, v.y * s, v.z * s);
}

vp_vec3_t vp_vec3_rotate_xyz(vp_vec3_t v, float rx, float ry, float rz) {
    float cx = cosf(rx), sx = sinf(rx);
    float cy = cosf(ry), sy = sinf(ry);
    float cz = cosf(rz), sz = sinf(rz);

    /* Rotate X */
    float y1 = v.y * cx - v.z * sx;
    float z1 = v.y * sx + v.z * cx;
    float x1 = v.x;

    /* Rotate Y */
    float x2 = x1 * cy + z1 * sy;
    float z2 = -x1 * sy + z1 * cy;
    float y2 = y1;

    /* Rotate Z */
    float x3 = x2 * cz - y2 * sz;
    float y3 = x2 * sz + y2 * cz;

    return vp_vec3(x3, y3, z2);
}

vp_proj_t vp_project_point(vp_vec3_t world_pt, float cam_x, float cam_y, float fov) {
    vp_proj_t out = { 0.0f, 0.0f, 0.0f, false };
    if (world_pt.z <= 0.25f) {
        return out;
    }
    float inv_z = fov / world_pt.z;
    out.sx = (VP_OLED_W * 0.5f) + (world_pt.x - cam_x) * inv_z;
    out.sy = (VP_OLED_H * 0.44f) + (world_pt.y - cam_y) * inv_z;
    out.scale = inv_z;
    out.visible = true;
    return out;
}

bool vp_clip_segment_near(vp_vec3_t* a, vp_vec3_t* b, float near_z) {
    bool a_in = (a->z >= near_z);
    bool b_in = (b->z >= near_z);

    if (!a_in && !b_in) {
        return false;
    }
    if (a_in && b_in) {
        return true;
    }
    float dz = b->z - a->z;
    if (fabsf(dz) < 1e-5f) {
        return false;
    }
    float t = (near_z - a->z) / dz;
    vp_vec3_t hit = vp_vec3(
        a->x + (b->x - a->x) * t,
        a->y + (b->y - a->y) * t,
        near_z
    );
    if (!a_in) {
        *a = hit;
    } else {
        *b = hit;
    }
    return true;
}
