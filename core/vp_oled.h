/*
 * VoidPulse OLED-01 — Software OLED Rasterizer & Phosphor Buffer (Pure C11)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_OLED_HEADER_H
#define VP_OLED_HEADER_H

#include "vp_types.h"
#include "vp_math.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vp_oled_fb_s {
    uint8_t pixels[VP_OLED_H][VP_OLED_W];   /* Current frame luminance 0..255 */
    uint8_t phosphor[VP_OLED_H][VP_OLED_W]; /* Decaying afterglow buffer 0..255 */
    bool    invert;                         /* Brief flash invert on big hits */
} vp_oled_fb_t;

void vp_oled_init(vp_oled_fb_t* fb);
void vp_oled_clear(vp_oled_fb_t* fb, uint8_t value);
void vp_oled_decay_phosphor(vp_oled_fb_t* fb, uint8_t decay_rate);

/* Pixel & 2D Primitives */
void vp_oled_pixel(vp_oled_fb_t* fb, int x, int y, uint8_t intensity);
void vp_oled_pixel_add(vp_oled_fb_t* fb, int x, int y, uint8_t intensity);
void vp_oled_line(vp_oled_fb_t* fb, int x0, int y0, int x1, int y1, uint8_t intensity);
void vp_oled_dashed_line(vp_oled_fb_t* fb, int x0, int y0, int x1, int y1, uint8_t intensity, int dash_len);
void vp_oled_rect(vp_oled_fb_t* fb, int x, int y, int w, int h, uint8_t intensity);
void vp_oled_fill_rect(vp_oled_fb_t* fb, int x, int y, int w, int h, uint8_t intensity);
void vp_oled_circle(vp_oled_fb_t* fb, int cx, int cy, int r, uint8_t intensity);

/* 3D Wireframe Primitives */
void vp_oled_line3d(vp_oled_fb_t* fb, vp_vec3_t a, vp_vec3_t b,
                    float cam_x, float cam_y, float fov, uint8_t intensity);

void vp_oled_draw_box3d(vp_oled_fb_t* fb, vp_vec3_t center, vp_vec3_t half_ext,
                        vp_vec3_t rot, float cam_x, float cam_y, float fov,
                        uint8_t intensity, bool draw_grid_face);

void vp_oled_draw_octahedron3d(vp_oled_fb_t* fb, vp_vec3_t center, float radius,
                               vp_vec3_t rot, float cam_x, float cam_y, float fov,
                               uint8_t intensity);

void vp_oled_draw_ring_gate3d(vp_oled_fb_t* fb, vp_vec3_t center, float outer_r,
                              float inner_r, vp_vec3_t rot,
                              float cam_x, float cam_y, float fov, uint8_t intensity);

/* Bitmap Font & Sprite Blitting */
void vp_oled_draw_char(vp_oled_fb_t* fb, int x, int y, char ch, uint8_t intensity, int scale);
void vp_oled_draw_text(vp_oled_fb_t* fb, int x, int y, const char* text, uint8_t intensity, int scale);
void vp_oled_draw_text_centered(vp_oled_fb_t* fb, int y, const char* text, uint8_t intensity, int scale);
int  vp_oled_measure_text(const char* text, int scale);

/* Blit an ASCII sprite ('#' = bright, '+' = mid, '.' = dim, ' ' = transparent) */
void vp_oled_blit_ascii(vp_oled_fb_t* fb, int cx, int cy, const char* const* rows,
                        int w, int h, uint8_t bright, uint8_t mid, uint8_t dim);

#ifdef __cplusplus
}
#endif

#endif /* VP_OLED_HEADER_H */
