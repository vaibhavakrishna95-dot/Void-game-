/*
 * VoidPulse OLED-01 — Persistent Save & CRC32 Integrity Module (Pure C11)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_SAVE_H
#define VP_SAVE_H

#include "vp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VP_LEADERBOARD_MAX 5
#define VP_SAVE_MAGIC      0x31305056u /* 'VP01' */
#define VP_SAVE_VERSION    1u

typedef struct vp_score_entry_s {
    char     initials[4]; /* 3 ASCII chars + NUL */
    uint32_t score;
    uint16_t wave;
    uint8_t  mode;
    uint8_t  reserved;
} vp_score_entry_t;

typedef struct vp_save_data_s {
    uint32_t         magic;
    uint32_t         version;
    uint32_t         best_scores[VP_MODE_COUNT];
    uint32_t         games_played;
    uint32_t         total_kills;
    uint32_t         best_combo;
    uint8_t          theme;
    uint8_t          cinema_view;
    uint8_t          muted;
    uint8_t          reserved;
    vp_score_entry_t leaderboard[VP_LEADERBOARD_MAX];
    uint32_t         crc32;
} vp_save_data_t;

void     vp_save_init_defaults(vp_save_data_t* data);
uint32_t vp_crc32(const void* buf, uint32_t len);
bool     vp_save_load(const char* path, vp_save_data_t* out_data);
bool     vp_save_write(const char* path, vp_save_data_t* data);
bool     vp_save_qualifies(const vp_save_data_t* data, uint32_t score);
int      vp_save_insert_score(vp_save_data_t* data, const char* initials,
                              uint32_t score, uint16_t wave, vp_game_mode_t mode);

#ifdef __cplusplus
}
#endif

#endif /* VP_SAVE_H */
