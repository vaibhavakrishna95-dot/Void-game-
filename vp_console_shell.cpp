/*
 * VoidPulse OLED-01 — Virtual Translucent Console & OLED Post-Processor (C++14)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#include "vp_console_shell.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace vp {

namespace {

inline uint32_t pack_bgra(uint8_t r, uint8_t g, uint8_t b) {
    return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

inline uint8_t clamp_u8(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return (uint8_t)v;
}

/* Minimal 3x5 tiny label font for hardware silkscreen & key legend */
void tiny_glyph(char ch, uint8_t rows[5]) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    std::memset(rows, 0, 5);
    switch (ch) {
        case 'A': rows[0]=2; rows[1]=5; rows[2]=7; rows[3]=5; rows[4]=5; break;
        case 'B': rows[0]=6; rows[1]=5; rows[2]=6; rows[3]=5; rows[4]=6; break;
        case 'C': rows[0]=3; rows[1]=4; rows[2]=4; rows[3]=4; rows[4]=3; break;
        case 'D': rows[0]=6; rows[1]=5; rows[2]=5; rows[3]=5; rows[4]=6; break;
        case 'E': rows[0]=7; rows[1]=4; rows[2]=6; rows[3]=4; rows[4]=7; break;
        case 'F': rows[0]=7; rows[1]=4; rows[2]=6; rows[3]=4; rows[4]=4; break;
        case 'G': rows[0]=3; rows[1]=4; rows[2]=5; rows[3]=5; rows[4]=3; break;
        case 'H': rows[0]=5; rows[1]=5; rows[2]=7; rows[3]=5; rows[4]=5; break;
        case 'I': rows[0]=7; rows[1]=2; rows[2]=2; rows[3]=2; rows[4]=7; break;
        case 'J': rows[0]=1; rows[1]=1; rows[2]=1; rows[3]=5; rows[4]=2; break;
        case 'K': rows[0]=5; rows[1]=5; rows[2]=6; rows[3]=5; rows[4]=5; break;
        case 'L': rows[0]=4; rows[1]=4; rows[2]=4; rows[3]=4; rows[4]=7; break;
        case 'M': rows[0]=5; rows[1]=7; rows[2]=7; rows[3]=5; rows[4]=5; break;
        case 'N': rows[0]=5; rows[1]=7; rows[2]=7; rows[3]=5; rows[4]=5; break;
        case 'O': rows[0]=2; rows[1]=5; rows[2]=5; rows[3]=5; rows[4]=2; break;
        case 'P': rows[0]=6; rows[1]=5; rows[2]=6; rows[3]=4; rows[4]=4; break;
        case 'Q': rows[0]=2; rows[1]=5; rows[2]=5; rows[3]=7; rows[4]=3; break;
        case 'R': rows[0]=6; rows[1]=5; rows[2]=6; rows[3]=5; rows[4]=5; break;
        case 'S': rows[0]=3; rows[1]=4; rows[2]=2; rows[3]=1; rows[4]=6; break;
        case 'T': rows[0]=7; rows[1]=2; rows[2]=2; rows[3]=2; rows[4]=2; break;
        case 'U': rows[0]=5; rows[1]=5; rows[2]=5; rows[3]=5; rows[4]=7; break;
        case 'V': rows[0]=5; rows[1]=5; rows[2]=5; rows[3]=2; rows[4]=2; break;
        case 'W': rows[0]=5; rows[1]=5; rows[2]=7; rows[3]=7; rows[4]=5; break;
        case 'X': rows[0]=5; rows[1]=5; rows[2]=2; rows[3]=5; rows[4]=5; break;
        case 'Y': rows[0]=5; rows[1]=5; rows[2]=2; rows[3]=2; rows[4]=2; break;
        case 'Z': rows[0]=7; rows[1]=1; rows[2]=2; rows[3]=4; rows[4]=7; break;
        case '0': rows[0]=7; rows[1]=5; rows[2]=5; rows[3]=5; rows[4]=7; break;
        case '1': rows[0]=2; rows[1]=6; rows[2]=2; rows[3]=2; rows[4]=7; break;
        case '2': rows[0]=6; rows[1]=1; rows[2]=2; rows[3]=4; rows[4]=7; break;
        case '-': rows[0]=0; rows[1]=0; rows[2]=7; rows[3]=0; rows[4]=0; break;
        case ':': rows[0]=0; rows[1]=2; rows[2]=0; rows[3]=2; rows[4]=0; break;
        case '/': rows[0]=1; rows[1]=1; rows[2]=2; rows[3]=4; rows[4]=4; break;
        case '|': rows[0]=2; rows[1]=2; rows[2]=2; rows[3]=2; rows[4]=2; break;
        case '<': rows[0]=1; rows[1]=2; rows[2]=4; rows[3]=2; rows[4]=1; break;
        case '>': rows[0]=4; rows[1]=2; rows[2]=1; rows[3]=2; rows[4]=4; break;
        case '[': rows[0]=6; rows[1]=4; rows[2]=4; rows[3]=4; rows[4]=6; break;
        case ']': rows[0]=3; rows[1]=1; rows[2]=1; rows[3]=1; rows[4]=3; break;
        default: break;
    }
}

/* Console geometry constants inside 960x640 viewport */
constexpr int SHELL_X = 165;
constexpr int SHELL_Y = 38;
constexpr int SHELL_W = 630;
constexpr int SHELL_H = 548;

constexpr int OLED_SCALE = 2; /* 256*2 = 512, 144*2 = 288 */
constexpr int OLED_DST_X = 480 - (VP_OLED_W * OLED_SCALE) / 2; /* 224 */
constexpr int OLED_DST_Y = 82;

constexpr int LKEY_X = 246, LKEY_Y = 432, LKEY_W = 212, LKEY_H = 122;
constexpr int RKEY_X = 502, RKEY_Y = 432, RKEY_W = 212, RKEY_H = 122;

constexpr int LPILL_X = 152, LPILL_Y = 168, LPILL_W = 20, LPILL_H = 112;
constexpr int RPILL_X = 788, RPILL_Y = 168, RPILL_W = 20, RPILL_H = 112;

} // namespace

ConsoleShellRenderer::ConsoleShellRenderer()
    : frame_(VP_WIN_W * VP_WIN_H, 0xFF000000u),
      studio_bg_(VP_WIN_W * VP_WIN_H, 0xFF000000u) {
    build_static_studio_bg();
}

void ConsoleShellRenderer::build_static_studio_bg() {
    for (int y = 0; y < VP_WIN_H; ++y) {
        float ny = (float)y / (float)VP_WIN_H;
        for (int x = 0; x < VP_WIN_W; ++x) {
            float nx = (float)x / (float)VP_WIN_W - 0.5f;
            float vignette = 1.0f - std::min(1.0f, (nx * nx * 1.4f + (ny - 0.45f) * (ny - 0.45f) * 1.1f));
            int r = (int)(12 + vignette * 18);
            int g = (int)(14 + vignette * 21);
            int b = (int)(20 + vignette * 28);
            studio_bg_[y * VP_WIN_W + x] = pack_bgra((uint8_t)r, (uint8_t)g, (uint8_t)b);
        }
    }
}

void ConsoleShellRenderer::blend_pixel(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if ((unsigned)x >= (unsigned)VP_WIN_W || (unsigned)y >= (unsigned)VP_WIN_H || a == 0) return;
    uint32_t& dst = frame_[y * VP_WIN_W + x];
    if (a == 255) {
        dst = pack_bgra(r, g, b);
        return;
    }
    uint32_t dr = (dst >> 16) & 0xFFu;
    uint32_t dg = (dst >> 8) & 0xFFu;
    uint32_t db = dst & 0xFFu;
    uint32_t inv = 255u - (uint32_t)a;
    uint8_t nr = (uint8_t)((r * (uint32_t)a + dr * inv) >> 8);
    uint8_t ng = (uint8_t)((g * (uint32_t)a + dg * inv) >> 8);
    uint8_t nb = (uint8_t)((b * (uint32_t)a + db * inv) >> 8);
    dst = pack_bgra(nr, ng, nb);
}

void ConsoleShellRenderer::fill_round_rect(int x, int y, int w, int h, int rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int x0 = std::max(0, x);
    int y0 = std::max(0, y);
    int x1 = std::min(VP_WIN_W, x + w);
    int y1 = std::min(VP_WIN_H, y + h);
    int r2 = rad * rad;

    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            int dx = 0, dy = 0;
            if (px < x + rad) dx = (x + rad) - px;
            else if (px >= x + w - rad) dx = px - (x + w - rad - 1);
            if (py < y + rad) dy = (y + rad) - py;
            else if (py >= y + h - rad) dy = py - (y + h - rad - 1);
            if (dx * dx + dy * dy <= r2) {
                blend_pixel(px, py, r, g, b, a);
            }
        }
    }
}

void ConsoleShellRenderer::stroke_round_rect(int x, int y, int w, int h, int rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int x0 = std::max(0, x);
    int y0 = std::max(0, y);
    int x1 = std::min(VP_WIN_W, x + w);
    int y1 = std::min(VP_WIN_H, y + h);
    int r2_out = rad * rad;
    int r2_in = (rad - 2) * (rad - 2);

    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            int dx = 0, dy = 0;
            if (px < x + rad) dx = (x + rad) - px;
            else if (px >= x + w - rad) dx = px - (x + w - rad - 1);
            if (py < y + rad) dy = (y + rad) - py;
            else if (py >= y + h - rad) dy = py - (y + h - rad - 1);

            bool on_border = (px <= x + 1 || px >= x + w - 2 || py <= y + 1 || py >= y + h - 2);
            int d2 = dx * dx + dy * dy;
            if ((dx > 0 && dy > 0 && d2 <= r2_out && d2 >= r2_in) || ((dx == 0 || dy == 0) && on_border)) {
                blend_pixel(px, py, r, g, b, a);
            }
        }
    }
}

void ConsoleShellRenderer::draw_radial_glow(float cx, float cy, float radius, vp_rgb_t col, float intensity) {
    if (intensity <= 0.01f) return;
    int x0 = std::max(0, (int)(cx - radius));
    int y0 = std::max(0, (int)(cy - radius));
    int x1 = std::min(VP_WIN_W, (int)(cx + radius) + 1);
    int y1 = std::min(VP_WIN_H, (int)(cy + radius) + 1);
    float inv_r = 1.0f / radius;

    for (int py = y0; py < y1; ++py) {
        float dy = ((float)py - cy) * inv_r;
        float dy2 = dy * dy;
        for (int px = x0; px < x1; ++px) {
            float dx = ((float)px - cx) * inv_r;
            float d2 = dx * dx + dy2;
            if (d2 >= 1.0f) continue;
            float falloff = (1.0f - d2);
            falloff *= falloff * intensity;
            uint32_t& dst = frame_[py * VP_WIN_W + px];
            int r = ((dst >> 16) & 0xFF) + (int)((float)col.r * falloff);
            int g = ((dst >> 8) & 0xFF) + (int)((float)col.g * falloff);
            int b = (dst & 0xFF) + (int)((float)col.b * falloff);
            dst = pack_bgra(clamp_u8(r), clamp_u8(g), clamp_u8(b));
        }
    }
}

void ConsoleShellRenderer::draw_small_text(int x, int y, const char* txt, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int cx = x;
    for (int i = 0; txt[i] != '\0'; ++i) {
        uint8_t rows[5];
        tiny_glyph(txt[i], rows);
        for (int ry = 0; ry < 5; ++ry) {
            for (int rx = 0; rx < 3; ++rx) {
                if (rows[ry] & (1u << (2 - rx))) {
                    blend_pixel(cx + rx, y + ry, r, g, b, a);
                }
            }
        }
        cx += 4;
    }
}

void ConsoleShellRenderer::draw_oled_rect_scaled(const vp_oled_fb_t& oled, vp_theme_id_t theme, int dst_x, int dst_y, int scale) {
    vp_theme_palette_t pal = vp_get_theme_palette(theme);

    for (int oy = 0; oy < VP_OLED_H; ++oy) {
        for (int ox = 0; ox < VP_OLED_W; ++ox) {
            uint8_t cur = oled.pixels[oy][ox];
            uint8_t ph  = (uint8_t)((oled.phosphor[oy][ox] * 3) / 5);
            uint8_t val = (cur > ph) ? cur : ph;

            /* Subtle neighbor bloom bleed */
            if (val < 200) {
                int nb = 0;
                if (ox > 0) nb += oled.pixels[oy][ox - 1];
                if (ox + 1 < VP_OLED_W) nb += oled.pixels[oy][ox + 1];
                if (oy > 0) nb += oled.pixels[oy - 1][ox];
                if (oy + 1 < VP_OLED_H) nb += oled.pixels[oy + 1][ox];
                int halo = nb >> 4;
                if (halo > val) val = (uint8_t)halo;
            }

            uint8_t pr = pal.bg.r, pg = pal.bg.g, pb = pal.bg.b;
            if (val > 0) {
                float t = (float)val / 255.0f;
                pr = clamp_u8((int)((float)pal.bg.r + ((float)pal.fg_bright.r - (float)pal.bg.r) * t));
                pg = clamp_u8((int)((float)pal.bg.g + ((float)pal.fg_bright.g - (float)pal.bg.g) * t));
                pb = clamp_u8((int)((float)pal.bg.b + ((float)pal.fg_bright.b - (float)pal.bg.b) * t));
            }

            uint32_t main_col = pack_bgra(pr, pg, pb);
            uint32_t scan_col = pack_bgra((uint8_t)(pr * 82 / 100), (uint8_t)(pg * 82 / 100), (uint8_t)(pb * 82 / 100));

            for (int sy = 0; sy < scale; ++sy) {
                int py = dst_y + oy * scale + sy;
                if ((unsigned)py >= (unsigned)VP_WIN_H) continue;
                uint32_t row_col = (scale >= 2 && sy == scale - 1) ? scan_col : main_col;
                for (int sx = 0; sx < scale; ++sx) {
                    int px = dst_x + ox * scale + sx;
                    if ((unsigned)px < (unsigned)VP_WIN_W) {
                        frame_[py * VP_WIN_W + px] = row_col;
                    }
                }
            }
        }
    }
}

void ConsoleShellRenderer::render(const vp_oled_fb_t& oled,
                                  const vp_led_state_t& leds,
                                  vp_theme_id_t theme,
                                  bool cinema_view,
                                  bool muted,
                                  const ConsoleButtonState& btns) {
    std::memcpy(frame_.data(), studio_bg_.data(), frame_.size() * sizeof(uint32_t));

    if (cinema_view) {
        /* Cinema / Full-Focus OLED Display Mode */
        int scale = 3; /* 768 x 432 */
        int ox = (VP_WIN_W - VP_OLED_W * scale) / 2;
        int oy = (VP_WIN_H - VP_OLED_H * scale) / 2 - 12;

        draw_radial_glow(140.0f, 310.0f, 260.0f, leds.left, leds.left_intensity * 0.55f);
        draw_radial_glow(820.0f, 310.0f, 260.0f, leds.right, leds.right_intensity * 0.55f);

        fill_round_rect(ox - 16, oy - 16, VP_OLED_W * scale + 32, VP_OLED_H * scale + 32, 16, 12, 15, 22, 240);
        stroke_round_rect(ox - 16, oy - 16, VP_OLED_W * scale + 32, VP_OLED_H * scale + 32, 16, 65, 80, 105, 190);
        draw_oled_rect_scaled(oled, theme, ox, oy, scale);

        draw_small_text(ox, oy + VP_OLED_H * scale + 26,
                        "WASD/ARROWS:STEER | SPACE/Z:FIRE | SHIFT/X:DASH | E/C:OVERDRIVE | T:THEME | V:CONSOLE | M:MUTE",
                        130, 145, 170, 220);
        return;
    }

    /* Hardware Handheld Console Mode */
    /* Top USB power cable */
    fill_round_rect(468, 0, 24, 42, 4, 215, 222, 232, 235);
    fill_round_rect(460, 26, 40, 18, 5, 185, 192, 204, 255);

    /* Outer drop shadow */
    fill_round_rect(SHELL_X + 8, SHELL_Y + 12, SHELL_W, SHELL_H, 28, 4, 6, 10, 180);

    /* Reactive RGB side LED light diffusion inside & around translucent shell */
    draw_radial_glow((float)(SHELL_X + 34), 255.0f, 195.0f, leds.left, leds.left_intensity * 0.80f);
    draw_radial_glow((float)(SHELL_X + SHELL_W - 34), 255.0f, 195.0f, leds.right, leds.right_intensity * 0.80f);
    draw_radial_glow((float)(SHELL_X + 42), 455.0f, 140.0f, leds.left, leds.left_intensity * 0.45f);
    draw_radial_glow((float)(SHELL_X + SHELL_W - 42), 455.0f, 140.0f, leds.right, leds.right_intensity * 0.45f);

    /* Translucent smoky-acrylic main chassis */
    fill_round_rect(SHELL_X, SHELL_Y, SHELL_W, SHELL_H, 26, 32, 38, 48, 175);
    stroke_round_rect(SHELL_X, SHELL_Y, SHELL_W, SHELL_H, 26, 145, 165, 195, 150);

    /* Internal dark PCB plate & copper/silver traces */
    fill_round_rect(SHELL_X + 18, SHELL_Y + 20, SHELL_W - 36, SHELL_H - 40, 18, 16, 20, 28, 220);
    stroke_round_rect(SHELL_X + 18, SHELL_Y + 20, SHELL_W - 36, SHELL_H - 40, 18, 55, 68, 86, 140);

    /* Glowing internal side LED bars */
    uint8_t lr = clamp_u8((int)(leds.left.r * leds.left_intensity));
    uint8_t lg = clamp_u8((int)(leds.left.g * leds.left_intensity));
    uint8_t lb = clamp_u8((int)(leds.left.b * leds.left_intensity));
    uint8_t rr = clamp_u8((int)(leds.right.r * leds.right_intensity));
    uint8_t rg = clamp_u8((int)(leds.right.g * leds.right_intensity));
    uint8_t rb = clamp_u8((int)(leds.right.b * leds.right_intensity));

    fill_round_rect(SHELL_X + 9, 108, 7, 320, 3, lr, lg, lb, 235);
    fill_round_rect(SHELL_X + SHELL_W - 16, 108, 7, 320, 3, rr, rg, rb, 235);

    /* I2C-style OLED Carrier Board & 4 corner hex standoffs */
    int mod_x = OLED_DST_X - 24;
    int mod_y = OLED_DST_Y - 20;
    int mod_w = VP_OLED_W * OLED_SCALE + 48;
    int mod_h = VP_OLED_H * OLED_SCALE + 56;
    fill_round_rect(mod_x, mod_y, mod_w, mod_h, 12, 20, 26, 38, 245);
    stroke_round_rect(mod_x, mod_y, mod_w, mod_h, 12, 84, 102, 128, 180);

    /* 4 corner standoffs/screws */
    int screw_pts[4][2] = {
        { mod_x + 12, mod_y + 12 },
        { mod_x + mod_w - 12, mod_y + 12 },
        { mod_x + 12, mod_y + mod_h - 12 },
        { mod_x + mod_w - 12, mod_y + mod_h - 12 }
    };
    for (int i = 0; i < 4; ++i) {
        fill_round_rect(screw_pts[i][0] - 5, screw_pts[i][1] - 5, 10, 10, 5, 160, 172, 190, 230);
        fill_round_rect(screw_pts[i][0] - 2, screw_pts[i][1] - 2, 4, 4, 2, 45, 54, 68, 255);
    }

    /* Soldered 4-pin OLED header & PCB silkscreen */
    for (int p = 0; p < 4; ++p) {
        int px = 446 + p * 18;
        int py = mod_y + mod_h - 14;
        fill_round_rect(px, py, 8, 8, 4, 195, 175, 110, 230);
        fill_round_rect(px + 2, py + 2, 4, 4, 2, 30, 34, 42, 255);
    }
    draw_small_text(mod_x + 34, mod_y + mod_h - 13, "VOIDPULSE-01", 130, 150, 178, 210);
    draw_small_text(mod_x + mod_w - 94, mod_y + mod_h - 13, muted ? "AUDIO:MUTE" : "AUDIO:ON", 130, 150, 178, 210);

    /* Crisp Active OLED Glass Bezel & Pixels */
    fill_round_rect(OLED_DST_X - 4, OLED_DST_Y - 4, VP_OLED_W * OLED_SCALE + 8, VP_OLED_H * OLED_SCALE + 8, 4, 4, 5, 8, 255);
    draw_oled_rect_scaled(oled, theme, OLED_DST_X, OLED_DST_Y, OLED_SCALE);

    /* Two Vertical White Pill Side Buttons */
    int lp_off = btns.side_left_pill ? 2 : 0;
    int rp_off = btns.side_right_pill ? 2 : 0;
    fill_round_rect(LPILL_X + lp_off, LPILL_Y, LPILL_W, LPILL_H, 10, 222, 228, 238, 245);
    stroke_round_rect(LPILL_X + lp_off, LPILL_Y, LPILL_W, LPILL_H, 10, 140, 150, 168, 220);
    draw_small_text(LPILL_X + lp_off + 8, LPILL_Y + 52, "T", 45, 52, 65, 220);

    fill_round_rect(RPILL_X - rp_off, RPILL_Y, RPILL_W, RPILL_H, 10, 222, 228, 238, 245);
    stroke_round_rect(RPILL_X - rp_off, RPILL_Y, RPILL_W, RPILL_H, 10, 140, 150, 168, 220);
    draw_small_text(RPILL_X - rp_off + 8, RPILL_Y + 52, "V", 45, 52, 65, 220);

    /* Two Large Bottom Tactile Mechanical Keycaps */
    auto draw_keycap = [&](int x, int y, int w, int h, bool pressed, const char* lbl) {
        int dy = pressed ? 4 : 0;
        fill_round_rect(x - 4, y + 4, w + 8, h + 4, 16, 10, 12, 18, 210);
        uint8_t base = pressed ? 78 : 64;
        fill_round_rect(x, y + dy, w, h, 14, base, (uint8_t)(base + 4), (uint8_t)(base + 12), 255);
        fill_round_rect(x + 12, y + 10 + dy, w - 24, h - 24, 10, (uint8_t)(base + 14), (uint8_t)(base + 18), (uint8_t)(base + 26), 255);
        stroke_round_rect(x, y + dy, w, h, 14, 118, 128, 145, 190);
        draw_small_text(x + w / 2 - (int)std::strlen(lbl) * 2, y + h / 2 - 3 + dy, lbl, 210, 220, 235, 230);
    };

    draw_keycap(LKEY_X, LKEY_Y, LKEY_W, LKEY_H, btns.left_keycap,  "< STEER >");
    draw_keycap(RKEY_X, RKEY_Y, RKEY_W, RKEY_H, btns.right_keycap, "FIRE / GO >");

    /* Bottom Studio Control Bar */
    draw_small_text(132, VP_WIN_H - 22,
                    "MOVE:WASD/ARROWS  FIRE:SPACE/Z  DASH:SHIFT/X  OVERDRIVE:E/C  THEME:T  CINEMA:V  MUTE:M  FULL:F11",
                    128, 144, 168, 220);
}

ConsoleHitZone ConsoleShellRenderer::hit_test(int win_x, int win_y, int client_w, int client_h, bool cinema_view) const {
    if (cinema_view || client_w <= 0 || client_h <= 0) return ConsoleHitZone::NONE;
    int vx = (win_x * VP_WIN_W) / client_w;
    int vy = (win_y * VP_WIN_H) / client_h;

    if (vx >= LKEY_X && vx <= LKEY_X + LKEY_W && vy >= LKEY_Y && vy <= LKEY_Y + LKEY_H) return ConsoleHitZone::LEFT_KEYCAP;
    if (vx >= RKEY_X && vx <= RKEY_X + RKEY_W && vy >= RKEY_Y && vy <= RKEY_Y + RKEY_H) return ConsoleHitZone::RIGHT_KEYCAP;
    if (vx >= LPILL_X && vx <= LPILL_X + LPILL_W && vy >= LPILL_Y && vy <= LPILL_Y + LPILL_H) return ConsoleHitZone::SIDE_LEFT_PILL;
    if (vx >= RPILL_X && vx <= RPILL_X + RPILL_W && vy >= RPILL_Y && vy <= RPILL_Y + RPILL_H) return ConsoleHitZone::SIDE_RIGHT_PILL;
    return ConsoleHitZone::NONE;
}

} // namespace vp
