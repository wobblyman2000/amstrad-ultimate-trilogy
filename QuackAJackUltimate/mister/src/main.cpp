// Quack-A-Jack Ultimate — MiSTer FPGA Native ARMv7 Cortex-A9 Edition (60 FPS Cached Framebuffer)
// 100% authentic 1984 Amstrad CPC gameplay by Paul Shirley (AMSOFT) with all Ultimate Edition upgrades:
// 6 painterly chasm backdrops, open chasm cutouts, falling tiles, 4-frame spinning coins, bubbling pots +
// steam wisps, low-timer danger cracking egg, 16 sculpted tile themes, 16 animated chasers, 16-Enemy Bestiary,
// persistent high scores, Ultimate Synth-Arcade & Original CPC title music toggle, and low-latency ALSA audio.
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "mister_fb.h"
#include "audio_mixer.h"
#include "nlohmann/json.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <thread>
#include <unordered_map>

using json = nlohmann::json;

static constexpr int COLS    = 20;
static constexpr int ROWS    = 11;
static constexpr int TILE    = 32;  // 20*32 = 640, 11*32 = 352
static constexpr int BOARD_Y = 20;  // 0..20 top bar, 20..372 playfield, 372..400 bottom HUD

static constexpr int CELL_EMPTY = 0;
static constexpr int CELL_GAP   = 3;
static constexpr int CELL_COIN  = 65;
static constexpr int CELL_EGG   = 129;
static constexpr int CELL_POT   = 193;

struct LevelTheme {
    int id;
    const char* enemy_name;
    const char* message;
    const char* bg_key;
};

static const LevelTheme LEVELS[16] = {
    { 1, "Vampire Rabbits",   "The Vampire Rabbits LAIR",                "castle"},
    { 2, "Filthy Ghosts",     "Those GHOSTs Look Filthy.",               "emerald"},
    { 3, "Kevin the Prawn",   "Kevin the prawn on a drinking spree!",    "volcanic"},
    { 4, "Space-Hoppers",     "Who Bought the Space-hopper ?",           "cosmic"},
    { 5, "Sue's Nose",        "Watch Out for SUE's Nose",                "celestial"},
    { 6, "Raw Burgers",       "Those Burgers look fresh or is it RAW ?", "volcanic"},
    { 7, "Vralos Knights",    "Down Under VRALOS CASTLE",                "castle"},
    { 8, "Orack",             "Is that a lame duck or is it an ORACK",   "cosmic"},
    { 9, "Stomp Feet",        "STOMP! STOMP! STOMP! I bet they smell",   "emerald"},
    {10, "Speed Demons",      "O.K. Jack can you out-run this lot ?",    "volcanic"},
    {11, "Pansies",           "What a Nice Bunch of PANSIES",            "emerald"},
    {12, "Walls Have Ears",   "REMEMBER:- WALL's have ears",             "chasm"},
    {13, "Walking Eggs",      "What are those eggs walking about for ?", "emerald"},
    {14, "Zippy",             "Dont get SPLATTED By ZIPPY !",            "cosmic"},
    {15, "Black Jack",        "Oh NO! Its your brother BLACK JACK",      "volcanic"},
    {16, "Invisible Chasers", "Thats funny I cant see any chasers ?",    "celestial"},
};

struct HighScore   { int score; std::string name; };
struct Chaser      { int x = 0, y = 0, px = 0, py = 0, facing = 0; };
struct Particle    { float x, y, vx, vy, life, max_life; int size; uint32_t col; };
struct FallingTile { int gx, gy, tidx; bool was_cracked; float t, dur; };

enum class QState { TITLE, SPAWN_FLASH, PLAYING, DYING_MELT, DYING_TERRA, LEVEL_CLEAR, BONUS_DUCK, LETHAL_WARN, GAME_OVER };

static AudioMixer g_audio;
static std::unordered_map<std::string, Sprite> g_spr;
// Pre-composited static playfield cache in BSS (never on ARMv7 stack!)
static uint32_t g_bg_cache[FB_W * (ROWS * TILE)];

static bool load_png(const std::string& p, Sprite& out) {
    int w, h, ch;
    unsigned char* d = stbi_load(p.c_str(), &w, &h, &ch, 4);
    if (!d) return false;
    out.w = w; out.h = h; out.px.resize(w * h);
    for (int i = 0; i < w * h; ++i) out.px[i] = pack_col(d[i*4], d[i*4+1], d[i*4+2], d[i*4+3]);
    stbi_image_free(d);
    return true;
}

static void load_all_assets(const std::string& base) {
    auto ld = [&](const std::string& k, const std::string& rel) {
        Sprite s; if (load_png(base + "/" + rel, s)) g_spr[k] = std::move(s);
    };
    ld("cover", "assets/backgrounds/cover_ultimate.png");
    for (const char* b : {"chasm","celestial","emerald","volcanic","castle","cosmic"})
        ld(std::string("bg_") + b, std::string("assets/backgrounds/bg_") + b + ".png");
    ld("gap", "assets/tiles/gap_tile.png");
    ld("egg", "assets/sprites/egg.png");
    char buf[128], k[32];
    for (int i = 0; i < 4; ++i) { std::snprintf(k, sizeof(k), "coins_%d", i); ld(k, std::string("assets/sprites/") + k + ".png"); }
    for (int i = 0; i < 2; ++i) { std::snprintf(k, sizeof(k), "egg_danger_%d", i); ld(k, std::string("assets/sprites/") + k + ".png"); }
    for (int i = 0; i < 2; ++i) { std::snprintf(k, sizeof(k), "pot_%d", i); ld(k, std::string("assets/sprites/") + k + ".png"); }
    for (int i = 0; i < 8; ++i) { std::snprintf(k, sizeof(k), "jack_%d", i); ld(k, std::string("assets/sprites/") + k + ".png"); }
    for (int i = 0; i < 4; ++i) { std::snprintf(k, sizeof(k), "terra_%d", i); ld(k, std::string("assets/sprites/") + k + ".png"); }
    for (int lv = 0; lv < 16; ++lv) {
        std::snprintf(k, sizeof(k), "tile_%02d", lv);
        std::snprintf(buf, sizeof(buf), "assets/tiles/tile_lv%02d.png", lv); ld(k, buf);
        std::snprintf(k, sizeof(k), "tile_crk_%02d", lv);
        std::snprintf(buf, sizeof(buf), "assets/tiles/tile_cracked_lv%02d.png", lv); ld(k, buf);
        for (int f = 0; f < 4; ++f) {
            std::snprintf(k, sizeof(k), "enemy_%02d_%d", lv, f);
            std::snprintf(buf, sizeof(buf), "assets/sprites/enemy_%02d_%d.png", lv, f); ld(k, buf);
        }
    }
    const char* sfx[] = {
        "step","shift","coin","egg","chaser_step","death_melt","terraductile",
        "level_clear","bonus_duck","menu_beep","title_music_cpc","title_music_ultimate","gameplay_music"
    };
    for (auto* n : sfx) g_audio.load_wav(n, base + "/assets/audio/" + n + ".wav");
}

static const Sprite* get_spr(const std::string& k) {
    auto it = g_spr.find(k);
    return (it != g_spr.end()) ? &it->second : nullptr;
}

struct QuackMisterGame {
    std::string base_dir;
    std::vector<HighScore> high_scores = {
        {41360, "QED"}, {37780, "Paul"}, {37650, "Susie"}, {27230, "Crazy Dave"},
        {13330, "Roger"}, {9020, "Hello AMSOFT"}, {6940, "Red Quack!"},
        {3000, "Kevin the Prawn"}, {2000, "Xeifod"}, {1000, "Steve Cox"},
    };

    QState state = QState::TITLE;
    int title_tab = 0; // 0=Splash, 1=Bestiary, 2=High Scores
    bool show_guide = false;
    bool use_ult_music = true;
    bool music_off = false;
    int start_level = 1, level = 1, score = 0, lives = 4, eggs_left = 5, coin_combo = 0;
    int time_ticks = 64, time_sub = 255;

    int grid[ROWS][COLS]{};
    bool cracked[ROWS][COLS]{};
    int egg_x = 0, egg_y = 0;
    int px = 10, py = 5, ppx = 10, ppy = 5, p_facing = 0, pmx = 0, pmy = 0, shift_dir = 0;
    bool p_wrapped = false;

    std::vector<Chaser> chasers;
    std::vector<Particle> particles;
    std::vector<FallingTile> falling;

    bool in_turn = false;
    float turn_prog = 0.0f, turn_dur = 0.17f, clock = 0.0f, seq_timer = 0.0f, melt_prog = 0.0f;
    float bonus_x = 0.0f, steam_t = 0.0f;
    float terra_sx = 0, terra_sy = 0, terra_tx = 0, terra_ty = 0, terra_x = 0, terra_y = 0;
    std::string status_msg;

    mutable bool bg_dirty = true;

    int theme_idx() const {
        int lv = level & 15;
        if (lv == 0) lv = 16;
        return std::clamp(lv - 1, 0, 15);
    }

    int next_start_level(int cur, int delta) const {
        static const int opts[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 17};
        int idx = 0;
        for (int i = 0; i < 10; ++i) if (opts[i] == cur) idx = i;
        return opts[(idx + delta + 10) % 10];
    }

    void load_scores() {
        std::ifstream f(base_dir + "/scores.json");
        if (!f) return;
        try {
            json j; f >> j;
            if (j.is_array() && !j.empty()) {
                high_scores.clear();
                for (const auto& e : j) high_scores.push_back({e.value("score", 0), e.value("name", std::string("JACK"))});
            }
        } catch (...) {}
    }

    void save_scores() {
        json j = json::array();
        for (const auto& hs : high_scores) j.push_back({{"score", hs.score}, {"name", hs.name}});
        std::ofstream f(base_dir + "/scores.json");
        if (f) f << j.dump(2);
    }

    void spawn_burst(float x, float y, uint32_t col, int n) {
        if (particles.size() > 64) return;
        for (int i = 0; i < n; ++i) {
            float a = (std::rand() % 628) * 0.01f, sp = 32.0f + (std::rand() % 75);
            particles.push_back({x, y, std::cos(a) * sp, std::sin(a) * sp, 0.45f, 0.45f, 2 + (std::rand() & 1), col});
        }
    }

    bool has_chaser_at(int x, int y) const {
        for (const auto& c : chasers) if (c.x == x && c.y == y) return true;
        return false;
    }

    void random_empty(int& ox, int& oy, bool avoid_chasers = false) {
        for (int i = 0; i < 500; ++i) {
            int x = std::rand() % COLS, y = std::rand() % ROWS;
            if (grid[y][x] != CELL_EMPTY) continue;
            if (avoid_chasers && has_chaser_at(x, y)) continue;
            ox = x; oy = y; return;
        }
        ox = 0; oy = 0;
    }

    void spawn_next_egg(bool dec) {
        time_ticks = 64; time_sub = 255;
        if (dec) {
            eggs_left--;
            if (eggs_left <= 0) {
                state = QState::LEVEL_CLEAR; seq_timer = 1.6f;
                g_audio.play("level_clear");
                spawn_burst(320, 180, pack_col(255, 232, 96), 24);
                return;
            }
        }
        int ex, ey;
        for (int t = 0; t < 50; ++t) { random_empty(ex, ey, true); if (ex != px || ey != py) break; }
        grid[ey][ex] = CELL_EGG; egg_x = ex; egg_y = ey;
    }

    void setup_level() {
        particles.clear(); falling.clear();
        coin_combo = 0; in_turn = false; turn_prog = 0.0f; shift_dir = 0; show_guide = false;
        int sp = std::max(10, 30 - level);
        turn_dur = 0.105f + (0.225f - 0.105f) * ((float)(sp - 10) / 19.0f);
        for (int y = 0; y < ROWS; ++y)
            for (int x = 0; x < COLS; ++x) { grid[y][x] = CELL_EMPTY; cracked[y][x] = false; }
        for (int i = 0; i < 20; ++i) cracked[std::rand() % ROWS][std::rand() % COLS] = true;
        int npots = std::min(30, 8 + level);
        for (int i = 0; i < npots; ++i) { int x, y; random_empty(x, y); grid[y][x] = CELL_POT; }
        int ncoins = 4 + (level / 4);
        for (int i = 0; i < ncoins; ++i) { int x, y; random_empty(x, y); grid[y][x] = CELL_COIN; }

        eggs_left = 5 + (level / 4);
        int tnum = theme_idx() + 1;
        int nch = level;
        if (nch > 4) nch = std::min(7, 3 + (level / 4));
        if (tnum == 10) nch = 16;
        else if (tnum == 16) nch = 6;

        chasers.clear();
        for (int i = 0; i < nch; ++i) { int cx, cy; random_empty(cx, cy); chasers.push_back({cx, cy, cx, cy, 0}); }
        random_empty(px, py, true);
        ppx = px; ppy = py; p_facing = 0; pmx = 0; pmy = 0;
        spawn_next_egg(false);
        status_msg = LEVELS[theme_idx()].message;
        state = QState::SPAWN_FLASH; seq_timer = 1.0f;
        bg_dirty = true;
    }

    void play_title_music() {
        g_audio.stop_music();
        if (!music_off) g_audio.play(use_ult_music ? "title_music_ultimate" : "title_music_cpc", 1.0f, 0.50f, true, true);
    }

    void show_title() {
        state = QState::TITLE; title_tab = 0; show_guide = false;
        play_title_music();
    }

    void start_new_game() {
        g_audio.stop_music();
        g_audio.play("menu_beep");
        if (!music_off) g_audio.play("gameplay_music", 1.0f, 0.28f, true, true);
        score = 0; lives = 4; level = start_level;
        setup_level();
    }

    bool can_shift_row(int row, int col, int sdir) const {
        int checks[2] = {(sdir > 0) ? (col - 1) : (col + 1), (sdir > 0) ? (COLS - 1) : 0};
        for (int cx : checks) {
            if (cx < 0 || cx >= COLS) continue;
            if ((grid[row][cx] & 0xC0) != 0) return false;
            if (has_chaser_at(cx, row)) return false;
        }
        return true;
    }

    void apply_row_shift(int row, int col, int sdir) {
        int old_g[COLS]; bool old_c[COLS];
        for (int x = 0; x < COLS; ++x) { old_g[x] = grid[row][x]; old_c[x] = cracked[row][x]; }
        if (sdir > 0) {
            for (int x = COLS - 1; x > 0; --x) {
                if (x == col) continue;
                int src = (x - 1 == col) ? (x - 2) : (x - 1);
                grid[row][x] = (src >= 0) ? old_g[src] : CELL_EMPTY;
                cracked[row][x] = (src >= 0) ? old_c[src] : false;
            }
            int fx = (col != 0) ? 0 : 1;
            grid[row][fx] = CELL_EMPTY; cracked[row][fx] = false;
        } else {
            for (int x = 0; x < COLS - 1; ++x) {
                if (x == col) continue;
                int src = (x + 1 == col) ? (x + 2) : (x + 1);
                grid[row][x] = (src < COLS) ? old_g[src] : CELL_EMPTY;
                cracked[row][x] = (src < COLS) ? old_c[src] : false;
            }
            int fx = (col != COLS - 1) ? (COLS - 1) : (COLS - 2);
            grid[row][fx] = CELL_EMPTY; cracked[row][fx] = false;
        }
        if (egg_y == row)
            for (int x = 0; x < COLS; ++x) if (grid[row][x] == CELL_EGG) { egg_x = x; break; }
        bg_dirty = true;
    }

    void trigger_melt(const char* why) {
        state = QState::DYING_MELT; melt_prog = 0.0f; seq_timer = 0.95f;
        status_msg = why;
        g_audio.play("death_melt");
        spawn_burst(px * TILE + 16.0f, BOARD_Y + py * TILE + 16.0f, pack_col(255, 115, 45), 18);
    }

    void finish_death() {
        lives--;
        if (lives > 0) setup_level();
        else {
            state = QState::GAME_OVER; g_audio.stop_music();
            for (size_t i = 0; i < high_scores.size(); ++i) {
                if (score > high_scores[i].score) {
                    high_scores.insert(high_scores.begin() + i, {score, "MISTER JACK"});
                    if (high_scores.size() > 10) high_scores.resize(10);
                    save_scores(); break;
                }
            }
        }
    }

    void begin_turn(const CommonInput& inp) {
        in_turn = true; turn_prog = 0.0f;
        ppx = px; ppy = py; pmx = 0; pmy = 0; p_wrapped = false; shift_dir = 0;

        int sdir = 0, mx = 0, my = 0;
        if (inp.pressed_prev) sdir = -1;
        else if (inp.pressed_next) sdir = 1;
        else if (inp.fire) { if (inp.left) sdir = -1; else if (inp.right) sdir = 1; }
        if (sdir == 0) {
            if (inp.up) my = -1; else if (inp.down) my = 1;
            else if (inp.left) mx = -1; else if (inp.right) mx = 1;
        }

        if (mx != 0 || my != 0) {
            if (my < 0) p_facing = 4; else if (my > 0) p_facing = 5;
            else if (mx < 0) p_facing = 1; else p_facing = 0;
            int nx = px + mx, ny = py + my; bool wr = false;
            if (nx < 0) { nx = COLS - 1; wr = true; } else if (nx >= COLS) { nx = 0; wr = true; }
            if (ny < 0) { ny = ROWS - 1; wr = true; } else if (ny >= ROWS) { ny = 0; wr = true; }
            if (level < 12 && grid[ny][nx] == CELL_GAP) { pmx = 0; pmy = 0; }
            else {
                if (grid[py][px] != CELL_GAP) {
                    falling.push_back({px, py, theme_idx(), cracked[py][px], 0.0f, 0.42f});
                    spawn_burst(px * TILE + 16.0f, BOARD_Y + py * TILE + 16.0f, pack_col(165, 155, 185), 4);
                }
                grid[py][px] = CELL_GAP; bg_dirty = true;
                px = nx; py = ny; pmx = mx; pmy = my; p_wrapped = wr;
                g_audio.play("step", 0.96f + (std::rand() % 8) * 0.01f, 0.70f);
            }
        } else if (sdir != 0 && can_shift_row(py, px, sdir)) {
            shift_dir = sdir; g_audio.play("shift");
            spawn_burst(px * TILE + 16.0f, BOARD_Y + py * TILE + 16.0f, pack_col(190, 220, 255), 8);
        }

        int tnum = theme_idx() + 1;
        int chsp = std::min(200, 60 + level * 3), chag = std::min(200, 40 + level * 5);
        if (tnum == 10 || tnum == 16) { chsp /= 4; chag = 40; }
        int moving = 0;
        for (auto& c : chasers) {
            c.px = c.x; c.py = c.y;
            if (shift_dir != 0 && c.y == py) {
                int nx = c.x + shift_dir;
                if (nx >= 0 && nx < COLS && nx != px) { c.x = nx; c.facing = (shift_dir < 0) ? 1 : 0; moving++; }
                continue;
            }
            if ((std::rand() & 255) >= chsp) continue;
            int dx = 0, dy = 0;
            if ((std::rand() & 255) < chag) {
                int ddx = px - c.x, ddy = py - c.y;
                if (std::abs(ddx) > std::abs(ddy)) dx = (ddx > 0) ? 1 : -1;
                else dy = (ddy > 0) ? 1 : -1;
            } else {
                static const int dirs[4][2] = {{0,-1},{0,1},{-1,0},{1,0}};
                int r = std::rand() & 3; dx = dirs[r][0]; dy = dirs[r][1];
            }
            int tx = c.x + dx, ty = c.y + dy;
            if (tx < 0 || tx >= COLS || ty < 0 || ty >= ROWS) continue;
            if (shift_dir != 0 && ty == py && tx != px) continue;
            if (grid[ty][tx] != CELL_EMPTY && (tx != px || ty != py)) continue;
            bool occ = false;
            for (const auto& o : chasers) if (&o != &c && o.x == tx && o.y == ty) { occ = true; break; }
            if (occ) continue;
            c.x = tx; c.y = ty; if (dx < 0) c.facing = 1; else if (dx > 0) c.facing = 0;
            moving++;
        }
        if (moving > 0) g_audio.play("chaser_step", 0.88f, 0.50f);
    }

    void end_turn() {
        if (shift_dir != 0) { apply_row_shift(py, px, shift_dir); shift_dir = 0; }
        for (const auto& c : chasers)
            if ((c.x == px && c.y == py) || (c.x == ppx && c.y == ppy && c.px == px && c.py == py && !p_wrapped)) {
                trigger_melt("CAUGHT BY A CHASER!"); return;
            }
        if (pmx != 0 || pmy != 0) {
            int v = grid[py][px];
            if (v == CELL_GAP) { trigger_melt("FELL INTO A LETHAL GAP!"); return; }
            if (v == CELL_POT) { trigger_melt("COOKED IN A POT! ROAST DUCK!"); return; }
            if (v == CELL_COIN) {
                grid[py][px] = CELL_EMPTY; coin_combo++; score += 100 * coin_combo;
                g_audio.play("coin", 0.92f + std::min(0.7f, coin_combo * 0.08f));
                spawn_burst(px * TILE + 16.0f, BOARD_Y + py * TILE + 16.0f, pack_col(255, 228, 65), 12);
            } else if (v == CELL_EGG) {
                grid[py][px] = CELL_EMPTY; score += 30 * (time_ticks / 4 + 1);
                g_audio.play("egg");
                spawn_burst(px * TILE + 16.0f, BOARD_Y + py * TILE + 16.0f, pack_col(115, 238, 255), 16);
                spawn_next_egg(true); if (state != QState::PLAYING) return;
            } else score += 10;
        }
        time_sub -= 240;
        if (time_sub < 0) {
            time_sub += 256; time_ticks--;
            if (time_ticks > 0 && time_ticks <= 14 && (time_ticks % 2 == 0))
                g_audio.play("menu_beep", 1.35f + (14 - time_ticks) * 0.05f, 0.35f);
            if (time_ticks <= 0) {
                time_ticks = 0; state = QState::DYING_TERRA;
                terra_sx = egg_x * TILE + 16.0f; terra_sy = BOARD_Y + egg_y * TILE + 16.0f;
                terra_tx = px * TILE + 16.0f;    terra_ty = BOARD_Y + py * TILE + 16.0f;
                terra_x = terra_sx; terra_y = terra_sy; seq_timer = 1.05f;
                status_msg = "TIME'S UP! THE TERRADUCTILE GOT JACK!";
                g_audio.play("terraductile");
            }
        }
    }

    void update(float dt, CommonInput& inp) {
        clock += dt;
        if (inp.pressed_mute) {
            music_off = !music_off;
            if (music_off) g_audio.stop_music();
            else if (state == QState::TITLE) play_title_music();
            else if (state != QState::GAME_OVER) g_audio.play("gameplay_music", 1.0f, 0.28f, true, true);
        }
        if (inp.pressed_esc) {
            if (show_guide) { show_guide = false; return; }
            if (state == QState::TITLE) inp.quit = true;
            else show_title();
            return;
        }
        if (inp.pressed_f2) {
            g_audio.play("menu_beep");
            if (state == QState::TITLE) title_tab = (title_tab == 1 ? 0 : 1);
            else if (state == QState::PLAYING) show_guide = !show_guide;
            return;
        }
        if (show_guide) { if (inp.pressed_fire) show_guide = false; return; }

        for (int i = (int)particles.size() - 1; i >= 0; --i) {
            auto& p = particles[i]; p.x += p.vx * dt; p.y += p.vy * dt; p.vx *= 0.93f; p.vy *= 0.93f; p.life -= dt;
            if (p.life <= 0) particles.erase(particles.begin() + i);
        }
        for (int i = (int)falling.size() - 1; i >= 0; --i) {
            falling[i].t += dt; if (falling[i].t >= falling[i].dur) falling.erase(falling.begin() + i);
        }

        if (state == QState::TITLE) {
            if (inp.pressed_h) { g_audio.play("menu_beep"); title_tab = (title_tab == 2 ? 0 : 2); return; }
            if (inp.pressed_e) { use_ult_music = !use_ult_music; g_audio.play("menu_beep"); if (!g_audio.muted.load()) play_title_music(); return; }
            if (inp.pressed_next) { g_audio.play("menu_beep"); start_level = next_start_level(start_level, 1); return; }
            if (inp.pressed_prev) { g_audio.play("menu_beep"); start_level = next_start_level(start_level, -1); return; }
            if (inp.pressed_fire) start_new_game();
            return;
        }
        if (state == QState::GAME_OVER) { if (inp.pressed_fire) start_new_game(); return; }

        if (state == QState::PLAYING) {
            steam_t -= dt;
            if (steam_t <= 0) {
                steam_t = 0.22f;
                for (int y = 0; y < ROWS; ++y)
                    for (int x = 0; x < COLS; ++x)
                        if (grid[y][x] == CELL_POT && (std::rand() % 8) == 0 && particles.size() < 48)
                            particles.push_back({x * TILE + 16.0f, BOARD_Y + y * TILE + 6.0f, 0, -18.0f, 0.55f, 0.55f, 2, pack_col(230, 238, 250)});
            }
        }

        switch (state) {
            case QState::SPAWN_FLASH: seq_timer -= dt; if (seq_timer <= 0) state = QState::PLAYING; break;
            case QState::PLAYING:
                if (!in_turn) begin_turn(inp);
                turn_prog += dt / turn_dur;
                if (turn_prog >= 1.0f) { turn_prog = 1.0f; end_turn(); in_turn = false; }
                break;
            case QState::DYING_MELT:
                melt_prog = std::min(1.0f, melt_prog + dt / 0.85f);
                seq_timer -= dt; if (seq_timer <= 0) finish_death(); break;
            case QState::DYING_TERRA: {
                float t = std::clamp(1.0f - (seq_timer / 1.05f), 0.0f, 1.0f);
                terra_x = terra_sx + (terra_tx - terra_sx) * t;
                terra_y = terra_sy + (terra_ty - terra_sy) * t;
                seq_timer -= dt; if (seq_timer <= 0) finish_death(); break;
            }
            case QState::LEVEL_CLEAR:
                seq_timer -= dt;
                if (seq_timer <= 0) {
                    level++;
                    if (level == 5 || level > 9) {
                        lives = std::min(7, lives + 1); state = QState::BONUS_DUCK; bonus_x = -32.0f; seq_timer = 1.9f;
                        g_audio.play("bonus_duck");
                    } else if (level == 12) { state = QState::LETHAL_WARN; seq_timer = 2.0f; }
                    else setup_level();
                }
                break;
            case QState::BONUS_DUCK:
                bonus_x += 360.0f * dt; seq_timer -= dt;
                if (seq_timer <= 0) { if (level == 12) { state = QState::LETHAL_WARN; seq_timer = 2.0f; } else setup_level(); }
                break;
            case QState::LETHAL_WARN: seq_timer -= dt; if (seq_timer <= 0) setup_level(); break;
            default: break;
        }
    }

    void draw_bestiary(const char* footer) const {
        fill_rect(12, 10, FB_W - 24, FB_H - 20, pack_col(10, 8, 24, 240));
        draw_text(320, 18, "QUACK-A-JACK ULTIMATE - 16-ENEMY BESTIARY", pack_col(255, 236, 110), 1, true);
        int af = ((int)(clock * 6.0f)) & 1;
        for (int i = 0; i < 16; ++i) {
            int cx = 24 + (i % 4) * 150, cy = 40 + (i / 4) * 80;
            fill_rect(cx, cy, 142, 72, pack_col(24, 20, 48, 220));
            char k[32]; std::snprintf(k, sizeof(k), "enemy_%02d_%d", i, af * 2);
            blit_sprite(get_spr(k), cx + 4, cy + 20, 32, 32);
            char lb[24]; std::snprintf(lb, sizeof(lb), "LV %02d", i + 1);
            draw_text(cx + 40, cy + 12, lb, pack_col(255, 224, 105), 1);
            std::string nm = LEVELS[i].enemy_name;
            if (nm.size() > 12) nm = nm.substr(0, 12);
            draw_text(cx + 40, cy + 32, nm, pack_col(228, 238, 255), 1);
        }
        draw_text(320, 372, footer, pack_col(255, 238, 115), 1, true);
    }

    void render() const {
        if (state == QState::TITLE) {
            blit_sprite(get_spr("cover"), 0, 0, FB_W, FB_H);
            if (title_tab == 0) {
                fill_rect(0, 312, FB_W, 88, pack_col(10, 8, 24, 220));
                fill_rect(0, 312, FB_W, 2, pack_col(238, 194, 72));
                char lb[128];
                std::snprintf(lb, sizeof(lb), "< LV %02d (%s) > | MUSIC [E]: %s",
                    start_level, LEVELS[(start_level - 1) & 15].enemy_name, use_ult_music ? "ULTIMATE" : "CPC");
                draw_text(320, 322, lb, pack_col(135, 242, 255), 1, true);
                draw_text(320, 344, "PRESS FIRE / SPACE TO PLAY", pack_col(255, 238, 105), 1, true);
                draw_text(320, 366, "LB/RB: Level | SEL/F2: Bestiary | H/X: Scores | M: Mute | ESC: Quit", pack_col(185, 210, 242), 1, true);
                draw_text(320, 384, "QUACK-A-JACK ULTIMATE (MiSTer ARMv7 60FPS)", pack_col(145, 168, 205), 1, true);
            } else if (title_tab == 1) {
                draw_bestiary("PRESS SEL/F2 TO RETURN  |  FIRE TO PLAY");
            } else {
                fill_rect(40, 24, FB_W - 80, FB_H - 48, pack_col(10, 8, 26, 238));
                draw_text(320, 38, "HALL OF FAME - HIGH SCORES", pack_col(255, 236, 110), 1, true);
                for (size_t i = 0; i < std::min<size_t>(10, high_scores.size()); ++i) {
                    char hb[96]; std::snprintf(hb, sizeof(hb), "%2zu.  %-18s  %06d", i + 1, high_scores[i].name.c_str(), high_scores[i].score);
                    draw_text(320, 72 + (int)i * 26, hb, i == 0 ? pack_col(255, 232, 95) : pack_col(224, 236, 255), 1, true);
                }
                draw_text(320, 348, "PRESS H/X TO RETURN  |  FIRE TO PLAY", pack_col(255, 238, 115), 1, true);
            }
            return;
        }

        int tidx = theme_idx();
        char tk[24], tck[24];
        std::snprintf(tk, sizeof(tk), "tile_%02d", tidx);
        std::snprintf(tck, sizeof(tck), "tile_crk_%02d", tidx);
        const Sprite* sp_bg = get_spr(std::string("bg_") + LEVELS[tidx].bg_key);
        const Sprite* sp_t  = get_spr(tk);
        const Sprite* sp_tc = get_spr(tck);
        const Sprite* sp_gap = get_spr("gap");

        // 1. Cached Static Playfield (1x memcpy/frame!)
        if (bg_dirty) {
            if (sp_bg) blit_sprite(sp_bg, 0, BOARD_Y, FB_W, ROWS * TILE);
            else fill_rect(0, BOARD_Y, FB_W, ROWS * TILE, pack_col(12, 10, 28));
            for (int y = 0; y < ROWS; ++y)
                for (int x = 0; x < COLS; ++x)
                    blit_sprite(grid[y][x] == CELL_GAP ? sp_gap : (cracked[y][x] ? sp_tc : sp_t), x * TILE, BOARD_Y + y * TILE, TILE, TILE);
            std::memcpy(g_bg_cache, &g_fb[BOARD_Y * FB_W], (size_t)FB_W * (ROWS * TILE) * 4);
            bg_dirty = false;
        } else {
            std::memcpy(&g_fb[BOARD_Y * FB_W], g_bg_cache, (size_t)FB_W * (ROWS * TILE) * 4);
        }

        // If row is actively shifting, redraw just that single row smoothly!
        if (shift_dir != 0) {
            if (sp_bg) blit_sprite(sp_bg, 0, BOARD_Y + py * TILE, FB_W, TILE, py * TILE, TILE);
            for (int x = 0; x < COLS; ++x) {
                int sx = x * TILE + (x != px ? (int)(shift_dir * turn_prog * TILE) : 0);
                blit_sprite(grid[py][x] == CELL_GAP ? sp_gap : (cracked[py][x] ? sp_tc : sp_t), sx, BOARD_Y + py * TILE, TILE, TILE);
            }
        }

        // Falling tiles tumbling into the chasm
        for (const auto& ft : falling) {
            float u = std::clamp(ft.t / ft.dur, 0.0f, 1.0f);
            int sz = std::max(6, (int)(TILE * (1.0f - 0.55f * u)));
            int fx = ft.gx * TILE + (TILE - sz) / 2;
            int fy = BOARD_Y + ft.gy * TILE + (TILE - sz) / 2 + (int)(u * u * 16.0f);
            blit_sprite(ft.was_cracked ? sp_tc : sp_t, fx, fy, sz, sz, 0, -1, (uint8_t)(255 * (1.0f - u)));
        }

        // 2. Dynamic Props (Spinning Coins, Cracking Danger Egg, Bubbling Pots)
        int pot_f = ((int)(clock * 6.0f)) & 1;
        int coin_f = ((int)(clock * 7.5f)) & 3;
        char potk[16], coink[16], eggk[24];
        std::snprintf(potk, sizeof(potk), "pot_%d", pot_f);
        std::snprintf(coink, sizeof(coink), "coins_%d", coin_f);
        bool danger = (time_ticks <= 14);
        std::snprintf(eggk, sizeof(eggk), danger ? "egg_danger_%d" : "egg", ((int)(clock * 10.0f)) & 1);
        const Sprite* sp_pot = get_spr(potk);
        const Sprite* sp_coin = get_spr(coink);
        const Sprite* sp_egg = get_spr(eggk);

        for (int y = 0; y < ROWS; ++y)
            for (int x = 0; x < COLS; ++x) {
                int v = grid[y][x];
                if (v == CELL_EMPTY || v == CELL_GAP) continue;
                int sx = x * TILE + ((shift_dir != 0 && y == py && x != px) ? (int)(shift_dir * turn_prog * TILE) : 0);
                int sy = BOARD_Y + y * TILE;
                if (v == CELL_COIN) blit_sprite(sp_coin, sx, sy, TILE, TILE);
                else if (v == CELL_EGG) blit_sprite(sp_egg, sx, sy, TILE, TILE);
                else if (v == CELL_POT) blit_sprite(sp_pot, sx, sy, TILE, TILE);
            }

        // 3. Chasers
        int anim_step = ((int)(clock * 8.0f)) & 1;
        for (const auto& c : chasers) {
            int cx = (int)((c.px + (c.x - c.px) * (in_turn ? turn_prog : 1.0f)) * TILE);
            int cy = BOARD_Y + (int)((c.py + (c.y - c.py) * (in_turn ? turn_prog : 1.0f)) * TILE);
            char ek[24]; std::snprintf(ek, sizeof(ek), "enemy_%02d_%d", tidx, (c.facing & 1) + anim_step * 2);
            blit_sprite(get_spr(ek), cx, cy, TILE, TILE);
        }

        // 4. Jack the Duck
        int jx = (int)((p_wrapped ? (float)px : (ppx + (px - ppx) * (in_turn ? turn_prog : 1.0f))) * TILE);
        int jy = BOARD_Y + (int)((p_wrapped ? (float)py : (ppy + (py - ppy) * (in_turn ? turn_prog : 1.0f))) * TILE);
        bool show_j = (state != QState::SPAWN_FLASH) || ((((int)(clock * 14.0f)) & 1) == 0);
        if (show_j && state != QState::GAME_OVER) {
            char jk[16]; std::snprintf(jk, sizeof(jk), "jack_%d", p_facing + (((int)(clock * 10.0f)) & 1) * 2);
            if (state == QState::DYING_MELT) {
                int mh = std::max(2, (int)(TILE * (1.0f - melt_prog)));
                blit_sprite(get_spr(jk), jx, jy + (TILE - mh), TILE, mh);
            } else blit_sprite(get_spr(jk), jx, jy, TILE, TILE);
        }

        // 5. Terraductile & Bonus Duck
        if (state == QState::DYING_TERRA) {
            char trk[16]; std::snprintf(trk, sizeof(trk), "terra_%d", ((int)(clock * 12.0f)) & 3);
            blit_sprite(get_spr(trk), (int)terra_x - 24, (int)terra_y - 24, 48, 48);
        } else if (state == QState::BONUS_DUCK) {
            char jk[16]; std::snprintf(jk, sizeof(jk), "jack_%d", (((int)(clock * 12.0f)) & 1) * 2);
            blit_sprite(get_spr(jk), (int)bonus_x, 160, 48, 48);
            draw_text(320, 120, "BONUS EXTRA DUCK!", pack_col(255, 238, 95), 2, true);
        }

        // 6. Particles
        for (const auto& p : particles) fill_rect((int)p.x, (int)p.y, p.size, p.size, p.col);

        // 7. Top Bar (0..20) & Bottom HUD (372..400)
        fill_rect(0, 0, FB_W, BOARD_Y, pack_col(14, 12, 30));
        fill_rect(0, BOARD_Y - 1, FB_W, 1, pack_col(232, 188, 68));
        char hb[128];
        std::snprintf(hb, sizeof(hb), "EGGS:%d", eggs_left);
        draw_text(10, 6, hb, pack_col(135, 244, 255), 1);
        draw_text(92, 6, "TIME:", pack_col(255, 224, 115), 1);
        fill_rect(142, 5, 320, 10, pack_col(42, 22, 38));
        float tf = std::clamp(time_ticks / 64.0f, 0.0f, 1.0f);
        fill_rect(142, 5, (int)(320.0f * tf), 10, tf < 0.28f ? pack_col(245, 62, 62) : pack_col(74, 224, 148));
        std::snprintf(hb, sizeof(hb), "HI:%06d", high_scores.empty() ? score : std::max(score, high_scores[0].score));
        draw_text(530, 6, hb, pack_col(255, 236, 120), 1);

        int hy = BOARD_Y + ROWS * TILE;
        fill_rect(0, hy, FB_W, FB_H - hy, pack_col(14, 12, 30));
        fill_rect(0, hy, FB_W, 2, pack_col(232, 188, 68));
        std::snprintf(hb, sizeof(hb), "SC:%06d LV:%02d MEN:%d", score, level, lives);
        draw_text(10, hy + 6, hb, pack_col(248, 250, 255), 1);
        draw_text(245, hy + 6, status_msg.substr(0, 46), pack_col(255, 226, 112), 1);
        draw_text(320, hy + 18, "Stick: Move | Fire+L/R or LB/RB: Shift Row | SEL/F2: Bestiary | ESC: Title", pack_col(145, 165, 200), 1, true);

        // 8. Overlays
        if (show_guide) draw_bestiary("PRESS SEL/F2 OR FIRE TO RESUME");
        else if (state == QState::LEVEL_CLEAR) draw_text(320, 175, "LEVEL CLEAR!", pack_col(255, 238, 96), 2, true);
        else if (state == QState::LETHAL_WARN) {
            fill_rect(90, 130, 460, 90, pack_col(20, 6, 14, 210));
            draw_text(320, 148, "WARNING: LEVEL 12+", pack_col(255, 86, 86), 2, true);
            draw_text(320, 184, "GAPS ARE NOW LETHAL - DO NOT FALL IN!", pack_col(255, 234, 128), 1, true);
        } else if (state == QState::GAME_OVER) {
            fill_rect(0, BOARD_Y, FB_W, ROWS * TILE, pack_col(0, 0, 0, 180));
            draw_text(320, 150, "GAME OVER", pack_col(255, 82, 82), 2, true);
            std::snprintf(hb, sizeof(hb), "FINAL SCORE: %06d - PRESS FIRE TO PLAY AGAIN", score);
            draw_text(320, 194, hb, pack_col(242, 246, 255), 1, true);
        }
    }
};

int main(int argc, char** argv) {
    std::srand((unsigned)std::chrono::system_clock::now().time_since_epoch().count());
    std::string base = (argc > 1) ? argv[1] : ".";
    PlatformFB plat;
    if (!plat.init("Quack-A-Jack Ultimate (MiSTer ARMv7)")) return 1;
    load_all_assets(base);
    g_audio.init();

    QuackMisterGame game;
    game.base_dir = base;
    game.load_scores();
    game.show_title();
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
