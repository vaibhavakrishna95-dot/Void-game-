/*
 * VoidPulse OLED-01 — Real-Time Procedural C11 Audio Synthesizer (WinMM PCM)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#include "vp_audio.h"
#include "vp_math.h"
#include <math.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#endif

#define VP_SAMPLE_RATE 22050
#define VP_BUF_SAMPLES 512
#define VP_NUM_BUFFERS 4
#define VP_MAX_VOICES  16

typedef enum vp_wave_e {
    VP_WAVE_SQUARE = 0,
    VP_WAVE_SAW,
    VP_WAVE_TRIANGLE,
    VP_WAVE_NOISE
} vp_wave_t;

typedef struct vp_voice_s {
    bool      active;
    vp_wave_t wave;
    float     phase;
    float     freq;
    float     freq_end;
    float     elapsed;
    float     duration;
    float     gain;
    float     attack;
    uint32_t  noise_lfsr;
    bool      is_music;
} vp_voice_t;

static struct {
    bool            initialized;
    volatile bool   running;
    bool            muted;
    float           sfx_vol;
    float           music_vol;
    vp_music_mode_t music_mode;
    float           music_timer;
    int             music_step;
    vp_voice_t      voices[VP_MAX_VOICES];
#ifdef _WIN32
    HWAVEOUT        hwo;
    HANDLE          event;
    HANDLE          thread;
    CRITICAL_SECTION cs;
    WAVEHDR         hdrs[VP_NUM_BUFFERS];
    int16_t         pcm_bufs[VP_NUM_BUFFERS][VP_BUF_SAMPLES];
#endif
} g_audio;

static void vp_spawn_voice(vp_wave_t wave, float f0, float f1, float dur, float gain, float attack, bool is_music) {
    if (!g_audio.initialized) return;
#ifdef _WIN32
    EnterCriticalSection(&g_audio.cs);
#endif
    int slot = -1;
    float oldest_ratio = -1.0f;
    for (int i = 0; i < VP_MAX_VOICES; ++i) {
        if (!g_audio.voices[i].active) {
            slot = i;
            break;
        }
        float ratio = g_audio.voices[i].elapsed / (g_audio.voices[i].duration + 0.001f);
        if (ratio > oldest_ratio) {
            oldest_ratio = ratio;
            slot = i;
        }
    }
    if (slot >= 0) {
        vp_voice_t* v = &g_audio.voices[slot];
        v->active = true;
        v->wave = wave;
        v->phase = 0.0f;
        v->freq = f0;
        v->freq_end = f1;
        v->elapsed = 0.0f;
        v->duration = dur;
        v->gain = gain;
        v->attack = attack;
        v->noise_lfsr = 0xACE1u + (uint32_t)(slot * 7919);
        v->is_music = is_music;
    }
#ifdef _WIN32
    LeaveCriticalSection(&g_audio.cs);
#endif
}

static float vp_osc_sample(vp_voice_t* v) {
    switch (v->wave) {
        case VP_WAVE_SQUARE:
            return (v->phase < 0.5f) ? 1.0f : -1.0f;
        case VP_WAVE_SAW:
            return 2.0f * v->phase - 1.0f;
        case VP_WAVE_TRIANGLE:
            return 1.0f - 4.0f * fabsf(v->phase - 0.5f);
        case VP_WAVE_NOISE: {
            uint32_t lsb = v->noise_lfsr & 1u;
            v->noise_lfsr >>= 1;
            if (lsb) {
                v->noise_lfsr ^= 0xB400u;
            }
            return (v->noise_lfsr & 1u) ? 0.85f : -0.85f;
        }
        default:
            return 0.0f;
    }
}

static void vp_tick_music(float dt) {
    if (g_audio.music_mode == VP_MUSIC_OFF || g_audio.muted) return;

    /* Original procedural arpeggiator scales (D minor pentatonic / Dorian sci-fi) */
    static const float title_arp[8]  = { 146.83f, 220.00f, 261.63f, 293.66f, 329.63f, 293.66f, 261.63f, 220.00f };
    static const float arcade_bass[8] = { 73.42f, 73.42f, 87.31f, 98.00f, 73.42f, 73.42f, 110.00f, 98.00f };
    static const float arcade_arp[8]  = { 293.66f, 349.23f, 440.00f, 523.25f, 440.00f, 349.23f, 392.00f, 329.63f };
    static const float boss_bass[8]   = { 65.41f, 65.41f, 77.78f, 65.41f, 98.00f, 65.41f, 77.78f, 92.50f };
    static const float zen_pad[8]     = { 196.00f, 246.94f, 293.66f, 392.00f, 329.63f, 293.66f, 246.94f, 220.00f };

    float step_len = 0.16f;
    if (g_audio.music_mode == VP_MUSIC_BOSS) step_len = 0.115f;
    else if (g_audio.music_mode == VP_MUSIC_ZEN) step_len = 0.36f;
    else if (g_audio.music_mode == VP_MUSIC_TITLE) step_len = 0.24f;

    g_audio.music_timer += dt;
    if (g_audio.music_timer >= step_len) {
        g_audio.music_timer -= step_len;
        int idx = g_audio.music_step & 7;
        int bar = (g_audio.music_step >> 3) & 3;
        g_audio.music_step++;

        if (g_audio.music_mode == VP_MUSIC_TITLE) {
            vp_spawn_voice(VP_WAVE_TRIANGLE, title_arp[idx], title_arp[idx], 0.28f, 0.12f, 0.02f, true);
            if ((idx & 3) == 0) {
                vp_spawn_voice(VP_WAVE_SAW, title_arp[0] * 0.5f, title_arp[0] * 0.5f, 0.55f, 0.07f, 0.04f, true);
            }
        } else if (g_audio.music_mode == VP_MUSIC_ARCADE) {
            float transpose = (bar == 3) ? 1.12246f : 1.0f;
            vp_spawn_voice(VP_WAVE_SAW, arcade_bass[idx] * transpose, arcade_bass[idx] * transpose, 0.14f, 0.11f, 0.008f, true);
            if ((idx & 1) == 0) {
                vp_spawn_voice(VP_WAVE_SQUARE, arcade_arp[(idx + bar) & 7] * transpose, arcade_arp[(idx + bar) & 7] * transpose, 0.11f, 0.055f, 0.005f, true);
            }
        } else if (g_audio.music_mode == VP_MUSIC_BOSS) {
            vp_spawn_voice(VP_WAVE_SAW, boss_bass[idx], boss_bass[idx] * 0.98f, 0.10f, 0.13f, 0.004f, true);
            vp_spawn_voice(VP_WAVE_SQUARE, boss_bass[idx] * 4.0f, boss_bass[idx] * 3.8f, 0.07f, 0.06f, 0.003f, true);
        } else if (g_audio.music_mode == VP_MUSIC_ZEN) {
            vp_spawn_voice(VP_WAVE_TRIANGLE, zen_pad[idx], zen_pad[idx], 0.55f, 0.12f, 0.08f, true);
            if ((idx & 3) == 0) {
                vp_spawn_voice(VP_WAVE_TRIANGLE, zen_pad[idx] * 0.5f, zen_pad[idx] * 0.5f, 0.90f, 0.09f, 0.12f, true);
            }
        }
    }
}

static void vp_render_samples(int16_t* out, int count) {
    const float dt = 1.0f / (float)VP_SAMPLE_RATE;
#ifdef _WIN32
    EnterCriticalSection(&g_audio.cs);
#endif
    for (int s = 0; s < count; ++s) {
        vp_tick_music(dt);
        float mix = 0.0f;
        if (!g_audio.muted) {
            for (int i = 0; i < VP_MAX_VOICES; ++i) {
                vp_voice_t* v = &g_audio.voices[i];
                if (!v->active) continue;
                float t = v->elapsed / v->duration;
                if (t >= 1.0f) {
                    v->active = false;
                    continue;
                }
                float env = 1.0f - t;
                if (v->elapsed < v->attack && v->attack > 0.0001f) {
                    env *= (v->elapsed / v->attack);
                }
                float cur_freq = v->freq + (v->freq_end - v->freq) * t;
                if (v->wave == VP_WAVE_NOISE) {
                    /* Noise updates step at rate proportional to cur_freq */
                    v->phase += cur_freq * dt;
                    if (v->phase >= 1.0f) {
                        v->phase -= floorf(v->phase);
                    }
                    mix += vp_osc_sample(v) * v->gain * env * (v->is_music ? g_audio.music_vol : g_audio.sfx_vol);
                } else {
                    v->phase += cur_freq * dt;
                    if (v->phase >= 1.0f) {
                        v->phase -= floorf(v->phase);
                    }
                    mix += vp_osc_sample(v) * v->gain * env * (v->is_music ? g_audio.music_vol : g_audio.sfx_vol);
                }
                v->elapsed += dt;
            }
        }
        if (mix > 0.95f) mix = 0.95f;
        if (mix < -0.95f) mix = -0.95f;
        out[s] = (int16_t)(mix * 28000.0f);
    }
#ifdef _WIN32
    LeaveCriticalSection(&g_audio.cs);
#endif
}

#ifdef _WIN32
static DWORD WINAPI vp_audio_thread_proc(LPVOID param) {
    (void)param;
    while (g_audio.running) {
        WaitForSingleObject(g_audio.event, 40);
        if (!g_audio.running) break;
        for (int i = 0; i < VP_NUM_BUFFERS; ++i) {
            if (g_audio.hdrs[i].dwFlags & WHDR_DONE) {
                vp_render_samples(g_audio.pcm_bufs[i], VP_BUF_SAMPLES);
                waveOutWrite(g_audio.hwo, &g_audio.hdrs[i], sizeof(WAVEHDR));
            }
        }
    }
    return 0;
}
#endif

bool vp_audio_init(void) {
    memset(&g_audio, 0, sizeof(g_audio));
    g_audio.sfx_vol = 0.85f;
    g_audio.music_vol = 0.55f;
    g_audio.music_mode = VP_MUSIC_OFF;

#ifdef _WIN32
    InitializeCriticalSection(&g_audio.cs);
    g_audio.event = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!g_audio.event) {
        return false;
    }

    WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = VP_SAMPLE_RATE;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    if (waveOutOpen(&g_audio.hwo, WAVE_MAPPER, &wfx, (DWORD_PTR)g_audio.event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(g_audio.event);
        g_audio.event = NULL;
        DeleteCriticalSection(&g_audio.cs);
        return false;
    }

    g_audio.initialized = true;
    g_audio.running = true;

    for (int i = 0; i < VP_NUM_BUFFERS; ++i) {
        memset(&g_audio.hdrs[i], 0, sizeof(WAVEHDR));
        g_audio.hdrs[i].lpData = (LPSTR)g_audio.pcm_bufs[i];
        g_audio.hdrs[i].dwBufferLength = sizeof(g_audio.pcm_bufs[i]);
        waveOutPrepareHeader(g_audio.hwo, &g_audio.hdrs[i], sizeof(WAVEHDR));
        vp_render_samples(g_audio.pcm_bufs[i], VP_BUF_SAMPLES);
        waveOutWrite(g_audio.hwo, &g_audio.hdrs[i], sizeof(WAVEHDR));
    }

    g_audio.thread = CreateThread(NULL, 0, vp_audio_thread_proc, NULL, 0, NULL);
    if (!g_audio.thread) {
        vp_audio_shutdown();
        return false;
    }
    return true;
#else
    return false;
#endif
}

void vp_audio_shutdown(void) {
#ifdef _WIN32
    if (!g_audio.initialized) return;
    g_audio.running = false;
    if (g_audio.event) SetEvent(g_audio.event);
    if (g_audio.thread) {
        WaitForSingleObject(g_audio.thread, 500);
        CloseHandle(g_audio.thread);
        g_audio.thread = NULL;
    }
    if (g_audio.hwo) {
        waveOutReset(g_audio.hwo);
        for (int i = 0; i < VP_NUM_BUFFERS; ++i) {
            waveOutUnprepareHeader(g_audio.hwo, &g_audio.hdrs[i], sizeof(WAVEHDR));
        }
        waveOutClose(g_audio.hwo);
        g_audio.hwo = NULL;
    }
    if (g_audio.event) {
        CloseHandle(g_audio.event);
        g_audio.event = NULL;
    }
    DeleteCriticalSection(&g_audio.cs);
    g_audio.initialized = false;
#endif
}

void vp_audio_play_sfx(vp_sfx_id_t sfx) {
    if (!g_audio.initialized || g_audio.muted) return;
    switch (sfx) {
        case VP_SFX_LASER:
            vp_spawn_voice(VP_WAVE_SQUARE, 1180.0f, 260.0f, 0.085f, 0.22f, 0.002f, false);
            break;
        case VP_SFX_SPREAD:
            vp_spawn_voice(VP_WAVE_SAW, 920.0f, 340.0f, 0.11f, 0.20f, 0.002f, false);
            vp_spawn_voice(VP_WAVE_SQUARE, 1360.0f, 480.0f, 0.09f, 0.14f, 0.002f, false);
            break;
        case VP_SFX_OVERDRIVE:
            vp_spawn_voice(VP_WAVE_SAW, 220.0f, 1520.0f, 0.34f, 0.28f, 0.01f, false);
            vp_spawn_voice(VP_WAVE_SQUARE, 440.0f, 110.0f, 0.42f, 0.24f, 0.01f, false);
            break;
        case VP_SFX_HIT:
            vp_spawn_voice(VP_WAVE_TRIANGLE, 420.0f, 170.0f, 0.06f, 0.24f, 0.001f, false);
            break;
        case VP_SFX_EXPLODE_SMALL:
            vp_spawn_voice(VP_WAVE_NOISE, 4000.0f, 400.0f, 0.18f, 0.30f, 0.002f, false);
            vp_spawn_voice(VP_WAVE_SAW, 190.0f, 55.0f, 0.16f, 0.22f, 0.002f, false);
            break;
        case VP_SFX_EXPLODE_LARGE:
            vp_spawn_voice(VP_WAVE_NOISE, 3200.0f, 180.0f, 0.55f, 0.42f, 0.005f, false);
            vp_spawn_voice(VP_WAVE_SAW, 140.0f, 34.0f, 0.50f, 0.35f, 0.005f, false);
            break;
        case VP_SFX_DAMAGE:
            vp_spawn_voice(VP_WAVE_SQUARE, 180.0f, 52.0f, 0.26f, 0.36f, 0.002f, false);
            vp_spawn_voice(VP_WAVE_NOISE, 2200.0f, 300.0f, 0.22f, 0.30f, 0.002f, false);
            break;
        case VP_SFX_POWERUP:
            vp_spawn_voice(VP_WAVE_SQUARE, 523.25f, 1046.5f, 0.22f, 0.22f, 0.005f, false);
            vp_spawn_voice(VP_WAVE_TRIANGLE, 659.25f, 1318.5f, 0.24f, 0.18f, 0.02f, false);
            break;
        case VP_SFX_DASH:
            vp_spawn_voice(VP_WAVE_NOISE, 5000.0f, 1200.0f, 0.11f, 0.20f, 0.002f, false);
            vp_spawn_voice(VP_WAVE_TRIANGLE, 340.0f, 880.0f, 0.10f, 0.18f, 0.002f, false);
            break;
        case VP_SFX_GATE_PASS:
            vp_spawn_voice(VP_WAVE_TRIANGLE, 660.0f, 990.0f, 0.16f, 0.22f, 0.005f, false);
            break;
        case VP_SFX_WAVE_CLEAR:
            vp_spawn_voice(VP_WAVE_SQUARE, 440.0f, 880.0f, 0.25f, 0.20f, 0.005f, false);
            vp_spawn_voice(VP_WAVE_TRIANGLE, 554.37f, 1108.7f, 0.32f, 0.20f, 0.04f, false);
            break;
        case VP_SFX_BOSS_WARN:
            vp_spawn_voice(VP_WAVE_SAW, 130.0f, 260.0f, 0.45f, 0.28f, 0.02f, false);
            break;
        case VP_SFX_GAMEOVER:
            vp_spawn_voice(VP_WAVE_SAW, 392.0f, 110.0f, 0.65f, 0.30f, 0.01f, false);
            vp_spawn_voice(VP_WAVE_SQUARE, 293.66f, 73.42f, 0.72f, 0.22f, 0.05f, false);
            break;
        case VP_SFX_MENU_MOVE:
            vp_spawn_voice(VP_WAVE_SQUARE, 620.0f, 740.0f, 0.04f, 0.14f, 0.002f, false);
            break;
        case VP_SFX_MENU_SELECT:
            vp_spawn_voice(VP_WAVE_SQUARE, 520.0f, 1040.0f, 0.11f, 0.18f, 0.002f, false);
            break;
    }
}

void vp_audio_set_music(vp_music_mode_t mode) {
#ifdef _WIN32
    if (g_audio.initialized) EnterCriticalSection(&g_audio.cs);
#endif
    if (g_audio.music_mode != mode) {
        g_audio.music_mode = mode;
        g_audio.music_timer = 0.0f;
        g_audio.music_step = 0;
    }
#ifdef _WIN32
    if (g_audio.initialized) LeaveCriticalSection(&g_audio.cs);
#endif
}

void vp_audio_set_muted(bool muted) {
    g_audio.muted = muted;
}

bool vp_audio_is_muted(void) {
    return g_audio.muted;
}

void vp_audio_set_volumes(float sfx_vol, float music_vol) {
    g_audio.sfx_vol = vp_clampf(sfx_vol, 0.0f, 1.0f);
    g_audio.music_vol = vp_clampf(music_vol, 0.0f, 1.0f);
}
