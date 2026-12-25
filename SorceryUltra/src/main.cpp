// Sorcery Ultra — 32-Bit Collector's Edition (Standalone C++17 + Hardware-Accelerated SDL2)
// 100% authentic 1985 Sorcery gameplay (40 rooms, 17 items, 8 trapped apprentices, 15:22 timer,
// authentic flight gravity, solid doors opened by pushing into them, locked barriers & trapdoors,
// animated water/waterfalls/torches, and original Amstrad CPC music & SFX).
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
#include <unordered_set>
#include <vector>

using json = nlohmann::json;

static constexpr int WIN_W = 1280;
static constexpr int WIN_H = 800;
static constexpr int PLAY_H = 576; // 144 * 4
static constexpr int SCALE = 4;    // 320x144 -> 1280x576
static constexpr int RM_W = 320;
static constexpr int RM_H = 144;

// Exact 5 random starting rooms & spawn coords from &1D80 in SORCERY.BIN
struct StartLoc { int room; float x, y; };
static const StartLoc START_LOCS[5] = {
    {0, 128, 0},   // In the Village
    {24, 152, 0},  // Above the Chateau
    {29, 248, 32}, // In the Wastelands
    {15, 232, 56}, // Near the Palace
    {22, 128, 16}, // In the Tunnel
};

// Exact poison cauldron room pairs from &1C3C in SORCERY.BIN (indexed by same 0..4 seed)
static const int POISON_SETS[5][2] = {
    {22, 4}, {13, 33}, {19, 23}, {23, 27}, {19, 31}
};

// Exact Sanctuary pillar positions for the 8 rescued sorcerers (&1250..&126F)
static const int SANCTUARY_PILLARS[8][2] = {
    {8, 104}, {280, 104}, {40, 88}, {248, 88},
    {72, 72}, {216, 72}, {104, 56}, {184, 56}
};

struct Particle {
    float x, y, vx, vy, life, max_life, size;
    uint8_t r, g, b;
};

struct UEnemy {
    int idx = 0, base_sid = 0, behavior = 1;
    float x = 0, y = 0, vx = 0, vy = 0, think = 0;
};

struct UProj {
    float x = 0, y = 0, vx = 0, vy = 0;
    bool eight_way = false;
};

struct UFx {
    float x = 0, y = 0, t = 0;
    bool rescue = false;
};

struct AnimTileSpot {
    int tx = 0, ty = 0;
    int kind = 0; // 0=water, 1=waterfall, 2=torch
};

enum class UState { SPLASH, TITLE, PLAYING, GAME_OVER, VICTORY };

class SorceryUltraApp {
public:
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    std::vector<SDL_GameController*> pads;
    AudioMixer audio;
    std::string base_dir;

    SDL_Texture* tex_cover = nullptr;
    SDL_Texture* tex_guide = nullptr;
    SDL_Texture* tex_glow = nullptr;
    SDL_Texture* tex_room = nullptr;
    int cached_room_id = -1;
    std::unordered_map<std::string, SDL_Texture*> tex_bgs;
    std::unordered_map<int, SDL_Texture*> tex_spr;
    SDL_Texture* tex_water[4] = {};
    SDL_Texture* tex_waterfall[4] = {};
    SDL_Texture* tex_torch[2] = {};
    SDL_Texture* tex_cauldron[4] = {};

    json data;
    json rooms;
    std::vector<std::string> sorc_names;
    std::unordered_set<int> visited_rooms;

    UState state = UState::SPLASH;
    int cur_room = 0;
    int poison_rooms[2] = {-1, -1};
    float px = 128, py = 0, vx = 0, vy = 0;
    int facing = 0; // -1 left, 0 front, +1 right
    bool drowned = false;
    float anim_t = 0, clock = 0;
    int carried_id = 0;
    std::string carried_name;
    float energy = 99.0f;
    float time_left = 922.0f;
    int score = 0, rescued = 0;
    float door_cd = 0, dmg_cd = 0, msg_timer = 0, caul_cd = 0;
    bool cheat_inf_energy = false;
    bool show_guide = false;
    bool show_map = false;
    bool paused = false;
    bool classic_title_music = false;
    float fade_alpha = 0.0f;
    float shake_t = 0.0f, shake_mag = 0.0f;
    float firework_cd = 0.0f;
    int best_score = 0;
    std::string message;
    std::string game_over_reason = "GAME OVER";

    std::vector<UEnemy> enemies;
    std::vector<UProj> projs;
    std::vector<UFx> fxs;
    std::vector<Particle> particles;
    std::vector<Particle> ambient;
    std::vector<AnimTileSpot> anim_spots;

    // 2-phase classic door opening & entering animation
    bool in_door = false;
    int door_phase = 0; // 0 = opening (4-frame creak), 1 = entering (walk in)
    int door_target_room = 0, door_target_slot = 0, door_slot = 0, door_closed_sid = 0x31;
    float door_timer = 0, door_sx = 0, door_sy = 0, door_ex = 0, door_ey = 0;
    std::string door_side;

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
        std::vector<uint32_t> pxbuf(sz * sz);
        for (int y = 0; y < sz; ++y) {
            for (int x = 0; x < sz; ++x) {
                float dx = (x - 63.5f) / 63.5f;
                float dy = (y - 63.5f) / 63.5f;
                float d = std::sqrt(dx * dx + dy * dy);
                float v = std::max(0.0f, 1.0f - d);
                uint8_t a = (uint8_t)(std::pow(v, 2.2f) * 255.0f);
                pxbuf[y * sz + x] = ((uint32_t)a << 24) | 0x00FFFFFFu;
            }
        }
        tex_glow = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, sz, sz);
        SDL_UpdateTexture(tex_glow, nullptr, pxbuf.data(), sz * 4);
        SDL_SetTextureBlendMode(tex_glow, SDL_BLENDMODE_ADD);
    }

    void draw_glow(float cx, float cy, float radius, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        if (!tex_glow) return;
        SDL_SetTextureColorMod(tex_glow, r, g, b);
        SDL_SetTextureAlphaMod(tex_glow, a);
        SDL_Rect dst{(int)(cx - radius), (int)(cy - radius), (int)(radius * 2), (int)(radius * 2)};
        SDL_RenderCopy(ren, tex_glow, nullptr, &dst);
    }

    void draw_text(int x, int y, const std::string& s, SDL_Color col, int sc = 2, bool centered = false) {
        int tw = (int)s.size() * 8 * sc;
        if (centered) x -= tw / 2;
        SDL_SetRenderDrawColor(ren, 6, 4, 14, 210);
        for (size_t i = 0; i < s.size(); ++i) {
            int c = (unsigned char)s[i];
            if (c < 32 || c > 126) continue;
            const uint8_t* g = FONT8X8[c - 32];
            for (int gy = 0; gy < 8; ++gy) {
                if (!g[gy]) continue;
                for (int gx = 0; gx < 8; ++gx) {
                    if (g[gy] & (0x80 >> gx)) {
                        SDL_Rect sh{x + (int)i * 8 * sc + gx * sc + sc, y + gy * sc + sc, sc, sc};
                        SDL_RenderFillRect(ren, &sh);
                    }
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
                for (int gx = 0; gx < 8; ++gx) {
                    if (g[gy] & (0x80 >> gx)) {
                        SDL_Rect rc{x + (int)i * 8 * sc + gx * sc, y + gy * sc, sc, sc};
                        SDL_RenderFillRect(ren, &rc);
                    }
                }
            }
        }
    }

    bool init(const std::string& base) {
        base_dir = base;
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) return false;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        win = SDL_CreateWindow("Sorcery Ultra — 32-Bit Collector's Edition",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WIN_W, WIN_H,
            SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_RESIZABLE);
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        SDL_RenderSetLogicalSize(ren, WIN_W, WIN_H);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

        for (int i = 0; i < SDL_NumJoysticks(); ++i) {
            if (SDL_IsGameController(i)) pads.push_back(SDL_GameControllerOpen(i));
        }

        create_glow_texture();
        tex_cover = load_tex(base + "/assets/backgrounds/cover_ultra.png");
        tex_guide = load_tex(base + "/assets/backgrounds/play_guide.png");
        for (const char* b : {"sanctuary", "forest", "dungeon", "twilight", "wastelands", "waterfall", "stonehenge", "palace", "chateau"}) {
            tex_bgs[b] = load_tex(base + "/assets/backgrounds/bg_" + b + ".png");
        }
        char buf[256];
        for (int sid = 0; sid < 96; ++sid) {
            std::snprintf(buf, sizeof(buf), "%s/assets/sprites/spr_%02X.png", base.c_str(), sid);
            tex_spr[sid] = load_tex(buf);
        }
        for (int i = 0; i < 4; ++i) {
            std::snprintf(buf, sizeof(buf), "%s/assets/anim/water_%d.png", base.c_str(), i);
            tex_water[i] = load_tex(buf);
            std::snprintf(buf, sizeof(buf), "%s/assets/anim/waterfall_%d.png", base.c_str(), i);
            tex_waterfall[i] = load_tex(buf);
            std::snprintf(buf, sizeof(buf), "%s/assets/anim/cauldron_%d.png", base.c_str(), i);
            tex_cauldron[i] = load_tex(buf);
        }
        for (int i = 0; i < 2; ++i) {
            std::snprintf(buf, sizeof(buf), "%s/assets/anim/torch_%d.png", base.c_str(), i);
            tex_torch[i] = load_tex(buf);
        }

        const char* sfx[] = {
            "door_open","door_close","door_locked","item_pickup","unlock","magic_cast",
            "explosion","splash","cauldron_good","cauldron_poison","damage","rescue",
            "start_game","game_over","victory","title_music_cpc","title_music_cinematic","gameplay_music"
        };
        for (auto* n : sfx) audio.load_wav(n, base + "/assets/audio/" + n + ".wav");
        audio.init();
        load_high_scores();

        std::ifstream f(base + "/data/sorcery_data.json");
        if (!f) return false;
        f >> data;
        for (const auto& s : data["sorcerer_names"]) sorc_names.push_back(s.get<std::string>());

        for (int i = 0; i < 36; ++i) {
            ambient.push_back({(float)(std::rand() % WIN_W), (float)(std::rand() % PLAY_H),
                ((std::rand() % 40) - 20) * 0.4f, -6.0f - (std::rand() % 18),
                1.0f, 1.0f, 2.0f + (std::rand() % 3), 200, 235, 255});
        }

        show_splash();
        return true;
    }

    void load_room_tex(int rid) {
        if (cached_room_id == rid) return;
        cached_room_id = rid;
        if (tex_room) { SDL_DestroyTexture(tex_room); tex_room = nullptr; }
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s/assets/rooms/room_%02d.png", base_dir.c_str(), rid);
        tex_room = load_tex(buf);
    }

    void collect_anim_spots(const json& tiles_arr) {
        anim_spots.clear();
        if (!tiles_arr.is_array() || tiles_arr.size() < 720) return;
        for (int ty = 0; ty < 18; ++ty) {
            int tx = 0;
            while (tx < 40) {
                int tid = tiles_arr[ty * 40 + tx].get<int>();
                if (tid == 0x1E) { anim_spots.push_back({tx, ty, 0}); tx += 2; }
                else if (tid == 0x46) { anim_spots.push_back({tx, ty, 1}); tx += 2; }
                else if (tid == 0x6E) { anim_spots.push_back({tx, ty, 2}); tx += 2; }
                else tx += 1;
            }
        }
    }

    const char* bg_for_loc(int loc) const {
        if (loc == 14) return "sanctuary";
        if (loc == 0)  return "forest";
        if (loc == 6)  return "wastelands";
        if (loc == 8)  return "waterfall";
        if (loc == 9 || loc == 10) return "palace";
        if (loc >= 3 && loc <= 5)  return "chateau";
        if (loc == 16 || loc == 17) return "stonehenge";
        if (loc >= 11 && loc <= 13) return "dungeon";
        if (loc == 15) return "dungeon";
        return "twilight";
    }

    int room_tile(int c, int r) const {
        if (c < 0 || c >= 40 || r < 0 || r >= 18) return 0x80;
        return rooms[cur_room]["tiles"][r * 40 + c].get<int>();
    }

    // Exact classification from &0EB4 in SORCERY.BIN
    bool is_solid_tile(int tid) const {
        if (tid == 0 || tid >= 0xDF) return false;
        if (tid == 0x1E || tid == 0x1F || tid == 0x46 || tid == 0x47 || tid == 0x6E || tid == 0x6F) return false;
        return true;
    }

    static bool rects_overlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
        return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
    }

    // Authentic solid collision: tiles + solid doors (&1D27) + solid cauldrons (&1D33) + solid barriers/trapdoors (&1D3C/&1D45)
    bool collides_solid(float x, float y) const {
        float rx = x + 4.0f, ry = y + 3.0f, rw = 16.0f, rh = 18.0f;
        int c0 = (int)std::floor(rx / 8.0f), c1 = (int)std::floor((rx + rw) / 8.0f);
        int r0 = (int)std::floor(ry / 8.0f), r1 = (int)std::floor((ry + rh) / 8.0f);
        for (int r = r0; r <= r1; ++r)
            for (int c = c0; c <= c1; ++c)
                if (is_solid_tile(room_tile(c, r))) return true;

        const auto& rm = rooms[cur_room];
        // Solid doors until pushed open (&0F53 / &0F92)
        for (const auto& d : rm["doors"]) {
            if (rects_overlap(rx, ry, rw, rh, d.value("x", 0.0f), d.value("y", 0.0f), 24.0f, 24.0f))
                return true;
        }
        // Solid cauldrons (top 8px passable, bottom 16px solid so you can sit on the rim)
        for (const auto& c : rm["cauldrons"]) {
            if (rects_overlap(rx, ry, rw, rh, c.value("x", 0.0f), c.value("y", 0.0f) + 8.0f, 24.0f, 16.0f))
                return true;
        }
        // Solid barriers (center 8x24 vertical bar) & trapdoors (bottom 24x8 floor)
        for (const auto& obs : rm["obstacles"]) {
            if (obs.value("opened", false)) continue;
            float ox = obs.value("x", 0.0f), oy = obs.value("y", 0.0f);
            bool is_bar = (obs.value("kind", std::string("barrier")) == "barrier");
            if (is_bar) {
                if (rects_overlap(rx, ry, rw, rh, ox + 8.0f, oy, 8.0f, 24.0f)) return true;
            } else {
                if (rects_overlap(rx, ry, rw, rh, ox, oy + 16.0f, 24.0f, 8.0f)) return true;
            }
        }
        return false;
    }

    void find_safe_spawn(float dx, float dy, float& outx, float& outy) const {
        float cx = std::clamp(dx, 0.0f, (float)(RM_W - 24));
        float cy = std::clamp(dy, 0.0f, (float)(RM_H - 24));
        if (!collides_solid(cx, cy)) { outx = cx; outy = cy; return; }
        for (int rad = 8; rad < 160; rad += 8) {
            for (int sy : {-rad, 0, rad}) {
                for (int sx : {-rad, 0, rad}) {
                    float tx = std::clamp(cx + sx, 0.0f, (float)(RM_W - 24));
                    float ty = std::clamp(cy + sy, 0.0f, (float)(RM_H - 24));
                    if (!collides_solid(tx, ty)) { outx = tx; outy = ty; return; }
                }
            }
        }
        outx = cx; outy = cy;
    }

    void load_high_scores() {
        std::ifstream f(base_dir + "/scores.json");
        if (!f) return;
        try {
            json j; f >> j;
            best_score = j.value("best_score", 0);
        } catch (...) {}
    }

    void save_high_scores() {
        if (score > best_score) best_score = score;
        json j;
        j["best_score"] = best_score;
        j["last_score"] = score;
        j["last_rescued"] = rescued;
        std::ofstream f(base_dir + "/scores.json");
        if (f) f << j.dump(2);
    }

    void trigger_shake(float dur, float mag) {
        if (dur > shake_t) shake_t = dur;
        if (mag > shake_mag) shake_mag = mag;
    }

    void set_msg(const std::string& m, float d = 2.6f) { message = m; msg_timer = d; }

    void spawn_burst(float wx, float wy, uint8_t r, uint8_t g, uint8_t b, int n) {
        for (int i = 0; i < n; ++i) {
            float a = (std::rand() % 628) * 0.01f;
            float sp = 45.0f + (std::rand() % 140);
            particles.push_back({wx, wy, std::cos(a)*sp, std::sin(a)*sp, 0.55f, 0.55f, 3.0f + (std::rand() % 4), r, g, b});
        }
    }

    void play_title_music() {
        if (classic_title_music) audio.play("title_music_cpc", 1.0f, 0.55f, true, true);
        else audio.play("title_music_cinematic", 1.0f, 0.65f, true, true);
    }

    void show_splash() {
        state = UState::SPLASH;
        play_title_music();
    }

    void show_title() {
        state = UState::TITLE;
        in_door = false;
        load_room_tex(40);
        if (data.contains("title_screen_tiles")) collect_anim_spots(data["title_screen_tiles"]);
        play_title_music();
    }

    void enter_room(int rid, float sx, float sy) {
        cur_room = std::clamp(rid, 0, (int)rooms.size() - 1);
        load_room_tex(cur_room);
        collect_anim_spots(rooms[cur_room]["tiles"]);
        find_safe_spawn(sx, sy, px, py);
        vx = vy = 0; door_cd = 0.35f; fade_alpha = 1.0f;
        projs.clear(); fxs.clear(); enemies.clear(); particles.clear();
        if (visited_rooms.find(cur_room) == visited_rooms.end()) {
            visited_rooms.insert(cur_room);
            score += 500;
        }
        const auto& rm = rooms[cur_room];
        for (size_t i = 0; i < rm["enemies"].size(); ++i) {
            const auto& e = rm["enemies"][i];
            if (e.value("dead", false)) continue;
            int beh = e.value("behavior_type", 1);
            enemies.push_back({(int)i, e.value("sprite_id", 0), beh,
                e.value("x", 0.0f), e.value("y", 0.0f), ((std::rand() & 1) ? 28.0f : -28.0f), 0.0f, 0.4f + (std::rand() % 80) * 0.01f});
        }
    }

    void start_new_game() {
        audio.stop_music();
        audio.play("start_game");
        audio.play("gameplay_music", 1.0f, 0.34f, true, true);
        state = UState::PLAYING;
        show_map = false; show_guide = false; paused = false;
        rooms = data["rooms"];
        visited_rooms.clear();
        int si = std::rand() % 5;
        poison_rooms[0] = POISON_SETS[si][0];
        poison_rooms[1] = POISON_SETS[si][1];
        for (int pid : poison_rooms)
            for (auto& c : rooms[pid]["cauldrons"]) c["is_poison"] = true;
        carried_id = 0; carried_name.clear();
        energy = 99.0f; time_left = 922.0f; score = 0; rescued = 0;
        in_door = false; drowned = false; facing = 0;
        set_msg("Hold UP to fly! Push into doors to open them.", 4.0f);
        enter_room(START_LOCS[si].room, START_LOCS[si].x, START_LOCS[si].y);
    }

    void trigger_game_over(const std::string& reason, bool play_dirge = true) {
        game_over_reason = reason;
        state = UState::GAME_OVER;
        audio.stop_music();
        save_high_scores();
        if (play_dirge) audio.play("game_over");
    }

    void kill_enemy(UEnemy& e) {
        rooms[cur_room]["enemies"][e.idx]["dead"] = true;
        score += 1000;
        audio.play("explosion");
        trigger_shake(0.18f, 7.0f);
        fxs.push_back({e.x, e.y, 0.0f, false});
        spawn_burst((e.x + 12) * SCALE, (e.y + 12) * SCALE, 255, 165, 55, 22);
        set_msg("Destroyed " + rooms[cur_room]["enemies"][e.idx].value("name", std::string("Enemy")) + "! (+1000)");
    }

    void handle_action() {
        if (in_door) return;
        auto& rm = rooms[cur_room];
        float pcx = px + 12.0f, pcy = py + 12.0f;

        // 1. Check melee item-vs-enemy counter (consumes carried counter item)
        int ct = (carried_id == 0x2D) ? 1 : (carried_id == 0x41 ? 2 : (carried_id == 0x2C ? 3 : 0));
        if (ct != 0) {
            for (auto& e : enemies) {
                if (rooms[cur_room]["enemies"][e.idx].value("dead", false)) continue;
                if (e.behavior == ct && std::hypot(pcx - (e.x + 12), pcy - (e.y + 12)) < 28.0f) {
                    carried_id = 0; carried_name.clear();
                    kill_enemy(e);
                    return;
                }
            }
        }

        // 2. Check item pickup / swap
        for (auto& it : rm["items"]) {
            int sid = it.value("sprite_id", 0);
            if (sid == 0 || it.value("taken", false)) continue;
            if (std::hypot(pcx - (it.value("x", 0.0f) + 12), pcy - (it.value("y", 0.0f) + 12)) < 22.0f) {
                if (!it.value("picked_before", false)) {
                    it["picked_before"] = true;
                    score += 250;
                }
                int old_id = carried_id;
                std::string old_name = carried_name;
                carried_id = sid;
                carried_name = it.value("name", std::string("Item"));
                it["sprite_id"] = old_id;
                it["name"] = old_name;
                it["taken"] = (old_id == 0);
                audio.play("item_pickup");
                spawn_burst(pcx * SCALE, pcy * SCALE, 120, 235, 255, 14);
                set_msg("Picked up " + carried_name);
                return;
            }
        }

        // 3. Check spell items (Shooting Star = 8-way, Sack of Spells = 4-way)
        if (carried_id == 0x37 || carried_id == 0x46) {
            bool eight = (carried_id == 0x37);
            audio.play("magic_cast");
            trigger_shake(0.16f, 6.0f);
            const float dirs[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{0.707f,0.707f},{-0.707f,0.707f},{0.707f,-0.707f},{-0.707f,-0.707f}};
            for (int i = 0; i < (eight ? 8 : 4); ++i)
                projs.push_back({pcx, pcy, dirs[i][0] * 145.0f, dirs[i][1] * 145.0f, eight});
            spawn_burst(pcx * SCALE, pcy * SCALE, 255, 240, 120, 20);
            set_msg(eight ? "Cast Shooting Star!" : "Cast Sack of Spells!");
            carried_id = 0; carried_name.clear();
            return;
        }
    }

    void run() {
        bool quit = false;
        auto prev = std::chrono::steady_clock::now();
        while (!quit) {
            auto now = std::chrono::steady_clock::now();
            float dt = std::min(0.05f, std::chrono::duration<float>(now - prev).count());
            prev = now;

            bool pressed_fire = false;
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) quit = true;
                else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                    auto k = ev.key.keysym.sym;
                    if (show_guide) {
                        if (k == SDLK_g || k == SDLK_h || k == SDLK_ESCAPE || k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_KP_ENTER)
                            show_guide = false;
                        else if (k == SDLK_TAB || k == SDLK_v)
                            { show_guide = false; if (state == UState::PLAYING) show_map = true; }
                        continue;
                    }
                    if (show_map) {
                        if (k == SDLK_TAB || k == SDLK_v || k == SDLK_ESCAPE || k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_KP_ENTER)
                            show_map = false;
                        else if (k == SDLK_g || k == SDLK_h)
                            { show_map = false; show_guide = true; }
                        continue;
                    }
                    if (paused) {
                        if (k == SDLK_p || k == SDLK_DELETE || k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE)
                            paused = false;
                        else if (k == SDLK_g || k == SDLK_h)
                            { paused = false; show_guide = true; }
                        else if (k == SDLK_TAB || k == SDLK_v)
                            { paused = false; show_map = true; }
                        continue;
                    }
                    if (k == SDLK_g || k == SDLK_h) {
                        if (state == UState::PLAYING || state == UState::TITLE) show_guide = true;
                    } else if ((k == SDLK_TAB || k == SDLK_v) && state == UState::PLAYING) {
                        show_map = true;
                    } else if ((k == SDLK_p || k == SDLK_DELETE) && state == UState::PLAYING) {
                        paused = true;
                    } else if (k == SDLK_ESCAPE || k == SDLK_q) {
                        if (state == UState::SPLASH || state == UState::TITLE) quit = true;
                        else show_title();
                    } else if (k == SDLK_F11) {
                        uint32_t fl = SDL_GetWindowFlags(win);
                        SDL_SetWindowFullscreen(win, (fl & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    } else if (k == SDLK_F8) {
                        cheat_inf_energy = !cheat_inf_energy;
                        if (cheat_inf_energy) energy = 99.0f;
                    } else if (k == SDLK_F9) {
                        for (auto& rm : rooms) {
                            for (auto& obs : rm["obstacles"]) obs["opened"] = true;
                            for (auto& d : rm["doors"]) d["lock_type"] = 0;
                        }
                    } else if (k == SDLK_c && (state == UState::SPLASH || state == UState::TITLE)) {
                        classic_title_music = !classic_title_music;
                        if (!audio.muted.load()) play_title_music();
                    } else if (k == SDLK_m) {
                        bool m = !audio.muted.load(); audio.muted.store(m);
                        if (m) audio.stop_music();
                        else if (state == UState::SPLASH || state == UState::TITLE) play_title_music();
                        else if (state == UState::PLAYING) audio.play("gameplay_music", 1.0f, 0.34f, true, true);
                    } else if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_z || k == SDLK_LCTRL || k == SDLK_RCTRL) {
                        pressed_fire = true;
                    }
                } else if (ev.type == SDL_CONTROLLERDEVICEADDED) {
                    if (SDL_IsGameController(ev.cdevice.which)) {
                        if (auto* p = SDL_GameControllerOpen(ev.cdevice.which)) pads.push_back(p);
                    }
                } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED) {
                    for (auto it = pads.begin(); it != pads.end(); ++it) {
                        if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(*it)) == ev.cdevice.which) {
                            SDL_GameControllerClose(*it);
                            pads.erase(it);
                            break;
                        }
                    }
                } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
                    auto b = ev.cbutton.button;
                    bool is_guide_btn = (b == SDL_CONTROLLER_BUTTON_BACK || b == SDL_CONTROLLER_BUTTON_GUIDE);
                    if (show_guide) {
                        if (is_guide_btn || b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_B || b == SDL_CONTROLLER_BUTTON_X || b == SDL_CONTROLLER_BUTTON_Y || b == SDL_CONTROLLER_BUTTON_START)
                            show_guide = false;
                        continue;
                    }
                    if (paused) {
                        if (b == SDL_CONTROLLER_BUTTON_START || b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_B)
                            paused = false;
                        else if (is_guide_btn)
                            { paused = false; show_guide = true; }
                        continue;
                    }
                    if (is_guide_btn && (state == UState::PLAYING || state == UState::TITLE))
                        show_guide = true;
                    else if (b == SDL_CONTROLLER_BUTTON_START && state == UState::PLAYING)
                        paused = true;
                    else if (b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_B || b == SDL_CONTROLLER_BUTTON_X || b == SDL_CONTROLLER_BUTTON_Y || b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER || b == SDL_CONTROLLER_BUTTON_START)
                        pressed_fire = true;
                    else if (b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER && state != UState::SPLASH)
                        show_title();
                }
            }

            // Read live directional input (Left/Right + UP thrust; gravity always pulls down when UP is released!)
            const uint8_t* ks = SDL_GetKeyboardState(nullptr);
            float ix = (ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D] ? 1.0f : 0.0f) - (ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A] ? 1.0f : 0.0f);
            bool thrust_up = (ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W]) != 0;
            for (auto* pad : pads) {
                int ax = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
                int ay = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || ax < -10000) ix = -1.0f;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || ax > 10000) ix = 1.0f;
                if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) || ay < -10000) thrust_up = true;
            }

            update(dt, ix, thrust_up, pressed_fire);
            render();
        }
    }

    void update(float dt, float ix, bool thrust_up, bool pressed_fire) {
        if (show_guide || show_map || paused) return;

        clock += dt;
        anim_t += dt * 8.0f;
        if (fade_alpha > 0.0f) fade_alpha = std::max(0.0f, fade_alpha - dt * 3.8f);
        if (shake_t > 0.0f) { shake_t = std::max(0.0f, shake_t - dt); if (shake_t <= 0.0f) shake_mag = 0.0f; }
        if (msg_timer > 0) { msg_timer -= dt; if (msg_timer <= 0) message.clear(); }

        for (auto& a : ambient) {
            a.x += a.vx * dt; a.y += a.vy * dt;
            if (a.y < -8) { a.y = PLAY_H + 8; a.x = (float)(std::rand() % WIN_W); }
            if (a.x < 0) a.x += WIN_W; else if (a.x >= WIN_W) a.x -= WIN_W;
        }
        for (int i = (int)particles.size() - 1; i >= 0; --i) {
            auto& p = particles[i];
            p.x += p.vx * dt; p.y += p.vy * dt; p.vx *= 0.94f; p.vy *= 0.94f; p.life -= dt;
            if (p.life <= 0) particles.erase(particles.begin() + i);
        }

        if (show_guide && tex_guide) {
            SDL_Rect r{0, 0, WIN_W, WIN_H};
            SDL_RenderCopy(ren, tex_guide, nullptr, &r);
            SDL_RenderPresent(ren);
            return;
        }

        if (show_map && state == UState::PLAYING) {
            SDL_SetRenderDrawColor(ren, 12, 10, 26, 255);
            SDL_RenderClear(ren);
            draw_text(640, 24, "SORCERY ULTRA  -  40-ROOM WORLD MAP", {255, 232, 118, 255}, 3, true);
            char mb[128];
            std::snprintf(mb, sizeof(mb), "EXPLORED: %d/40   |   APPRENTICES RESCUED: %d/8   |   TAB/ESC: RESUME   |   G: PLAY GUIDE",
                (int)visited_rooms.size(), rescued);
            draw_text(640, 62, mb, {182, 214, 248, 255}, 2, true);
            // 8 columns x 5 rows grid of all 40 rooms
            for (int r = 0; r < 40 && r < (int)rooms.size(); ++r) {
                int col = r % 8, row = r / 8;
                int rx = 36 + col * 152, ry = 104 + row * 124;
                bool vis = visited_rooms.count(r) > 0;
                bool cur = (r == cur_room);
                bool has_sorc = !rooms[r]["sorcerer"].is_null() && !rooms[r]["sorcerer"].value("rescued", false);
                SDL_SetRenderDrawColor(ren, cur ? 68 : (vis ? 34 : 20), cur ? 54 : (vis ? 32 : 18), cur ? 116 : (vis ? 66 : 38), 255);
                SDL_Rect cell{rx, ry, 140, 110};
                SDL_RenderFillRect(ren, &cell);
                SDL_SetRenderDrawColor(ren, cur ? 255 : (has_sorc ? 96 : (vis ? 110 : 52)), cur ? 220 : (has_sorc ? 238 : (vis ? 128 : 50)), cur ? 72 : (has_sorc ? 148 : (vis ? 186 : 82)), 255);
                SDL_RenderDrawRect(ren, &cell);
                if (cur) { SDL_Rect cell2{rx + 1, ry + 1, 138, 108}; SDL_RenderDrawRect(ren, &cell2); }
                std::snprintf(mb, sizeof(mb), "RM %02d", r);
                draw_text(rx + 10, ry + 10, mb, cur ? SDL_Color{255, 238, 110, 255} : (vis ? SDL_Color{224, 236, 255, 255} : SDL_Color{110, 120, 152, 255}), 2);
                std::string loc = rooms[r].value("location_name", std::string(""));
                if (loc.rfind("In the ", 0) == 0) loc = loc.substr(7);
                else if (loc.rfind("At the ", 0) == 0) loc = loc.substr(7);
                else if (loc.rfind("At ", 0) == 0) loc = loc.substr(3);
                else if (loc.rfind("Near the ", 0) == 0) loc = loc.substr(9);
                else if (loc.rfind("Near ", 0) == 0) loc = loc.substr(5);
                else if (loc.rfind("Above the ", 0) == 0) loc = loc.substr(10);
                else if (loc.rfind("Outside the ", 0) == 0) loc = loc.substr(12);
                if (loc.size() > 14) loc = loc.substr(0, 14);
                draw_text(rx + 10, ry + 38, loc, vis ? SDL_Color{176, 206, 240, 255} : SDL_Color{82, 90, 118, 255}, 1);
                if (has_sorc) draw_text(rx + 10, ry + 62, "* APPRENTICE", {128, 248, 168, 255}, 1);
                if (r == 28) draw_text(rx + 10, ry + 80, "* SANCTUARY", {255, 224, 110, 255}, 1);
                if (cur) draw_text(rx + 10, ry + 86, ">> YOU ARE HERE", {255, 236, 115, 255}, 1);
            }
            draw_text(640, 744, "GOLD: Current Room   |   GREEN: Trapped Apprentice   |   BRIGHT: Explored   |   DARK: Unvisited", {175, 198, 232, 255}, 2, true);
            SDL_RenderPresent(ren);
            return;
        }

        if (state == UState::SPLASH) { if (pressed_fire) show_title(); return; }
        if (state == UState::VICTORY) {
            firework_cd -= dt;
            if (firework_cd <= 0.0f) {
                firework_cd = 0.42f;
                float fx = 140.0f + (float)(std::rand() % 1000);
                float fy = 70.0f + (float)(std::rand() % 230);
                static const uint8_t pals[4][3] = {{255,232,96}, {110,238,255}, {236,138,255}, {128,255,168}};
                const auto& c = pals[std::rand() % 4];
                spawn_burst(fx, fy, c[0], c[1], c[2], 26);
            }
            if (pressed_fire) start_new_game();
            return;
        }
        if (state == UState::TITLE || state == UState::GAME_OVER) {
            if (pressed_fire) start_new_game();
            return;
        }

        // Classic 2-phase creaking door opening & wizard walk-through animation
        if (in_door) {
            door_timer += dt;
            if (door_phase == 0) {
                if (door_timer >= 0.30f) {
                    door_phase = 1;
                    door_timer = 0.0f;
                }
            } else {
                float t = std::clamp(door_timer / 0.22f, 0.0f, 1.0f);
                px = door_sx + (door_ex - door_sx) * t;
                py = door_sy + (door_ey - door_sy) * t;
                if (t >= 1.0f) {
                    in_door = false;
                    audio.play("door_close");
                    float nx = 120, ny = 64;
                    int tr = std::clamp(door_target_room, 0, (int)rooms.size() - 1);
                    for (const auto& d : rooms[tr]["doors"]) {
                        if (d.value("slot", -1) == door_target_slot) {
                            float off = (d.value("side", std::string("left")) == "left") ? 26.0f : -26.0f;
                            nx = std::clamp(d.value("x", 120.0f) + off, 0.0f, 296.0f);
                            ny = d.value("y", 64.0f);
                            break;
                        }
                    }
                    enter_room(tr, nx, ny);
                }
            }
            return;
        }

        if (door_cd > 0) door_cd -= dt;
        if (dmg_cd > 0) dmg_cd -= dt;
        if (caul_cd > 0) caul_cd -= dt;
        time_left = std::max(0.0f, time_left - dt);
        if (time_left <= 0.0f) { trigger_game_over("YOUR LUCK AND TIME RAN OUT!"); return; }
        if (pressed_fire) handle_action();

        // Authentic Sorcery flight & constant downward gravity (&0F2F / &0FBE):
        // Hold UP to rise; release UP and gravity continuously pulls the Sorcerer downward!
        if (ix < 0) facing = -1; else if (ix > 0) facing = 1; else facing = 0;
        float target_vx = ix * 84.0f;
        float target_vy = thrust_up ? -66.0f : 64.0f;
        vx += (target_vx - vx) * std::clamp(dt * 10.0f, 0.0f, 1.0f);
        vy += (target_vy - vy) * std::clamp(dt * 11.0f, 0.0f, 1.0f);

        float nx = std::clamp(px + vx * dt, 0.0f, (float)(RM_W - 24));
        if (!collides_solid(nx, py)) px = nx; else vx = 0;
        float ny = std::clamp(py + vy * dt, 0.0f, (float)(RM_H - 24));
        if (!collides_solid(px, ny)) py = ny; else vy = 0;

        // Subtle magic trail when flying upward or horizontally
        if ((thrust_up || std::fabs(vx) > 25.0f) && (std::rand() % 4) == 0) {
            particles.push_back({(px + 12) * SCALE, (py + 18) * SCALE, -vx * 0.35f, 16.0f, 0.35f, 0.35f, 3.0f, 150, 225, 255});
        }

        float pcx = px + 12.0f, pcy = py + 12.0f;

        if (cheat_inf_energy) energy = 99.0f;

        // River water drowning check (tiles 0x1E..0x1F from &0EB4 / &0FD1)
        int foot_tx = std::clamp((int)(pcx / 8.0f), 0, 39);
        int foot_ty = std::clamp((int)((py + 22.0f) / 8.0f), 0, 17);
        int foot_tid = room_tile(foot_tx, foot_ty);
        if (!cheat_inf_energy && (foot_tid == 0x1E || foot_tid == 0x1F)) {
            drowned = true;
            audio.play("splash");
            spawn_burst(pcx * SCALE, (py + 20) * SCALE, 110, 210, 255, 24);
            trigger_game_over("YOU HAVE DROWNED IN THE RIVER!", false);
            return;
        }

        // Burning torch flame damage (tiles 0x6E..0x6F from &1065..&1084)
        int mid_tx = std::clamp((int)(pcx / 8.0f), 0, 39);
        int mid_ty = std::clamp((int)(pcy / 8.0f), 0, 17);
        int mid_tid = room_tile(mid_tx, mid_ty);
        if (!cheat_inf_energy && (mid_tid == 0x6E || mid_tid == 0x6F) && dmg_cd <= 0.0f) {
            energy = std::max(0.0f, energy - 3.0f);
            dmg_cd = 0.35f;
            audio.play("damage");
            spawn_burst(pcx * SCALE, pcy * SCALE, 255, 160, 50, 12);
            set_msg("Burned by torch flame!");
            if (energy <= 0.0f) { trigger_game_over("YOU HAVE RUN OUT OF ENERGY!"); return; }
        }

        // Update enemies
        for (auto& e : enemies) {
            if (rooms[cur_room]["enemies"][e.idx].value("dead", false)) continue;
            e.think -= dt;
            if (e.think <= 0.0f) {
                e.think = 0.5f + (std::rand() % 80) * 0.01f;
                float dx = pcx - (e.x + 12.0f), dy = pcy - (e.y + 12.0f);
                float d = std::max(1.0f, std::hypot(dx, dy));
                if (e.behavior == 1) { e.vx = (dx / d) * 42.0f; e.vy = (dy / d) * 42.0f; }
                else if (e.behavior == 2) { e.vx = (dx >= 0 ? 34.0f : -34.0f); e.vy = (dy / d) * 16.0f; }
                else { e.vx = (dx / d) * 36.0f; e.vy = (dy / d) * 36.0f; }
            }
            float enx = e.x + e.vx * dt;
            if (enx >= 0 && enx <= RM_W - 24 && !collides_solid(enx, e.y)) e.x = enx;
            else e.vx = -e.vx;
            float eny = e.y + e.vy * dt;
            if (eny >= 0 && eny <= RM_H - 24 && !collides_solid(e.x, eny)) e.y = eny;
            else e.vy = -e.vy;

            if (!cheat_inf_energy && dmg_cd <= 0.0f && std::hypot(pcx - (e.x + 12), pcy - (e.y + 12)) < 16.0f) {
                energy = std::max(0.0f, energy - 8.0f);
                dmg_cd = 0.55f;
                audio.play("damage");
                trigger_shake(0.22f, 8.0f);
                spawn_burst(pcx * SCALE, pcy * SCALE, 255, 80, 95, 16);
                set_msg("Hit by " + rooms[cur_room]["enemies"][e.idx].value("name", std::string("Enemy")) + "! (-8 Energy)");
                if (energy <= 0.0f) { trigger_game_over("YOU HAVE RUN OUT OF ENERGY!"); return; }
            }
        }

        // Piercing spell projectiles
        for (int i = (int)projs.size() - 1; i >= 0; --i) {
            auto& p = projs[i];
            p.x += p.vx * dt; p.y += p.vy * dt;
            if (p.x < -8 || p.x > RM_W + 8 || p.y < -8 || p.y > RM_H + 8) { projs.erase(projs.begin() + i); continue; }
            for (auto& e : enemies) {
                if (rooms[cur_room]["enemies"][e.idx].value("dead", false)) continue;
                if (std::hypot(p.x - (e.x + 12), p.y - (e.y + 12)) < 22.0f) kill_enemy(e);
            }
        }

        // Explosions & ascending spinning rescue stars (shoot straight up to the top of the screen!)
        for (int i = (int)fxs.size() - 1; i >= 0; --i) {
            if (fxs[i].rescue) {
                fxs[i].t += dt * 16.0f;
                fxs[i].y -= 135.0f * dt;
                if ((std::rand() % 2) == 0) {
                    particles.push_back({(fxs[i].x + 12.0f + ((std::rand() % 9) - 4)) * SCALE,
                        (fxs[i].y + 18.0f) * SCALE, ((std::rand() % 30) - 15) * 1.2f, 28.0f,
                        0.45f, 0.45f, 3.0f + (std::rand() % 3), 255, 238, 105});
                }
                if (fxs[i].y < -24.0f) fxs.erase(fxs.begin() + i);
            } else {
                fxs[i].t += dt * 10.0f;
                if ((int)fxs[i].t >= 4) fxs.erase(fxs.begin() + i);
            }
        }

        auto& rm = rooms[cur_room];

        // Authentic Amstrad CPC automatic door opening (&0F40..&0FBE & &1332):
        // Pushing Left into a left door or Right into a right door opens it automatically (no Fire button needed).
        if (door_cd <= 0.0f && (ix < -0.1f || ix > 0.1f)) {
            for (auto& d : rm["doors"]) {
                std::string side = d.value("side", std::string("left"));
                bool pushing_in = (side == "left" && ix < -0.1f) || (side == "right" && ix > 0.1f);
                if (!pushing_in) continue;
                float dx = d.value("x", 0.0f), dy = d.value("y", 0.0f);
                float probe_x = (side == "left") ? (px + 4.0f - 4.0f) : (px + 4.0f);
                bool touching = rects_overlap(probe_x, py + 3.0f, 20.0f, 18.0f, dx, dy, 24.0f, 24.0f);
                if (touching && std::fabs(pcy - (dy + 12.0f)) < 14.0f) {
                    int lock = d.value("lock_type", 0);
                    if (lock == 1 && carried_id != 0x3B) {
                        audio.play("door_locked");
                        set_msg("Locked! Requires Coat of Arms.");
                        door_cd = 0.6f;
                        break;
                    } else if (lock == 2 && carried_id != 0x2B) {
                        audio.play("door_locked");
                        set_msg("Locked! Requires Fleur de Lys.");
                        door_cd = 0.6f;
                        break;
                    }
                    if (lock > 0) {
                        d["lock_type"] = 0;
                        audio.play("unlock");
                        spawn_burst((dx + 12) * SCALE, (dy + 12) * SCALE, 255, 225, 95, 18);
                        set_msg("Unlocked door!");
                    }
                    in_door = true;
                    door_phase = 0;
                    door_timer = 0.0f;
                    door_target_room = d.value("target_room", 0);
                    door_target_slot = d.value("target_door_slot", 0);
                    door_slot = d.value("slot", 0);
                    door_side = side;
                    door_closed_sid = (door_side == "left") ? 0x31 : 0x35;
                    facing = (door_side == "left") ? -1 : 1;
                    door_sx = px; door_sy = py;
                    door_ex = dx; door_ey = dy;
                    audio.play("door_open");
                    return;
                }
            }
        }

        // Subtle rising ember sparks from burning torches in the current room
        for (const auto& sp : anim_spots) {
            if (sp.kind == 2 && (std::rand() % 14) == 0) {
                float tx = (sp.tx * 8 + 4 + (std::rand() % 9)) * SCALE;
                float ty = (sp.ty * 8 + 2) * SCALE;
                particles.push_back({tx, ty, ((std::rand() % 24) - 12) * 1.4f, -38.0f - (std::rand() % 32),
                    0.65f, 0.65f, 2.0f + (std::rand() % 3), 255, (uint8_t)(165 + (std::rand() % 75)), 55});
            }
        }

        // Cauldrons (Good refills energy smoothly, Poisoned drains energy! Continuous bubbling particles)
        for (const auto& c : rm["cauldrons"]) {
            float cx = c.value("x", 0.0f), cy = c.value("y", 0.0f);
            if ((std::rand() % 10) == 0) {
                float bx = (cx + 6.0f + (std::rand() % 13)) * SCALE;
                float by = (cy + 8.0f) * SCALE;
                particles.push_back({bx, by, ((std::rand() % 20) - 10) * 1.2f, -32.0f - (std::rand() % 28),
                    0.75f, 0.75f, 3.0f + (std::rand() % 4), 120, 250, 232});
            }
            if (std::hypot(pcx - (cx + 12.0f), pcy - cy) < 20.0f) {
                if (c.value("is_poison", false)) {
                    if (!cheat_inf_energy) {
                        energy = std::max(0.0f, energy - dt * 28.0f);
                        if (caul_cd <= 0.0f) {
                            audio.play("cauldron_poison"); caul_cd = 0.22f;
                            spawn_burst(pcx * SCALE, pcy * SCALE, 120, 255, 80, 6);
                        }
                        set_msg("POISONED CAULDRON! Draining energy!", 0.5f);
                        if (energy <= 0.0f) { trigger_game_over("YOU HAVE RUN OUT OF ENERGY!"); return; }
                    }
                } else {
                    if (energy < 99.0f && caul_cd <= 0.0f) {
                        audio.play("cauldron_good"); caul_cd = 0.20f;
                        spawn_burst(pcx * SCALE, pcy * SCALE, 100, 240, 255, 6);
                    }
                    energy = std::min(99.0f, energy + dt * 32.0f);
                }
            }
        }

        // Barriers & Trapdoors (locked bars blocking items/alcoves!)
        for (auto& obs : rm["obstacles"]) {
            if (obs.value("opened", false)) continue;
            float ox = obs.value("x", 0.0f), oy = obs.value("y", 0.0f);
            if (std::hypot(pcx - (ox + 12.0f), pcy - (oy + 12.0f)) < 26.0f) {
                int req_id = obs.value("required_item_id", -1);
                std::string req_name = obs.value("required_item_name", std::string("Item"));
                if (carried_id == req_id) {
                    obs["opened"] = true;
                    carried_id = 0; carried_name.clear();
                    audio.play("unlock");
                    spawn_burst((ox + 12) * SCALE, (oy + 12) * SCALE, 255, 232, 105, 22);
                    set_msg("Opened with " + req_name + "!");
                    break;
                } else if (msg_timer <= 0.0f) {
                    set_msg("Requires " + req_name, 0.8f);
                }
            }
        }

        // Trapped Sorcerer rescue
        if (!rm["sorcerer"].is_null() && !rm["sorcerer"].value("rescued", false)) {
            float sx = rm["sorcerer"].value("x", 0.0f), sy = rm["sorcerer"].value("y", 0.0f);
            if (std::hypot(pcx - (sx + 12), pcy - (sy + 12)) < 20.0f) {
                rm["sorcerer"]["rescued"] = true;
                fxs.push_back({sx, sy, 0.0f, true});
                spawn_burst((sx + 12) * SCALE, (sy + 12) * SCALE, 255, 238, 95, 28);
                std::string sn = sorc_names.empty() ? "Apprentice" : sorc_names[rescued % sorc_names.size()];
                rescued++; score += 2000; audio.play("rescue");
                set_msg("Rescued " + sn + "! (" + std::to_string(rescued) + "/8)  +2000");
            }
        }

        // Sanctuary Victory check (Room 28, all 8 rescued, top center pedestal)
        if (cur_room == 28 && rescued >= 8 && std::hypot(pcx - 156.0f, pcy - 36.0f) < 28.0f) {
            score += 10000;
            audio.stop_music();
            audio.play("victory");
            save_high_scores();
            state = UState::VICTORY;
        }
    }

    void draw_spr(int sid, float x, float y, uint8_t a = 255) {
        auto it = tex_spr.find(sid);
        if (it == tex_spr.end() || !it->second) return;
        SDL_SetTextureAlphaMod(it->second, a);
        SDL_Rect dst{(int)(x * SCALE), (int)(y * SCALE), 96, 96};
        SDL_RenderCopy(ren, it->second, nullptr, &dst);
    }

    void render() {
        SDL_SetRenderDrawColor(ren, 8, 6, 18, 255);
        SDL_RenderClear(ren);

        if (show_guide && tex_guide) {
            SDL_Rect r{0, 0, WIN_W, WIN_H};
            SDL_RenderCopy(ren, tex_guide, nullptr, &r);
            SDL_RenderPresent(ren);
            return;
        }

        if (show_map && state == UState::PLAYING) {
            SDL_SetRenderDrawColor(ren, 12, 10, 26, 255);
            SDL_RenderClear(ren);
            draw_text(640, 24, "SORCERY ULTRA  -  40-ROOM WORLD MAP", {255, 232, 118, 255}, 3, true);
            char mb[128];
            std::snprintf(mb, sizeof(mb), "EXPLORED: %d/40   |   APPRENTICES RESCUED: %d/8   |   TAB/ESC: RESUME   |   G: PLAY GUIDE",
                (int)visited_rooms.size(), rescued);
            draw_text(640, 62, mb, {182, 214, 248, 255}, 2, true);
            // 8 columns x 5 rows grid of all 40 rooms
            for (int r = 0; r < 40 && r < (int)rooms.size(); ++r) {
                int col = r % 8, row = r / 8;
                int rx = 36 + col * 152, ry = 104 + row * 124;
                bool vis = visited_rooms.count(r) > 0;
                bool cur = (r == cur_room);
                bool has_sorc = !rooms[r]["sorcerer"].is_null() && !rooms[r]["sorcerer"].value("rescued", false);
                SDL_SetRenderDrawColor(ren, cur ? 68 : (vis ? 34 : 20), cur ? 54 : (vis ? 32 : 18), cur ? 116 : (vis ? 66 : 38), 255);
                SDL_Rect cell{rx, ry, 140, 110};
                SDL_RenderFillRect(ren, &cell);
                SDL_SetRenderDrawColor(ren, cur ? 255 : (has_sorc ? 96 : (vis ? 110 : 52)), cur ? 220 : (has_sorc ? 238 : (vis ? 128 : 50)), cur ? 72 : (has_sorc ? 148 : (vis ? 186 : 82)), 255);
                SDL_RenderDrawRect(ren, &cell);
                if (cur) { SDL_Rect cell2{rx + 1, ry + 1, 138, 108}; SDL_RenderDrawRect(ren, &cell2); }
                std::snprintf(mb, sizeof(mb), "RM %02d", r);
                draw_text(rx + 10, ry + 10, mb, cur ? SDL_Color{255, 238, 110, 255} : (vis ? SDL_Color{224, 236, 255, 255} : SDL_Color{110, 120, 152, 255}), 2);
                std::string loc = rooms[r].value("location_name", std::string(""));
                if (loc.rfind("In the ", 0) == 0) loc = loc.substr(7);
                else if (loc.rfind("At the ", 0) == 0) loc = loc.substr(7);
                else if (loc.rfind("At ", 0) == 0) loc = loc.substr(3);
                else if (loc.rfind("Near the ", 0) == 0) loc = loc.substr(9);
                else if (loc.rfind("Near ", 0) == 0) loc = loc.substr(5);
                else if (loc.rfind("Above the ", 0) == 0) loc = loc.substr(10);
                else if (loc.rfind("Outside the ", 0) == 0) loc = loc.substr(12);
                if (loc.size() > 14) loc = loc.substr(0, 14);
                draw_text(rx + 10, ry + 38, loc, vis ? SDL_Color{176, 206, 240, 255} : SDL_Color{82, 90, 118, 255}, 1);
                if (has_sorc) draw_text(rx + 10, ry + 62, "* APPRENTICE", {128, 248, 168, 255}, 1);
                if (r == 28) draw_text(rx + 10, ry + 80, "* SANCTUARY", {255, 224, 110, 255}, 1);
                if (cur) draw_text(rx + 10, ry + 86, ">> YOU ARE HERE", {255, 236, 115, 255}, 1);
            }
            draw_text(640, 744, "GOLD: Current Room   |   GREEN: Trapped Apprentice   |   BRIGHT: Explored   |   DARK: Unvisited", {175, 198, 232, 255}, 2, true);
            SDL_RenderPresent(ren);
            return;
        }

        if (state == UState::SPLASH) {
            if (tex_cover) { SDL_Rect r{0, 0, WIN_W, WIN_H}; SDL_RenderCopy(ren, tex_cover, nullptr, &r); }
            draw_text(640, 26, "S  O  R  C  E  R  Y   U  L  T  R  A", {255, 236, 115, 255}, 4, true);
            draw_text(640, 74, "32-BIT COLLECTOR'S EDITION  -  PURE C++17 / SDL2", {195, 224, 255, 255}, 2, true);
            SDL_SetRenderDrawColor(ren, 8, 5, 20, 205);
            SDL_Rect bar{0, 688, WIN_W, 112}; SDL_RenderFillRect(ren, &bar);
            draw_text(640, 706, "PRESS SPACE / ENTER / FIRE TO CONTINUE", {255, 245, 125, 255}, 3, true);
            draw_text(640, 750, "C: Cinematic/1985 Music  |  F11: Fullscreen  |  M: Mute  |  ESC: Quit", {175, 200, 240, 255}, 2, true);
            SDL_RenderPresent(ren);
            return;
        }

        // Painterly Environment Backdrop + High-Detail 1280x576 Room Layer (with tactile screen-shake!)
        int loc_id = (state == UState::TITLE) ? 14 : rooms[cur_room].value("location_id", 7);
        int shx = 0, shy = 0;
        if (shake_t > 0.0f && state == UState::PLAYING) {
            shx = (int)(((std::rand() % 200) / 100.0f - 1.0f) * shake_mag);
            shy = (int)(((std::rand() % 200) / 100.0f - 1.0f) * shake_mag);
        }
        SDL_Rect play_vp{shx, shy, WIN_W, PLAY_H};
        SDL_RenderSetViewport(ren, &play_vp);
        SDL_Rect play_rc{0, 0, WIN_W, PLAY_H};
        auto bit = tex_bgs.find(bg_for_loc(loc_id));
        if (bit != tex_bgs.end() && bit->second) SDL_RenderCopy(ren, bit->second, nullptr, &play_rc);

        // Soft drifting atmospheric mist / light haze behind foreground architecture
        if (loc_id == 0 || loc_id == 6 || loc_id == 8 || loc_id == 16 || loc_id == 17) {
            uint8_t mr = (loc_id == 8) ? 140 : (loc_id == 16 || loc_id == 17 ? 155 : 175);
            uint8_t mg = (loc_id == 0) ? 215 : (loc_id == 8 ? 225 : 170);
            uint8_t mb = 235;
            for (int i = 0; i < 4; ++i) {
                float mx = std::fmod(clock * (14.0f + i * 5.0f) + i * 340.0f, (float)(WIN_W + 420)) - 210.0f;
                float my = 390.0f + i * 42.0f + std::sin(clock * 0.7f + i) * 14.0f;
                draw_glow(mx, my, 195.0f, mr, mg, mb, 26);
            }
        }

        // Ambient floating particles tailored to the current zone (fireflies, dungeon embers, waterfall mist, sanctuary gold!)
        for (const auto& a : ambient) {
            uint8_t r = 200, g = 235, b = 255;
            uint8_t al = (uint8_t)(95 + 75 * std::sin(clock * 3.0f + a.x * 0.02f));
            if (loc_id == 0) { r = 185; g = 255; b = 120; al = (uint8_t)(110 + 100 * std::sin(clock * 4.5f + a.x * 0.05f)); } // Woods fireflies
            else if (loc_id >= 10 && loc_id <= 13) { r = 255; g = 148; b = 62; al = (uint8_t)(85 + 85 * std::sin(clock * 5.2f + a.x * 0.04f)); } // Dungeon embers
            else if (loc_id == 8) { r = 175; g = 242; b = 255; al = (uint8_t)(95 + 65 * std::sin(clock * 2.5f + a.x * 0.03f)); } // Waterfall mist
            else if (loc_id == 14) { r = 255; g = 234; b = 128; al = (uint8_t)(105 + 85 * std::sin(clock * 3.8f + a.x * 0.03f)); } // Sanctuary gold dust
            SDL_SetRenderDrawColor(ren, r, g, b, al);
            SDL_Rect pr{(int)a.x, (int)a.y, (int)a.size, (int)a.size};
            SDL_RenderFillRect(ren, &pr);
        }

        if (tex_room) SDL_RenderCopy(ren, tex_room, nullptr, &play_rc);

        // Animated water, waterfalls, and dynamically lit flickering torches
        int fw = ((int)(anim_t * 1.1f)) % 4;
        int ff = ((int)(anim_t * 1.4f)) % 4;
        int ft = ((int)(anim_t * 1.0f)) % 2;
        for (const auto& sp : anim_spots) {
            SDL_Texture* t = (sp.kind == 0) ? tex_water[fw] : (sp.kind == 1 ? tex_waterfall[ff] : tex_torch[ft]);
            SDL_Rect dst{sp.tx * 8 * SCALE, sp.ty * 8 * SCALE, 16 * SCALE, 8 * SCALE};
            if (t) SDL_RenderCopy(ren, t, nullptr, &dst);
            if (sp.kind == 2) {
                float cx = (sp.tx * 8 + 8) * SCALE, cy = (sp.ty * 8 + 4) * SCALE;
                float flick = 0.5f * std::sin(clock * 13.0f + sp.tx * 1.7f) + 0.5f * std::cos(clock * 21.0f + sp.ty * 2.3f);
                // Wide warm flickering torchlight pool illuminating surrounding stone + bright inner flame core
                draw_glow(cx, cy + 8, 128.0f + flick * 14.0f, 255, 138, 42, (uint8_t)(74 + flick * 22));
                draw_glow(cx, cy, 56.0f + flick * 8.0f, 255, 224, 118, (uint8_t)(122 + flick * 28));
            }
        }

        int frame = ((int)anim_t) % 4;
        if (state != UState::TITLE) {
            const auto& rm = rooms[cur_room];

            // Doors (with 4-frame creaking open animation when entering!)
            for (const auto& d : rm["doors"]) {
                int sid = (d.value("side", std::string("left")) == "left") ? 0x31 : 0x35;
                if (in_door && d.value("slot", -1) == door_slot) {
                    int step = (door_phase == 0) ? std::min(3, (int)(door_timer * 12.0f)) : 3;
                    sid = door_closed_sid - step;
                }
                draw_spr(sid, d.value("x", 0.0f), d.value("y", 0.0f));
            }

            // Animated Bubbling Cauldrons
            int cf = ((int)(anim_t * 0.9f)) % 4;
            for (const auto& c : rm["cauldrons"]) {
                float cx = c.value("x", 0.0f), cy = c.value("y", 0.0f);
                uint8_t ga = (uint8_t)(88 + 24 * std::sin(clock * 5.0f + cx * 0.1f));
                draw_glow((cx + 12) * SCALE, (cy + 10) * SCALE, 66, 60, 238, 222, ga);
                if (tex_cauldron[cf]) {
                    SDL_Rect dst{(int)(cx * SCALE), (int)(cy * SCALE), 96, 96};
                    SDL_RenderCopy(ren, tex_cauldron[cf], nullptr, &dst);
                } else {
                    draw_spr(0x36, cx, cy);
                }
            }

            // Obstacles (Locked Barriers 0x43 & Trapdoors 0x42!)
            for (const auto& obs : rm["obstacles"]) {
                if (obs.value("opened", false)) continue;
                float ox = obs.value("x", 0.0f), oy = obs.value("y", 0.0f);
                int osid = (obs.value("kind", std::string("barrier")) == "barrier") ? 0x43 : 0x42;
                draw_glow((ox + 12) * SCALE, (oy + 12) * SCALE, 44, 255, 190, 90, 55);
                draw_spr(osid, ox, oy);
            }

            // Pickup Items
            for (const auto& it : rm["items"]) {
                int sid = it.value("sprite_id", 0);
                if (sid == 0 || it.value("taken", false)) continue;
                float ix = it.value("x", 0.0f), iy = it.value("y", 0.0f);
                draw_glow((ix + 12) * SCALE, (iy + 12) * SCALE, 48, 255, 225, 115, 75);
                draw_spr(sid, ix, iy + std::sin(clock * 4.0f + ix) * 1.2f);
            }

            // Trapped Sorcerer
            if (!rm["sorcerer"].is_null() && !rm["sorcerer"].value("rescued", false)) {
                float sx = rm["sorcerer"].value("x", 0.0f), sy = rm["sorcerer"].value("y", 0.0f);
                draw_glow((sx + 12) * SCALE, (sy + 12) * SCALE, 68, 255, 220, 95, 115);
                draw_spr(0x54 + frame, sx, sy);
            }

            // Sanctuary Pillars (Room 28)
            if (cur_room == 28 && rescued > 0) {
                int pbase = (state == UState::VICTORY) ? 0x20 : 0x54;
                for (int i = 0; i < std::min(rescued, 8); ++i) {
                    draw_glow((SANCTUARY_PILLARS[i][0] + 12) * SCALE, (SANCTUARY_PILLARS[i][1] + 12) * SCALE, 56, 170, 215, 255, 85);
                    draw_spr(pbase + ((frame + i) % 4), (float)SANCTUARY_PILLARS[i][0], (float)SANCTUARY_PILLARS[i][1]);
                }
            }

            // Enemies (with authentic 4-frame directional banks!)
            for (const auto& e : enemies) {
                if (rooms[cur_room]["enemies"][e.idx].value("dead", false)) continue;
                int anim_base = e.base_sid & 0xFC;
                if (e.base_sid >= 0x04 && e.base_sid <= 0x0F)
                    anim_base = (e.vx < -6.0f) ? 0x04 : (e.vx > 6.0f ? 0x0C : 0x08);
                else if (e.base_sid >= 0x10 && e.base_sid <= 0x1B)
                    anim_base = (e.vx < -6.0f) ? 0x10 : (e.vx > 6.0f ? 0x18 : 0x14);
                draw_spr(anim_base + frame, e.x, e.y);
            }

            // Hero Sorcerer with dynamic arcane aura (or splash if drowned!)
            if (drowned) {
                draw_spr(0x49, px, py);
            } else {
                int pbase = (facing < 0) ? 0x1C : (facing > 0 ? 0x24 : 0x20);
                if (state == UState::VICTORY) pbase = 0x20;
                draw_glow((px + 12) * SCALE, (py + 12) * SCALE, 76, 155, 200, 255, 95);
                draw_spr(pbase + frame, px, py);
            }

            // Projectiles
            bool flash = (((int)(anim_t * 1.6f)) & 1) == 0;
            for (const auto& p : projs) {
                draw_glow(p.x * SCALE, p.y * SCALE, 28, 255, 240, 120, 160);
                SDL_SetRenderDrawColor(ren, flash ? 255 : 140, flash ? 255 : 245, flash ? 190 : 255, 255);
                SDL_Rect br{(int)((p.x - 2) * SCALE), (int)((p.y - 2) * SCALE), 16, 16};
                SDL_RenderFillRect(ren, &br);
            }

            // Explosions & Ascending Spinning Rescue Stars
            for (const auto& fx : fxs) {
                int fi = (int)fx.t;
                int sid = fx.rescue ? (0x50 + (fi % 4)) : (0x4C + std::min(3, fi));
                draw_glow((fx.x + 12) * SCALE, (fx.y + 12) * SCALE, 76, 255, fx.rescue ? 235 : 130, fx.rescue ? 105 : 40, 155);
                draw_spr(sid, fx.x, fx.y, 255);
            }

            // Particles
            for (const auto& p : particles) {
                uint8_t a = (uint8_t)(255.0f * std::clamp(p.life / p.max_life, 0.0f, 1.0f));
                SDL_SetRenderDrawColor(ren, p.r, p.g, p.b, a);
                SDL_Rect pr{(int)p.x, (int)p.y, (int)p.size, (int)p.size};
                SDL_RenderFillRect(ren, &pr);
            }
        } else {
            draw_text(640, 410, "PRESS FIRE / SPACE / ENTER TO PLAY", {255, 245, 115, 255}, 3, true);
            draw_text(640, 456, "Rescue the 8 trapped sorcerers!  |  F11: Fullscreen  |  M: Mute", {215, 232, 255, 255}, 2, true);
        }

        // Smooth room transition fade-in overlay & reset viewport before HUD
        if (fade_alpha > 0.01f && state == UState::PLAYING) {
            SDL_SetRenderDrawColor(ren, 10, 8, 24, (uint8_t)(fade_alpha * 230.0f));
            SDL_RenderFillRect(ren, &play_rc);
        }
        SDL_RenderSetViewport(ren, nullptr);

        // Ornate Bottom HUD Panel (576..800)
        SDL_SetRenderDrawColor(ren, 12, 10, 26, 255);
        SDL_Rect hud{0, PLAY_H, WIN_W, WIN_H - PLAY_H}; SDL_RenderFillRect(ren, &hud);
        SDL_SetRenderDrawColor(ren, 224, 182, 74, 255);
        SDL_Rect bdr{0, PLAY_H, WIN_W, 5}; SDL_RenderFillRect(ren, &bdr);

        char hb[160];
        if (state == UState::TITLE) {
            draw_text(28, 604, "SORCERY ULTRA  (32-BIT C++ COLLECTOR'S EDITION)", {255, 238, 130, 255}, 2);
            draw_text(28, 646, "ORIGINAL 1985 AMSTRAD CPC CLASSIC BY THE GANG OF FIVE / VIRGIN GAMES", {195, 215, 245, 255}, 2);
            if (best_score > 0) {
                std::snprintf(hb, sizeof(hb), "HIGH SCORE: %06d", best_score);
                draw_text(28, 688, hb, {140, 248, 185, 255}, 2);
            }
        } else {
            draw_text(28, 600, "YOU ARE " + rooms[cur_room].value("location_name", std::string("IN THE CASTLE")), {242, 246, 255, 255}, 2);
            draw_text(28, 638, "CARRYING: " + (carried_id ? carried_name : std::string("NOTHING")), {185, 235, 255, 255}, 2);
            draw_text(28, 682, message, {255, 224, 108, 255}, 2);
            int mins = (int)time_left / 60, secs = (int)time_left % 60;
            std::snprintf(hb, sizeof(hb), "ENERGY: %02d   SCORE: %06d", (int)energy, score);
            draw_text(768, 600, hb, {245, 248, 255, 255}, 2);
            SDL_SetRenderDrawColor(ren, 48, 18, 28, 255);
            SDL_Rect eb{768, 638, 480, 24}; SDL_RenderFillRect(ren, &eb);
            SDL_SetRenderDrawColor(ren, energy < 25.0f ? 242 : 62, energy < 25.0f ? 64 : 224, energy < 25.0f ? 56 : 128, 255);
            SDL_Rect ef{768, 638, (int)(480.0f * std::clamp(energy / 99.0f, 0.0f, 1.0f)), 24}; SDL_RenderFillRect(ren, &ef);
            std::snprintf(hb, sizeof(hb), "RESCUED: %d/8   TIME: %02d:%02d", rescued, mins, secs);
            draw_text(768, 682, hb, {185, 240, 208, 255}, 2);
        }
        draw_text(640, 748, "UP: Fly | Fire: Action | G/Select: Guide | Tab: Map | P/Start: Pause | M: Music", {155, 175, 210, 255}, 2, true);

        if (paused && state == UState::PLAYING) {
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 155);
            SDL_RenderFillRect(ren, &play_rc);
            draw_text(640, 232, "PAUSED", {255, 236, 110, 255}, 5, true);
            draw_text(640, 304, "PRESS FIRE / SPACE / P TO RESUME  |  G: PLAY GUIDE", {224, 236, 255, 255}, 2, true);
        }

        if (state == UState::GAME_OVER || state == UState::VICTORY) {
            if (state == UState::GAME_OVER) {
                SDL_SetRenderDrawColor(ren, 0, 0, 0, 175);
                SDL_RenderFillRect(ren, &play_rc);
            }
            draw_text(640, 200, state == UState::VICTORY ? "VICTORY! ALL 8 SORCERERS RESCUED!" : game_over_reason,
                state == UState::VICTORY ? SDL_Color{255, 236, 95, 255} : SDL_Color{255, 85, 85, 255}, 3, true);
            std::snprintf(hb, sizeof(hb), "FINAL SCORE: %06d   |   HIGH SCORE: %06d", score, std::max(score, best_score));
            draw_text(640, 272, hb, {140, 248, 185, 255}, 2, true);
            draw_text(640, 316, "PRESS FIRE / SPACE TO PLAY AGAIN", {240, 245, 255, 255}, 2, true);
        }

        SDL_RenderPresent(ren);
    }

    void shutdown() {
        audio.shutdown();
        for (auto* p : pads) SDL_GameControllerClose(p);
        if (tex_cover) SDL_DestroyTexture(tex_cover);
        if (tex_guide) SDL_DestroyTexture(tex_guide);
        if (tex_glow) SDL_DestroyTexture(tex_glow);
        if (tex_room) SDL_DestroyTexture(tex_room);
        for (auto& kv : tex_bgs) if (kv.second) SDL_DestroyTexture(kv.second);
        for (auto& kv : tex_spr) if (kv.second) SDL_DestroyTexture(kv.second);
        for (auto* t : tex_water) if (t) SDL_DestroyTexture(t);
        for (auto* t : tex_waterfall) if (t) SDL_DestroyTexture(t);
        for (auto* t : tex_torch) if (t) SDL_DestroyTexture(t);
        for (auto* t : tex_cauldron) if (t) SDL_DestroyTexture(t);
        if (ren) SDL_DestroyRenderer(ren);
        if (win) SDL_DestroyWindow(win);
        SDL_Quit();
    }
};

int main(int argc, char** argv) {
    std::srand((unsigned)std::chrono::system_clock::now().time_since_epoch().count());
    std::string base = (argc > 1) ? argv[1] : ".";
    SorceryUltraApp app;
    if (!app.init(base)) {
        std::fprintf(stderr, "Failed to initialize Sorcery Ultra from '%s'\n", base.c_str());
        return 1;
    }
    app.run();
    app.shutdown();
    return 0;
}
