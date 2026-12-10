/*
 * VoidPulse OLED-01 — Real-Time Procedural C11 Audio Synthesizer (WinMM PCM)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_AUDIO_H
#define VP_AUDIO_H

#include "vp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum vp_sfx_id_e {
    VP_SFX_LASER = 0,
    VP_SFX_SPREAD,
    VP_SFX_OVERDRIVE,
    VP_SFX_HIT,
    VP_SFX_EXPLODE_SMALL,
    VP_SFX_EXPLODE_LARGE,
    VP_SFX_DAMAGE,
    VP_SFX_POWERUP,
    VP_SFX_DASH,
    VP_SFX_GATE_PASS,
    VP_SFX_WAVE_CLEAR,
    VP_SFX_BOSS_WARN,
    VP_SFX_GAMEOVER,
    VP_SFX_MENU_MOVE,
    VP_SFX_MENU_SELECT
} vp_sfx_id_t;

typedef enum vp_music_mode_e {
    VP_MUSIC_OFF = 0,
    VP_MUSIC_TITLE,
    VP_MUSIC_ARCADE,
    VP_MUSIC_BOSS,
    VP_MUSIC_ZEN
} vp_music_mode_t;

bool vp_audio_init(void);
void vp_audio_shutdown(void);

void vp_audio_play_sfx(vp_sfx_id_t sfx);
void vp_audio_set_music(vp_music_mode_t mode);
void vp_audio_set_muted(bool muted);
bool vp_audio_is_muted(void);
void vp_audio_set_volumes(float sfx_vol, float music_vol);

#ifdef __cplusplus
}
#endif

#endif /* VP_AUDIO_H */
