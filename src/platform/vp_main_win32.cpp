/*
 * VoidPulse OLED-01 — Win32 Native Window, High-Precision Loop & Input Driver
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../core/vp_types.h"
#include "../core/vp_audio.h"
#include "../game/vp_engine.hpp"
#include "vp_console_shell.hpp"
#include <cstring>

namespace {

struct AppContext {
    vp::VoidPulseEngine*     engine = nullptr;
    vp::ConsoleShellRenderer* shell = nullptr;
    bool                     running = true;
    bool                     fullscreen = false;
    WINDOWPLACEMENT          prev_placement = {};
    bool                     keys_down[256] = {};
    bool                     keys_prev[256] = {};
    bool                     mouse_left_down = false;
    vp::ConsoleHitZone       mouse_zone = vp::ConsoleHitZone::NONE;
    bool                     mouse_clicked_pill_left = false;
    bool                     mouse_clicked_pill_right = false;
    bool                     mouse_clicked_rkey = false;
};

AppContext* g_app = nullptr;

void toggle_fullscreen(HWND hwnd) {
    if (!g_app) return;
    DWORD style = GetWindowLongA(hwnd, GWL_STYLE);
    if (!g_app->fullscreen) {
        MONITORINFO mi;
        std::memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        if (GetWindowPlacement(hwnd, &g_app->prev_placement) &&
            GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongA(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd, HWND_TOP,
                         mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_app->fullscreen = true;
        }
    } else {
        SetWindowLongA(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &g_app->prev_placement);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_app->fullscreen = false;
    }
}

LRESULT CALLBACK vp_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
            if (g_app) g_app->running = false;
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
            if (wp < 256) g_app->keys_down[wp] = true;
            if ((lp & (1 << 30)) == 0 && g_app && g_app->engine) {
                if (wp == 'T') g_app->engine->cycle_theme();
                else if (wp == 'V') g_app->engine->toggle_cinema_view();
                else if (wp == 'M') g_app->engine->toggle_mute();
                else if (wp == 'P') g_app->engine->trigger_pause_toggle();
                else if (wp == VK_F11) toggle_fullscreen(hwnd);
            }
            return 0;
        case WM_KEYUP:
            if (wp < 256) g_app->keys_down[wp] = false;
            return 0;
        case WM_KILLFOCUS:
            if (g_app) {
                std::memset(g_app->keys_down, 0, sizeof(g_app->keys_down));
                g_app->mouse_left_down = false;
                g_app->mouse_zone = vp::ConsoleHitZone::NONE;
            }
            return 0;
        case WM_LBUTTONDOWN: {
            if (g_app && g_app->shell && g_app->engine) {
                RECT rc;
                GetClientRect(hwnd, &rc);
                int mx = (int)(short)LOWORD(lp);
                int my = (int)(short)HIWORD(lp);
                vp::ConsoleHitZone z = g_app->shell->hit_test(mx, my, rc.right - rc.left, rc.bottom - rc.top, g_app->engine->cinema_view());
                g_app->mouse_left_down = true;
                g_app->mouse_zone = z;
                if (z == vp::ConsoleHitZone::SIDE_LEFT_PILL) g_app->mouse_clicked_pill_left = true;
                else if (z == vp::ConsoleHitZone::SIDE_RIGHT_PILL) g_app->mouse_clicked_pill_right = true;
                else if (z == vp::ConsoleHitZone::RIGHT_KEYCAP) g_app->mouse_clicked_rkey = true;
            }
            return 0;
        }
        case WM_LBUTTONUP:
            if (g_app) {
                g_app->mouse_left_down = false;
                g_app->mouse_zone = vp::ConsoleHitZone::NONE;
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        default:
            return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

bool edge_pressed(const AppContext& ctx, int vk) {
    return ctx.keys_down[vk] && !ctx.keys_prev[vk];
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    vp_audio_init();

    vp::VoidPulseEngine engine("voidpulse_save.dat", true);
    vp::ConsoleShellRenderer shell;

    AppContext app;
    app.engine = &engine;
    app.shell = &shell;
    g_app = &app;

    WNDCLASSEXA wc;
    std::memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = vp_wnd_proc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = "VoidPulseOLEDWindowClass";
    if (!RegisterClassExA(&wc)) {
        vp_audio_shutdown();
        return 1;
    }

    RECT wr = { 0, 0, VP_WIN_W, VP_WIN_H };
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);

    HWND hwnd = CreateWindowExA(
        0,
        wc.lpszClassName,
        "VOIDPULSE // OLED-01 (C/C++ Edition)",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) {
        vp_audio_shutdown();
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    BITMAPINFO bmi;
    std::memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = VP_WIN_W;
    bmi.bmiHeader.biHeight = -VP_WIN_H; /* Top-down DIB */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    LARGE_INTEGER freq, prev_cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev_cnt);
    double accum = 0.0;

    HDC hdc = GetDC(hwnd);

    while (app.running && !engine.wants_quit()) {
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                app.running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (!app.running) break;

        if (app.mouse_clicked_pill_left) {
            app.mouse_clicked_pill_left = false;
            engine.cycle_theme();
        }
        if (app.mouse_clicked_pill_right) {
            app.mouse_clicked_pill_right = false;
            engine.toggle_cinema_view();
        }

        LARGE_INTEGER now_cnt;
        QueryPerformanceCounter(&now_cnt);
        double frame_dt = (double)(now_cnt.QuadPart - prev_cnt.QuadPart) / (double)freq.QuadPart;
        prev_cnt = now_cnt;
        if (frame_dt > 0.1) frame_dt = 0.1;
        accum += frame_dt;

        while (accum >= (double)VP_FIXED_DT) {
            vp::InputState in;
            if (app.keys_down[VK_LEFT] || app.keys_down['A'])  in.move_x -= 1.0f;
            if (app.keys_down[VK_RIGHT] || app.keys_down['D']) in.move_x += 1.0f;
            if (app.keys_down[VK_UP] || app.keys_down['W'])    in.move_y -= 1.0f;
            if (app.keys_down[VK_DOWN] || app.keys_down['S'])  in.move_y += 1.0f;

            in.fire_held = app.keys_down[VK_SPACE] || app.keys_down['Z'] || app.keys_down['J'] ||
                           (app.mouse_left_down && app.mouse_zone == vp::ConsoleHitZone::RIGHT_KEYCAP);

            in.up_pressed    = edge_pressed(app, VK_UP) || edge_pressed(app, 'W');
            in.down_pressed  = edge_pressed(app, VK_DOWN) || edge_pressed(app, 'S');
            in.left_pressed  = edge_pressed(app, VK_LEFT) || edge_pressed(app, 'A');
            in.right_pressed = edge_pressed(app, VK_RIGHT) || edge_pressed(app, 'D');

            in.fire_pressed = edge_pressed(app, VK_SPACE) || edge_pressed(app, 'Z') ||
                              edge_pressed(app, 'J') || app.mouse_clicked_rkey;
            in.dash_pressed = edge_pressed(app, VK_SHIFT) || edge_pressed(app, 'X') || edge_pressed(app, 'K');
            in.overdrive_pressed = edge_pressed(app, 'E') || edge_pressed(app, 'C') || edge_pressed(app, 'L');
            in.confirm_pressed = edge_pressed(app, VK_RETURN);
            in.back_pressed = edge_pressed(app, VK_ESCAPE);

            app.mouse_clicked_rkey = false;
            std::memcpy(app.keys_prev, app.keys_down, sizeof(app.keys_prev));

            engine.update(VP_FIXED_DT, in);
            accum -= (double)VP_FIXED_DT;
        }

        engine.render();

        vp::ConsoleButtonState btns;
        btns.left_keycap = app.keys_down[VK_LEFT] || app.keys_down[VK_RIGHT] ||
                           app.keys_down['A'] || app.keys_down['D'] ||
                           (app.mouse_left_down && app.mouse_zone == vp::ConsoleHitZone::LEFT_KEYCAP);
        btns.right_keycap = app.keys_down[VK_SPACE] || app.keys_down['Z'] || app.keys_down[VK_RETURN] ||
                            (app.mouse_left_down && app.mouse_zone == vp::ConsoleHitZone::RIGHT_KEYCAP);
        btns.side_left_pill = app.keys_down['T'] || (app.mouse_left_down && app.mouse_zone == vp::ConsoleHitZone::SIDE_LEFT_PILL);
        btns.side_right_pill = app.keys_down['V'] || (app.mouse_left_down && app.mouse_zone == vp::ConsoleHitZone::SIDE_RIGHT_PILL);

        shell.render(engine.framebuffer(), engine.leds(), engine.theme(),
                     engine.cinema_view(), engine.save_data().muted != 0, btns);

        RECT rc;
        GetClientRect(hwnd, &rc);
        int cw = rc.right - rc.left;
        int ch = rc.bottom - rc.top;
        if (cw > 0 && ch > 0) {
            SetStretchBltMode(hdc, COLORONCOLOR);
            StretchDIBits(hdc, 0, 0, cw, ch,
                          0, 0, VP_WIN_W, VP_WIN_H,
                          shell.bgra_pixels(), &bmi, DIB_RGB_COLORS, SRCCOPY);
        }

        Sleep(1);
    }

    ReleaseDC(hwnd, hdc);
    vp_audio_shutdown();
    return 0;
}
