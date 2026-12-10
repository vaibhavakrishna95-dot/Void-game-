/*
 * VoidPulse OLED-01 — Master Game Engine & Wave Director (C++14)
 * Copyright (c) 2026 VoidPulse Project. All rights reserved.
 */

#ifndef VP_ENGINE_HPP
#define VP_ENGINE_HPP

#include "../core/vp_types.h"
#include "../core/vp_math.h"
#include "../core/vp_oled.h"
#include "../core/vp_save.h"
#include "vp_entities.hpp"
#include <string>
#include <vector>

namespace vp {

class VoidPulseEngine {
public:
    explicit VoidPulseEngine(const std::string& save_path = "voidpulse_save.dat", bool enable_audio = true);

    void update(float dt, const InputState& in);
    void render();

    /* Accessors for platform layer */
    const vp_oled_fb_t&  framebuffer() const { return fb_; }
    const vp_led_state_t& leds() const { return leds_; }
    vp_theme_id_t        theme() const { return static_cast<vp_theme_id_t>(save_.theme); }
    bool                 cinema_view() const { return save_.cinema_view != 0; }
    GameState            state() const { return state_; }
    bool                 wants_quit() const { return wants_quit_; }

    /* Quick-toggle actions (callable by keyboard shortcuts or console pill buttons) */
    void cycle_theme();
    void toggle_cinema_view();
    void toggle_mute();
    void trigger_pause_toggle();

    /* Inspection helpers for automated tests */
    uint32_t           score() const { return score_; }
    uint32_t           best_score() const;
    int                wave() const { return wave_; }
    int                combo() const { return combo_; }
    const PlayerShip&  player() const { return player_; }
    const Boss&        boss() const { return boss_; }
    const vp_save_data_t& save_data() const { return save_; }

    void start_new_run(vp_game_mode_t mode, uint32_t seed = 0);

private:
    static constexpr float PLAYER_Z = 2.6f;
    static constexpr float FOV      = 160.0f;
    static constexpr float FAR_Z    = 26.0f;

    vp_oled_fb_t   fb_;
    vp_led_state_t leds_;
    vp_rng_t       rng_;
    vp_save_data_t save_;
    std::string    save_path_;
    bool           audio_enabled_ = true;
    bool           wants_quit_ = false;

    GameState      state_ = GameState::TITLE_ATTRACT;
    vp_game_mode_t mode_ = VP_MODE_ARCADE;

    int   menu_cursor_ = 0;
    int   pause_cursor_ = 0;
    char  initials_[4] = { 'A', 'A', 'A', '\0' };
    int   initial_slot_ = 0;

    /* Run state */
    PlayerShip player_;
    uint32_t   score_ = 0;
    uint32_t   kills_this_run_ = 0;
    uint32_t   shots_fired_ = 0;
    uint32_t   shots_hit_ = 0;
    bool       new_best_achieved_ = false;
    int        wave_ = 1;
    int        combo_ = 1;
    float      combo_timer_ = 0.0f;
    float      wave_timer_ = 0.0f;
    float      spawn_timer_ = 0.0f;
    float      gate_timer_ = 0.0f;
    float      banner_timer_ = 0.0f;
    std::string banner_text_;

    /* Camera & Juice */
    float cam_x_ = 0.0f;
    float cam_y_ = 0.0f;
    float shake_timer_ = 0.0f;
    float shake_mag_ = 0.0f;
    float hit_stop_timer_ = 0.0f;
    float time_sec_ = 0.0f;

    /* RGB LED targets */
    float led_flash_green_ = 0.0f;
    float led_flash_cyan_ = 0.0f;
    float led_flash_red_ = 0.0f;

    /* World entities */
    std::vector<Star3D>        stars_;
    std::vector<Projectile>    bullets_;
    std::vector<Obstacle3D>    obstacles_;
    std::vector<Enemy>         enemies_;
    std::vector<PowerUp>       powerups_;
    std::vector<Particle>      particles_;
    std::vector<FloatingLabel> labels_;
    Boss                       boss_;

    /* Simulation helpers */
    void init_starfield();
    void update_starfield(float dt, float speed_mult);
    void update_title(float dt, const InputState& in);
    void update_mode_select(float dt, const InputState& in);
    void update_playing(float dt, const InputState& in);
    void update_paused(const InputState& in);
    void update_game_over(const InputState& in);
    void update_initials_entry(const InputState& in);
    void update_leaderboard(const InputState& in);
    void update_leds(float dt);

    void spawn_wave_entity();
    void spawn_boss(int wave_num);
    void update_boss(float dt);
    void fire_player_weapon();
    void trigger_overdrive();
    void damage_player();
    void add_score(uint32_t base_pts, int sx, int sy, bool bump_combo);
    void spawn_explosion(vp_vec3_t pos, int count, bool big);
    void spawn_floating(int sx, int sy, const std::string& txt);
    void maybe_drop_powerup(vp_vec3_t pos, float chance);
    void finalize_game_over();
    void persist_save();

    /* Rendering helpers */
    void render_starfield();
    void render_3d_world();
    void render_player();
    void render_hud();
    void render_title();
    void render_mode_select();
    void render_paused();
    void render_game_over();
    void render_initials_entry();
    void render_leaderboard();
};

} // namespace vp

#endif // VP_ENGINE_HPP
