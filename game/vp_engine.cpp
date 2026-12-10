/*
 * VoidPulse OLED-01 — Master Game Engine & Wave Director (C++14)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#include "vp_engine.hpp"
#include "vp_sprites.hpp"
#include "../core/vp_audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vp {

namespace {
const char* mode_label(vp_game_mode_t m) {
    switch (m) {
        case VP_MODE_ARCADE:  return "ARCADE RUN";
        case VP_MODE_ENDLESS: return "ENDLESS OVERDRIVE";
        case VP_MODE_ZEN:     return "ZEN BRAIN-CLEAR";
        default:              return "ARCADE RUN";
    }
}
} // namespace

VoidPulseEngine::VoidPulseEngine(const std::string& save_path, bool enable_audio)
    : save_path_(save_path), audio_enabled_(enable_audio) {
    vp_oled_init(&fb_);
    vp_rng_seed(&rng_, 0x56504F4Cu);
    vp_save_load(save_path_.c_str(), &save_);

    if (audio_enabled_) {
        vp_audio_set_muted(save_.muted != 0);
        vp_audio_set_music(VP_MUSIC_TITLE);
    }

    init_starfield();

    /* Seed attract-mode wireframe showcase */
    Obstacle3D box;
    box.kind = ObstacleKind::MONOLITH_BOX;
    box.pos = vp_vec3(0.0f, -0.25f, 8.5f);
    box.half_ext = vp_vec3(1.1f, 1.1f, 1.1f);
    box.rot_vel = vp_vec3(0.45f, 0.85f, 0.25f);
    obstacles_.push_back(box);
}

void VoidPulseEngine::init_starfield() {
    stars_.clear();
    stars_.reserve(72);
    for (int i = 0; i < 72; ++i) {
        Star3D s;
        s.x = vp_rng_range(&rng_, -9.0f, 9.0f);
        s.y = vp_rng_range(&rng_, -5.5f, 5.5f);
        s.z = vp_rng_range(&rng_, 1.0f, FAR_Z);
        s.speed = vp_rng_range(&rng_, 5.0f, 12.0f);
        stars_.push_back(s);
    }
}

void VoidPulseEngine::update_starfield(float dt, float speed_mult) {
    for (auto& s : stars_) {
        s.z -= s.speed * speed_mult * dt;
        if (s.z <= 0.6f) {
            s.x = vp_rng_range(&rng_, -9.0f, 9.0f);
            s.y = vp_rng_range(&rng_, -5.5f, 5.5f);
            s.z = FAR_Z;
        }
    }
}

uint32_t VoidPulseEngine::best_score() const {
    return save_.best_scores[mode_];
}

void VoidPulseEngine::persist_save() {
    vp_save_write(save_path_.c_str(), &save_);
}

void VoidPulseEngine::cycle_theme() {
    save_.theme = (uint8_t)((save_.theme + 1) % VP_THEME_COUNT);
    if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    persist_save();
}

void VoidPulseEngine::toggle_cinema_view() {
    save_.cinema_view = (save_.cinema_view == 0) ? 1 : 0;
    if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    persist_save();
}

void VoidPulseEngine::toggle_mute() {
    save_.muted = (save_.muted == 0) ? 1 : 0;
    if (audio_enabled_) {
        vp_audio_set_muted(save_.muted != 0);
        if (!save_.muted) vp_audio_play_sfx(VP_SFX_MENU_SELECT);
    }
    persist_save();
}

void VoidPulseEngine::trigger_pause_toggle() {
    if (state_ == GameState::PLAYING) {
        state_ = GameState::PAUSED;
        pause_cursor_ = 0;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    } else if (state_ == GameState::PAUSED) {
        state_ = GameState::PLAYING;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_SELECT);
    }
}

void VoidPulseEngine::start_new_run(vp_game_mode_t mode, uint32_t seed) {
    mode_ = mode;
    if (seed != 0) {
        vp_rng_seed(&rng_, seed);
    } else {
        vp_rng_seed(&rng_, (uint32_t)(time_sec_ * 10000.0f) ^ 0xA341316Cu);
    }

    player_ = PlayerShip{};
    player_.y = 0.92f;
    player_.lives = (mode_ == VP_MODE_ZEN) ? 4 : 3;
    player_.shields = (mode_ == VP_MODE_ZEN) ? 2 : 1;

    score_ = 0;
    kills_this_run_ = 0;
    shots_fired_ = 0;
    shots_hit_ = 0;
    new_best_achieved_ = false;
    wave_ = 1;
    combo_ = 1;
    combo_timer_ = 0.0f;
    wave_timer_ = 0.0f;
    spawn_timer_ = 0.6f;
    gate_timer_ = 4.5f;
    banner_timer_ = 2.0f;
    banner_text_ = "SECTOR 01 // ENGAGE";

    cam_x_ = 0.0f;
    cam_y_ = 0.0f;
    shake_timer_ = 0.0f;
    hit_stop_timer_ = 0.0f;

    bullets_.clear();
    obstacles_.clear();
    enemies_.clear();
    powerups_.clear();
    particles_.clear();
    labels_.clear();
    boss_ = Boss{};

    state_ = GameState::PLAYING;
    if (audio_enabled_) {
        vp_audio_set_music(mode_ == VP_MODE_ZEN ? VP_MUSIC_ZEN : VP_MUSIC_ARCADE);
        vp_audio_play_sfx(VP_SFX_MENU_SELECT);
    }
}

void VoidPulseEngine::update(float dt, const InputState& in) {
    dt = vp_clampf(dt, 0.0f, 0.05f);
    time_sec_ += dt;

    switch (state_) {
        case GameState::TITLE_ATTRACT:   update_title(dt, in); break;
        case GameState::MODE_SELECT:     update_mode_select(dt, in); break;
        case GameState::PLAYING:         update_playing(dt, in); break;
        case GameState::PAUSED:          update_paused(in); break;
        case GameState::GAME_OVER:       update_game_over(in); break;
        case GameState::INITIALS_ENTRY:  update_initials_entry(in); break;
        case GameState::LEADERBOARD:     update_leaderboard(in); break;
    }

    update_leds(dt);
}

void VoidPulseEngine::update_title(float dt, const InputState& in) {
    update_starfield(dt, 0.7f);
    if (!obstacles_.empty()) {
        obstacles_[0].rot.x += obstacles_[0].rot_vel.x * dt;
        obstacles_[0].rot.y += obstacles_[0].rot_vel.y * dt;
        obstacles_[0].rot.z += obstacles_[0].rot_vel.z * dt;
    }

    if (in.up_pressed || in.down_pressed) {
        menu_cursor_ = (menu_cursor_ + (in.down_pressed ? 1 : 2)) % 3;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.confirm_pressed || in.fire_pressed) {
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_SELECT);
        if (menu_cursor_ == 0) {
            state_ = GameState::MODE_SELECT;
            menu_cursor_ = (int)mode_;
        } else if (menu_cursor_ == 1) {
            state_ = GameState::LEADERBOARD;
        } else {
            wants_quit_ = true;
        }
    }
}

void VoidPulseEngine::update_mode_select(float dt, const InputState& in) {
    update_starfield(dt, 0.85f);
    if (in.up_pressed) {
        menu_cursor_ = (menu_cursor_ + VP_MODE_COUNT - 1) % VP_MODE_COUNT;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.down_pressed) {
        menu_cursor_ = (menu_cursor_ + 1) % VP_MODE_COUNT;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.confirm_pressed || in.fire_pressed) {
        start_new_run(static_cast<vp_game_mode_t>(menu_cursor_));
    } else if (in.back_pressed) {
        state_ = GameState::TITLE_ATTRACT;
        menu_cursor_ = 0;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
}

void VoidPulseEngine::update_paused(const InputState& in) {
    if (in.back_pressed) {
        state_ = GameState::PLAYING;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_SELECT);
        return;
    }
    if (in.up_pressed) {
        pause_cursor_ = (pause_cursor_ + 3) % 4;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.down_pressed) {
        pause_cursor_ = (pause_cursor_ + 1) % 4;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.confirm_pressed || in.fire_pressed) {
        if (pause_cursor_ == 0) {
            state_ = GameState::PLAYING;
            if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_SELECT);
        } else if (pause_cursor_ == 1) {
            cycle_theme();
        } else if (pause_cursor_ == 2) {
            toggle_cinema_view();
        } else {
            state_ = GameState::TITLE_ATTRACT;
            menu_cursor_ = 0;
            if (audio_enabled_) vp_audio_set_music(VP_MUSIC_TITLE);
        }
    }
}

void VoidPulseEngine::update_game_over(const InputState& in) {
    if (in.up_pressed || in.down_pressed || in.left_pressed || in.right_pressed) {
        menu_cursor_ = (menu_cursor_ == 0) ? 1 : 0;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.confirm_pressed || in.fire_pressed) {
        if (menu_cursor_ == 0) {
            start_new_run(mode_);
        } else {
            state_ = GameState::TITLE_ATTRACT;
            menu_cursor_ = 0;
            if (audio_enabled_) vp_audio_set_music(VP_MUSIC_TITLE);
        }
    } else if (in.back_pressed) {
        state_ = GameState::TITLE_ATTRACT;
        menu_cursor_ = 0;
        if (audio_enabled_) vp_audio_set_music(VP_MUSIC_TITLE);
    }
}

void VoidPulseEngine::update_initials_entry(const InputState& in) {
    if (in.up_pressed) {
        initials_[initial_slot_] = (initials_[initial_slot_] == 'Z') ? 'A' : (char)(initials_[initial_slot_] + 1);
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.down_pressed) {
        initials_[initial_slot_] = (initials_[initial_slot_] == 'A') ? 'Z' : (char)(initials_[initial_slot_] - 1);
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.right_pressed) {
        initial_slot_ = (initial_slot_ + 1) % 3;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.left_pressed) {
        initial_slot_ = (initial_slot_ + 2) % 3;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
    if (in.confirm_pressed || in.fire_pressed) {
        if (initial_slot_ < 2 && in.fire_pressed && !in.confirm_pressed) {
            initial_slot_++;
            if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
        } else {
            vp_save_insert_score(&save_, initials_, score_, (uint16_t)wave_, mode_);
            persist_save();
            state_ = GameState::GAME_OVER;
            menu_cursor_ = 0;
            if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_SELECT);
        }
    }
}

void VoidPulseEngine::update_leaderboard(const InputState& in) {
    if (in.back_pressed || in.confirm_pressed || in.fire_pressed) {
        state_ = GameState::TITLE_ATTRACT;
        menu_cursor_ = 0;
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_MENU_MOVE);
    }
}

void VoidPulseEngine::update_playing(float dt, const InputState& in) {
    if (in.back_pressed) {
        trigger_pause_toggle();
        return;
    }

    if (hit_stop_timer_ > 0.0f) {
        hit_stop_timer_ -= dt;
        return;
    }

    if (shake_timer_ > 0.0f) {
        shake_timer_ -= dt;
    }
    if (banner_timer_ > 0.0f) {
        banner_timer_ -= dt;
    }

    /* Combo decay */
    if (combo_ > 1) {
        combo_timer_ -= dt;
        if (combo_timer_ <= 0.0f) {
            combo_ = 1;
        }
    }

    /* Zen shield regeneration */
    if (mode_ == VP_MODE_ZEN && player_.shields < player_.max_shields) {
        player_.zen_regen_timer += dt;
        if (player_.zen_regen_timer >= 10.0f) {
            player_.zen_regen_timer = 0.0f;
            player_.shields++;
            spawn_floating(44, VP_OLED_H - 18, "SHIELD+");
        }
    }

    /* Player movement & phase-dash */
    if (player_.dash_cooldown > 0.0f) player_.dash_cooldown -= dt;
    if (player_.dash_timer > 0.0f) {
        player_.dash_timer -= dt;
        player_.ghosts.push_back({ player_.x, player_.y, 0.85f });
    }
    if (in.dash_pressed && player_.dash_cooldown <= 0.0f) {
        player_.dash_timer = 0.16f;
        player_.dash_cooldown = 0.85f;
        player_.invuln_timer = std::max(player_.invuln_timer, 0.22f);
        float dir = (std::fabs(in.move_x) > 0.1f) ? (in.move_x > 0 ? 1.0f : -1.0f) : (player_.vx >= 0 ? 1.0f : -1.0f);
        player_.vx = dir * 10.5f;
        led_flash_cyan_ = std::max(led_flash_cyan_, 0.6f);
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_DASH);
    }

    float accel = (player_.dash_timer > 0.0f) ? 8.0f : 26.0f;
    float max_vx = (player_.dash_timer > 0.0f) ? 10.5f : 4.2f;
    player_.vx += in.move_x * accel * dt;
    player_.vy += in.move_y * (accel * 0.6f) * dt;
    float damp = std::exp(-10.5f * dt);
    if (std::fabs(in.move_x) < 0.05f && player_.dash_timer <= 0.0f) player_.vx *= damp;
    if (std::fabs(in.move_y) < 0.05f) player_.vy *= damp;
    player_.vx = vp_clampf(player_.vx, -max_vx, max_vx);
    player_.vy = vp_clampf(player_.vy, -2.2f, 2.2f);

    player_.x = vp_clampf(player_.x + player_.vx * dt, -2.25f, 2.25f);
    player_.y = vp_clampf(player_.y + player_.vy * dt, 0.25f, 1.02f);

    for (auto& g : player_.ghosts) g.alpha -= dt * 4.5f;
    player_.ghosts.erase(std::remove_if(player_.ghosts.begin(), player_.ghosts.end(),
        [](const PlayerShip::Ghost& g) { return g.alpha <= 0.0f; }), player_.ghosts.end());

    /* Camera smoothly tracks player */
    cam_x_ = vp_lerpf(cam_x_, player_.x * 0.35f, 1.0f - std::exp(-8.0f * dt));
    cam_y_ = vp_lerpf(cam_y_, (player_.y - 0.85f) * 0.25f, 1.0f - std::exp(-8.0f * dt));

    if (player_.invuln_timer > 0.0f) player_.invuln_timer -= dt;
    if (player_.muzzle_flash > 0.0f) player_.muzzle_flash -= dt;
    if (player_.overclock_timer > 0.0f) player_.overclock_timer -= dt;

    /* Overdrive activation */
    if (in.overdrive_pressed && player_.overdrive_energy >= 50.0f && player_.overdrive_active <= 0.0f) {
        trigger_overdrive();
    }
    if (player_.overdrive_active > 0.0f) {
        player_.overdrive_active -= dt;
    }

    /* Firing */
    if (player_.fire_cooldown > 0.0f) player_.fire_cooldown -= dt;
    if ((in.fire_held || in.fire_pressed) && player_.fire_cooldown <= 0.0f) {
        fire_player_weapon();
    }

    /* Starfield speed scales with wave & overdrive */
    float speed_mult = 1.0f + 0.08f * (float)(wave_ - 1) + (player_.overdrive_active > 0.0f ? 0.65f : 0.0f);
    update_starfield(dt, speed_mult);

    /* Wave Director & Spawning */
    if (!boss_.active) {
        wave_timer_ += dt;
        float wave_duration = (mode_ == VP_MODE_ENDLESS) ? 18.0f : 20.0f;
        if (wave_timer_ >= wave_duration && enemies_.empty()) {
            wave_++;
            wave_timer_ = 0.0f;
            if (audio_enabled_) vp_audio_play_sfx(VP_SFX_WAVE_CLEAR);
            if (mode_ != VP_MODE_ZEN && (wave_ % 3 == 0)) {
                spawn_boss(wave_);
            } else {
                char buf[48];
                std::snprintf(buf, sizeof(buf), "SECTOR %02d // SPEED UP", wave_);
                banner_text_ = buf;
                banner_timer_ = 2.0f;
            }
        } else if (wave_timer_ < wave_duration - 2.0f) {
            spawn_timer_ -= dt;
            if (spawn_timer_ <= 0.0f) {
                spawn_wave_entity();
                float base_interval = (mode_ == VP_MODE_ZEN) ? 1.45f : 1.05f;
                spawn_timer_ = std::max(0.42f, base_interval - 0.055f * (float)(wave_ - 1));
            }
            gate_timer_ -= dt;
            if (gate_timer_ <= 0.0f) {
                Obstacle3D gate;
                gate.kind = ObstacleKind::TUNNEL_GATE;
                gate.pos = vp_vec3(vp_rng_range(&rng_, -1.4f, 1.4f), vp_rng_range(&rng_, 0.35f, 0.85f), FAR_Z);
                gate.vel = vp_vec3(0.0f, 0.0f, -(6.8f + 0.35f * (float)wave_));
                gate.half_ext = vp_vec3(0.85f, 0.85f, 0.2f);
                gate.rot_vel = vp_vec3(0.0f, 0.0f, 0.8f);
                gate.hp = 999;
                obstacles_.push_back(gate);
                gate_timer_ = vp_rng_range(&rng_, 6.5f, 9.5f);
            }
        }
    } else {
        update_boss(dt);
    }

    /* Update Projectiles */
    for (auto& b : bullets_) {
        b.pos = vp_vec3_add(b.pos, vp_vec3_scale(b.vel, dt));
        b.life -= dt;
        if (b.life <= 0.0f || b.pos.z > FAR_Z + 2.0f || b.pos.z < 0.4f) {
            b.alive = false;
        }
    }

    /* Update 3D Obstacles */
    for (auto& o : obstacles_) {
        o.pos = vp_vec3_add(o.pos, vp_vec3_scale(o.vel, dt));
        o.rot = vp_vec3_add(o.rot, vp_vec3_scale(o.rot_vel, dt));
        if (o.hit_flash > 0.0f) o.hit_flash -= dt;

        if (o.kind == ObstacleKind::LASER_PILLAR) {
            o.pos.x += std::sin(time_sec_ * 2.4f + o.pos.z * 0.4f) * 1.4f * dt;
        }

        /* Tunnel Gate bonus pass check */
        if (o.kind == ObstacleKind::TUNNEL_GATE && !o.gate_scored && o.pos.z <= PLAYER_Z + 0.35f) {
            float dx = std::fabs(o.pos.x - player_.x);
            float dy = std::fabs(o.pos.y - player_.y);
            if (dx < 0.78f && dy < 0.78f) {
                o.gate_scored = true;
                player_.overdrive_energy = std::min(100.0f, player_.overdrive_energy + 18.0f);
                vp_proj_t p = vp_project_point(vp_vec3(player_.x, player_.y, PLAYER_Z), cam_x_, cam_y_, FOV);
                add_score(50, (int)p.sx, (int)p.sy - 14, true);
                led_flash_green_ = std::max(led_flash_green_, 0.8f);
                if (audio_enabled_) vp_audio_play_sfx(VP_SFX_GATE_PASS);
            }
        }

        /* Player collision with solid obstacles */
        if (o.kind != ObstacleKind::TUNNEL_GATE && std::fabs(o.pos.z - PLAYER_Z) < (o.half_ext.z + 0.25f)) {
            if (std::fabs(o.pos.x - player_.x) < (o.half_ext.x + 0.24f) &&
                std::fabs(o.pos.y - player_.y) < (o.half_ext.y + 0.22f)) {
                o.alive = false;
                spawn_explosion(o.pos, 10, false);
                damage_player();
            }
        }
        if (o.pos.z < 0.4f) o.alive = false;
    }

    /* Update Enemies */
    for (auto& e : enemies_) {
        e.phase += dt * 3.0f;
        if (e.hit_flash > 0.0f) e.hit_flash -= dt;
        e.rot.y += 1.6f * dt;
        e.rot.x += 0.9f * dt;

        if (e.kind == EnemyKind::SCOUT_DRONE) {
            e.pos.x += std::cos(e.phase) * 1.8f * dt;
            e.pos.z += e.vel.z * dt;
        } else if (e.kind == EnemyKind::INTERCEPTOR) {
            float dx = player_.x - e.pos.x;
            e.pos.x += vp_clampf(dx * 1.4f, -2.5f, 2.5f) * dt;
            e.pos.z += e.vel.z * dt;
        } else if (e.kind == EnemyKind::SENTINEL_CUBE) {
            if (e.pos.z > 8.5f) {
                e.pos.z += e.vel.z * dt;
            } else {
                e.pos.x += std::sin(e.phase * 0.6f) * 1.1f * dt;
            }
        } else {
            e.pos = vp_vec3_add(e.pos, vp_vec3_scale(e.vel, dt));
        }

        /* Enemy firing */
        e.fire_timer -= dt;
        if (e.fire_timer <= 0.0f && e.pos.z > PLAYER_Z + 2.2f && e.pos.z < 18.0f) {
            float rate = (mode_ == VP_MODE_ZEN) ? 3.2f : std::max(1.2f, 2.5f - 0.08f * (float)wave_);
            e.fire_timer = vp_rng_range(&rng_, rate * 0.7f, rate * 1.3f);
            Projectile ep;
            ep.from_player = false;
            ep.pos = e.pos;
            float speed = (mode_ == VP_MODE_ZEN) ? 5.2f : 7.4f;
            vp_vec3_t to_p = vp_vec3(player_.x - e.pos.x, player_.y - e.pos.y, PLAYER_Z - e.pos.z);
            float len = std::sqrt(to_p.x * to_p.x + to_p.y * to_p.y + to_p.z * to_p.z) + 0.001f;
            ep.vel = vp_vec3_scale(to_p, speed / len);
            ep.life = 4.0f;
            bullets_.push_back(ep);
        }

        if (std::fabs(e.pos.z - PLAYER_Z) < 0.45f &&
            std::fabs(e.pos.x - player_.x) < 0.42f &&
            std::fabs(e.pos.y - player_.y) < 0.38f) {
            e.alive = false;
            spawn_explosion(e.pos, 12, false);
            damage_player();
        }
        if (e.pos.z < 0.4f) e.alive = false;
    }

    /* Bullet Collisions */
    for (auto& b : bullets_) {
        if (!b.alive) continue;
        if (b.from_player) {
            /* Against obstacles */
            for (auto& o : obstacles_) {
                if (!o.alive || o.kind == ObstacleKind::TUNNEL_GATE) continue;
                if (std::fabs(b.pos.z - o.pos.z) < (o.half_ext.z + 0.55f) &&
                    std::fabs(b.pos.x - o.pos.x) < (o.half_ext.x + 0.28f) &&
                    std::fabs(b.pos.y - o.pos.y) < (o.half_ext.y + 0.28f)) {
                    o.hp -= b.damage;
                    o.hit_flash = 0.10f;
                    shots_hit_++;
                    if (!b.piercing) b.alive = false;
                    if (o.hp <= 0) {
                        o.alive = false;
                        kills_this_run_++;
                        player_.overdrive_energy = std::min(100.0f, player_.overdrive_energy + 8.0f);
                        vp_proj_t pr = vp_project_point(o.pos, cam_x_, cam_y_, FOV);
                        add_score(30, (int)pr.sx, (int)pr.sy, true);
                        spawn_explosion(o.pos, 14, false);
                        maybe_drop_powerup(o.pos, 0.16f);
                        led_flash_green_ = std::max(led_flash_green_, 0.9f);
                        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_EXPLODE_SMALL);
                    } else {
                        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_HIT);
                    }
                    break;
                }
            }
            if (!b.alive) continue;

            /* Against enemies */
            for (auto& e : enemies_) {
                if (!e.alive) continue;
                float hit_r = (e.kind == EnemyKind::SENTINEL_CUBE) ? 0.55f : 0.42f;
                if (std::fabs(b.pos.z - e.pos.z) < 0.65f &&
                    std::fabs(b.pos.x - e.pos.x) < hit_r &&
                    std::fabs(b.pos.y - e.pos.y) < hit_r) {
                    e.hp -= b.damage;
                    e.hit_flash = 0.10f;
                    shots_hit_++;
                    if (!b.piercing) b.alive = false;
                    if (e.hp <= 0) {
                        e.alive = false;
                        kills_this_run_++;
                        player_.overdrive_energy = std::min(100.0f, player_.overdrive_energy + 10.0f);
                        vp_proj_t pr = vp_project_point(e.pos, cam_x_, cam_y_, FOV);
                        add_score((uint32_t)e.score_val, (int)pr.sx, (int)pr.sy, true);
                        spawn_explosion(e.pos, 14, false);
                        maybe_drop_powerup(e.pos, 0.20f);
                        led_flash_green_ = std::max(led_flash_green_, 0.95f);
                        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_EXPLODE_SMALL);

                        /* Splitter spawns 2 mini shards */
                        if (e.kind == EnemyKind::PRISM_SPLITTER) {
                            for (int s = -1; s <= 1; s += 2) {
                                Enemy shard;
                                shard.kind = EnemyKind::MINI_SHARD;
                                shard.pos = e.pos;
                                shard.vel = vp_vec3((float)s * 1.8f, 0.0f, -6.5f);
                                shard.hp = 1;
                                shard.max_hp = 1;
                                shard.score_val = 15;
                                enemies_.push_back(shard);
                            }
                        }
                    } else {
                        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_HIT);
                    }
                    break;
                }
            }
            if (!b.alive) continue;

            /* Against Boss */
            if (boss_.active && boss_.enter_timer <= 0.0f) {
                if (std::fabs(b.pos.z - boss_.pos.z) < 1.3f &&
                    std::fabs(b.pos.x - boss_.pos.x) < 1.35f &&
                    std::fabs(b.pos.y - boss_.pos.y) < 1.25f) {
                    boss_.hp -= b.damage;
                    boss_.hit_flash = 0.08f;
                    shots_hit_++;
                    if (!b.piercing) b.alive = false;
                    led_flash_green_ = std::max(led_flash_green_, 0.5f);
                    if (audio_enabled_) vp_audio_play_sfx(VP_SFX_HIT);
                    if (boss_.hp <= 0) {
                        boss_.active = false;
                        kills_this_run_ += 5;
                        vp_proj_t pr = vp_project_point(boss_.pos, cam_x_, cam_y_, FOV);
                        add_score(500, (int)pr.sx, (int)pr.sy, true);
                        spawn_explosion(boss_.pos, 38, true);
                        hit_stop_timer_ = 0.08f;
                        shake_timer_ = 0.45f;
                        shake_mag_ = 4.5f;
                        led_flash_cyan_ = 1.0f;
                        banner_text_ = "BOSS DESTROYED!";
                        banner_timer_ = 2.4f;
                        maybe_drop_powerup(boss_.pos, 1.0f);
                        if (audio_enabled_) {
                            vp_audio_play_sfx(VP_SFX_EXPLODE_LARGE);
                            vp_audio_set_music(mode_ == VP_MODE_ZEN ? VP_MUSIC_ZEN : VP_MUSIC_ARCADE);
                        }
                    }
                }
            }
        } else {
            /* Enemy projectile vs Player */
            if (std::fabs(b.pos.z - PLAYER_Z) < 0.38f &&
                std::fabs(b.pos.x - player_.x) < 0.32f &&
                std::fabs(b.pos.y - player_.y) < 0.28f) {
                b.alive = false;
                damage_player();
            }
        }
    }

    /* Update PowerUps */
    for (auto& p : powerups_) {
        p.phase += dt * 4.0f;
        p.pos.z -= 4.8f * dt;
        if (std::fabs(p.pos.z - PLAYER_Z) < 0.45f &&
            std::fabs(p.pos.x - player_.x) < 0.48f &&
            std::fabs(p.pos.y - player_.y) < 0.48f) {
            p.alive = false;
            led_flash_cyan_ = 1.0f;
            if (audio_enabled_) vp_audio_play_sfx(VP_SFX_POWERUP);
            vp_proj_t pr = vp_project_point(p.pos, cam_x_, cam_y_, FOV);
            switch (p.kind) {
                case PowerUpKind::SHIELD:
                    player_.shields = std::min(player_.max_shields, player_.shields + 1);
                    spawn_floating((int)pr.sx, (int)pr.sy, "SHIELD+");
                    break;
                case PowerUpKind::RAPID_OVERCLOCK:
                    player_.overclock_timer = 8.0f;
                    spawn_floating((int)pr.sx, (int)pr.sy, "RAPID!");
                    break;
                case PowerUpKind::SPREAD_UPGRADE:
                    if (player_.weapon == WeaponTier::PULSE) player_.weapon = WeaponTier::TWIN;
                    else player_.weapon = WeaponTier::SPREAD;
                    spawn_floating((int)pr.sx, (int)pr.sy, "WEAPON+");
                    break;
                case PowerUpKind::REPAIR_HEART:
                    player_.lives = std::min(player_.max_lives, player_.lives + 1);
                    spawn_floating((int)pr.sx, (int)pr.sy, "LIFE+");
                    break;
                case PowerUpKind::OVERDRIVE_CELL:
                    player_.overdrive_energy = std::min(100.0f, player_.overdrive_energy + 40.0f);
                    spawn_floating((int)pr.sx, (int)pr.sy, "ENERGY+");
                    break;
            }
        }
        if (p.pos.z < 0.4f) p.alive = false;
    }

    /* Update Particles & Floating Labels */
    for (auto& pt : particles_) {
        pt.x += pt.vx * dt;
        pt.y += pt.vy * dt;
        pt.z += pt.vz * dt;
        pt.life -= dt;
    }
    for (auto& lb : labels_) {
        lb.sy -= (int)(16.0f * dt + 0.5f);
        lb.life -= dt;
    }

    /* Cleanup dead objects */
    bullets_.erase(std::remove_if(bullets_.begin(), bullets_.end(), [](const Projectile& p) { return !p.alive; }), bullets_.end());
    obstacles_.erase(std::remove_if(obstacles_.begin(), obstacles_.end(), [](const Obstacle3D& o) { return !o.alive; }), obstacles_.end());
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(), [](const Enemy& e) { return !e.alive; }), enemies_.end());
    powerups_.erase(std::remove_if(powerups_.begin(), powerups_.end(), [](const PowerUp& p) { return !p.alive; }), powerups_.end());
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.life <= 0.0f; }), particles_.end());
    labels_.erase(std::remove_if(labels_.begin(), labels_.end(), [](const FloatingLabel& l) { return l.life <= 0.0f; }), labels_.end());
}

void VoidPulseEngine::spawn_wave_entity() {
    float rx = vp_rng_range(&rng_, -1.85f, 1.85f);
    float ry = vp_rng_range(&rng_, 0.25f, 0.90f);
    float spd = 6.2f + 0.4f * (float)(wave_ - 1);
    if (mode_ == VP_MODE_ZEN) spd *= 0.72f;

    int roll = vp_rng_int(&rng_, 0, 99);
    if (roll < 36) {
        /* 3D Gridded Wireframe Box / Monolith */
        Obstacle3D o;
        o.kind = (roll < 12 && wave_ >= 2) ? ObstacleKind::LASER_PILLAR : ObstacleKind::MONOLITH_BOX;
        o.pos = vp_vec3(rx, ry - 0.1f, FAR_Z);
        o.vel = vp_vec3(0.0f, 0.0f, -spd);
        if (o.kind == ObstacleKind::LASER_PILLAR) {
            o.half_ext = vp_vec3(0.28f, 0.78f, 0.28f);
            o.hp = 3 + wave_ / 2;
        } else {
            float sz = vp_rng_range(&rng_, 0.36f, 0.56f);
            o.half_ext = vp_vec3(sz, sz, sz);
            o.rot_vel = vp_vec3(vp_rng_range(&rng_, -0.6f, 0.6f), vp_rng_range(&rng_, -0.9f, 0.9f), 0.2f);
            o.hp = 2 + wave_ / 3;
        }
        o.max_hp = o.hp;
        obstacles_.push_back(o);
    } else {
        /* Active Enemy */
        Enemy e;
        if (roll < 62) {
            e.kind = EnemyKind::SCOUT_DRONE;
            e.hp = 2;
            e.score_val = 20;
            e.vel = vp_vec3(0.0f, 0.0f, -spd * 0.85f);
        } else if (roll < 80) {
            e.kind = EnemyKind::INTERCEPTOR;
            e.hp = 2 + wave_ / 4;
            e.score_val = 35;
            e.vel = vp_vec3(0.0f, 0.0f, -spd * 1.05f);
        } else if (roll < 92) {
            e.kind = EnemyKind::PRISM_SPLITTER;
            e.hp = 3 + wave_ / 3;
            e.score_val = 45;
            e.vel = vp_vec3(0.0f, 0.0f, -spd * 0.75f);
        } else {
            e.kind = EnemyKind::SENTINEL_CUBE;
            e.hp = 5 + wave_ / 2;
            e.score_val = 75;
            e.vel = vp_vec3(0.0f, 0.0f, -spd * 0.9f);
        }
        e.max_hp = e.hp;
        e.pos = vp_vec3(rx, ry, FAR_Z);
        e.phase = vp_rng_range(&rng_, 0.0f, 6.28f);
        enemies_.push_back(e);
    }
}

void VoidPulseEngine::spawn_boss(int wave_num) {
    boss_ = Boss{};
    boss_.active = true;
    int idx = ((wave_num / 3) - 1) % 3;
    boss_.kind = static_cast<BossKind>(idx);
    boss_.pos = vp_vec3(0.0f, 0.05f, 22.0f);
    boss_.max_hp = 55 + wave_num * 14;
    boss_.hp = boss_.max_hp;
    boss_.enter_timer = 1.8f;
    boss_.attack_timer = 1.4f;

    if (boss_.kind == BossKind::AEGIS_MONOLITH) boss_.title = "BOSS: AEGIS MONOLITH";
    else if (boss_.kind == BossKind::PRISM_SERAPH) boss_.title = "BOSS: PRISM SERAPH";
    else boss_.title = "BOSS: VOID HYPERCUBE";

    banner_text_ = "! WARNING: BOSS DETECTED !";
    banner_timer_ = 2.6f;
    led_flash_red_ = 1.0f;
    if (audio_enabled_) {
        vp_audio_play_sfx(VP_SFX_BOSS_WARN);
        vp_audio_set_music(VP_MUSIC_BOSS);
    }
}

void VoidPulseEngine::update_boss(float dt) {
    if (boss_.hit_flash > 0.0f) boss_.hit_flash -= dt;
    boss_.pattern_timer += dt;
    boss_.rot.y += 1.1f * dt;
    boss_.rot.x += 0.55f * dt;

    if (boss_.enter_timer > 0.0f) {
        boss_.enter_timer -= dt;
        boss_.pos.z = vp_lerpf(boss_.pos.z, 10.5f, 3.0f * dt);
        return;
    }

    boss_.pos.x = std::sin(boss_.pattern_timer * 1.15f) * 1.55f;
    boss_.pos.y = 0.08f + std::cos(boss_.pattern_timer * 1.7f) * 0.25f;

    boss_.attack_timer -= dt;
    if (boss_.attack_timer <= 0.0f) {
        bool enraged = (boss_.hp < boss_.max_hp / 2);
        boss_.attack_timer = enraged ? 0.85f : 1.25f;

        int fan = (boss_.kind == BossKind::VOID_HYPERCUBE) ? 5 : 3;
        for (int i = 0; i < fan; ++i) {
            float offset = ((float)i - (float)(fan - 1) * 0.5f) * 0.55f;
            Projectile bp;
            bp.from_player = false;
            bp.pos = boss_.pos;
            vp_vec3_t target = vp_vec3(player_.x + offset - boss_.pos.x,
                                       player_.y - boss_.pos.y,
                                       PLAYER_Z - boss_.pos.z);
            float len = std::sqrt(target.x * target.x + target.y * target.y + target.z * target.z) + 0.001f;
            bp.vel = vp_vec3_scale(target, (enraged ? 9.2f : 7.6f) / len);
            bp.life = 4.0f;
            bullets_.push_back(bp);
        }
    }
}

void VoidPulseEngine::fire_player_weapon() {
    bool over = (player_.overclock_timer > 0.0f || player_.overdrive_active > 0.0f);
    float cd = over ? 0.09f : 0.16f;
    player_.fire_cooldown = cd;
    player_.muzzle_flash = 0.09f;

    auto spawn_bolt = [&](float ox, float vx, int dmg, bool pierce) {
        Projectile p;
        p.from_player = true;
        p.pos = vp_vec3(player_.x + ox, player_.y - 0.06f, PLAYER_Z + 0.35f);
        p.vel = vp_vec3(vx, 0.0f, 28.0f);
        p.damage = dmg;
        p.piercing = pierce;
        p.life = 1.4f;
        bullets_.push_back(p);
        shots_fired_++;
    };

    bool pierce = (player_.overdrive_active > 0.0f);
    int dmg = pierce ? 2 : 1;

    if (player_.weapon == WeaponTier::PULSE && !pierce) {
        spawn_bolt(0.0f, 0.0f, dmg, false);
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_LASER);
    } else if (player_.weapon == WeaponTier::TWIN && !pierce) {
        spawn_bolt(-0.14f, 0.0f, dmg, false);
        spawn_bolt(0.14f, 0.0f, dmg, false);
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_LASER);
    } else {
        spawn_bolt(0.0f, 0.0f, dmg, pierce);
        spawn_bolt(-0.14f, -1.6f, dmg, pierce);
        spawn_bolt(0.14f, 1.6f, dmg, pierce);
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_SPREAD);
    }

    led_flash_green_ = std::max(led_flash_green_, 0.38f);
}

void VoidPulseEngine::trigger_overdrive() {
    player_.overdrive_active = 4.0f;
    player_.overdrive_energy = 0.0f;
    player_.invuln_timer = std::max(player_.invuln_timer, 1.0f);
    shake_timer_ = 0.22f;
    shake_mag_ = 2.2f;
    led_flash_cyan_ = 1.0f;
    spawn_floating(VP_OLED_W / 2, VP_OLED_H - 36, "OVERDRIVE!");
    if (audio_enabled_) vp_audio_play_sfx(VP_SFX_OVERDRIVE);
}

void VoidPulseEngine::damage_player() {
    if (player_.invuln_timer > 0.0f) return;

    shake_timer_ = 0.28f;
    shake_mag_ = 3.5f;
    hit_stop_timer_ = 0.045f;
    led_flash_red_ = 1.0f;
    combo_ = 1;
    player_.invuln_timer = 1.4f;

    if (player_.shields > 0) {
        player_.shields--;
        spawn_floating(VP_OLED_W / 2, VP_OLED_H - 28, "SHIELD BREAK!");
        if (audio_enabled_) vp_audio_play_sfx(VP_SFX_DAMAGE);
        return;
    }

    if (mode_ != VP_MODE_ZEN) {
        player_.lives--;
    } else if (player_.lives > 1) {
        player_.lives--;
    }

    if (player_.weapon == WeaponTier::SPREAD) player_.weapon = WeaponTier::TWIN;
    else if (player_.weapon == WeaponTier::TWIN) player_.weapon = WeaponTier::PULSE;

    if (audio_enabled_) vp_audio_play_sfx(VP_SFX_DAMAGE);

    if (player_.lives <= 0) {
        finalize_game_over();
    }
}

void VoidPulseEngine::finalize_game_over() {
    save_.games_played++;
    save_.total_kills += kills_this_run_;
    if (score_ > save_.best_scores[mode_]) {
        save_.best_scores[mode_] = score_;
        new_best_achieved_ = true;
    }
    persist_save();

    if (audio_enabled_) {
        vp_audio_play_sfx(VP_SFX_GAMEOVER);
        vp_audio_set_music(VP_MUSIC_OFF);
    }

    if (vp_save_qualifies(&save_, score_)) {
        state_ = GameState::INITIALS_ENTRY;
        initial_slot_ = 0;
    } else {
        state_ = GameState::GAME_OVER;
        menu_cursor_ = 0;
    }
}

void VoidPulseEngine::add_score(uint32_t base_pts, int sx, int sy, bool bump_combo) {
    if (bump_combo) {
        combo_ = std::min(8, combo_ + 1);
        combo_timer_ = 3.6f;
        if ((uint32_t)combo_ > save_.best_combo) {
            save_.best_combo = (uint32_t)combo_;
        }
    }
    uint32_t pts = base_pts * (uint32_t)combo_;
    score_ += pts;
    if (score_ > save_.best_scores[mode_]) {
        save_.best_scores[mode_] = score_;
        new_best_achieved_ = true;
    }
    char buf[24];
    std::snprintf(buf, sizeof(buf), "+%u", (unsigned)pts);
    spawn_floating(vp_clampf((float)sx, 20.0f, VP_OLED_W - 24.0f),
                   vp_clampf((float)sy, 24.0f, VP_OLED_H - 20.0f), buf);
}

void VoidPulseEngine::spawn_explosion(vp_vec3_t pos, int count, bool big) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.x = pos.x;
        p.y = pos.y;
        p.z = pos.z;
        float spd = big ? 5.2f : 3.2f;
        p.vx = vp_rng_range(&rng_, -spd, spd);
        p.vy = vp_rng_range(&rng_, -spd, spd);
        p.vz = vp_rng_range(&rng_, -spd * 0.5f, spd * 0.5f);
        p.max_life = vp_rng_range(&rng_, 0.25f, big ? 0.85f : 0.50f);
        p.life = p.max_life;
        p.cross_shape = (i % 3 == 0);
        particles_.push_back(p);
    }
}

void VoidPulseEngine::spawn_floating(int sx, int sy, const std::string& txt) {
    FloatingLabel lb;
    lb.sx = sx;
    lb.sy = sy;
    lb.life = 0.75f;
    lb.text = txt;
    labels_.push_back(lb);
}

void VoidPulseEngine::maybe_drop_powerup(vp_vec3_t pos, float chance) {
    if (vp_rng_float01(&rng_) > chance) return;
    PowerUp p;
    p.pos = pos;
    int r = vp_rng_int(&rng_, 0, 99);
    if (r < 25) p.kind = PowerUpKind::SHIELD;
    else if (r < 50) p.kind = PowerUpKind::RAPID_OVERCLOCK;
    else if (r < 72) p.kind = PowerUpKind::SPREAD_UPGRADE;
    else if (r < 88) p.kind = PowerUpKind::OVERDRIVE_CELL;
    else p.kind = PowerUpKind::REPAIR_HEART;
    powerups_.push_back(p);
}

void VoidPulseEngine::update_leds(float dt) {
    led_flash_green_ = std::max(0.0f, led_flash_green_ - dt * 3.8f);
    led_flash_cyan_  = std::max(0.0f, led_flash_cyan_ - dt * 2.4f);
    led_flash_red_   = std::max(0.0f, led_flash_red_ - dt * 2.8f);

    if (state_ == GameState::GAME_OVER || state_ == GameState::INITIALS_ENTRY) {
        /* Signature split amber-left & electric-blue-right LED glow on Game Over */
        leds_.left  = { 255, 130, 28 };
        leds_.right = { 35, 135, 255 };
        float pulse = 0.78f + 0.22f * std::sin(time_sec_ * 3.0f);
        leds_.left_intensity  = pulse;
        leds_.right_intensity = pulse;
        return;
    }

    if (state_ != GameState::PLAYING) {
        float breath = 0.22f + 0.10f * std::sin(time_sec_ * 2.2f);
        leds_.left  = { 60, 180, 255 };
        leds_.right = { 60, 180, 255 };
        leds_.left_intensity  = breath;
        leds_.right_intensity = breath;
        return;
    }

    float r = 20.0f + led_flash_red_ * 235.0f;
    float g = 30.0f + led_flash_green_ * 225.0f + led_flash_cyan_ * 170.0f;
    float b = 45.0f + led_flash_cyan_ * 210.0f + led_flash_green_ * 60.0f;

    if (player_.overdrive_active > 0.0f) {
        float strobe = 0.65f + 0.35f * std::sin(time_sec_ * 18.0f);
        r = 50.0f;
        g = 225.0f * strobe;
        b = 255.0f;
    }

    float inten = vp_clampf(0.18f + std::max({ led_flash_green_, led_flash_cyan_, led_flash_red_ }) * 0.85f, 0.15f, 1.0f);
    leds_.left  = { (uint8_t)vp_clampf(r, 0, 255), (uint8_t)vp_clampf(g, 0, 255), (uint8_t)vp_clampf(b, 0, 255) };
    leds_.right = leds_.left;
    leds_.left_intensity = inten;
    leds_.right_intensity = inten;
}

void VoidPulseEngine::render() {
    vp_oled_clear(&fb_, 0);

    switch (state_) {
        case GameState::TITLE_ATTRACT:
            render_starfield();
            if (!obstacles_.empty()) {
                vp_oled_draw_box3d(&fb_, obstacles_[0].pos, obstacles_[0].half_ext,
                                   obstacles_[0].rot, 0.0f, 0.0f, FOV, 165, true);
            }
            render_title();
            break;
        case GameState::MODE_SELECT:
            render_starfield();
            render_mode_select();
            break;
        case GameState::PLAYING:
            render_starfield();
            render_3d_world();
            render_player();
            render_hud();
            break;
        case GameState::PAUSED:
            render_starfield();
            render_3d_world();
            render_player();
            render_hud();
            render_paused();
            break;
        case GameState::GAME_OVER:
            render_starfield();
            render_3d_world();
            render_game_over();
            break;
        case GameState::INITIALS_ENTRY:
            render_starfield();
            render_initials_entry();
            break;
        case GameState::LEADERBOARD:
            render_starfield();
            render_leaderboard();
            break;
    }

    vp_oled_decay_phosphor(&fb_, 44);
}

void VoidPulseEngine::render_starfield() {
    float sx_off = (shake_timer_ > 0.0f) ? std::sin(time_sec_ * 57.0f) * shake_mag_ : 0.0f;
    float sy_off = (shake_timer_ > 0.0f) ? std::cos(time_sec_ * 49.0f) * shake_mag_ : 0.0f;

    /* Subtle horizon perspective tunnel guides */
    vp_oled_dashed_line(&fb_, 0, 128, 128 + (int)sx_off, 63 + (int)sy_off, 40, 3);
    vp_oled_dashed_line(&fb_, VP_OLED_W - 1, 128, 128 + (int)sx_off, 63 + (int)sy_off, 40, 3);

    for (const auto& s : stars_) {
        vp_proj_t pr = vp_project_point(vp_vec3(s.x, s.y, s.z), cam_x_, cam_y_, FOV);
        if (!pr.visible) continue;
        int ix = (int)(pr.sx + sx_off);
        int iy = (int)(pr.sy + sy_off);
        uint8_t bright = (uint8_t)vp_clampf(255.0f * (1.0f - s.z / FAR_Z) + 45.0f, 40.0f, 220.0f);
        vp_oled_pixel(&fb_, ix, iy, bright);
        if (s.z < 7.0f) {
            vp_oled_pixel(&fb_, ix, iy + 1, (uint8_t)(bright * 0.6f));
        }
    }
}

void VoidPulseEngine::render_3d_world() {
    float sx_off = (shake_timer_ > 0.0f) ? std::sin(time_sec_ * 57.0f) * shake_mag_ : 0.0f;
    float sy_off = (shake_timer_ > 0.0f) ? std::cos(time_sec_ * 49.0f) * shake_mag_ : 0.0f;
    float cx = cam_x_ - sx_off * 0.02f;
    float cy = cam_y_ - sy_off * 0.02f;

    /* Draw Obstacles */
    for (const auto& o : obstacles_) {
        uint8_t inten = (o.hit_flash > 0.0f) ? 255 : (uint8_t)vp_clampf(255.0f * (1.15f - o.pos.z / FAR_Z), 90.0f, 245.0f);
        if (o.kind == ObstacleKind::TUNNEL_GATE) {
            vp_oled_draw_ring_gate3d(&fb_, o.pos, o.half_ext.x, o.half_ext.x * 0.72f, o.rot, cx, cy, FOV, inten);
        } else {
            vp_oled_draw_box3d(&fb_, o.pos, o.half_ext, o.rot, cx, cy, FOV, inten, true);
        }
    }

    /* Draw Enemies */
    for (const auto& e : enemies_) {
        uint8_t inten = (e.hit_flash > 0.0f) ? 255 : (uint8_t)vp_clampf(255.0f * (1.15f - e.pos.z / FAR_Z), 100.0f, 245.0f);
        if (e.kind == EnemyKind::PRISM_SPLITTER || e.kind == EnemyKind::MINI_SHARD) {
            float rad = (e.kind == EnemyKind::MINI_SHARD) ? 0.22f : 0.42f;
            vp_oled_draw_octahedron3d(&fb_, e.pos, rad, e.rot, cx, cy, FOV, inten);
        } else if (e.kind == EnemyKind::SENTINEL_CUBE) {
            vp_oled_draw_box3d(&fb_, e.pos, vp_vec3(0.48f, 0.48f, 0.48f), e.rot, cx, cy, FOV, inten, true);
        } else {
            vp_proj_t pr = vp_project_point(e.pos, cx, cy, FOV);
            if (pr.visible) {
                if (e.kind == EnemyKind::SCOUT_DRONE) {
                    vp_oled_blit_ascii(&fb_, (int)pr.sx, (int)pr.sy, SPR_SCOUT, 11, 9, inten, (uint8_t)(inten * 0.65f), 80);
                } else {
                    vp_oled_blit_ascii(&fb_, (int)pr.sx, (int)pr.sy, SPR_INTERCEPTOR, 13, 9, inten, (uint8_t)(inten * 0.65f), 80);
                }
            }
        }
    }

    /* Draw Boss */
    if (boss_.active) {
        uint8_t bi = (boss_.hit_flash > 0.0f) ? 255 : 235;
        if (boss_.kind == BossKind::AEGIS_MONOLITH) {
            vp_oled_draw_box3d(&fb_, boss_.pos, vp_vec3(1.25f, 1.1f, 1.25f), boss_.rot, cx, cy, FOV, bi, true);
            vp_oled_draw_octahedron3d(&fb_, boss_.pos, 0.68f, vp_vec3(-boss_.rot.x, -boss_.rot.y * 1.6f, 0.0f), cx, cy, FOV, 255);
        } else if (boss_.kind == BossKind::PRISM_SERAPH) {
            vp_oled_draw_octahedron3d(&fb_, boss_.pos, 1.35f, boss_.rot, cx, cy, FOV, bi);
            vp_oled_draw_ring_gate3d(&fb_, boss_.pos, 1.65f, 1.35f, vp_vec3(0.3f, 0.0f, boss_.rot.y * 2.0f), cx, cy, FOV, 190);
        } else {
            vp_oled_draw_box3d(&fb_, boss_.pos, vp_vec3(1.35f, 1.35f, 1.35f), boss_.rot, cx, cy, FOV, bi, true);
            vp_oled_draw_box3d(&fb_, boss_.pos, vp_vec3(0.75f, 0.75f, 0.75f), vp_vec3(-boss_.rot.x * 1.5f, -boss_.rot.y * 1.5f, boss_.rot.z), cx, cy, FOV, 255, false);
        }
    }

    /* Draw PowerUps */
    for (const auto& p : powerups_) {
        vp_proj_t pr = vp_project_point(p.pos, cx, cy, FOV);
        if (!pr.visible) continue;
        int ix = (int)pr.sx;
        int iy = (int)pr.sy;
        int r = 5 + ((int)(p.phase) & 1);
        vp_oled_circle(&fb_, ix, iy, r, 235);
        char glyph = 'S';
        if (p.kind == PowerUpKind::RAPID_OVERCLOCK) glyph = 'R';
        else if (p.kind == PowerUpKind::SPREAD_UPGRADE) glyph = 'W';
        else if (p.kind == PowerUpKind::REPAIR_HEART) glyph = '+';
        else if (p.kind == PowerUpKind::OVERDRIVE_CELL) glyph = 'O';
        vp_oled_draw_char(&fb_, ix - 2, iy - 3, glyph, 255, 1);
    }

    /* Draw Projectiles */
    for (const auto& b : bullets_) {
        vp_proj_t p0 = vp_project_point(b.pos, cx, cy, FOV);
        vp_vec3_t tail = vp_vec3_sub(b.pos, vp_vec3_scale(b.vel, 0.032f));
        if (tail.z < 0.35f) tail.z = 0.35f;
        vp_proj_t p1 = vp_project_point(tail, cx, cy, FOV);
        if (p0.visible && p1.visible) {
            if (b.from_player) {
                vp_oled_line(&fb_, (int)p0.sx, (int)p0.sy, (int)p1.sx, (int)p1.sy, 255);
                vp_oled_pixel(&fb_, (int)p0.sx - 1, (int)p0.sy, 175);
                vp_oled_pixel(&fb_, (int)p0.sx + 1, (int)p0.sy, 175);
            } else {
                vp_oled_circle(&fb_, (int)p0.sx, (int)p0.sy, 2, 245);
                vp_oled_pixel(&fb_, (int)p0.sx, (int)p0.sy, 255);
            }
        }
    }

    /* Draw Particles (+ / * pixel sparks) */
    for (const auto& pt : particles_) {
        vp_proj_t pr = vp_project_point(vp_vec3(pt.x, pt.y, pt.z), cx, cy, FOV);
        if (!pr.visible) continue;
        uint8_t inten = (uint8_t)(255.0f * (pt.life / pt.max_life));
        int ix = (int)pr.sx;
        int iy = (int)pr.sy;
        if (pt.cross_shape) {
            vp_oled_pixel(&fb_, ix, iy, inten);
            vp_oled_pixel(&fb_, ix - 1, iy, inten);
            vp_oled_pixel(&fb_, ix + 1, iy, inten);
            vp_oled_pixel(&fb_, ix, iy - 1, inten);
            vp_oled_pixel(&fb_, ix, iy + 1, inten);
        } else {
            vp_oled_pixel(&fb_, ix, iy, inten);
        }
    }

    /* Draw Floating Labels */
    for (const auto& lb : labels_) {
        vp_oled_draw_text(&fb_, lb.sx - vp_oled_measure_text(lb.text.c_str(), 1) / 2, lb.sy, lb.text.c_str(), 235, 1);
    }
}

void VoidPulseEngine::render_player() {
    vp_proj_t pr = vp_project_point(vp_vec3(player_.x, player_.y, PLAYER_Z), cam_x_, cam_y_, FOV);
    if (!pr.visible) return;
    int px = (int)pr.sx;
    int py = (int)pr.sy;

    /* Dash afterimage ghosts */
    for (const auto& g : player_.ghosts) {
        vp_proj_t gp = vp_project_point(vp_vec3(g.x, g.y, PLAYER_Z), cam_x_, cam_y_, FOV);
        if (gp.visible) {
            uint8_t gi = (uint8_t)(160.0f * g.alpha);
            vp_oled_blit_ascii(&fb_, (int)gp.sx, (int)gp.sy, SPR_SHIP_CENTER, 15, 13, gi, (uint8_t)(gi * 0.5f), 0);
        }
    }

    /* Jagged vertical laser muzzle tracer on shot */
    if (player_.muzzle_flash > 0.0f) {
        int top_y = (player_.overdrive_active > 0.0f) ? 14 : 52;
        int cur_x = px;
        for (int y = py - 8; y > top_y; y -= 6) {
            int nx = px + (((y / 6) & 1) ? 2 : -2);
            vp_oled_line(&fb_, cur_x, y, nx, y - 6, 255);
            cur_x = nx;
        }
    }

    /* Blink during invulnerability frames */
    if (player_.invuln_timer > 0.0f && ((int)(time_sec_ * 20.0f) & 1)) {
        return;
    }

    const char* const* spr = SPR_SHIP_CENTER;
    if (player_.vx < -1.1f) spr = SPR_SHIP_LEFT;
    else if (player_.vx > 1.1f) spr = SPR_SHIP_RIGHT;

    vp_oled_blit_ascii(&fb_, px, py, spr, 15, 13, 255, 180, 95);

    /* Shield ring */
    if (player_.shields > 0) {
        vp_oled_circle(&fb_, px, py, 10, (uint8_t)(120 + ((int)(time_sec_ * 6.0f) & 1) * 50));
    }
}

void VoidPulseEngine::render_hud() {
    char buf[48];
    /* Top-Left: Numeric Score + Combo badge */
    std::snprintf(buf, sizeof(buf), "%u", (unsigned)score_);
    vp_oled_draw_text(&fb_, 5, 4, buf, 255, 1);
    if (combo_ > 1) {
        std::snprintf(buf, sizeof(buf), "x%d", combo_);
        vp_oled_draw_text(&fb_, 5, 13, buf, 195, 1);
    }

    /* Top-Center: Wave or Boss HP bar */
    if (boss_.active) {
        vp_oled_draw_text_centered(&fb_, 3, boss_.title.c_str(), 245, 1);
        int bar_w = 88;
        int bx = (VP_OLED_W - bar_w) / 2;
        vp_oled_rect(&fb_, bx, 12, bar_w, 5, 200);
        int fill = (int)((float)(bar_w - 2) * (float)std::max(0, boss_.hp) / (float)std::max(1, boss_.max_hp));
        vp_oled_fill_rect(&fb_, bx + 1, 13, fill, 3, 255);
    } else {
        std::snprintf(buf, sizeof(buf), "W%02d", wave_);
        vp_oled_draw_text_centered(&fb_, 4, buf, 180, 1);
    }

    /* Top-Right: Overdrive energy bar + Weapon tag */
    const char* wtag = (player_.weapon == WeaponTier::SPREAD) ? "SPR" : (player_.weapon == WeaponTier::TWIN ? "TWN" : "PLS");
    vp_oled_draw_text(&fb_, VP_OLED_W - 24, 4, wtag, 185, 1);
    vp_oled_rect(&fb_, VP_OLED_W - 44, 13, 39, 5, 165);
    int od_fill = (int)(37.0f * (player_.overdrive_energy / 100.0f));
    if (player_.overdrive_active > 0.0f) od_fill = (int)(37.0f * (player_.overdrive_active / 4.0f));
    vp_oled_fill_rect(&fb_, VP_OLED_W - 43, 14, od_fill, 3, (player_.overdrive_energy >= 50.0f || player_.overdrive_active > 0.0f) ? 255 : 140);

    /* Bottom-Left: Pixel Hearts (matching classic handheld OLED HUD!) */
    for (int i = 0; i < player_.max_lives; ++i) {
        if (i >= 3 && i >= player_.lives) break;
        const char* const* hspr = (i < player_.lives) ? SPR_HEART_FULL : SPR_HEART_EMPTY;
        vp_oled_blit_ascii(&fb_, 9 + i * 11, VP_OLED_H - 8, hspr, 9, 8, 255, 110, 0);
    }

    /* Bottom-Right: Shield pips & Dash ready */
    for (int s = 0; s < player_.shields; ++s) {
        vp_oled_rect(&fb_, VP_OLED_W - 10 - s * 8, VP_OLED_H - 11, 6, 6, 235);
        vp_oled_fill_rect(&fb_, VP_OLED_W - 8 - s * 8, VP_OLED_H - 9, 2, 2, 255);
    }

    /* Center Banner */
    if (banner_timer_ > 0.0f) {
        int bw = vp_oled_measure_text(banner_text_.c_str(), 1) + 12;
        int bx = (VP_OLED_W - bw) / 2;
        vp_oled_fill_rect(&fb_, bx, 28, bw, 13, 0);
        vp_oled_rect(&fb_, bx, 28, bw, 13, 235);
        vp_oled_draw_text_centered(&fb_, 31, banner_text_.c_str(), 255, 1);
    }
}

void VoidPulseEngine::render_title() {
    vp_oled_rect(&fb_, 3, 3, VP_OLED_W - 6, VP_OLED_H - 6, 95);
    vp_oled_draw_text_centered(&fb_, 14, "VOIDPULSE", 255, 2);
    vp_oled_draw_text_centered(&fb_, 33, "OLED-01 // MONOLITH BREAKER", 175, 1);

    const char* items[3] = { "PLAY MISSION", "HIGH SCORES", "EXIT" };
    for (int i = 0; i < 3; ++i) {
        int y = 78 + i * 14;
        if (i == menu_cursor_) {
            char line[32];
            std::snprintf(line, sizeof(line), "> %s <", items[i]);
            vp_oled_draw_text_centered(&fb_, y, line, 255, 1);
        } else {
            vp_oled_draw_text_centered(&fb_, y, items[i], 145, 1);
        }
    }

    char best_buf[40];
    std::snprintf(best_buf, sizeof(best_buf), "BEST:%u   THEME:%s", (unsigned)best_score(), vp_get_theme_palette(theme()).name);
    vp_oled_draw_text_centered(&fb_, VP_OLED_H - 15, best_buf, 120, 1);
}

void VoidPulseEngine::render_mode_select() {
    vp_oled_rect(&fb_, 10, 10, VP_OLED_W - 20, VP_OLED_H - 20, 150);
    vp_oled_draw_text_centered(&fb_, 18, "SELECT PROTOCOL", 255, 1);

    const char* desc[VP_MODE_COUNT] = {
        "SECTORS + 3D BOSSES",
        "NON-STOP SPEED ESCALATION",
        "REGEN SHIELD + CALM FLOW"
    };

    for (int i = 0; i < VP_MODE_COUNT; ++i) {
        int y = 42 + i * 24;
        const char* lbl = mode_label(static_cast<vp_game_mode_t>(i));
        if (i == menu_cursor_) {
            vp_oled_rect(&fb_, 24, y - 4, VP_OLED_W - 48, 20, 235);
            vp_oled_draw_text_centered(&fb_, y, lbl, 255, 1);
            vp_oled_draw_text_centered(&fb_, y + 9, desc[i], 180, 1);
        } else {
            vp_oled_draw_text_centered(&fb_, y + 3, lbl, 130, 1);
        }
    }
    vp_oled_draw_text_centered(&fb_, VP_OLED_H - 19, "SPACE/ENTER:GO   ESC:BACK", 115, 1);
}

void VoidPulseEngine::render_paused() {
    vp_oled_fill_rect(&fb_, 54, 28, VP_OLED_W - 108, 86, 0);
    vp_oled_rect(&fb_, 54, 28, VP_OLED_W - 108, 86, 255);
    vp_oled_draw_text_centered(&fb_, 35, "PAUSED", 255, 1);

    char theme_line[32];
    std::snprintf(theme_line, sizeof(theme_line), "THEME:%s", vp_get_theme_palette(theme()).name);
    const char* view_line = cinema_view() ? "VIEW:CINEMA" : "VIEW:CONSOLE";
    const char* items[4] = { "RESUME", theme_line, view_line, "ABORT RUN" };

    for (int i = 0; i < 4; ++i) {
        int y = 52 + i * 13;
        if (i == pause_cursor_) {
            char buf[40];
            std::snprintf(buf, sizeof(buf), ">%s<", items[i]);
            vp_oled_draw_text_centered(&fb_, y, buf, 255, 1);
        } else {
            vp_oled_draw_text_centered(&fb_, y, items[i], 145, 1);
        }
    }
}

void VoidPulseEngine::render_game_over() {
    /* Signature crisp centered bordered OLED overlay */
    vp_oled_fill_rect(&fb_, 46, 24, VP_OLED_W - 92, 96, 0);
    vp_oled_rect(&fb_, 46, 24, VP_OLED_W - 92, 96, 255);
    vp_oled_rect(&fb_, 48, 26, VP_OLED_W - 96, 92, 110);

    vp_oled_draw_text_centered(&fb_, 34, "GAME OVER", 255, 2);

    char buf[48];
    std::snprintf(buf, sizeof(buf), "SCORE %u", (unsigned)score_);
    vp_oled_draw_text_centered(&fb_, 56, buf, 235, 1);

    if (new_best_achieved_) {
        std::snprintf(buf, sizeof(buf), "NEW BEST %u", (unsigned)save_.best_scores[mode_]);
        vp_oled_draw_text_centered(&fb_, 67, buf, 255, 1);
    } else {
        std::snprintf(buf, sizeof(buf), "BEST %u", (unsigned)save_.best_scores[mode_]);
        vp_oled_draw_text_centered(&fb_, 67, buf, 165, 1);
    }

    const char* opt0 = (menu_cursor_ == 0) ? "> RETRY <" : "RETRY";
    const char* opt1 = (menu_cursor_ == 1) ? "> MENU <"  : "MENU";
    vp_oled_draw_text(&fb_, 70, 92, opt0, (menu_cursor_ == 0) ? 255 : 140, 1);
    vp_oled_draw_text(&fb_, 144, 92, opt1, (menu_cursor_ == 1) ? 255 : 140, 1);
}

void VoidPulseEngine::render_initials_entry() {
    vp_oled_fill_rect(&fb_, 40, 24, VP_OLED_W - 80, 96, 0);
    vp_oled_rect(&fb_, 40, 24, VP_OLED_W - 80, 96, 255);
    vp_oled_draw_text_centered(&fb_, 32, "NEW RECORD!", 255, 1);

    char buf[32];
    std::snprintf(buf, sizeof(buf), "SCORE %u", (unsigned)score_);
    vp_oled_draw_text_centered(&fb_, 44, buf, 200, 1);
    vp_oled_draw_text_centered(&fb_, 56, "ENTER CALLSIGN", 160, 1);

    for (int i = 0; i < 3; ++i) {
        int x = 104 + i * 20;
        char ch_str[2] = { initials_[i], '\0' };
        vp_oled_draw_text(&fb_, x, 72, ch_str, 255, 2);
        if (i == initial_slot_) {
            vp_oled_fill_rect(&fb_, x, 89, 10, 2, 255);
        }
    }
    vp_oled_draw_text_centered(&fb_, 102, "UP/DN:CHAR  ENTER:SAVE", 140, 1);
}

void VoidPulseEngine::render_leaderboard() {
    vp_oled_rect(&fb_, 14, 10, VP_OLED_W - 28, VP_OLED_H - 20, 180);
    vp_oled_draw_text_centered(&fb_, 16, "TOP PILOTS", 255, 1);

    for (int i = 0; i < VP_LEADERBOARD_MAX; ++i) {
        const auto& e = save_.leaderboard[i];
        char line[48];
        std::snprintf(line, sizeof(line), "#%d  %s   %6u   W%02u", i + 1, e.initials, (unsigned)e.score, (unsigned)e.wave);
        vp_oled_draw_text_centered(&fb_, 32 + i * 13, line, (i == 0) ? 255 : 185, 1);
    }

    char stats[48];
    std::snprintf(stats, sizeof(stats), "RUNS:%u  KILLS:%u  MAX x%u",
                  (unsigned)save_.games_played, (unsigned)save_.total_kills, (unsigned)std::max(1u, save_.best_combo));
    vp_oled_draw_text_centered(&fb_, 106, stats, 140, 1);
    vp_oled_draw_text_centered(&fb_, 120, "ESC / SPACE : BACK", 165, 1);
}

} // namespace vp
