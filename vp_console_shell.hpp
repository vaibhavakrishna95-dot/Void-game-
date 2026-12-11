/*
 * VoidPulse OLED-01 — Virtual Translucent Console & OLED Post-Processor (C++14)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_CONSOLE_SHELL_HPP
#define VP_CONSOLE_SHELL_HPP

#include "../core/vp_types.h"
#include "../core/vp_oled.h"
#include <vector>
#include <cstdint>

namespace vp {

struct ConsoleButtonState {
    bool left_keycap = false;
    bool right_keycap = false;
    bool side_left_pill = false;
    bool side_right_pill = false;
};

enum class ConsoleHitZone {
    NONE = 0,
    LEFT_KEYCAP,
    RIGHT_KEYCAP,
    SIDE_LEFT_PILL,
    SIDE_RIGHT_PILL
};

class ConsoleShellRenderer {
public:
    ConsoleShellRenderer();

    void render(const vp_oled_fb_t& oled,
                const vp_led_state_t& leds,
                vp_theme_id_t theme,
                bool cinema_view,
                bool muted,
                const ConsoleButtonState& btns);

    ConsoleHitZone hit_test(int win_x, int win_y, int client_w, int client_h, bool cinema_view) const;

    const uint32_t* bgra_pixels() const { return frame_.data(); }
    int width() const { return VP_WIN_W; }
    int height() const { return VP_WIN_H; }

private:
    std::vector<uint32_t> frame_;
    std::vector<uint32_t> studio_bg_; /* Precomputed static studio & chassis base */

    void build_static_studio_bg();
    void blend_pixel(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void fill_round_rect(int x, int y, int w, int h, int rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void stroke_round_rect(int x, int y, int w, int h, int rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    void draw_radial_glow(float cx, float cy, float radius, vp_rgb_t col, float intensity);
    void draw_oled_rect_scaled(const vp_oled_fb_t& oled, vp_theme_id_t theme, int dst_x, int dst_y, int scale);
    void draw_small_text(int x, int y, const char* txt, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
};

} // namespace vp

#endif // VP_CONSOLE_SHELL_HPP
