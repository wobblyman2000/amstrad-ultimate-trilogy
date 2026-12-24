// Quack-A-Jack Ultimate — 32-Bit Collector's Edition (Standalone C++17 + Hardware-Accelerated SDL2)
// 100% authentic 1984 Amstrad CPC gameplay by Paul Shirley (AMSOFT) pushed over the top with
// 1280x800 fullscreen rendering, 64x64 4x-supersampled 32-bit sprites & 3D floor tiles,
// 3 painterly chasm backdrops, additive lighting, floating score popups, screen-shake,
// persistent high scores, controller hot-plugging, and upbeat arcade-fantasy soundtrack.
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "font8x8.h"
#include "audio_mixer.h"
#include "nlohmann/json.hpp"

#include <SDL2/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

using json = nlohmann::json;

static constexpr int WIN_W   = 1280;
static constexpr int WIN_H   = 720;    // True 16:9 widescreen (fills 1080p/1440p/4K edge-to-edge)
static constexpr int COLS    = 20;
static constexpr int ROWS    = 11;
static constexpr int TILE_W  = 64;     // 20*64 = 1280
static constexpr int TILE_H  = 58;     // 11*58 = 638
static constexpr int BOARD_Y = 36;     // 0..36 top bar, 36..674 playfield, 674..720 bottom HUD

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
struct Particle    { float x, y, vx, vy, life, max_life, size; uint8_t r, g, b; };
struct FloatText   { float x, y, life, max_life; std::string text; SDL_Color col; };
struct FallingTile { int gx, gy, tidx; bool was_cracked; float t, dur, rot_spd; };

enum class QState {
    TITLE, SPAWN_FLASH, PLAYING, DYING_MELT, DYING_TERRA,
    LEVEL_CLEAR, BONUS_DUCK, LETHAL_WARN, NAME_ENTRY, GAME_OVER
};

class QuackUltimateApp {
public:
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    std::vector<SDL_GameController*> pads;
    AudioMixer audio;
    std::string base_dir;

    SDL_Texture* tex_cover = nullptr;
    SDL_Texture* tex_glow = nullptr;
    std::unordered_map<std::string, SDL_Texture*> tex;

    std::vector<HighScore> high_scores = {
        {41360, "QED"}, {37780, "Paul"}, {37650, "Susie"}, {27230, "Crazy Dave"},
        {13330, "Roger"}, {9020, "Hello AMSOFT"}, {6940, "Red Quack!"},
        {3000, "Kevin the Prawn"}, {2000, "Xeifod"}, {1000, "Steve Cox"},
    };

    QState state = QState::TITLE;
    int title_tab = 0; // 0=Splash/Play, 1=Cast & Rules, 2=High Scores
    bool paused = false;
    bool show_guide = false;
    bool use_ultimate_title_music = true;
    bool cheat_invincible = false; // Silent F8 test cheat
    std::string entry_name;
    int entry_char_idx = 0;
    float steam_timer = 0.0f;
    int start_level = 1;
    int level = 1;
    int score = 0;
    int lives = 4;
    int eggs_left = 5;
    int coin_combo = 0;
    int time_ticks = 64;
    int time_sub = 255;

    int grid[ROWS][COLS]{};
    bool cracked[ROWS][COLS]{};
    int egg_x = 0, egg_y = 0;

    int px = 10, py = 5, ppx = 10, ppy = 5;
    int p_facing = 0; // 0=R, 1=L, 4=U, 5=D
    int pmx = 0, pmy = 0;
    bool p_wrapped = false;
    int shift_dir = 0;

    std::vector<Chaser> chasers;
    std::vector<Particle> particles;
    std::vector<Particle> ambient;
    std::vector<FloatText> floats;
    std::vector<FallingTile> falling_tiles;

    bool in_turn = false;
    float turn_prog = 0.0f, turn_dur = 0.17f;
    float clock = 0.0f, seq_timer = 0.0f, melt_prog = 0.0f;
    float bonus_x = 0.0f;
    float terra_sx = 0, terra_sy = 0, terra_tx = 0, terra_ty = 0, terra_x = 0, terra_y = 0;
    float fade_alpha = 0.0f, shake_t = 0.0f, shake_mag = 0.0f;
    std::string status_msg;

    // Queued responsive arcade input
    int queued_dx = 0, queued_dy = 0, queued_shift = 0;

    SDL_Texture* load_tex(const std::string& path) {
        int w, h, ch;
        unsigned char* d = stbi_load(path.c_str(), &w, &h, &ch, 4);
        if (!d) return nullptr;
        SDL_Texture* t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
        if (t) {
            SDL_UpdateTexture(t, nullptr, d, w * 4);
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        }
        stbi_image_free(d);
        return t;
    }

    void create_glow_texture() {
        const int sz = 128;
        std::vector<uint32_t> buf(sz * sz);
        for (int y = 0; y < sz; ++y)
            for (int x = 0; x < sz; ++x) {
                float dx = (x - 63.5f) / 63.5f, dy = (y - 63.5f) / 63.5f;
                float v = std::max(0.0f, 1.0f - std::sqrt(dx * dx + dy * dy));
                uint8_t a = (uint8_t)(std::pow(v, 2.2f) * 255.0f);
                buf[y * sz + x] = ((uint32_t)a << 24) | 0x00FFFFFFu;
            }
        tex_glow = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, sz, sz);
        SDL_UpdateTexture(tex_glow, nullptr, buf.data(), sz * 4);
        SDL_SetTextureBlendMode(tex_glow, SDL_BLENDMODE_ADD);
    }

    void draw_glow(float cx, float cy, float rad, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        if (!tex_glow) return;
        SDL_SetTextureColorMod(tex_glow, r, g, b);
        SDL_SetTextureAlphaMod(tex_glow, a);
        SDL_Rect dst{(int)(cx - rad), (int)(cy - rad), (int)(rad * 2), (int)(rad * 2)};
        SDL_RenderCopy(ren, tex_glow, nullptr, &dst);
    }

    void draw_text(int x, int y, const std::string& s, SDL_Color col, int sc = 2, bool centered = false) {
        int tw = (int)s.size() * 8 * sc;
        if (centered) x -= tw / 2;
        SDL_SetRenderDrawColor(ren, 6, 4, 14, 215);
        for (size_t i = 0; i < s.size(); ++i) {
            int c = (unsigned char)s[i];
            if (c < 32 || c > 126) continue;
            const uint8_t* g = FONT8X8[c - 32];
            for (int gy = 0; gy < 8; ++gy) {
                if (!g[gy]) continue;
                for (int gx = 0; gx < 8; ++gx)
                    if (g[gy] & (0x80 >> gx)) {
                        SDL_Rect sh{x + (int)i * 8 * sc + gx * sc + sc, y + gy * sc + sc, sc, sc};
                        SDL_RenderFillRect(ren, &sh);
                    }
            }
        }
        SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, col.a);
        for (size_t i = 0; i < s.size(); ++i) {
            int c = (unsigned char)s[i];
            if (c < 32 || c > 126) continue;
            const uint8_t* g = FONT8X8[c - 32];
            for (int gy = 0; gy < 8; ++gy) {
                if (!g[gy]) continue;
                for (int gx = 0; gx < 8; ++gx)
                    if (g[gy] & (0x80 >> gx)) {
                        SDL_Rect rc{x + (int)i * 8 * sc + gx * sc, y + gy * sc, sc, sc};
                        SDL_RenderFillRect(ren, &rc);
                    }
            }
        }
    }

    void load_scores() {
        std::ifstream f(base_dir + "/scores.json");
        if (!f) return;
        try {
            json j; f >> j;
            if (j.is_array() && !j.empty()) {
                high_scores.clear();
                for (const auto& e : j)
                    high_scores.push_back({e.value("score", 0), e.value("name", std::string("PLAYER"))});
            }
        } catch (...) {}
    }

    void save_scores() {
        json j = json::array();
        for (const auto& hs : high_scores) j.push_back({{"score", hs.score}, {"name", hs.name}});
        std::ofstream f(base_dir + "/scores.json");
        if (f) f << j.dump(2);
    }

    bool init(const std::string& base) {
        base_dir = base;
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) return false;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        win = SDL_CreateWindow("Quack-A-Jack Ultimate — 32-Bit Collector's Edition",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WIN_W, WIN_H,
            SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_RESIZABLE);
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        SDL_RenderSetLogicalSize(ren, WIN_W, WIN_H);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

        for (int i = 0; i < SDL_NumJoysticks(); ++i)
            if (SDL_IsGameController(i)) pads.push_back(SDL_GameControllerOpen(i));

        create_glow_texture();
        tex_cover = load_tex(base + "/assets/backgrounds/cover_ultimate.png");
        for (const char* b : {"chasm", "celestial", "emerald", "volcanic", "castle", "cosmic"})
            tex[std::string("bg_") + b] = load_tex(base + "/assets/backgrounds/bg_" + b + ".png");
        tex["gap"]   = load_tex(base + "/assets/tiles/gap_tile.png");
        tex["coins"] = load_tex(base + "/assets/sprites/coins.png");
        tex["egg"]   = load_tex(base + "/assets/sprites/egg.png");

        char buf[160];
        for (int i = 0; i < 4; ++i) { std::snprintf(buf, sizeof(buf), "coins_%d", i); tex[buf] = load_tex(base + "/assets/sprites/" + buf + ".png"); }
        for (int i = 0; i < 2; ++i) { std::snprintf(buf, sizeof(buf), "egg_danger_%d", i); tex[buf] = load_tex(base + "/assets/sprites/" + buf + ".png"); }
        for (int i = 0; i < 2; ++i) { std::snprintf(buf, sizeof(buf), "pot_%d", i); tex[buf] = load_tex(base + "/assets/sprites/" + buf + ".png"); }
        for (int i = 0; i < 8; ++i) { std::snprintf(buf, sizeof(buf), "jack_%d", i); tex[buf] = load_tex(base + "/assets/sprites/" + buf + ".png"); }
        for (int i = 0; i < 4; ++i) { std::snprintf(buf, sizeof(buf), "terra_%d", i); tex[buf] = load_tex(base + "/assets/sprites/" + buf + ".png"); }
        for (int lv = 0; lv < 16; ++lv) {
            char k[32];
            std::snprintf(k, sizeof(k), "tile_%02d", lv);
            std::snprintf(buf, sizeof(buf), "%s/assets/tiles/tile_lv%02d.png", base.c_str(), lv);
            tex[k] = load_tex(buf);
            std::snprintf(k, sizeof(k), "tile_crk_%02d", lv);
            std::snprintf(buf, sizeof(buf), "%s/assets/tiles/tile_cracked_lv%02d.png", base.c_str(), lv);
            tex[k] = load_tex(buf);
            for (int f = 0; f < 4; ++f) {
                std::snprintf(k, sizeof(k), "enemy_%02d_%d", lv, f);
                std::snprintf(buf, sizeof(buf), "%s/assets/sprites/enemy_%02d_%d.png", base.c_str(), lv, f);
                tex[k] = load_tex(buf);
            }
        }

        const char* sfx[] = {
            "step","shift","coin","egg","chaser_step","death_melt","terraductile",
            "level_clear","bonus_duck","menu_beep","title_music_cpc","title_music_ultimate","gameplay_music"
        };
        for (auto* n : sfx) audio.load_wav(n, base + "/assets/audio/" + n + ".wav");
        audio.init();
        load_scores();

        for (int i = 0; i < 32; ++i)
            ambient.push_back({(float)(std::rand() % WIN_W), (float)(BOARD_Y + (std::rand() % (ROWS * TILE_H))),
                ((std::rand() % 30) - 15) * 0.5f, -8.0f - (std::rand() % 18), 1.0f, 1.0f, 2.5f + (std::rand() % 3), 210, 230, 255});

        show_title(0);
        return true;
    }

    int theme_idx() const {
        int lv = level & 15;
        if (lv == 0) lv = 16;
        return std::clamp(lv - 1, 0, 15);
    }

    // Authentic 1984 level selector (1..9, 17)
    int next_start_level(int cur, int delta) const {
        static const int opts[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 17};
        int idx = 0;
        for (int i = 0; i < 10; ++i) if (opts[i] == cur) idx = i;
        return opts[(idx + delta + 10) % 10];
    }

    void trigger_shake(float dur, float mag) {
        if (dur > shake_t) shake_t = dur;
        if (mag > shake_mag) shake_mag = mag;
    }

    void spawn_burst(float x, float y, uint8_t r, uint8_t g, uint8_t b, int n) {
        for (int i = 0; i < n; ++i) {
            float a = (std::rand() % 628) * 0.01f;
            float sp = 65.0f + (std::rand() % 160);
            particles.push_back({x, y, std::cos(a)*sp, std::sin(a)*sp, 0.50f, 0.50f, 4.0f + (std::rand() % 4), r, g, b});
        }
    }

    void add_float(float x, float y, const std::string& t, SDL_Color c) {
        floats.push_back({x, y, 0.85f, 0.85f, t, c});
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
                state = QState::LEVEL_CLEAR;
                seq_timer = 1.6f;
                audio.play("level_clear");
                spawn_burst(WIN_W * 0.5f, WIN_H * 0.45f, 255, 232, 96, 36);
                return;
            }
        }
        int ex, ey;
        for (int t = 0; t < 50; ++t) { random_empty(ex, ey, true); if (ex != px || ey != py) break; }
        grid[ey][ex] = CELL_EGG; egg_x = ex; egg_y = ey;
    }

    void setup_level() {
        particles.clear(); floats.clear(); falling_tiles.clear();
        coin_combo = 0; in_turn = false; turn_prog = 0.0f; shift_dir = 0; show_guide = false;
        fade_alpha = 1.0f;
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
        state = QState::SPAWN_FLASH;
        seq_timer = 1.0f;
    }

    void play_title_music() {
        audio.play(use_ultimate_title_music ? "title_music_ultimate" : "title_music_cpc", 1.0f, 0.52f, true, true);
    }

    void show_title(int tab = 0) {
        state = QState::TITLE;
        title_tab = tab;
        paused = false;
        show_guide = false;
        play_title_music();
    }

    void start_new_game() {
        audio.stop_music();
        audio.play("menu_beep");
        audio.play("gameplay_music", 1.0f, 0.30f, true, true);
        score = 0; lives = 4; level = start_level; paused = false;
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
    }

    void trigger_melt(const char* why) {
        if (cheat_invincible) return;
        state = QState::DYING_MELT; melt_prog = 0.0f; seq_timer = 0.95f;
        status_msg = why;
        audio.play("death_melt");
        trigger_shake(0.28f, 10.0f);
        spawn_burst(px * TILE_W + TILE_W * 0.5f, BOARD_Y + py * TILE_H + TILE_H * 0.5f, 255, 115, 45, 26);
    }

    void commit_high_score() {
        std::string nm = entry_name;
        while (!nm.empty() && nm.back() == ' ') nm.pop_back();
        if (nm.empty()) nm = "JACK";
        for (size_t i = 0; i <= high_scores.size(); ++i) {
            if (i == high_scores.size() || score > high_scores[i].score) {
                high_scores.insert(high_scores.begin() + i, {score, nm});
                if (high_scores.size() > 10) high_scores.resize(10);
                save_scores();
                break;
            }
        }
        state = QState::GAME_OVER;
    }

    void finish_death() {
        lives--;
        if (lives > 0) {
            setup_level();
        } else {
            audio.stop_music();
            bool qualifies = (score > 0) && (high_scores.size() < 10 || score > high_scores.back().score);
            if (qualifies) {
                entry_name.clear();
                entry_char_idx = 0;
                state = QState::NAME_ENTRY;
                audio.play("level_clear");
            } else {
                state = QState::GAME_OVER;
            }
        }
    }

    void begin_turn(bool up, bool down, bool left, bool right, bool fire, bool sh_l, bool sh_r) {
        in_turn = true; turn_prog = 0.0f;
        ppx = px; ppy = py; pmx = 0; pmy = 0; p_wrapped = false; shift_dir = 0;

        int sdir = 0, mx = 0, my = 0;
        if (queued_shift != 0) { sdir = queued_shift; queued_shift = 0; }
        else if (sh_l) sdir = -1;
        else if (sh_r) sdir = 1;
        else if (fire) { if (left) sdir = -1; else if (right) sdir = 1; }

        if (sdir == 0) {
            if (queued_dx != 0 || queued_dy != 0) { mx = queued_dx; my = queued_dy; queued_dx = 0; queued_dy = 0; }
            else if (up) my = -1;
            else if (down) my = 1;
            else if (left) mx = -1;
            else if (right) mx = 1;
        }

        if (mx != 0 || my != 0) {
            if (my < 0) p_facing = 4; else if (my > 0) p_facing = 5;
            else if (mx < 0) p_facing = 1; else p_facing = 0;

            int nx = px + mx, ny = py + my;
            bool wr = false;
            if (nx < 0) { nx = COLS - 1; wr = true; } else if (nx >= COLS) { nx = 0; wr = true; }
            if (ny < 0) { ny = ROWS - 1; wr = true; } else if (ny >= ROWS) { ny = 0; wr = true; }

            if (level < 12 && grid[ny][nx] == CELL_GAP) { pmx = 0; pmy = 0; }
            else {
                if (grid[py][px] != CELL_GAP) {
                    falling_tiles.push_back({px, py, theme_idx(), cracked[py][px], 0.0f, 0.48f,
                        ((std::rand() & 1) ? 1.0f : -1.0f) * (28.0f + (std::rand() % 35))});
                    spawn_burst(px * TILE_W + TILE_W * 0.5f, BOARD_Y + py * TILE_H + TILE_H * 0.5f, 165, 155, 185, 6);
                }
                grid[py][px] = CELL_GAP;
                px = nx; py = ny; pmx = mx; pmy = my; p_wrapped = wr;
                audio.play("step", 0.95f + (std::rand() % 10) * 0.01f, 0.70f);
            }
        } else if (sdir != 0 && can_shift_row(py, px, sdir)) {
            shift_dir = sdir;
            audio.play("shift");
            trigger_shake(0.10f, 4.0f);
            spawn_burst(px * TILE_W + TILE_W * 0.5f, BOARD_Y + py * TILE_H + TILE_H * 0.5f, 190, 220, 255, 10);
        }

        int tnum = theme_idx() + 1;
        int chsp = std::min(200, 60 + level * 3);
        int chag = std::min(200, 40 + level * 5);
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
            c.x = tx; c.y = ty;
            if (dx < 0) c.facing = 1; else if (dx > 0) c.facing = 0;
            moving++;
        }
        if (moving > 0) audio.play("chaser_step", 0.85f + std::min(0.4f, moving * 0.04f), 0.50f);
    }

    void end_turn() {
        if (shift_dir != 0) { apply_row_shift(py, px, shift_dir); shift_dir = 0; }
        for (const auto& c : chasers) {
            if ((c.x == px && c.y == py) || (c.x == ppx && c.y == ppy && c.px == px && c.py == py && !p_wrapped)) {
                trigger_melt("CAUGHT BY A CHASER!"); return;
            }
        }
        if (pmx != 0 || pmy != 0) {
            int v = grid[py][px];
            if (v == CELL_GAP) { trigger_melt("FELL INTO A LETHAL GAP!"); return; }
            if (v == CELL_POT) { trigger_melt("COOKED IN A POT! ROAST DUCK!"); return; }
            if (v == CELL_COIN) {
                grid[py][px] = CELL_EMPTY;
                coin_combo++;
                int pts = 100 * coin_combo;
                score += pts;
                audio.play("coin", 0.92f + std::min(0.7f, coin_combo * 0.08f));
                spawn_burst(px * TILE_W + TILE_W * 0.5f, BOARD_Y + py * TILE_H + TILE_H * 0.5f, 255, 228, 65, 16);
                add_float(px * TILE_W + TILE_W * 0.5f, BOARD_Y + py * TILE_H + 10.0f, "+" + std::to_string(pts), {255, 236, 96, 255});
            } else if (v == CELL_EGG) {
                grid[py][px] = CELL_EMPTY;
                int pts = 30 * (time_ticks / 4 + 1);
                score += pts;
                audio.play("egg");
                trigger_shake(0.14f, 5.0f);
                spawn_burst(px * TILE_W + TILE_W * 0.5f, BOARD_Y + py * TILE_H + TILE_H * 0.5f, 115, 238, 255, 24);
                add_float(px * TILE_W + TILE_W * 0.5f, BOARD_Y + py * TILE_H + 8.0f, "EGG! +" + std::to_string(pts), {130, 248, 255, 255});
                spawn_next_egg(true);
                if (state != QState::PLAYING) return;
            } else {
                score += 10;
            }
        }
        time_sub -= 240;
        if (time_sub < 0) {
            time_sub += 256;
            time_ticks--;
            if (time_ticks > 0 && time_ticks <= 14 && (time_ticks % 2 == 0)) {
                audio.play("menu_beep", 1.35f + (14 - time_ticks) * 0.05f, 0.35f);
            }
            if (time_ticks <= 0) {
                if (cheat_invincible) {
                    time_ticks = 64; time_sub = 255;
                } else {
                    time_ticks = 0;
                    state = QState::DYING_TERRA;
                    terra_sx = egg_x * TILE_W + TILE_W * 0.5f; terra_sy = BOARD_Y + egg_y * TILE_H + TILE_H * 0.5f;
                    terra_tx = px * TILE_W + TILE_W * 0.5f;    terra_ty = BOARD_Y + py * TILE_H + TILE_H * 0.5f;
                    terra_x = terra_sx; terra_y = terra_sy;
                    seq_timer = 1.05f;
                    status_msg = "TIME'S UP! THE TERRADUCTILE GOT JACK!";
                    audio.play("terraductile");
                    trigger_shake(0.30f, 9.0f);
                }
            }
        }
    }

    void draw_tex(const std::string& k, int x, int y, int w = TILE_W, int h = TILE_H, uint8_t a = 255) {
        auto it = tex.find(k);
        if (it == tex.end() || !it->second) return;
        SDL_SetTextureAlphaMod(it->second, a);
        SDL_Rect dst{x, y, w, h};
        SDL_RenderCopy(ren, it->second, nullptr, &dst);
    }

    void run() {
        bool quit = false;
        auto prev = std::chrono::steady_clock::now();
        while (!quit) {
            auto now = std::chrono::steady_clock::now();
            float dt = std::min(0.05f, std::chrono::duration<float>(now - prev).count());
            prev = now;

            bool pressed_play = false, pressed_lvl_l = false, pressed_lvl_r = false;
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) quit = true;
                else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                    auto k = ev.key.keysym.sym;
                    if (state == QState::NAME_ENTRY) {
                        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                            audio.play("menu_beep");
                            commit_high_score();
                        } else if (k == SDLK_BACKSPACE && !entry_name.empty()) {
                            entry_name.pop_back();
                            audio.play("menu_beep", 0.8f);
                        } else if ((k >= SDLK_a && k <= SDLK_z) || (k >= SDLK_0 && k <= SDLK_9) || k == SDLK_SPACE) {
                            if (entry_name.size() < 12) {
                                char ch = (k == SDLK_SPACE) ? ' ' : (char)std::toupper((int)k);
                                entry_name.push_back(ch);
                                audio.play("menu_beep", 1.15f);
                            }
                        } else if (k == SDLK_ESCAPE) {
                            commit_high_score();
                        }
                        continue;
                    }
                    if (show_guide) {
                        if (k == SDLK_TAB || k == SDLK_ESCAPE || k == SDLK_p || k == SDLK_SPACE || k == SDLK_RETURN) show_guide = false;
                        continue;
                    }
                    if (paused) {
                        if (k == SDLK_p || k == SDLK_ESCAPE || k == SDLK_SPACE || k == SDLK_RETURN) paused = false;
                        continue;
                    }
                    if (k == SDLK_F11) {
                        uint32_t fl = SDL_GetWindowFlags(win);
                        SDL_SetWindowFullscreen(win, (fl & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    } else if (k == SDLK_F8) {
                        cheat_invincible = !cheat_invincible;
                    } else if (k == SDLK_F9 && state == QState::PLAYING) {
                        level++; setup_level();
                    } else if (k == SDLK_TAB && state == QState::PLAYING) {
                        show_guide = true; audio.play("menu_beep");
                    } else if (k == SDLK_t && state == QState::TITLE) {
                        use_ultimate_title_music = !use_ultimate_title_music;
                        audio.play("menu_beep");
                        if (!audio.muted.load()) play_title_music();
                    } else if (k == SDLK_m) {
                        bool m = !audio.muted.load(); audio.muted.store(m);
                        if (m) audio.stop_music();
                        else if (state == QState::TITLE) play_title_music();
                        else if (state != QState::GAME_OVER && state != QState::NAME_ENTRY) audio.play("gameplay_music", 1.0f, 0.30f, true, true);
                    } else if (k == SDLK_p && state == QState::PLAYING) {
                        paused = true;
                    } else if (k == SDLK_ESCAPE || k == SDLK_q) {
                        if (state == QState::TITLE) quit = true;
                        else show_title(0);
                    } else if (k == SDLK_UP || k == SDLK_w) { queued_dx = 0; queued_dy = -1; }
                    else if (k == SDLK_DOWN || k == SDLK_s) { queued_dx = 0; queued_dy = 1; }
                    else if (k == SDLK_LEFT || k == SDLK_a) { queued_dx = -1; queued_dy = 0; pressed_lvl_l = true; }
                    else if (k == SDLK_RIGHT || k == SDLK_d) { queued_dx = 1; queued_dy = 0; pressed_lvl_r = true; }
                    else if (k == SDLK_z) { queued_shift = -1; }
                    else if (k == SDLK_x) { queued_shift = 1; }
                    else if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_1) { pressed_play = true; }
                    else if (k == SDLK_i && state == QState::TITLE) { audio.play("menu_beep"); title_tab = (title_tab == 1 ? 0 : 1); }
                    else if (k == SDLK_h && state == QState::TITLE) { audio.play("menu_beep"); title_tab = (title_tab == 2 ? 0 : 2); }
                    else if (k == SDLK_RIGHTBRACKET && state == QState::PLAYING) { level++; setup_level(); }
                    else if (k == SDLK_LEFTBRACKET && state == QState::PLAYING && level > 1) { level--; setup_level(); }
                } else if (ev.type == SDL_CONTROLLERDEVICEADDED) {
                    if (SDL_IsGameController(ev.cdevice.which))
                        if (auto* p = SDL_GameControllerOpen(ev.cdevice.which)) pads.push_back(p);
                } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED) {
                    for (auto it = pads.begin(); it != pads.end(); ++it)
                        if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(*it)) == ev.cdevice.which) {
                            SDL_GameControllerClose(*it); pads.erase(it); break;
                        }
                } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                    auto b = ev.cbutton.button;
                    if (state == QState::NAME_ENTRY) {
                        static const char ALPH[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
                        constexpr int ALEN = 37;
                        if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) { entry_char_idx = (entry_char_idx + 1) % ALEN; audio.play("menu_beep", 1.1f); }
                        else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) { entry_char_idx = (entry_char_idx + ALEN - 1) % ALEN; audio.play("menu_beep", 0.9f); }
                        else if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT || b == SDL_CONTROLLER_BUTTON_A) {
                            if (entry_name.size() < 12) { entry_name.push_back(ALPH[entry_char_idx]); audio.play("menu_beep", 1.25f); }
                        } else if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT || b == SDL_CONTROLLER_BUTTON_B) {
                            if (!entry_name.empty()) { entry_name.pop_back(); audio.play("menu_beep", 0.8f); }
                        } else if (b == SDL_CONTROLLER_BUTTON_START) {
                            audio.play("menu_beep"); commit_high_score();
                        }
                        continue;
                    }
                    if (show_guide) {
                        if (b == SDL_CONTROLLER_BUTTON_BACK || b == SDL_CONTROLLER_BUTTON_B || b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_START) show_guide = false;
                        continue;
                    }
                    if (paused) { if (b == SDL_CONTROLLER_BUTTON_START || b == SDL_CONTROLLER_BUTTON_A) paused = false; continue; }
                    if (b == SDL_CONTROLLER_BUTTON_BACK && state == QState::PLAYING) { show_guide = true; audio.play("menu_beep"); }
                    else if (b == SDL_CONTROLLER_BUTTON_BACK && state == QState::TITLE) {
                        use_ultimate_title_music = !use_ultimate_title_music;
                        audio.play("menu_beep");
                        if (!audio.muted.load()) play_title_music();
                    } else if (b == SDL_CONTROLLER_BUTTON_START && state == QState::PLAYING) paused = true;
                    else if (b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_START) pressed_play = true;
                    else if (b == SDL_CONTROLLER_BUTTON_B && state != QState::TITLE) show_title(0);
                    else if (b == SDL_CONTROLLER_BUTTON_Y && state == QState::TITLE) { audio.play("menu_beep"); title_tab = (title_tab == 1 ? 0 : 1); }
                    else if (b == SDL_CONTROLLER_BUTTON_X && state == QState::TITLE) { audio.play("menu_beep"); title_tab = (title_tab == 2 ? 0 : 2); }
                    else if (b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) { queued_shift = -1; pressed_lvl_l = true; }
                    else if (b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) { queued_shift = 1; pressed_lvl_r = true; }
                    else if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) { queued_dx = -1; queued_dy = 0; pressed_lvl_l = true; }
                    else if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) { queued_dx = 1; queued_dy = 0; pressed_lvl_r = true; }
                    else if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) { queued_dx = 0; queued_dy = -1; }
                    else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) { queued_dx = 0; queued_dy = 1; }
                }
            }

            const uint8_t* ks = SDL_GetKeyboardState(nullptr);
            bool up = ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W];
            bool dn = ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S];
            bool lt = ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A];
            bool rt = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D];
            bool fire = ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT];
            bool sh_l = ks[SDL_SCANCODE_Z], sh_r = ks[SDL_SCANCODE_X];
            for (auto* pad : pads) {
                int ax = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
                int ay = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) || ay < -12000) up = true;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ay > 12000) dn = true;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || ax < -12000) lt = true;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || ax > 12000) rt = true;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A) || SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B)) fire = true;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) sh_l = true;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) sh_r = true;
            }

            if (!paused && !show_guide) update(dt, up, dn, lt, rt, fire, sh_l, sh_r, pressed_play, pressed_lvl_l, pressed_lvl_r);
            else clock += dt; // Keep bestiary sprites animating while paused/guide open!
            render();
        }
    }

    void update(float dt, bool up, bool dn, bool lt, bool rt, bool fire, bool sh_l, bool sh_r,
                bool pressed_play, bool pressed_lvl_l, bool pressed_lvl_r) {
        clock += dt;
        if (fade_alpha > 0.0f) fade_alpha = std::max(0.0f, fade_alpha - dt * 3.5f);
        if (shake_t > 0.0f) { shake_t = std::max(0.0f, shake_t - dt); if (shake_t <= 0.0f) shake_mag = 0.0f; }

        for (auto& a : ambient) {
            a.x += a.vx * dt; a.y += a.vy * dt;
            if (a.y < BOARD_Y) { a.y = BOARD_Y + ROWS * TILE_H; a.x = (float)(std::rand() % WIN_W); }
        }
        for (int i = (int)particles.size() - 1; i >= 0; --i) {
            auto& p = particles[i];
            p.x += p.vx * dt; p.y += p.vy * dt; p.vx *= 0.93f; p.vy *= 0.93f; p.life -= dt;
            if (p.life <= 0.0f) particles.erase(particles.begin() + i);
        }
        for (int i = (int)floats.size() - 1; i >= 0; --i) {
            floats[i].y -= 36.0f * dt; floats[i].life -= dt;
            if (floats[i].life <= 0.0f) floats.erase(floats.begin() + i);
        }
        for (int i = (int)falling_tiles.size() - 1; i >= 0; --i) {
            falling_tiles[i].t += dt;
            if (falling_tiles[i].t >= falling_tiles[i].dur) falling_tiles.erase(falling_tiles.begin() + i);
        }
        // Rising steam wisps from bubbling cooking pots
        if (state == QState::PLAYING || state == QState::SPAWN_FLASH) {
            steam_timer -= dt;
            if (steam_timer <= 0.0f) {
                steam_timer = 0.14f;
                for (int y = 0; y < ROWS; ++y)
                    for (int x = 0; x < COLS; ++x)
                        if (grid[y][x] == CELL_POT && (std::rand() % 6) == 0) {
                            particles.push_back({
                                x * TILE_W + 24.0f + (std::rand() % 18),
                                BOARD_Y + y * TILE_H + 14.0f,
                                ((std::rand() % 20) - 10) * 0.8f,
                                -26.0f - (std::rand() % 18),
                                0.65f, 0.65f, 4.0f + (std::rand() % 4), 235, 240, 250
                            });
                        }
            }
        }

        if (state == QState::TITLE) {
            if (pressed_play) { start_new_game(); return; }
            if (pressed_lvl_r) { audio.play("menu_beep"); start_level = next_start_level(start_level, 1); }
            if (pressed_lvl_l) { audio.play("menu_beep"); start_level = next_start_level(start_level, -1); }
            return;
        }
        if (state == QState::NAME_ENTRY) return;
        if (state == QState::GAME_OVER) {
            if (pressed_play) start_new_game();
            return;
        }

        switch (state) {
            case QState::SPAWN_FLASH:
                seq_timer -= dt; if (seq_timer <= 0.0f) state = QState::PLAYING; break;
            case QState::PLAYING:
                if (!in_turn) begin_turn(up, dn, lt, rt, fire, sh_l, sh_r);
                turn_prog += dt / turn_dur;
                if (turn_prog >= 1.0f) { turn_prog = 1.0f; end_turn(); in_turn = false; }
                break;
            case QState::DYING_MELT:
                melt_prog = std::min(1.0f, melt_prog + dt / 0.85f);
                seq_timer -= dt; if (seq_timer <= 0.0f) finish_death(); break;
            case QState::DYING_TERRA: {
                float t = std::clamp(1.0f - (seq_timer / 1.05f), 0.0f, 1.0f);
                terra_x = terra_sx + (terra_tx - terra_sx) * t;
                terra_y = terra_sy + (terra_ty - terra_sy) * t;
                seq_timer -= dt; if (seq_timer <= 0.0f) finish_death(); break;
            }
            case QState::LEVEL_CLEAR:
                seq_timer -= dt;
                if (seq_timer <= 0.0f) {
                    level++;
                    if (level == 5 || level > 9) {
                        lives = std::min(7, lives + 1);
                        state = QState::BONUS_DUCK; bonus_x = -64.0f; seq_timer = 1.9f;
                        audio.play("bonus_duck");
                    } else if (level == 12) {
                        state = QState::LETHAL_WARN; seq_timer = 2.0f;
                    } else setup_level();
                }
                break;
            case QState::BONUS_DUCK:
                bonus_x += 720.0f * dt;
                seq_timer -= dt;
                if (seq_timer <= 0.0f) {
                    if (level == 12) { state = QState::LETHAL_WARN; seq_timer = 2.0f; }
                    else setup_level();
                }
                break;
            case QState::LETHAL_WARN:
                seq_timer -= dt; if (seq_timer <= 0.0f) setup_level(); break;
            default: break;
        }
    }

    void draw_bestiary_overlay(const char* footer_msg) {
        SDL_SetRenderDrawColor(ren, 10, 8, 24, 242);
        SDL_Rect box{36, 22, WIN_W - 72, WIN_H - 44}; SDL_RenderFillRect(ren, &box);
        SDL_SetRenderDrawColor(ren, 238, 194, 72, 255);
        SDL_RenderDrawRect(ren, &box);

        draw_text(640, 36, "QUACK-A-JACK ULTIMATE  -  16-ENEMY BESTIARY & PLAY GUIDE", {255, 236, 110, 255}, 2, true);
        draw_text(640, 62, "COLLECT GLOWING EGGS BEFORE TIMER EXPIRES  |  HOLD FIRE + L/R (OR Z/X / L1/R1) TO SHIFT ROWS", {145, 245, 195, 255}, 1, true);
        draw_text(640, 78, "AVOID CHASERS, BUBBLING COOKING POTS, AND LETHAL CHASM GAPS (FROM LEVEL 12+)", {255, 155, 140, 255}, 1, true);

        int af = ((int)(clock * 6.0f)) & 1;
        for (int i = 0; i < 16; ++i) {
            int col = i % 4, row = i / 4;
            int cx = 64 + col * 294;
            int cy = 104 + row * 134;
            SDL_SetRenderDrawColor(ren, 24, 20, 48, 210);
            SDL_Rect card{cx, cy, 280, 122}; SDL_RenderFillRect(ren, &card);
            SDL_SetRenderDrawColor(ren, (i == theme_idx() && state != QState::TITLE) ? 255 : 92,
                                        (i == theme_idx() && state != QState::TITLE) ? 226 : 86,
                                        (i == theme_idx() && state != QState::TITLE) ? 95 : 145, 255);
            SDL_RenderDrawRect(ren, &card);

            char k[32]; std::snprintf(k, sizeof(k), "enemy_%02d_%d", i, af * 2);
            draw_tex(k, cx + 10, cy + 28, 64, 64);
            char lvb[32]; std::snprintf(lvb, sizeof(lvb), "LEVEL %02d", i + 1);
            draw_text(cx + 84, cy + 18, lvb, {255, 224, 105, 255}, 2);
            draw_text(cx + 84, cy + 46, LEVELS[i].enemy_name, {235, 244, 255, 255}, 1);
            const char* note = (i == 9) ? "16x SWARM!" : (i == 11) ? "LETHAL GAPS!" : (i == 15) ? "STEALTH!" : LEVELS[i].bg_key;
            draw_text(cx + 84, cy + 68, note, {145, 212, 245, 255}, 1);
        }
        draw_text(640, 658, footer_msg, {255, 238, 115, 255}, 2, true);
    }

    void render() {
        SDL_SetRenderDrawColor(ren, 10, 8, 22, 255);
        SDL_RenderClear(ren);

        if (state == QState::TITLE) {
            if (tex_cover) { SDL_Rect r{0, 0, WIN_W, WIN_H}; SDL_RenderCopy(ren, tex_cover, nullptr, &r); }
            if (title_tab == 0) {
                SDL_SetRenderDrawColor(ren, 10, 8, 24, 215);
                SDL_Rect bar{0, 544, WIN_W, 176}; SDL_RenderFillRect(ren, &bar);
                SDL_SetRenderDrawColor(ren, 238, 194, 72, 255);
                SDL_Rect ln{0, 544, WIN_W, 4}; SDL_RenderFillRect(ren, &ln);
                char lb[160];
                std::snprintf(lb, sizeof(lb), "<  START LEVEL: %02d (%s)  >   |   MUSIC [T]: %s",
                    start_level, LEVELS[(start_level - 1) & 15].enemy_name,
                    use_ultimate_title_music ? "ULTIMATE" : "ORIGINAL CPC");
                draw_text(640, 562, lb, {135, 242, 255, 255}, 2, true);
                draw_text(640, 602, "PRESS SPACE / ENTER / FIRE TO PLAY", {255, 238, 105, 255}, 3, true);
                draw_text(640, 650, "LEFT/RIGHT: Level  |  I/Y: 16-Enemy Bestiary  |  H/X: High Scores  |  T/Select: Title Music  |  M: Mute", {185, 208, 242, 255}, 1, true);
                draw_text(640, 684, "QUACK-A-JACK ULTIMATE (32-BIT C++ EDITION)  -  ORIGINAL 1984 CLASSIC BY PAUL SHIRLEY / AMSOFT", {145, 168, 205, 255}, 1, true);
            } else if (title_tab == 1) {
                draw_bestiary_overlay("PRESS I / Y TO RETURN  |  SPACE / FIRE TO PLAY");
            } else {
                SDL_SetRenderDrawColor(ren, 12, 10, 28, 238);
                SDL_Rect box{80, 44, WIN_W - 160, WIN_H - 88}; SDL_RenderFillRect(ren, &box);
                SDL_SetRenderDrawColor(ren, 238, 194, 72, 255);
                SDL_RenderDrawRect(ren, &box);
                draw_text(640, 66, "HALL OF FAME  -  HIGH SCORES", {255, 236, 110, 255}, 3, true);
                for (size_t i = 0; i < std::min<size_t>(10, high_scores.size()); ++i) {
                    char hb[128];
                    std::snprintf(hb, sizeof(hb), "%2zu.   %-20s   %06d", i + 1, high_scores[i].name.c_str(), high_scores[i].score);
                    draw_text(640, 128 + (int)i * 44, hb, i == 0 ? SDL_Color{255, 232, 95, 255} : SDL_Color{224, 236, 255, 255}, 2, true);
                }
                draw_text(640, 626, "PRESS H / X TO RETURN  |  SPACE / FIRE TO PLAY", {255, 238, 115, 255}, 2, true);
            }
            SDL_RenderPresent(ren);
            return;
        }

        // Tactile Screen Shake offset (applied directly so we never break SDL_RenderSetLogicalSize!)
        int shx = 0, shy = 0;
        if (shake_t > 0.0f) {
            shx = (int)(((std::rand() % 200) / 100.0f - 1.0f) * shake_mag);
            shy = (int)(((std::rand() % 200) / 100.0f - 1.0f) * shake_mag);
        }

        // 1. Painterly Chasm Backdrop behind the floating 20x11 floor!
        int tidx = theme_idx();
        std::string bgk = std::string("bg_") + LEVELS[tidx].bg_key;
        draw_tex(bgk, shx, BOARD_Y + shy, WIN_W, ROWS * TILE_H);

        // Subtle drifting chasm mist motes
        for (const auto& a : ambient) {
            uint8_t al = (uint8_t)(75 + 65 * std::sin(clock * 3.0f + a.x * 0.02f));
            SDL_SetRenderDrawColor(ren, a.r, a.g, a.b, al);
            SDL_Rect pr{(int)a.x + shx, (int)a.y + shy, (int)a.size, (int)a.size};
            SDL_RenderFillRect(ren, &pr);
        }

        // 1b. Animated Fracturing Tiles tumbling down into the abyss behind the floor!
        for (const auto& ft : falling_tiles) {
            float u = std::clamp(ft.t / ft.dur, 0.0f, 1.0f);
            float sc = 1.0f - 0.58f * u;
            int fw = std::max(8, (int)(TILE_W * sc));
            int fh = std::max(8, (int)(TILE_H * sc));
            int fx = ft.gx * TILE_W + (TILE_W - fw) / 2 + shx;
            int fy = BOARD_Y + ft.gy * TILE_H + (TILE_H - fh) / 2 + (int)(u * u * 34.0f) + shy;
            char fk[32]; std::snprintf(fk, sizeof(fk), ft.was_cracked ? "tile_crk_%02d" : "tile_%02d", ft.tidx);
            auto it = tex.find(fk);
            if (it != tex.end() && it->second) {
                SDL_SetTextureAlphaMod(it->second, (uint8_t)(255.0f * (1.0f - u)));
                SDL_Rect dst{fx, fy, fw, fh};
                SDL_RenderCopyEx(ren, it->second, nullptr, &dst, ft.rot_spd * u, nullptr, SDL_FLIP_NONE);
                SDL_SetTextureAlphaMod(it->second, 255);
            }
        }

        // 2. Render 20x11 Sculpted 3D Floor Tiles + Props (with smooth row-shift interpolation!)
        char tk[32], tck[32];
        std::snprintf(tk, sizeof(tk), "tile_%02d", tidx);
        std::snprintf(tck, sizeof(tck), "tile_crk_%02d", tidx);
        int pot_f = ((int)(clock * 6.0f)) & 1;
        char potk[16]; std::snprintf(potk, sizeof(potk), "pot_%d", pot_f);
        int coin_f = ((int)(clock * 7.5f)) & 3;
        char coink[16]; std::snprintf(coink, sizeof(coink), "coins_%d", coin_f);
        bool egg_danger = (time_ticks <= 14);
        int egg_df = ((int)(clock * 10.0f)) & 1;
        char eggk[24]; std::snprintf(eggk, sizeof(eggk), egg_danger ? "egg_danger_%d" : "egg", egg_df);

        for (int y = 0; y < ROWS; ++y) {
            for (int x = 0; x < COLS; ++x) {
                int sx = x * TILE_W + shx;
                if (shift_dir != 0 && y == py && x != px)
                    sx += (int)(shift_dir * turn_prog * TILE_W);
                int sy = BOARD_Y + y * TILE_H + shy;
                int v = grid[y][x];
                if (v == CELL_GAP) {
                    draw_tex("gap", sx, sy, TILE_W, TILE_H);
                } else {
                    draw_tex(cracked[y][x] ? tck : tk, sx, sy, TILE_W, TILE_H);
                    if (v == CELL_COIN) {
                        draw_glow(sx + TILE_W * 0.5f, sy + TILE_H * 0.5f, 36.0f, 255, 224, 75, 75);
                        draw_tex(coink, sx + 3, sy + (int)(std::sin(clock * 5.0f + x) * 2.5f), TILE_H, TILE_H);
                    } else if (v == CELL_EGG) {
                        if (egg_danger) {
                            uint8_t ga = (uint8_t)(135 + 80 * std::sin(clock * 16.0f));
                            draw_glow(sx + TILE_W * 0.5f, sy + TILE_H * 0.5f, 54.0f, 255, 58, 46, ga);
                            draw_tex(eggk, sx + 3, sy + (int)(std::sin(clock * 18.0f) * 3.0f), TILE_H, TILE_H);
                        } else {
                            uint8_t ga = (uint8_t)(105 + 45 * std::sin(clock * 7.0f));
                            draw_glow(sx + TILE_W * 0.5f, sy + TILE_H * 0.5f, 46.0f, 105, 238, 255, ga);
                            draw_tex("egg", sx + 3, sy + (int)(std::sin(clock * 6.0f) * 3.0f), TILE_H, TILE_H);
                        }
                    } else if (v == CELL_POT) {
                        draw_glow(sx + TILE_W * 0.5f, sy + TILE_H * 0.65f, 40.0f, 255, 118, 42, 85);
                        draw_tex(potk, sx + 3, sy, TILE_H, TILE_H);
                    }
                }
            }
        }

        // 3. Render Chasers (smooth turn interpolation!)
        int anim_step = ((int)(clock * 8.0f)) & 1;
        for (const auto& c : chasers) {
            float cx = (c.px + (c.x - c.px) * (in_turn ? turn_prog : 1.0f)) * TILE_W + shx;
            float cy = BOARD_Y + (c.py + (c.y - c.py) * (in_turn ? turn_prog : 1.0f)) * TILE_H + shy;
            int ef = (c.facing & 1) + anim_step * 2;
            char ek[32]; std::snprintf(ek, sizeof(ek), "enemy_%02d_%d", tidx, ef);
            draw_tex(ek, (int)cx + 3, (int)cy, TILE_H, TILE_H);
        }

        // 4. Render Jack the Duck (smooth interpolation, spawn flash, or melt!)
        float jx = (p_wrapped ? (float)px : (ppx + (px - ppx) * (in_turn ? turn_prog : 1.0f))) * TILE_W + shx;
        float jy = BOARD_Y + (p_wrapped ? (float)py : (ppy + (py - ppy) * (in_turn ? turn_prog : 1.0f))) * TILE_H + shy;
        bool show_jack = (state != QState::SPAWN_FLASH) || ((((int)(clock * 14.0f)) & 1) == 0);
        if (show_jack && state != QState::GAME_OVER) {
            int jf = p_facing + (((int)(clock * 10.0f)) & 1) * 2;
            char jk[16]; std::snprintf(jk, sizeof(jk), "jack_%d", jf);
            draw_glow(jx + TILE_W * 0.5f, jy + TILE_H * 0.5f, 44.0f, 255, 230, 110, 75);
            if (state == QState::DYING_MELT) {
                int mh = std::max(4, (int)(TILE_H * (1.0f - melt_prog)));
                draw_tex(jk, (int)jx + 3, (int)jy + (TILE_H - mh), TILE_H, mh);
            } else {
                draw_tex(jk, (int)jx + 3, (int)jy, TILE_H, TILE_H);
            }
        }

        // 5. Swooping Terraductile & Bonus Duck
        if (state == QState::DYING_TERRA) {
            int tf = ((int)(clock * 12.0f)) & 3;
            char trk[16]; std::snprintf(trk, sizeof(trk), "terra_%d", tf);
            draw_glow(terra_x + shx, terra_y + shy, 64.0f, 255, 72, 96, 130);
            draw_tex(trk, (int)terra_x - 48 + shx, (int)terra_y - 48 + shy, 96, 96);
        } else if (state == QState::BONUS_DUCK) {
            int jf = (((int)(clock * 12.0f)) & 1) * 2;
            char jk[16]; std::snprintf(jk, sizeof(jk), "jack_%d", jf);
            draw_glow(bonus_x + 48, 330, 72, 255, 238, 96, 130);
            draw_tex(jk, (int)bonus_x, 282, 96, 96);
            draw_text(640, 210, "BONUS EXTRA DUCK!", {255, 238, 95, 255}, 4, true);
        }

        // 6. Particles & Floating Score Popups
        for (const auto& p : particles) {
            uint8_t a = (uint8_t)(255.0f * std::clamp(p.life / p.max_life, 0.0f, 1.0f));
            SDL_SetRenderDrawColor(ren, p.r, p.g, p.b, a);
            SDL_Rect pr{(int)p.x + shx, (int)p.y + shy, (int)p.size, (int)p.size};
            SDL_RenderFillRect(ren, &pr);
        }
        for (const auto& fl : floats) {
            draw_text((int)fl.x + shx, (int)fl.y + shy, fl.text, fl.col, 2, true);
        }

        // Smooth level transition fade-in
        if (fade_alpha > 0.01f) {
            SDL_SetRenderDrawColor(ren, 8, 6, 20, (uint8_t)(fade_alpha * 220.0f));
            SDL_Rect br{0, BOARD_Y, WIN_W, ROWS * TILE_H};
            SDL_RenderFillRect(ren, &br);
        }

        // 7. Top Bar (0..36): Eggs Left + Terraductile Danger Timer Bar
        SDL_SetRenderDrawColor(ren, 14, 12, 30, 255);
        SDL_Rect topb{0, 0, WIN_W, BOARD_Y}; SDL_RenderFillRect(ren, &topb);
        SDL_SetRenderDrawColor(ren, 232, 188, 68, 255);
        SDL_Rect tln{0, BOARD_Y - 2, WIN_W, 2}; SDL_RenderFillRect(ren, &tln);
        char hb[160];
        std::snprintf(hb, sizeof(hb), "EGGS LEFT: %d", eggs_left);
        draw_text(24, 9, hb, {135, 244, 255, 255}, 2);
        draw_text(270, 9, "TIMER:", {255, 224, 115, 255}, 2);
        SDL_SetRenderDrawColor(ren, 42, 22, 38, 255);
        SDL_Rect tbg{380, 8, 560, 18}; SDL_RenderFillRect(ren, &tbg);
        float tf = std::clamp(time_ticks / 64.0f, 0.0f, 1.0f);
        SDL_SetRenderDrawColor(ren, tf < 0.28f ? 245 : 74, tf < 0.28f ? 62 : 224, tf < 0.28f ? 62 : 148, 255);
        SDL_Rect tfill{380, 8, (int)(560.0f * tf), 18}; SDL_RenderFillRect(ren, &tfill);
        std::snprintf(hb, sizeof(hb), "HI: %06d", high_scores.empty() ? score : std::max(score, high_scores[0].score));
        draw_text(980, 9, hb, {255, 236, 120, 255}, 2);

        // 8. Bottom HUD (674..720): Score, Lives (duck icons), Level & Message
        const int hud_y = BOARD_Y + ROWS * TILE_H;
        SDL_SetRenderDrawColor(ren, 14, 12, 30, 255);
        SDL_Rect botb{0, hud_y, WIN_W, WIN_H - hud_y};
        SDL_RenderFillRect(ren, &botb);
        SDL_SetRenderDrawColor(ren, 232, 188, 68, 255);
        SDL_Rect bln{0, hud_y, WIN_W, 3}; SDL_RenderFillRect(ren, &bln);

        std::snprintf(hb, sizeof(hb), "SCORE: %06d   LV %02d", score, level);
        draw_text(20, hud_y + 8, hb, {248, 250, 255, 255}, 2);
        for (int i = 0; i < std::min(lives, 7); ++i)
            draw_tex("jack_0", 380 + i * 34, hud_y + 5, 28, 28);
        draw_text(640, hud_y + 8, status_msg, {255, 226, 112, 255}, 2);
        draw_text(640, hud_y + 34, "Move: Arrows/Stick | Shift Row: Fire+L/R or Z/X/L1/R1 | Tab/Select: Bestiary | P/Start: Pause | M: Music", {145, 165, 200, 255}, 1, true);

        // 9. Banner Overlays (Level Clear, Lethal Gaps Warning, Bestiary Guide, Paused, Name Entry, Game Over)
        if (show_guide) {
            draw_bestiary_overlay("PRESS TAB / SELECT / B / ESC TO RESUME GAME");
        } else if (state == QState::LEVEL_CLEAR) {
            draw_text(640, 310, "LEVEL CLEAR!", {255, 238, 96, 255}, 5, true);
        } else if (state == QState::LETHAL_WARN) {
            SDL_SetRenderDrawColor(ren, 20, 6, 14, 195);
            SDL_Rect r{180, 230, 920, 170}; SDL_RenderFillRect(ren, &r);
            draw_text(640, 264, "WARNING: LEVEL 12+", {255, 86, 86, 255}, 4, true);
            draw_text(640, 330, "GAPS ARE NOW LETHAL — DO NOT FALL IN!", {255, 234, 128, 255}, 2, true);
        } else if (paused) {
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 155);
            SDL_Rect r{0, BOARD_Y, WIN_W, ROWS * TILE_H}; SDL_RenderFillRect(ren, &r);
            draw_text(640, 280, "PAUSED", {255, 236, 110, 255}, 5, true);
            draw_text(640, 356, "PRESS SPACE / P / START TO RESUME  |  TAB / SELECT: BESTIARY", {224, 236, 255, 255}, 2, true);
        } else if (state == QState::NAME_ENTRY) {
            SDL_SetRenderDrawColor(ren, 8, 6, 22, 220);
            SDL_Rect r{210, 170, 860, 340}; SDL_RenderFillRect(ren, &r);
            SDL_SetRenderDrawColor(ren, 238, 194, 72, 255);
            SDL_RenderDrawRect(ren, &r);
            draw_text(640, 202, "NEW HIGH SCORE!", {255, 236, 98, 255}, 4, true);
            std::snprintf(hb, sizeof(hb), "SCORE: %06d", score);
            draw_text(640, 260, hb, {135, 244, 255, 255}, 3, true);
            static const char ALPH[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
            std::string disp = entry_name;
            if (disp.size() < 12 && (((int)(clock * 4.0f)) & 1) == 0) disp.push_back('_');
            draw_text(640, 326, disp.empty() ? "_" : disp, {255, 255, 255, 255}, 4, true);
            char gp[96];
            std::snprintf(gp, sizeof(gp), "GAMEPAD PICKER: [ %c ]  (UP/DN: Char | A/RIGHT: Add | B/LEFT: Del | START: Save)", ALPH[entry_char_idx]);
            draw_text(640, 412, "KEYBOARD: TYPE YOUR NAME & PRESS ENTER TO SAVE", {185, 228, 255, 255}, 2, true);
            draw_text(640, 452, gp, {165, 196, 230, 255}, 1, true);
        } else if (state == QState::GAME_OVER) {
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 180);
            SDL_Rect r{0, BOARD_Y, WIN_W, ROWS * TILE_H}; SDL_RenderFillRect(ren, &r);
            draw_text(640, 255, "GAME OVER", {255, 82, 82, 255}, 5, true);
            std::snprintf(hb, sizeof(hb), "FINAL SCORE: %06d   |   PRESS SPACE / FIRE TO PLAY AGAIN", score);
            draw_text(640, 345, hb, {242, 246, 255, 255}, 2, true);
        }

        SDL_RenderPresent(ren);
    }

    void shutdown() {
        audio.shutdown();
        for (auto* p : pads) SDL_GameControllerClose(p);
        if (tex_cover) SDL_DestroyTexture(tex_cover);
        if (tex_glow) SDL_DestroyTexture(tex_glow);
        for (auto& kv : tex) if (kv.second) SDL_DestroyTexture(kv.second);
        if (ren) SDL_DestroyRenderer(ren);
        if (win) SDL_DestroyWindow(win);
        SDL_Quit();
    }
};

int main(int argc, char** argv) {
    std::srand((unsigned)std::chrono::system_clock::now().time_since_epoch().count());
    std::string base = (argc > 1) ? argv[1] : ".";
    QuackUltimateApp app;
    if (!app.init(base)) {
        std::fprintf(stderr, "Failed to initialize Quack-A-Jack Ultimate from '%s'\n", base.c_str());
        return 1;
    }
    app.run();
    app.shutdown();
    return 0;
}
