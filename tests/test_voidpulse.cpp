/*
 * VoidPulse OLED-01 — Automated C11 & C++14 Engine Verification Suite
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#include "../src/core/vp_types.h"
#include "../src/core/vp_math.h"
#include "../src/core/vp_oled.h"
#include "../src/core/vp_save.h"
#include "../src/game/vp_engine.hpp"
#include "../src/platform/vp_console_shell.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace {

void test_math_and_clipping() {
    vp_rng_t rng;
    vp_rng_seed(&rng, 12345u);
    uint32_t a = vp_rng_next_u32(&rng);
    uint32_t b = vp_rng_next_u32(&rng);
    assert(a != b);

    vp_vec3_t p0 = vp_vec3(0.0f, 0.0f, 0.1f);
    vp_vec3_t p1 = vp_vec3(2.0f, 0.0f, 2.1f);
    bool vis = vp_clip_segment_near(&p0, &p1, 0.5f);
    assert(vis);
    assert(p0.z >= 0.499f && p0.z <= 0.501f);
    assert(p0.x > 0.39f && p0.x < 0.41f);

    vp_proj_t pr = vp_project_point(vp_vec3(0.0f, 0.0f, 4.0f), 0.0f, 0.0f, 160.0f);
    assert(pr.visible);
    assert(pr.sx > 127.0f && pr.sx < 129.0f);
}

void test_oled_rasterizer() {
    vp_oled_fb_t fb;
    vp_oled_init(&fb);
    vp_oled_draw_box3d(&fb, vp_vec3(0.0f, 0.0f, 6.0f), vp_vec3(1.0f, 1.0f, 1.0f),
                       vp_vec3(0.2f, 0.4f, 0.1f), 0.0f, 0.0f, 160.0f, 255, true);
    int lit = 0;
    for (int y = 0; y < VP_OLED_H; ++y) {
        for (int x = 0; x < VP_OLED_W; ++x) {
            if (fb.pixels[y][x] > 0) ++lit;
        }
    }
    assert(lit > 60);

    vp_oled_draw_text_centered(&fb, 10, "VOIDPULSE", 240, 1);
    vp_oled_decay_phosphor(&fb, 20);
    assert(fb.phosphor[10][VP_OLED_W / 2] >= 0);
}

void test_save_crc32_and_tamper_detection() {
    const char* path = "build/test_save.dat";
    vp_save_data_t data;
    vp_save_init_defaults(&data);
    data.best_scores[VP_MODE_ARCADE] = 4200;
    int pos = vp_save_insert_score(&data, "VKS", 4200, 7, VP_MODE_ARCADE);
    assert(pos == 0);
    assert(vp_save_write(path, &data));

    vp_save_data_t loaded;
    assert(vp_save_load(path, &loaded));
    assert(loaded.best_scores[VP_MODE_ARCADE] == 4200);
    assert(std::strcmp(loaded.leaderboard[0].initials, "VKS") == 0);

    /* Corrupt 1 byte and verify CRC32 rejects tampered file */
    {
        std::fstream fs(path, std::ios::in | std::ios::out | std::ios::binary);
        assert(fs.is_open());
        fs.seekp(12);
        char bad = 0x5A;
        fs.write(&bad, 1);
    }
    vp_save_data_t tampered;
    assert(!vp_save_load(path, &tampered));
    assert(tampered.best_scores[VP_MODE_ARCADE] == 0);
}

void test_engine_simulation_and_shell_render() {
    const char* path = "build/test_engine_save.dat";
    std::remove(path);

    vp::VoidPulseEngine engine(path, false);
    assert(engine.state() == vp::GameState::TITLE_ATTRACT);

    /* Start Arcade run deterministically */
    engine.start_new_run(VP_MODE_ARCADE, 998877u);
    assert(engine.state() == vp::GameState::PLAYING);
    assert(engine.player().lives == 3);

    /* Simulate 900 frames (15 seconds) of active strafing & firing */
    for (int f = 0; f < 900; ++f) {
        vp::InputState in;
        in.move_x = ((f / 45) % 2 == 0) ? 0.85f : -0.85f;
        in.fire_held = true;
        in.fire_pressed = (f % 10 == 0);
        if (f == 180) in.dash_pressed = true;
        if (f == 500) in.overdrive_pressed = true;
        engine.update(VP_FIXED_DT, in);
    }
    engine.render();

    /* Verify OLED output has active rendered pixels */
    int oled_lit = 0;
    for (int y = 0; y < VP_OLED_H; ++y) {
        for (int x = 0; x < VP_OLED_W; ++x) {
            if (engine.framebuffer().pixels[y][x] > 0) ++oled_lit;
        }
    }
    assert(oled_lit > 100);

    /* Verify Console Shell renders both Hardware Mode and Cinema Mode cleanly */
    vp::ConsoleShellRenderer shell;
    vp::ConsoleButtonState btns;
    btns.right_keycap = true;
    shell.render(engine.framebuffer(), engine.leds(), VP_THEME_PHOSPHOR, false, false, btns);
    assert(shell.bgra_pixels()[0] != 0);

    engine.toggle_cinema_view();
    assert(engine.cinema_view());
    shell.render(engine.framebuffer(), engine.leds(), VP_THEME_CYBER, true, true, btns);
    assert(shell.bgra_pixels()[VP_WIN_W * (VP_WIN_H / 2) + VP_WIN_W / 2] != 0);
}

} // namespace

int main() {
    test_math_and_clipping();
    test_oled_rasterizer();
    test_save_crc32_and_tamper_detection();
    test_engine_simulation_and_shell_render();
    std::printf("ALL VOIDPULSE C/C++ ENGINE TESTS PASSED.\n");
    return 0;
}
