/*
 * VoidPulse OLED-01 — Persistent Save & CRC32 Integrity Module (Pure C11)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#include "vp_save.h"
#include <stdio.h>
#include <string.h>

uint32_t vp_crc32(const void* buf, uint32_t len) {
    const uint8_t* p = (const uint8_t*)buf;
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < len; ++i) {
        crc ^= (uint32_t)p[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

void vp_save_init_defaults(vp_save_data_t* data) {
    memset(data, 0, sizeof(*data));
    data->magic = VP_SAVE_MAGIC;
    data->version = VP_SAVE_VERSION;
    data->theme = (uint8_t)VP_THEME_ARCTIC;
    data->cinema_view = 0;
    data->muted = 0;

    static const char* default_names[VP_LEADERBOARD_MAX] = { "VPD", "NEO", "KAI", "LUX", "ARC" };
    static const uint32_t default_scores[VP_LEADERBOARD_MAX] = { 1200, 850, 500, 300, 150 };
    for (int i = 0; i < VP_LEADERBOARD_MAX; ++i) {
        memcpy(data->leaderboard[i].initials, default_names[i], 4);
        data->leaderboard[i].score = default_scores[i];
        data->leaderboard[i].wave = (uint16_t)(5 - i);
        data->leaderboard[i].mode = (uint8_t)VP_MODE_ARCADE;
    }
    data->crc32 = vp_crc32(data, (uint32_t)(sizeof(*data) - sizeof(uint32_t)));
}

bool vp_save_load(const char* path, vp_save_data_t* out_data) {
    vp_save_init_defaults(out_data);
    if (!path) return false;
    FILE* f = fopen(path, "rb");
    if (!f) return false;

    vp_save_data_t tmp;
    size_t rd = fread(&tmp, 1, sizeof(tmp), f);
    fclose(f);
    if (rd != sizeof(tmp)) return false;
    if (tmp.magic != VP_SAVE_MAGIC || tmp.version != VP_SAVE_VERSION) return false;

    uint32_t expected = vp_crc32(&tmp, (uint32_t)(sizeof(tmp) - sizeof(uint32_t)));
    if (expected != tmp.crc32) return false;

    *out_data = tmp;
    return true;
}

bool vp_save_write(const char* path, vp_save_data_t* data) {
    if (!path || !data) return false;
    data->magic = VP_SAVE_MAGIC;
    data->version = VP_SAVE_VERSION;
    data->crc32 = vp_crc32(data, (uint32_t)(sizeof(*data) - sizeof(uint32_t)));

    FILE* f = fopen(path, "wb");
    if (!f) return false;
    size_t wr = fwrite(data, 1, sizeof(*data), f);
    fclose(f);
    return wr == sizeof(*data);
}

bool vp_save_qualifies(const vp_save_data_t* data, uint32_t score) {
    if (score == 0) return false;
    return score > data->leaderboard[VP_LEADERBOARD_MAX - 1].score;
}

int vp_save_insert_score(vp_save_data_t* data, const char* initials,
                         uint32_t score, uint16_t wave, vp_game_mode_t mode) {
    int pos = -1;
    for (int i = 0; i < VP_LEADERBOARD_MAX; ++i) {
        if (score > data->leaderboard[i].score) {
            pos = i;
            break;
        }
    }
    if (pos < 0) return -1;

    for (int i = VP_LEADERBOARD_MAX - 1; i > pos; --i) {
        data->leaderboard[i] = data->leaderboard[i - 1];
    }
    memset(&data->leaderboard[pos], 0, sizeof(vp_score_entry_t));
    for (int c = 0; c < 3; ++c) {
        char ch = (initials && initials[c]) ? initials[c] : 'A';
        data->leaderboard[pos].initials[c] = ch;
    }
    data->leaderboard[pos].initials[3] = '\0';
    data->leaderboard[pos].score = score;
    data->leaderboard[pos].wave = wave;
    data->leaderboard[pos].mode = (uint8_t)mode;
    return pos;
}
