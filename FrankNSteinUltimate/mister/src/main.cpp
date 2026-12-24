// Frank 'N' Stein Ultimate — MiSTer FPGA Native ARMv7 Cortex-A9 Edition (60 FPS Cached Framebuffer)
// 100% authentic 50-level gameplay (25 Build + 25 Chase/Plunger levels), fixed fireman's pole sliding,
// authentic full-skeleton 7-bone assembly + slab reanimation over his bones, Gothic stone stairs,
// 3 Gothic lab backdrops, Gothic pipe-organ & CPC title music toggle, 45s lab gameplay music,
// in-game Lab Guide & Bestiary, and 1x-memcpy static playfield caching for locked 60 FPS on Cortex-A9.
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "mister_fb.h"
#include "audio_mixer.h"
#include "nlohmann/json.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <random>
#include <thread>
#include <unordered_map>

using json = nlohmann::json;

static constexpr int TILE_SZ = 8;
static constexpr int VIEW_SC = 2;      // 320x168 -> 640x336 playfield, 336..400 bottom HUD
static constexpr int G_COLS  = 40;
static constexpr int G_ROWS  = 16;
static constexpr int G_YOFF  = 5;
static constexpr int LOG_W   = 320;
static constexpr int LOG_H   = 168;

static constexpr int T_EMPTY = 0x00, T_SPRING = 0x01, T_FLOOR_MIN = 0x02, T_FLOOR_MAX = 0x08;
static constexpr int T_STAIR_TL = 0x09, T_STAIR_LD = 0x0A, T_STAIR_RD = 0x0B, T_STAIR_TR = 0x0C;
static constexpr int T_POLE_TOP = 0x0D, T_POLE_MID = 0x0E, T_POLE_BOT = 0x0F;
static constexpr int T_ICE_L = 0x10, T_ICE_R = 0x11, T_BULB_LIT = 0x12;
static constexpr int T_BONE_FIRST = 0x13, T_BONE_LAST = 0x19;
static constexpr int T_PLUNGER_0 = 0x36;
static constexpr int T_JET_PAD = 0x57, T_SLIME_1 = 0x58, T_SLIME_2 = 0x59, T_BULB_UNLIT = 0x5A;
static constexpr int TOTAL_LEVELS = 50;

static const int ENEMY_TYPES[9] = {0x00,0x08,0x10,0x18,0x20,0x28,0x30,0x38,0x40};
static const char* ENEMY_NAMES[9] = {
    "Vampire Bat","Dungeon Spider","Crypt Phantom","Lab Sewer Rat","Floating Skull",
    "Acid Crawler","Tesla Spark","Stone Imp","Crawling Hand"
};

static AudioMixer g_audio;
static std::unordered_map<int, Sprite> g_tiles;
static std::unordered_map<std::string, Sprite> g_spr;
static Sprite g_cover, g_top_lab, g_bg[3];
// Static BSS playfield cache (NEVER on ARMv7 stack!)
static uint32_t g_bg_cache[FB_W * 336];

static bool load_png(const std::string& p, Sprite& out) {
    int w, h, ch;
    unsigned char* d = stbi_load(p.c_str(), &w, &h, &ch, 4);
    if (!d) return false;
    out.w = w; out.h = h; out.px.resize(w * h);
    for (int i = 0; i < w * h; ++i) out.px[i] = pack_col(d[i*4], d[i*4+1], d[i*4+2], d[i*4+3]);
    stbi_image_free(d);
    return true;
}

static void load_assets(const std::string& base) {
    load_png(base + "/assets/backgrounds/cover_ultimate.png", g_cover);
    load_png(base + "/assets/backgrounds/top_lab_ultimate.png", g_top_lab);
    load_png(base + "/assets/backgrounds/bg_dungeon.png", g_bg[0]);
    load_png(base + "/assets/backgrounds/bg_tesla.png", g_bg[1]);
    load_png(base + "/assets/backgrounds/bg_catacombs.png", g_bg[2]);

    char buf[192];
    for (int tid = 0; tid < 0x60; ++tid) {
        Sprite s;
        std::snprintf(buf, sizeof(buf), "%s/assets/tiles/tile_%02X.png", base.c_str(), tid);
        if (load_png(buf, s)) g_tiles[tid] = std::move(s);
    }
    for (int et : ENEMY_TYPES) {
        for (int f = 0; f < 8; ++f) {
            char k[24]; std::snprintf(k, sizeof(k), "enemy_%02X_%d", et, f);
            Sprite s; if (load_png(base + "/assets/sprites/" + k + ".png", s)) g_spr[k] = std::move(s);
        }
    }
    const char* pkeys[] = {
        "prof_r_0","prof_r_1","prof_r_2","prof_r_3","prof_l_0","prof_l_1","prof_l_2","prof_l_3",
        "prof_jump_r","prof_jump_l","prof_slide","monster_0","monster_1","monster_slab","thrown_obj"
    };
    for (auto* k : pkeys) { Sprite s; if (load_png(base + "/assets/sprites/" + k + ".png", s)) g_spr[k] = std::move(s); }

    const char* sfx[] = {
        "bone_pickup","wrong_bone","bulb_pickup","spring_jump","jet_jump","pole_slide",
        "fall_whistle","land_thud","stair_step","electrocute_zap","ice_slide","slime_squelch",
        "switch_activate","death","level_complete","start_game",
        "title_music_cpc","title_music_ultimate","gameplay_music"
    };
    for (auto* n : sfx) g_audio.load_wav(n, base + "/assets/audio/" + n + ".wav");
}

static const Sprite* get_spr(const std::string& k) {
    auto it = g_spr.find(k); return (it != g_spr.end()) ? &it->second : nullptr;
}

enum class FState { TITLE, PLAYING, CUTSCENE, LEVEL_CLEAR, GAME_OVER, VICTORY };
struct Enemy    { int type_id = 0, dir = 1; float x = 0, y = 0, min_x = 0, max_x = 0, speed = 25, anim_fps = 8, anim = 0; };
struct BoneInfo { int tile_id = 0, table_x = 0, table_row = 0; std::string name; };

struct FrankMisterGame {
    json data;
    std::vector<BoneInfo> bone_order;
    std::string scroll_full;
    float scroll_off = 0.0f;

    FState state = FState::TITLE;
    int title_tab = 0; // 0=Splash, 1=Lab Guide, 2=High Scores
    bool show_guide = false;
    bool use_ult_music = true;
    bool music_off = false;

    int cur_lv = 0;
    bool is_even = false;
    int floor_style = T_FLOOR_MIN;
    int grid[G_ROWS][G_COLS]{};
    std::vector<Enemy> enemies;

    float px = 24, py = 32, vx = 0, vy = 0;
    int facing = 1;
    bool on_ground = true, on_pole = false, on_ice = false, in_slime = false;
    float spring_left = 0, fall_dist = 0, elec_timer = 0, jet_cd = 0;
    float anim_t = 0, invuln = 0, wrong_cd = 0, slime_cd = 0, ice_cd = 0;
    int walk_frame = 0;

    int score = 0, men = 4, bone_step = 0;
    float cut_timer = 0, cut_total = 2.4f, msg_timer = 0, clock = 0;
    std::string custom_msg;

    int thrown_st = 0;
    float thrown_x = 26, thrown_y = 12, thrown_tx = 160, thrown_pause = 0.65f;
    int plunger_frame = 0;
    mutable bool bg_dirty = true;

    bool is_solid(int t) const {
        return (t >= T_FLOOR_MIN && t <= T_FLOOR_MAX) || t == T_SPRING || t == T_ICE_L || t == T_ICE_R
            || t == T_BULB_LIT || t == T_BULB_UNLIT || (t >= T_BONE_FIRST && t <= T_BONE_LAST)
            || t == T_JET_PAD || t == T_SLIME_1 || t == T_SLIME_2 || t == T_POLE_TOP;
    }
    bool is_stair(int t) const { return t >= T_STAIR_TL && t <= T_STAIR_TR; }
    bool is_pole(int t) const { return t == T_POLE_TOP || t == T_POLE_MID; }

    int tile_at(int col, int srow) const {
        if (col < 0 || col >= G_COLS) return T_EMPTY;
        if (srow == 4 && !is_even) return ((col <= 4) || (col >= 9 && col <= 28)) ? T_FLOOR_MIN : T_EMPTY;
        int gr = srow - G_YOFF;
        if (gr < 0 || gr >= G_ROWS) return T_EMPTY;
        return grid[gr][col];
    }

    int support_col() const {
        float hx = (facing >= 0) ? (px - 3.0f) : (px + 3.0f);
        return std::clamp((int)(hx / TILE_SZ), 0, G_COLS - 1);
    }

    void msg(const std::string& m, float d) { custom_msg = m; msg_timer = d; }

    void load_json(const std::string& path) {
        std::ifstream f(path); if (!f) return;
        f >> data;
        scroll_full = "          " + data.value("scroll_text", std::string("FRANK 'N' STEIN (C) 1985 P.S.S. LTD")) + "          ";
        if (data.contains("bone_order"))
            for (const auto& b : data["bone_order"])
                bone_order.push_back({b.value("tile_id", 19), b.value("table_x_px", 248), b.value("table_row", 2), b.value("name", std::string("BONE"))});
    }

    void play_title_music() {
        g_audio.stop_music();
        if (!music_off) g_audio.play(use_ult_music ? "title_music_ultimate" : "title_music_cpc", 1.0f, 0.50f, true, true);
    }

    void enter_title() {
        state = FState::TITLE; title_tab = 0; show_guide = false;
        play_title_music();
    }

    void spawn_player() {
        if (is_even) { px = 12.0f; py = (float)((G_YOFF + 15) * TILE_SZ); }
        else { px = 24.0f; py = 32.0f; }
        vx = vy = 0; facing = 1; on_ground = true; on_pole = false;
        spring_left = fall_dist = elec_timer = jet_cd = 0;
    }

    void load_level(int idx) {
        cur_lv = std::clamp(idx, 0, TOTAL_LEVELS - 1);
        int lnum = cur_lv + 1;
        is_even = (lnum % 2 == 0);
        bone_step = 0; invuln = 1.2f; elec_timer = 0; on_pole = false; plunger_frame = 0;
        custom_msg.clear(); msg_timer = 0; enemies.clear();

        if (!is_even) {
            const auto& lvs = data["levels"];
            int didx = std::min(cur_lv / 2, (int)lvs.size() - 1);
            const auto& lv = lvs[didx];
            floor_style = lv.value("floor_style", T_FLOOR_MIN);
            for (int r = 0; r < G_ROWS; ++r)
                for (int c = 0; c < G_COLS; ++c)
                    grid[r][c] = lv["grid"][r][c].get<int>();
            for (const auto& ed : lv["enemies"]) {
                int sd = std::max(2, ed.value("speed_delay", 10));
                float spd = (50.0f / (float)std::max(1, sd / 2)) * 4.0f;
                enemies.push_back({ed.value("type_id", 0), ed.value("dir", 1),
                    ed.value("x_px", 0.0f), ed.value("y_px", 0.0f),
                    ed.value("min_x_px", 0.0f), ed.value("max_x_px", 300.0f),
                    spd, std::clamp(spd * 0.25f, 4.0f, 12.0f), (float)(std::rand() % 4)});
            }
        } else {
            std::mt19937 rng(198500 + lnum * 7919);
            floor_style = T_FLOOR_MIN + ((lnum / 2) % 7);
            for (int r = 0; r < G_ROWS; ++r) for (int c = 0; c < G_COLS; ++c) grid[r][c] = T_EMPTY;
            for (int c = 0; c < G_COLS; ++c) grid[0][c] = floor_style;
            const int tiers[5] = {3, 6, 9, 12, 15};
            for (int ti = 0; ti < 5; ++ti) {
                int r = tiers[ti];
                for (int c = 0; c < G_COLS; ++c) grid[r][c] = floor_style;
                if (ti < 4) for (int g = 0; g < 2; ++g) { int gc = 4 + (int)(rng() % 31); grid[r][gc] = T_EMPTY; if (gc + 1 < 38) grid[r][gc + 1] = T_EMPTY; }
                int scs[3] = {4 + (int)(rng() % 9), 15 + (int)(rng() % 10), 27 + (int)(rng() % 9)};
                int up_r = (ti == 0) ? 0 : tiers[ti - 1];
                for (int sc : scs) {
                    grid[r][sc] = T_SPRING; grid[up_r][sc] = floor_style;
                    if (sc > 1) grid[up_r][sc - 1] = floor_style;
                    if (sc < 38) grid[up_r][sc + 1] = floor_style;
                }
            }
            for (int ei = 0; ei < 4; ++ei) {
                int srow = G_YOFF + tiers[ei + 1] - 1;
                int minc = 2 + (int)(rng() % 11), maxc = 24 + (int)(rng() % 13);
                int sd = std::clamp(16 - (lnum / 8) - (ei % 3) * 2, 7, 16);
                float spd = (50.0f / (float)std::max(1, sd / 2)) * 4.0f;
                enemies.push_back({ENEMY_TYPES[(lnum + ei * 2) % 9], 1, (float)(minc * TILE_SZ), (float)(srow * TILE_SZ),
                    (float)(minc * TILE_SZ), (float)(maxc * TILE_SZ), spd, 8.0f, (float)(std::rand() % 4)});
            }
            thrown_st = 0; thrown_pause = 0.65f; thrown_x = 26; thrown_y = 12;
        }
        spawn_player();
        bg_dirty = true;
    }

    void start_new_game() {
        g_audio.stop_music();
        g_audio.play("start_game");
        if (!music_off) g_audio.play("gameplay_music", 1.0f, 0.28f, true, true);
        score = 0; men = 4; state = FState::PLAYING;
        load_level(0);
    }

    void hit_player() {
        g_audio.play("death"); men--;
        if (men <= 0) { state = FState::GAME_OVER; g_audio.stop_music(); }
        else { invuln = 2.0f; spawn_player(); msg("OUCH! " + std::to_string(men) + " MEN LEFT!", 2.0f); }
    }

    void check_pickups() {
        int c0 = std::clamp((int)((px - 3.0f) / TILE_SZ), 0, G_COLS - 1);
        int c1 = std::clamp((int)((px + 3.0f) / TILE_SZ), 0, G_COLS - 1);
        int r0 = (int)((py - 12.0f) / TILE_SZ) - G_YOFF;
        int r1 = (int)((py + 1.0f) / TILE_SZ) - G_YOFF;
        int need = (bone_step < (int)bone_order.size()) ? bone_order[bone_step].tile_id : -1;
        for (int r = std::max(0, r0); r < std::min(G_ROWS, r1 + 1); ++r)
            for (int c = c0; c <= c1; ++c) {
                int tid = grid[r][c];
                if (tid == T_BULB_LIT) {
                    grid[r][c] = T_BULB_UNLIT; elec_timer = 1.05f; bg_dirty = true;
                    g_audio.play("electrocute_zap", 1.0f, 0.75f);
                    msg("BZZZT!! ELECTROCUTED BY LIGHTBULB!", 1.4f);
                } else if (tid >= T_BONE_FIRST && tid <= T_BONE_LAST) {
                    if (tid == need) {
                        grid[r][c] = floor_style; score += 250; bg_dirty = true;
                        std::string bn = bone_order[bone_step].name; bone_step++;
                        g_audio.play("bone_pickup");
                        if (bone_step >= 7) msg("ALL 7 BONES! THROW TOP SWITCH (OR PRESS E)!", 4.5f);
                        else msg("COLLECTED " + bn + "! (+250)", 1.8f);
                    } else if (wrong_cd <= 0.0f && bone_step < (int)bone_order.size()) {
                        wrong_cd = 1.1f; g_audio.play("wrong_bone", 1.0f, 0.6f);
                        msg("WRONG ORDER! COLLECT " + bone_order[bone_step].name + " FIRST!", 1.6f);
                    }
                }
            }
    }

    void trigger_cutscene() {
        state = FState::CUTSCENE; cut_total = 2.4f; cut_timer = cut_total;
        score += 500 + (cur_lv + 1) * 100;
        g_audio.play("switch_activate");
        msg("THROWING THE SWITCH... IT'S ALIVE!!", 2.6f);
    }

    void update(float dt, CommonInput& inp) {
        clock += dt;
        if (inp.pressed_mute) {
            music_off = !music_off;
            if (music_off) { g_audio.stop_music(); msg("MUSIC OFF (SFX ONLY)", 1.5f); }
            else {
                if (state == FState::TITLE) play_title_music();
                else if (state == FState::PLAYING) g_audio.play("gameplay_music", 1.0f, 0.28f, true, true);
                msg("MUSIC ON", 1.5f);
            }
        }
        if (inp.pressed_esc) {
            if (show_guide) { show_guide = false; return; }
            if (state == FState::TITLE) inp.quit = true;
            else enter_title();
            return;
        }
        if (inp.pressed_f2) {
            if (state == FState::TITLE) title_tab = (title_tab == 1 ? 0 : 1);
            else if (state == FState::PLAYING) show_guide = !show_guide;
            return;
        }
        if (show_guide) { if (inp.pressed_fire) show_guide = false; return; }

        if (state == FState::TITLE) {
            scroll_off += dt * 14.0f;
            if (inp.pressed_h) title_tab = (title_tab == 2 ? 0 : 2);
            else if (inp.pressed_e) { use_ult_music = !use_ult_music; if (!g_audio.muted.load()) play_title_music(); }
            else if (inp.pressed_fire) start_new_game();
            return;
        }
        if (state == FState::LEVEL_CLEAR) {
            if (inp.pressed_fire) {
                if (cur_lv + 1 < TOTAL_LEVELS) { load_level(cur_lv + 1); state = FState::PLAYING; }
                else state = FState::VICTORY;
            }
            return;
        }
        if (state == FState::GAME_OVER || state == FState::VICTORY) { if (inp.pressed_fire) enter_title(); return; }
        if (state == FState::CUTSCENE) {
            cut_timer -= dt; if (cut_timer <= 0.0f) { g_audio.play("level_complete"); state = FState::LEVEL_CLEAR; }
            return;
        }

        if (inp.pressed_next) { load_level((cur_lv + 1) % TOTAL_LEVELS); return; }
        if (inp.pressed_prev) { load_level((cur_lv - 1 + TOTAL_LEVELS) % TOTAL_LEVELS); return; }
        if (inp.pressed_e && !is_even && bone_step >= 7) { trigger_cutscene(); return; }

        if (invuln > 0) invuln = std::max(0.0f, invuln - dt);
        if (wrong_cd > 0) wrong_cd = std::max(0.0f, wrong_cd - dt);
        if (slime_cd > 0) slime_cd = std::max(0.0f, slime_cd - dt);
        if (ice_cd > 0) ice_cd = std::max(0.0f, ice_cd - dt);
        if (jet_cd > 0) jet_cd = std::max(0.0f, jet_cd - dt);
        if (msg_timer > 0) msg_timer = std::max(0.0f, msg_timer - dt);

        if (elec_timer > 0) { elec_timer = std::max(0.0f, elec_timer - dt); vx = vy = 0; }
        else {
            float mdir = (inp.right ? 1.0f : 0.0f) - (inp.left ? 1.0f : 0.0f);
            bool want_act = inp.fire || inp.up;
            int ccol = std::clamp((int)(px / TILE_SZ), 0, G_COLS - 1);
            int hcol = support_col();
            int frow = (int)((py - 1.0f) / TILE_SZ), brow = (int)((py + 0.5f) / TILE_SZ);
            int tat = tile_at(ccol, frow), tbc = tile_at(ccol, brow), tbh = tile_at(hcol, brow);
            int tb = is_solid(tbc) ? tbc : tbh;

            if (spring_left > 0.0f) {
                float step = std::min(spring_left, 100.0f * dt);
                py = std::max(16.0f, py - step); spring_left -= step; on_ground = false; fall_dist = 0;
                if (spring_left <= 0.0f) {
                    int sr = (int)std::round(py / TILE_SZ);
                    if (is_solid(tile_at(ccol, sr)) || is_stair(tile_at(ccol, sr))) { py = (float)(sr * TILE_SZ); on_ground = true; g_audio.play("land_thud", 1.0f, 0.55f); }
                }
                check_pickups();
            } else if (on_pole) {
                py += 58.0f * dt; fall_dist = 0; on_ground = false;
                int cr = (int)((py - 1.0f) / TILE_SZ);
                int ct = tile_at(ccol, cr), nb = tile_at(ccol, cr + 1);
                bool reached_bot = (ct == T_POLE_BOT && py >= (float)((cr + 1) * TILE_SZ) - 1.0f);
                bool hit_flr = (is_solid(nb) && nb != T_POLE_TOP && py >= (float)((cr + 1) * TILE_SZ) - 1.0f);
                if (reached_bot || hit_flr || (!is_pole(ct) && ct != T_POLE_BOT)) {
                    on_pole = false; py = (float)((cr + 1) * TILE_SZ); on_ground = true; g_audio.play("land_thud", 1.0f, 0.6f);
                }
                check_pickups();
            } else {
                bool standing = is_solid(tbc) || is_stair(tbc) || is_solid(tbh) || is_stair(tbh);
                if (!standing) {
                    on_ground = false; float fall_step = 96.0f * dt;
                    if (fall_dist == 0.0f) g_audio.play("fall_whistle", 1.0f, 0.5f);
                    py += fall_step; fall_dist += fall_step;
                    int mr = (int)((py - 1.0f) / TILE_SZ), mt = tile_at(ccol, mr);
                    if (mt == T_POLE_TOP || mt == T_POLE_MID) {
                        on_pole = true; fall_dist = 0; px = ccol * TILE_SZ + 4.0f; g_audio.play("pole_slide"); check_pickups();
                    } else {
                        int nr = (int)((py + 0.5f) / TILE_SZ);
                        if (is_solid(tile_at(ccol, nr)) || is_stair(tile_at(ccol, nr)) || is_solid(tile_at(hcol, nr))) {
                            py = (float)(nr * TILE_SZ); on_ground = true;
                            if (fall_dist >= 40.0f) { fall_dist = 0; hit_player(); return; }
                            fall_dist = 0; g_audio.play("land_thud", 1.0f, 0.55f);
                        } else if (py > LOG_H + 8) { hit_player(); return; }
                    }
                } else {
                    on_ground = true; fall_dist = 0;
                    bool near_pole = (tbc == T_POLE_TOP || tbh == T_POLE_TOP || tat == T_POLE_TOP || tat == T_POLE_MID);
                    if (want_act && tb == T_SPRING) {
                        spring_left = 32.0f; on_ground = false; g_audio.play("spring_jump");
                    } else if ((inp.down || inp.fire) && near_pole) {
                        int pcol = (tbc == T_POLE_TOP || tat == T_POLE_TOP || tat == T_POLE_MID) ? ccol : hcol;
                        on_pole = true; on_ground = false; px = pcol * TILE_SZ + 4.0f; py += 4.0f; g_audio.play("pole_slide");
                    } else {
                        if (!is_even && (tb == T_JET_PAD || tat == T_JET_PAD) && jet_cd <= 0.0f) {
                            px = std::clamp(px + facing * 16.0f, 4.0f, (float)LOG_W - 4.0f); jet_cd = 0.45f; g_audio.play("jet_jump");
                        }
                        on_ice = (tb == T_ICE_L || tb == T_ICE_R);
                        in_slime = (tat == T_SLIME_1 || tat == T_SLIME_2 || tb == T_SLIME_1 || tb == T_SLIME_2);
                        if (in_slime && slime_cd <= 0.0f && std::abs(mdir) > 0.0f) { g_audio.play("slime_squelch", 1.0f, 0.5f); slime_cd = 0.55f; }
                        if (on_ice) { mdir = (float)facing; if (ice_cd <= 0.0f) { g_audio.play("ice_slide", 1.0f, 0.7f); ice_cd = 0.28f; } }
                        else { ice_cd = 0.0f; if (mdir != 0.0f) facing = (mdir > 0) ? 1 : -1; }
                        vx = mdir * (in_slime ? 12.0f : (on_ice ? 46.0f : 36.0f));
                        px = std::clamp(px + vx * dt, 4.0f, (float)LOG_W - 4.0f);
                        if (mdir != 0.0f) {
                            int nc = std::clamp((int)(px / TILE_SZ), 0, G_COLS - 1);
                            int rh = (int)((py - 1.0f) / TILE_SZ);
                            if (is_stair(tile_at(nc, rh))) { py = (float)(rh * TILE_SZ); g_audio.play("stair_step", 1.0f, 0.35f); }
                            else if (is_stair(tile_at(nc, rh + 1))) { py = (float)((rh + 1) * TILE_SZ); g_audio.play("stair_step", 1.0f, 0.35f); }
                        }
                        if (std::abs(vx) > 2.0f) { anim_t += dt * (in_slime ? 4.0f : 8.0f); walk_frame = ((int)anim_t) % 4; }
                        else walk_frame = 0;
                    }
                    check_pickups();
                }
            }
            if (is_even) {
                if (std::hypot(px - 296.0f, py - 40.0f) < 16.0f) {
                    plunger_frame = 3; score += 500; g_audio.play("switch_activate"); g_audio.play("level_complete");
                    state = FState::LEVEL_CLEAR; return;
                }
            } else if (bone_step >= 7 && std::hypot(px - 224.0f, py - 32.0f) < 22.0f) { trigger_cutscene(); return; }
        }

        for (auto& e : enemies) {
            e.x += e.dir * e.speed * dt;
            if (e.x >= e.max_x) { e.x = e.max_x; e.dir = -1; } else if (e.x <= e.min_x) { e.x = e.min_x; e.dir = 1; }
            e.anim += dt * e.anim_fps;
            if (invuln <= 0.0f && px - 2.5f < e.x + 13.0f && px + 2.5f > e.x + 3.0f && py - 12.0f < e.y + 7.0f && py - 1.0f > e.y + 1.0f) { hit_player(); return; }
        }
        if (is_even) {
            float sc = 1.0f + std::min(0.75f, cur_lv * 0.018f), hs = 92.0f * sc, vs = 96.0f * sc;
            if (thrown_st == 0) {
                thrown_pause -= dt;
                if (thrown_pause <= 0.0f) { thrown_st = 1; thrown_x = 26.0f; thrown_y = 12.0f; thrown_tx = std::clamp(px, 48.0f, 300.0f); g_audio.play("spring_jump", 1.0f, 0.45f); }
            } else if (thrown_st == 1) { thrown_x += hs * dt; if (thrown_x >= thrown_tx) { thrown_x = thrown_tx; thrown_st = 2; } }
            else if (thrown_st == 2) { thrown_y += vs * dt; if (thrown_y >= 156.0f) { thrown_y = 156.0f; thrown_st = 3; g_audio.play("land_thud", 1.0f, 0.5f); } }
            else if (thrown_st == 3) { thrown_x += hs * 0.9f * dt; if (thrown_x > 316.0f) { thrown_st = 0; thrown_pause = std::max(0.2f, 0.55f - cur_lv * 0.008f); } }
            if (thrown_st > 0 && invuln <= 0.0f && std::abs(px - thrown_x) < 6.0f && py - 12.0f < thrown_y + 3.5f && py - 1.0f > thrown_y - 3.5f) {
                thrown_st = 0; thrown_pause = 0.8f; hit_player(); return;
            }
        }
    }

    void draw_guide(const char* footer) const {
        fill_rect(16, 12, FB_W - 32, FB_H - 24, pack_col(8, 10, 22, 242));
        draw_text(320, 22, "FRANK 'N' STEIN ULTIMATE - LAB GUIDE", pack_col(130, 255, 168), 1, true);
        draw_text(320, 40, "BONE ORDER (1 TO 7):", pack_col(255, 232, 110), 1, true);
        for (size_t i = 0; i < bone_order.size(); ++i) {
            int bx = 28 + (int)i * 84, by = 58;
            bool got = (state != FState::TITLE && !is_even && (int)i < bone_step);
            fill_rect(bx, by, 78, 52, got ? pack_col(22, 54, 34, 220) : pack_col(20, 24, 44, 220));
            auto it = g_tiles.find(bone_order[i].tile_id);
            if (it != g_tiles.end()) blit_sprite(&it->second, bx + 31, by + 6, 16, 16);
            draw_text(bx + 39, by + 28, std::to_string(i + 1), pack_col(255, 232, 110), 1, true);
            draw_text(bx + 39, by + 40, bone_order[i].name.substr(0, 9), got ? pack_col(120, 255, 160) : pack_col(230, 240, 255), 1, true);
        }
        int af = ((int)(clock * 7.0f)) & 3;
        for (int i = 0; i < 9; ++i) {
            int cx = 36 + (i % 3) * 194, cy = 132 + (i / 3) * 66;
            fill_rect(cx, cy, 184, 56, pack_col(20, 24, 44, 215));
            char k[24]; std::snprintf(k, sizeof(k), "enemy_%02X_%d", ENEMY_TYPES[i], af);
            blit_sprite(get_spr(k), cx + 8, cy + 20, 32, 16);
            draw_text(cx + 46, cy + 24, ENEMY_NAMES[i], pack_col(236, 244, 255), 1);
        }
        draw_text(320, 366, footer, pack_col(255, 238, 115), 1, true);
    }

    void render() const {
        if (state == FState::TITLE) {
            blit_sprite(&g_cover, 0, 0, FB_W, FB_H);
            if (title_tab == 0) {
                draw_text(320, 24, "FRANK 'N' STEIN", pack_col(128, 255, 165), 3, true);
                draw_text(320, 56, "ULTIMATE MiSTer ARMv7 EDITION", pack_col(255, 236, 112), 1, true);
                fill_rect(0, 316, FB_W, 84, pack_col(8, 10, 22, 224));
                fill_rect(0, 316, FB_W, 2, pack_col(86, 232, 136));
                char mb[96]; std::snprintf(mb, sizeof(mb), "MUSIC [E/Y]: %s  |  PRESS FIRE TO PLAY", use_ult_music ? "GOTHIC ORGAN" : "1985 CPC");
                draw_text(320, 328, mb, pack_col(255, 238, 105), 1, true);
                draw_text(320, 348, "SEL/F2: Lab Guide & Bestiary | H/X: Scores | M: Mute | ESC: Quit", pack_col(185, 212, 240), 1, true);
                if (!scroll_full.empty()) {
                    int idx = ((int)scroll_off) % (int)scroll_full.size();
                    draw_text(320, 372, (scroll_full.substr(idx) + scroll_full).substr(0, 74), pack_col(125, 245, 185), 1, true);
                }
            } else if (title_tab == 1) draw_guide("PRESS SEL/F2 TO RETURN  |  FIRE TO PLAY");
            else {
                fill_rect(40, 24, FB_W - 80, FB_H - 48, pack_col(8, 10, 22, 238));
                draw_text(320, 38, "FRANK 'N' STEIN 1985 HALL OF FAME", pack_col(130, 255, 168), 1, true);
                if (data.contains("high_scores")) {
                    const auto& hs = data["high_scores"];
                    for (int i = 0; i < 10 && i < (int)hs.size(); ++i) {
                        char lb[96]; std::snprintf(lb, sizeof(lb), "%2d.  %6d   -   %s", i + 1, hs[i].value("score", 0), hs[i].value("name", std::string("")).c_str());
                        draw_text(160, 70 + i * 24, lb, pack_col(230, 244, 255), 1);
                    }
                }
                draw_text(320, 348, "PRESS H/X TO RETURN  |  FIRE TO PLAY", pack_col(255, 238, 115), 1, true);
            }
            return;
        }

        // 1. Cached Static Playfield (1x memcpy/frame!)
        if (bg_dirty) {
            blit_sprite(&g_bg[(cur_lv / 2) % 3], 0, 0, FB_W, 336);
            if (!is_even) {
                blit_sprite(&g_top_lab, 0, 0, FB_W, 80);
                for (int i = 0; i < std::min(bone_step, (int)bone_order.size()); ++i) {
                    const auto& b = bone_order[i];
                    auto it = g_tiles.find(b.tile_id);
                    if (it != g_tiles.end()) blit_sprite(&it->second, b.table_x * VIEW_SC, b.table_row * TILE_SZ * VIEW_SC, 16, 16);
                }
            }
            for (int r = 0; r < G_ROWS; ++r)
                for (int c = 0; c < G_COLS; ++c) {
                    int tid = grid[r][c]; if (tid == T_EMPTY) continue;
                    auto it = g_tiles.find(tid);
                    if (it != g_tiles.end()) blit_sprite(&it->second, c * 16, (G_YOFF + r) * 16, 16, 16);
                }
            std::memcpy(g_bg_cache, g_fb, (size_t)FB_W * 336 * 4);
            bg_dirty = false;
        } else {
            std::memcpy(g_fb, g_bg_cache, (size_t)FB_W * 336 * 4);
        }

        if (is_even) {
            blit_sprite(get_spr(thrown_st == 1 ? "monster_1" : "monster_0"), 4, 16, 48, 64);
            auto pit = g_tiles.find(T_PLUNGER_0 + plunger_frame);
            if (pit != g_tiles.end()) blit_sprite(&pit->second, 296 * VIEW_SC, 32 * VIEW_SC, 16, 16);
            if (thrown_st > 0) blit_sprite(get_spr("thrown_obj"), (int)((thrown_x - 4) * VIEW_SC), (int)((thrown_y - 4) * VIEW_SC), 16, 16);
        }

        for (const auto& e : enemies) {
            char k[24]; std::snprintf(k, sizeof(k), "enemy_%02X_%d", e.type_id, (e.dir >= 0 ? 0 : 4) + (((int)e.anim) % 4));
            blit_sprite(get_spr(k), (int)(e.x * VIEW_SC), (int)(e.y * VIEW_SC), 32, 16);
        }

        bool show_p = (invuln <= 0.0f) || ((((int)(clock * 14.0f)) & 1) == 0);
        if (show_p) {
            std::string pk = on_pole ? "prof_slide" : ((!on_ground || on_ice) ? (facing >= 0 ? "prof_jump_r" : "prof_jump_l") : ((facing >= 0 ? "prof_r_" : "prof_l_") + std::to_string(walk_frame)));
            int sx = (elec_timer > 0) ? ((std::rand() % 5) - 2) : 0;
            blit_sprite(get_spr(pk), (int)((px - 8) * VIEW_SC) + sx, (int)((py - 16) * VIEW_SC), 32, 32);
        }

        if (state == FState::CUTSCENE) {
            float prog = std::clamp(1.0f - (cut_timer / cut_total), 0.0f, 1.0f);
            const Sprite* sp = get_spr("monster_slab");
            if (sp && sp->h > 0) {
                int sh = std::clamp((int)(std::floor(prog * 32.0f) / 32.0f * sp->h), 1, sp->h);
                int sy = sp->h - sh;
                blit_sprite(sp, 496, 32 + sy, 32, sh, sy, sh);
            }
            const int srcs[3][2] = {{474,17},{550,17},{448,35}};
            for (int i = 0; i < 3; ++i) {
                uint32_t lc = ((std::rand() & 1) == 0) ? pack_col(165, 250, 255) : pack_col(130, 255, 165);
                int xm = (srcs[i][0] + 512) / 2 + (std::rand() % 20) - 10;
                int ym = (srcs[i][1] + 64) / 2 + (std::rand() % 16) - 8;
                draw_line(srcs[i][0], srcs[i][1], xm, ym, lc, 2);
                draw_line(xm, ym, 512 + (std::rand() % 14) - 7, 64 + (std::rand() % 16) - 8, lc, 2);
            }
        }

        fill_rect(0, 336, FB_W, 64, pack_col(10, 14, 24));
        fill_rect(0, 336, FB_W, 2, pack_col(86, 232, 136));
        char hb[128];
        std::snprintf(hb, sizeof(hb), "SCORE: %06d    MEN: %d    LEVEL: %02d/%02d", score, men, cur_lv + 1, TOTAL_LEVELS);
        draw_text(14, 346, hb, pack_col(240, 248, 255), 1);
        std::string mline = (msg_timer > 0 && !custom_msg.empty()) ? custom_msg :
            (is_even ? "DODGE BOULDERS! SPRING TO TOP-RIGHT PLUNGER!" :
            (bone_step < (int)bone_order.size() ? ("NEXT BONE: " + bone_order[bone_step].name + " (" + std::to_string(bone_step + 1) + "/7)") :
             "ALL 7 BONES! THROW TOP SWITCH (OR PRESS E)!"));
        draw_text(14, 366, mline, pack_col(255, 230, 115), 1);
        draw_text(14, 384, "Stick: Move | Fire/Up: Spring | Down/Fire: Pole | SEL/F2: Lab Guide | LB/RB: Lv", pack_col(155, 190, 205), 1);

        if (show_guide) draw_guide("PRESS SEL/F2 OR FIRE TO RESUME");
        else if (state == FState::LEVEL_CLEAR || state == FState::GAME_OVER || state == FState::VICTORY) {
            fill_rect(0, 0, FB_W, 336, pack_col(0, 0, 0, 175));
            if (state == FState::LEVEL_CLEAR) {
                std::snprintf(hb, sizeof(hb), is_even ? "PLUNGER DEPRESSED! LEVEL %02d COMPLETE!" : "IT'S ALIVE!! LEVEL %02d COMPLETE!", cur_lv + 1);
                draw_text(320, 140, hb, pack_col(125, 255, 165), 1, true);
                draw_text(320, 172, "PRESS FIRE FOR NEXT LEVEL", pack_col(240, 245, 255), 1, true);
            } else if (state == FState::GAME_OVER) {
                draw_text(320, 136, "GAME OVER", pack_col(255, 90, 90), 2, true);
                std::snprintf(hb, sizeof(hb), "FINAL SCORE: %06d - PRESS FIRE FOR TITLE", score);
                draw_text(320, 176, hb, pack_col(240, 245, 255), 1, true);
            } else {
                draw_text(320, 132, "CONGRATULATIONS! ALL 50 LEVELS COMPLETE!", pack_col(255, 235, 90), 1, true);
                draw_text(320, 164, "Now lets see you raise the Titanic!", pack_col(220, 245, 255), 1, true);
            }
        }
    }
};

int main(int argc, char** argv) {
    std::srand((unsigned)std::chrono::system_clock::now().time_since_epoch().count());
    std::string base = (argc > 1) ? argv[1] : ".";
    PlatformFB plat;
    if (!plat.init("Frank 'N' Stein Ultimate (MiSTer ARMv7)")) return 1;
    load_assets(base);
    g_audio.init();

    FrankMisterGame game;
    game.load_json(base + "/data/franknstein_data.json");
    game.enter_title();
    CommonInput inp;

    auto prev = std::chrono::steady_clock::now();
    while (!inp.quit) {
        auto now = std::chrono::steady_clock::now();
        float dt = std::min(0.05f, std::chrono::duration<float>(now - prev).count());
        prev = now;
        plat.poll(inp);
        game.update(dt, inp);
        game.render();
        plat.present();
        float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - now).count();
        if (ms < 16.0f) std::this_thread::sleep_for(std::chrono::milliseconds((int)(16.0f - ms)));
    }
    g_audio.shutdown();
    plat.shutdown();
    return 0;
}
