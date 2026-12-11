/*
 * VoidPulse OLED-01 — Game Entities & Simulation Structures (C++14)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_ENTITIES_HPP
#define VP_ENTITIES_HPP

#include "../core/vp_types.h"
#include "../core/vp_math.h"
#include <vector>
#include <string>

namespace vp {

enum class GameState {
    TITLE_ATTRACT = 0,
    MODE_SELECT,
    PLAYING,
    PAUSED,
    GAME_OVER,
    INITIALS_ENTRY,
    LEADERBOARD
};

enum class WeaponTier {
    PULSE = 0,
    TWIN = 1,
    SPREAD = 2
};

enum class ObstacleKind {
    MONOLITH_BOX = 0,
    TUNNEL_GATE = 1,
    LASER_PILLAR = 2
};

enum class EnemyKind {
    SCOUT_DRONE = 0,
    INTERCEPTOR = 1,
    PRISM_SPLITTER = 2,
    SENTINEL_CUBE = 3,
    MINI_SHARD = 4
};

enum class BossKind {
    AEGIS_MONOLITH = 0,
    PRISM_SERAPH = 1,
    VOID_HYPERCUBE = 2
};

enum class PowerUpKind {
    SHIELD = 0,
    RAPID_OVERCLOCK = 1,
    SPREAD_UPGRADE = 2,
    REPAIR_HEART = 3,
    OVERDRIVE_CELL = 4
};

struct InputState {
    float move_x = 0.0f;
    float move_y = 0.0f;
    bool  fire_held = false;

    bool  up_pressed = false;
    bool  down_pressed = false;
    bool  left_pressed = false;
    bool  right_pressed = false;
    bool  fire_pressed = false;
    bool  dash_pressed = false;
    bool  overdrive_pressed = false;
    bool  confirm_pressed = false;
    bool  back_pressed = false;
};

struct Star3D {
    float x;
    float y;
    float z;
    float speed;
};

struct PlayerShip {
    float x = 0.0f;
    float y = 1.65f;
    float vx = 0.0f;
    float vy = 0.0f;
    int   lives = 3;
    int   max_lives = 5;
    int   shields = 1;
    int   max_shields = 2;
    WeaponTier weapon = WeaponTier::PULSE;
    float fire_cooldown = 0.0f;
    float overclock_timer = 0.0f;
    float overdrive_energy = 35.0f; /* 0..100 */
    float overdrive_active = 0.0f;
    float dash_timer = 0.0f;
    float dash_cooldown = 0.0f;
    float invuln_timer = 0.0f;
    float muzzle_flash = 0.0f;
    float zen_regen_timer = 0.0f;

    struct Ghost {
        float x;
        float y;
        float alpha;
    };
    std::vector<Ghost> ghosts;
};

struct Projectile {
    vp_vec3_t pos;
    vp_vec3_t vel;
    bool      from_player = true;
    bool      piercing = false;
    int       damage = 1;
    float     life = 3.0f;
    bool      alive = true;
};

struct Obstacle3D {
    ObstacleKind kind = ObstacleKind::MONOLITH_BOX;
    vp_vec3_t    pos;
    vp_vec3_t    vel;
    vp_vec3_t    half_ext;
    vp_vec3_t    rot;
    vp_vec3_t    rot_vel;
    int          hp = 3;
    int          max_hp = 3;
    float        hit_flash = 0.0f;
    bool         gate_scored = false;
    bool         alive = true;
};

struct Enemy {
    EnemyKind kind = EnemyKind::SCOUT_DRONE;
    vp_vec3_t pos;
    vp_vec3_t vel;
    vp_vec3_t rot;
    float     phase = 0.0f;
    float     fire_timer = 1.5f;
    float     hit_flash = 0.0f;
    int       hp = 2;
    int       max_hp = 2;
    int       score_val = 25;
    bool      alive = true;
};

struct Boss {
    bool      active = false;
    BossKind  kind = BossKind::AEGIS_MONOLITH;
    vp_vec3_t pos = { 0.0f, -0.3f, 11.5f };
    vp_vec3_t rot = { 0.0f, 0.0f, 0.0f };
    int       hp = 100;
    int       max_hp = 100;
    int       phase_index = 0;
    float     pattern_timer = 0.0f;
    float     attack_timer = 1.2f;
    float     hit_flash = 0.0f;
    float     enter_timer = 1.8f;
    std::string title;
};

struct PowerUp {
    PowerUpKind kind = PowerUpKind::SHIELD;
    vp_vec3_t   pos;
    float       phase = 0.0f;
    bool        alive = true;
};

struct Particle {
    float x = 0.0f;
    float y = 0.0f;
    float z = 3.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float vz = 0.0f;
    float life = 0.5f;
    float max_life = 0.5f;
    bool  cross_shape = false;
};

struct FloatingLabel {
    int         sx = 0;
    int         sy = 0;
    float       life = 0.8f;
    std::string text;
};

} // namespace vp

#endif // VP_ENTITIES_HPP
