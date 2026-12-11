/*
 * VoidPulse OLED-01 — Software OLED Rasterizer & Phosphor Buffer (Pure C11)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#include "vp_oled.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

void vp_oled_init(vp_oled_fb_t* fb) {
    memset(fb, 0, sizeof(*fb));
}

void vp_oled_clear(vp_oled_fb_t* fb, uint8_t value) {
    memset(fb->pixels, value, sizeof(fb->pixels));
}

void vp_oled_decay_phosphor(vp_oled_fb_t* fb, uint8_t decay_rate) {
    for (int y = 0; y < VP_OLED_H; ++y) {
        for (int x = 0; x < VP_OLED_W; ++x) {
            uint8_t cur = fb->pixels[y][x];
            uint8_t ph  = fb->phosphor[y][x];
            if (ph > decay_rate) {
                ph = (uint8_t)(ph - decay_rate);
            } else {
                ph = 0;
            }
            if (cur > ph) {
                ph = cur;
            }
            fb->phosphor[y][x] = ph;
        }
    }
}

void vp_oled_pixel(vp_oled_fb_t* fb, int x, int y, uint8_t intensity) {
    if ((unsigned)x < (unsigned)VP_OLED_W && (unsigned)y < (unsigned)VP_OLED_H) {
        if (intensity > fb->pixels[y][x]) {
            fb->pixels[y][x] = intensity;
        }
    }
}

void vp_oled_pixel_add(vp_oled_fb_t* fb, int x, int y, uint8_t intensity) {
    if ((unsigned)x < (unsigned)VP_OLED_W && (unsigned)y < (unsigned)VP_OLED_H) {
        int sum = (int)fb->pixels[y][x] + (int)intensity;
        fb->pixels[y][x] = (sum > 255) ? 255 : (uint8_t)sum;
    }
}

void vp_oled_line(vp_oled_fb_t* fb, int x0, int y0, int x1, int y1, uint8_t intensity) {
    int dx = abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    int steps = 0;
    const int max_steps = VP_OLED_W + VP_OLED_H + 64;

    while (steps++ < max_steps) {
        vp_oled_pixel(fb, x0, y0, intensity);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void vp_oled_dashed_line(vp_oled_fb_t* fb, int x0, int y0, int x1, int y1, uint8_t intensity, int dash_len) {
    int dx = abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    int step = 0;
    int period = (dash_len > 0) ? dash_len * 2 : 4;

    while (step < VP_OLED_W + VP_OLED_H + 64) {
        if ((step % period) < dash_len) {
            vp_oled_pixel(fb, x0, y0, intensity);
        }
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
        ++step;
    }
}

void vp_oled_rect(vp_oled_fb_t* fb, int x, int y, int w, int h, uint8_t intensity) {
    if (w <= 0 || h <= 0) return;
    vp_oled_line(fb, x, y, x + w - 1, y, intensity);
    vp_oled_line(fb, x, y + h - 1, x + w - 1, y + h - 1, intensity);
    vp_oled_line(fb, x, y, x, y + h - 1, intensity);
    vp_oled_line(fb, x + w - 1, y, x + w - 1, y + h - 1, intensity);
}

void vp_oled_fill_rect(vp_oled_fb_t* fb, int x, int y, int w, int h, uint8_t intensity) {
    int x0 = (x < 0) ? 0 : x;
    int y0 = (y < 0) ? 0 : y;
    int x1 = (x + w > VP_OLED_W) ? VP_OLED_W : x + w;
    int y1 = (y + h > VP_OLED_H) ? VP_OLED_H : y + h;
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            fb->pixels[py][px] = intensity;
        }
    }
}

void vp_oled_circle(vp_oled_fb_t* fb, int cx, int cy, int r, uint8_t intensity) {
    if (r <= 0) {
        vp_oled_pixel(fb, cx, cy, intensity);
        return;
    }
    int x = r;
    int y = 0;
    int err = 1 - x;
    while (x >= y) {
        vp_oled_pixel(fb, cx + x, cy + y, intensity);
        vp_oled_pixel(fb, cx + y, cy + x, intensity);
        vp_oled_pixel(fb, cx - y, cy + x, intensity);
        vp_oled_pixel(fb, cx - x, cy + y, intensity);
        vp_oled_pixel(fb, cx - x, cy - y, intensity);
        vp_oled_pixel(fb, cx - y, cy - x, intensity);
        vp_oled_pixel(fb, cx + y, cy - x, intensity);
        vp_oled_pixel(fb, cx + x, cy - y, intensity);
        ++y;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            --x;
            err += 2 * (y - x) + 1;
        }
    }
}

void vp_oled_line3d(vp_oled_fb_t* fb, vp_vec3_t a, vp_vec3_t b,
                    float cam_x, float cam_y, float fov, uint8_t intensity) {
    if (!vp_clip_segment_near(&a, &b, 0.35f)) {
        return;
    }
    vp_proj_t pa = vp_project_point(a, cam_x, cam_y, fov);
    vp_proj_t pb = vp_project_point(b, cam_x, cam_y, fov);
    if (!pa.visible || !pb.visible) {
        return;
    }
    /* Reject extreme off-screen spikes */
    if ((pa.sx < -400.0f && pb.sx < -400.0f) || (pa.sx > 656.0f && pb.sx > 656.0f) ||
        (pa.sy < -400.0f && pb.sy < -400.0f) || (pa.sy > 544.0f && pb.sy > 544.0f)) {
        return;
    }
    vp_oled_line(fb, (int)(pa.sx + 0.5f), (int)(pa.sy + 0.5f),
                 (int)(pb.sx + 0.5f), (int)(pb.sy + 0.5f), intensity);
}

void vp_oled_draw_box3d(vp_oled_fb_t* fb, vp_vec3_t center, vp_vec3_t half_ext,
                        vp_vec3_t rot, float cam_x, float cam_y, float fov,
                        uint8_t intensity, bool draw_grid_face) {
    static const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    vp_vec3_t local[8] = {
        {-half_ext.x, -half_ext.y, -half_ext.z},
        { half_ext.x, -half_ext.y, -half_ext.z},
        { half_ext.x,  half_ext.y, -half_ext.z},
        {-half_ext.x,  half_ext.y, -half_ext.z},
        {-half_ext.x, -half_ext.y,  half_ext.z},
        { half_ext.x, -half_ext.y,  half_ext.z},
        { half_ext.x,  half_ext.y,  half_ext.z},
        {-half_ext.x,  half_ext.y,  half_ext.z}
    };
    vp_vec3_t world[8];
    for (int i = 0; i < 8; ++i) {
        world[i] = vp_vec3_add(center, vp_vec3_rotate_xyz(local[i], rot.x, rot.y, rot.z));
    }
    for (int e = 0; e < 12; ++e) {
        uint8_t edge_int = (e >= 4 && e < 8) ? (uint8_t)(intensity * 0.55f) : intensity;
        vp_oled_line3d(fb, world[edges[e][0]], world[edges[e][1]], cam_x, cam_y, fov, edge_int);
    }
    if (draw_grid_face) {
        /* Signature front-face lattice cross & inner core frame */
        vp_vec3_t mid_t = vp_vec3_scale(vp_vec3_add(world[0], world[1]), 0.5f);
        vp_vec3_t mid_b = vp_vec3_scale(vp_vec3_add(world[3], world[2]), 0.5f);
        vp_vec3_t mid_l = vp_vec3_scale(vp_vec3_add(world[0], world[3]), 0.5f);
        vp_vec3_t mid_r = vp_vec3_scale(vp_vec3_add(world[1], world[2]), 0.5f);
        uint8_t sub_int = (uint8_t)(intensity * 0.65f);
        vp_oled_line3d(fb, mid_t, mid_b, cam_x, cam_y, fov, sub_int);
        vp_oled_line3d(fb, mid_l, mid_r, cam_x, cam_y, fov, sub_int);
    }
}

void vp_oled_draw_octahedron3d(vp_oled_fb_t* fb, vp_vec3_t center, float radius,
                               vp_vec3_t rot, float cam_x, float cam_y, float fov,
                               uint8_t intensity) {
    static const int edges[12][2] = {
        {0,2},{0,3},{0,4},{0,5},
        {1,2},{1,3},{1,4},{1,5},
        {2,4},{4,3},{3,5},{5,2}
    };
    vp_vec3_t local[6] = {
        { 0.0f, -radius,  0.0f},
        { 0.0f,  radius,  0.0f},
        {-radius, 0.0f,   0.0f},
        { radius, 0.0f,   0.0f},
        { 0.0f,   0.0f, -radius},
        { 0.0f,   0.0f,  radius}
    };
    vp_vec3_t world[6];
    for (int i = 0; i < 6; ++i) {
        world[i] = vp_vec3_add(center, vp_vec3_rotate_xyz(local[i], rot.x, rot.y, rot.z));
    }
    for (int e = 0; e < 12; ++e) {
        vp_oled_line3d(fb, world[edges[e][0]], world[edges[e][1]], cam_x, cam_y, fov, intensity);
    }
}

void vp_oled_draw_ring_gate3d(vp_oled_fb_t* fb, vp_vec3_t center, float outer_r,
                              float inner_r, vp_vec3_t rot,
                              float cam_x, float cam_y, float fov, uint8_t intensity) {
    const int segs = 8;
    vp_vec3_t outer_pts[8];
    vp_vec3_t inner_pts[8];
    for (int i = 0; i < segs; ++i) {
        float ang = (2.0f * VP_PI * (float)i) / (float)segs;
        float ca = cosf(ang), sa = sinf(ang);
        outer_pts[i] = vp_vec3_add(center, vp_vec3_rotate_xyz(vp_vec3(ca * outer_r, sa * outer_r, 0.0f), rot.x, rot.y, rot.z));
        inner_pts[i] = vp_vec3_add(center, vp_vec3_rotate_xyz(vp_vec3(ca * inner_r, sa * inner_r, 0.0f), rot.x, rot.y, rot.z));
    }
    for (int i = 0; i < segs; ++i) {
        int next = (i + 1) % segs;
        vp_oled_line3d(fb, outer_pts[i], outer_pts[next], cam_x, cam_y, fov, intensity);
        vp_oled_line3d(fb, inner_pts[i], inner_pts[next], cam_x, cam_y, fov, (uint8_t)(intensity * 0.65f));
        if ((i & 1) == 0) {
            vp_oled_line3d(fb, inner_pts[i], outer_pts[i], cam_x, cam_y, fov, (uint8_t)(intensity * 0.45f));
        }
    }
}

/* Compact original 5x7 bitmap font (columns encoded LSB-top to MSB-bottom) */
static void vp_get_glyph_5x7(char c, uint8_t cols[5]) {
    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    memset(cols, 0, 5);
    switch (c) {
        case 'A': cols[0]=0x7E; cols[1]=0x09; cols[2]=0x09; cols[3]=0x09; cols[4]=0x7E; break;
        case 'B': cols[0]=0x7F; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x36; break;
        case 'C': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x41; cols[3]=0x41; cols[4]=0x22; break;
        case 'D': cols[0]=0x7F; cols[1]=0x41; cols[2]=0x41; cols[3]=0x22; cols[4]=0x1C; break;
        case 'E': cols[0]=0x7F; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x41; break;
        case 'F': cols[0]=0x7F; cols[1]=0x09; cols[2]=0x09; cols[3]=0x09; cols[4]=0x01; break;
        case 'G': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x49; cols[3]=0x49; cols[4]=0x7A; break;
        case 'H': cols[0]=0x7F; cols[1]=0x08; cols[2]=0x08; cols[3]=0x08; cols[4]=0x7F; break;
        case 'I': cols[0]=0x00; cols[1]=0x41; cols[2]=0x7F; cols[3]=0x41; cols[4]=0x00; break;
        case 'J': cols[0]=0x20; cols[1]=0x40; cols[2]=0x41; cols[3]=0x3F; cols[4]=0x01; break;
        case 'K': cols[0]=0x7F; cols[1]=0x08; cols[2]=0x14; cols[3]=0x22; cols[4]=0x41; break;
        case 'L': cols[0]=0x7F; cols[1]=0x40; cols[2]=0x40; cols[3]=0x40; cols[4]=0x40; break;
        case 'M': cols[0]=0x7F; cols[1]=0x02; cols[2]=0x0C; cols[3]=0x02; cols[4]=0x7F; break;
        case 'N': cols[0]=0x7F; cols[1]=0x04; cols[2]=0x08; cols[3]=0x10; cols[4]=0x7F; break;
        case 'O': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x41; cols[3]=0x41; cols[4]=0x3E; break;
        case 'P': cols[0]=0x7F; cols[1]=0x09; cols[2]=0x09; cols[3]=0x09; cols[4]=0x06; break;
        case 'Q': cols[0]=0x3E; cols[1]=0x41; cols[2]=0x51; cols[3]=0x21; cols[4]=0x5E; break;
        case 'R': cols[0]=0x7F; cols[1]=0x09; cols[2]=0x19; cols[3]=0x29; cols[4]=0x46; break;
        case 'S': cols[0]=0x46; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x31; break;
        case 'T': cols[0]=0x01; cols[1]=0x01; cols[2]=0x7F; cols[3]=0x01; cols[4]=0x01; break;
        case 'U': cols[0]=0x3F; cols[1]=0x40; cols[2]=0x40; cols[3]=0x40; cols[4]=0x3F; break;
        case 'V': cols[0]=0x1F; cols[1]=0x20; cols[2]=0x40; cols[3]=0x20; cols[4]=0x1F; break;
        case 'W': cols[0]=0x3F; cols[1]=0x40; cols[2]=0x38; cols[3]=0x40; cols[4]=0x3F; break;
        case 'X': cols[0]=0x63; cols[1]=0x14; cols[2]=0x08; cols[3]=0x14; cols[4]=0x63; break;
        case 'Y': cols[0]=0x07; cols[1]=0x08; cols[2]=0x70; cols[3]=0x08; cols[4]=0x07; break;
        case 'Z': cols[0]=0x61; cols[1]=0x51; cols[2]=0x49; cols[3]=0x45; cols[4]=0x43; break;
        case '0': cols[0]=0x3E; cols[1]=0x51; cols[2]=0x49; cols[3]=0x45; cols[4]=0x3E; break;
        case '1': cols[0]=0x00; cols[1]=0x42; cols[2]=0x7F; cols[3]=0x40; cols[4]=0x00; break;
        case '2': cols[0]=0x42; cols[1]=0x61; cols[2]=0x51; cols[3]=0x49; cols[4]=0x46; break;
        case '3': cols[0]=0x21; cols[1]=0x41; cols[2]=0x45; cols[3]=0x4B; cols[4]=0x31; break;
        case '4': cols[0]=0x18; cols[1]=0x14; cols[2]=0x12; cols[3]=0x7F; cols[4]=0x10; break;
        case '5': cols[0]=0x27; cols[1]=0x45; cols[2]=0x45; cols[3]=0x45; cols[4]=0x39; break;
        case '6': cols[0]=0x3C; cols[1]=0x4A; cols[2]=0x49; cols[3]=0x49; cols[4]=0x30; break;
        case '7': cols[0]=0x01; cols[1]=0x71; cols[2]=0x09; cols[3]=0x05; cols[4]=0x03; break;
        case '8': cols[0]=0x36; cols[1]=0x49; cols[2]=0x49; cols[3]=0x49; cols[4]=0x36; break;
        case '9': cols[0]=0x06; cols[1]=0x49; cols[2]=0x49; cols[3]=0x29; cols[4]=0x1E; break;
        case ':': cols[0]=0x00; cols[1]=0x36; cols[2]=0x36; cols[3]=0x00; cols[4]=0x00; break;
        case '.': cols[0]=0x00; cols[1]=0x60; cols[2]=0x60; cols[3]=0x00; cols[4]=0x00; break;
        case ',': cols[0]=0x00; cols[1]=0x50; cols[2]=0x30; cols[3]=0x00; cols[4]=0x00; break;
        case '-': cols[0]=0x08; cols[1]=0x08; cols[2]=0x08; cols[3]=0x08; cols[4]=0x08; break;
        case '+': cols[0]=0x08; cols[1]=0x08; cols[2]=0x3E; cols[3]=0x08; cols[4]=0x08; break;
        case '!': cols[0]=0x00; cols[1]=0x00; cols[2]=0x5F; cols[3]=0x00; cols[4]=0x00; break;
        case '?': cols[0]=0x02; cols[1]=0x01; cols[2]=0x51; cols[3]=0x09; cols[4]=0x06; break;
        case '/': cols[0]=0x20; cols[1]=0x10; cols[2]=0x08; cols[3]=0x04; cols[4]=0x02; break;
        case '%': cols[0]=0x23; cols[1]=0x13; cols[2]=0x08; cols[3]=0x64; cols[4]=0x62; break;
        case '<': cols[0]=0x08; cols[1]=0x14; cols[2]=0x22; cols[3]=0x41; cols[4]=0x00; break;
        case '>': cols[0]=0x00; cols[1]=0x41; cols[2]=0x22; cols[3]=0x14; cols[4]=0x08; break;
        case '[': cols[0]=0x00; cols[1]=0x7F; cols[2]=0x41; cols[3]=0x41; cols[4]=0x00; break;
        case ']': cols[0]=0x00; cols[1]=0x41; cols[2]=0x41; cols[3]=0x7F; cols[4]=0x00; break;
        case '*': cols[0]=0x14; cols[1]=0x08; cols[2]=0x3E; cols[3]=0x08; cols[4]=0x14; break;
        case '#': cols[0]=0x14; cols[1]=0x7F; cols[2]=0x14; cols[3]=0x7F; cols[4]=0x14; break;
        case '|': cols[0]=0x00; cols[1]=0x00; cols[2]=0x7F; cols[3]=0x00; cols[4]=0x00; break;
        case '_': cols[0]=0x40; cols[1]=0x40; cols[2]=0x40; cols[3]=0x40; cols[4]=0x40; break;
        case ' ': default: break;
    }
}

void vp_oled_draw_char(vp_oled_fb_t* fb, int x, int y, char ch, uint8_t intensity, int scale) {
    if (scale < 1) scale = 1;
    uint8_t cols[5];
    vp_get_glyph_5x7(ch, cols);
    for (int col = 0; col < 5; ++col) {
        uint8_t bits = cols[col];
        for (int row = 0; row < 7; ++row) {
            if (bits & (1u << row)) {
                if (scale == 1) {
                    vp_oled_pixel(fb, x + col, y + row, intensity);
                } else {
                    vp_oled_fill_rect(fb, x + col * scale, y + row * scale, scale, scale, intensity);
                }
            }
        }
    }
}

int vp_oled_measure_text(const char* text, int scale) {
    if (!text || !text[0]) return 0;
    if (scale < 1) scale = 1;
    int len = (int)strlen(text);
    return len * 6 * scale - scale;
}

void vp_oled_draw_text(vp_oled_fb_t* fb, int x, int y, const char* text, uint8_t intensity, int scale) {
    if (!text) return;
    if (scale < 1) scale = 1;
    int cx = x;
    for (int i = 0; text[i] != '\0'; ++i) {
        vp_oled_draw_char(fb, cx, y, text[i], intensity, scale);
        cx += 6 * scale;
    }
}

void vp_oled_draw_text_centered(vp_oled_fb_t* fb, int y, const char* text, uint8_t intensity, int scale) {
    int w = vp_oled_measure_text(text, scale);
    int x = (VP_OLED_W - w) / 2;
    vp_oled_draw_text(fb, x, y, text, intensity, scale);
}

void vp_oled_blit_ascii(vp_oled_fb_t* fb, int cx, int cy, const char* const* rows,
                        int w, int h, uint8_t bright, uint8_t mid, uint8_t dim) {
    int ox = cx - w / 2;
    int oy = cy - h / 2;
    for (int r = 0; r < h; ++r) {
        const char* line = rows[r];
        for (int c = 0; c < w && line[c] != '\0'; ++c) {
            char ch = line[c];
            if (ch == '#') {
                vp_oled_pixel(fb, ox + c, oy + r, bright);
            } else if (ch == '+') {
                vp_oled_pixel(fb, ox + c, oy + r, mid);
            } else if (ch == '.') {
                vp_oled_pixel(fb, ox + c, oy + r, dim);
            }
        }
    }
}
