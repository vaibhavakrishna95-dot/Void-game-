/*
 * VoidPulse OLED-01 — Original Retro-3D Handheld Arcade Engine
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 *
 * Core shared C11 types, configuration constants, and hardware palette defs.
 */

#ifndef VP_TYPES_H
#define VP_TYPES_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Logical OLED screen resolution (16:9 crisp monochrome/duotone matrix) */
#define VP_OLED_W 256
#define VP_OLED_H 144

/* Virtual window framebuffer resolution */
#define VP_WIN_W 960
#define VP_WIN_H 640

/* Fixed simulation rate */
#define VP_TARGET_FPS 60
#define VP_FIXED_DT   (1.0f / 60.0f)

typedef enum vp_theme_id_e {
    VP_THEME_ARCTIC = 0,   /* Crisp monochrome white-on-obsidian OLED */
    VP_THEME_PHOSPHOR = 1, /* Classic emerald/mint phosphor glow */
    VP_THEME_AMBER = 2,    /* Warm amber monochrome terminal */
    VP_THEME_CYBER = 3,    /* Electric ice-cyan OLED */
    VP_THEME_COUNT = 4
} vp_theme_id_t;

typedef enum vp_game_mode_e {
    VP_MODE_ARCADE = 0,  /* Structured sectors + multi-phase 3D bosses */
    VP_MODE_ENDLESS = 1, /* Unrelenting escalating wireframe gauntlet */
    VP_MODE_ZEN = 2,     /* Rhythmic flow mode with regenerating shields */
    VP_MODE_COUNT = 3
} vp_game_mode_t;

typedef struct vp_rgb_s {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} vp_rgb_t;

/* Reactive chassis LED state driven by gameplay events */
typedef struct vp_led_state_s {
    vp_rgb_t left;
    vp_rgb_t right;
    float    left_intensity;
    float    right_intensity;
} vp_led_state_t;

typedef struct vp_theme_palette_s {
    const char* name;
    vp_rgb_t    bg;
    vp_rgb_t    fg_dim;
    vp_rgb_t    fg_mid;
    vp_rgb_t    fg_bright;
    vp_rgb_t    glow;
} vp_theme_palette_t;

static inline vp_theme_palette_t vp_get_theme_palette(vp_theme_id_t id) {
    static const vp_theme_palette_t palettes[VP_THEME_COUNT] = {
        { "ARCTIC WHITE",  {  4,   6,  10 }, {  42,  52,  66 }, { 145, 168, 192 }, { 244, 250, 255 }, { 160, 210, 255 } },
        { "PHOSPHOR MINT", {  3,  10,   6 }, {  22,  64,  38 }, {  78, 192, 118 }, { 196, 255, 214 }, {  64, 255, 140 } },
        { "SOLAR AMBER",   { 10,   6,   2 }, {  68,  38,  12 }, { 200, 120,  28 }, { 255, 216, 124 }, { 255, 160,  40 } },
        { "PLASMA CYAN",   {  3,   8,  14 }, {  18,  60,  86 }, {  64, 184, 224 }, { 206, 248, 255 }, {  40, 220, 255 } }
    };
    if ((int)id < 0 || id >= VP_THEME_COUNT) {
        return palettes[0];
    }
    return palettes[id];
}

#ifdef __cplusplus
}
#endif

#endif /* VP_TYPES_H */
