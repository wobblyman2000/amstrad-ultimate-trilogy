// Sorcery Ultra — MiSTer FPGA Native ARMv7 Cortex-A9 Edition (60 FPS Pre-Baked Room Cache)
// 100% authentic 1985 Sorcery gameplay (40 rooms, 8 trapped apprentices, authentic flight gravity,
// Push into doors to open them, spinning upward rescue star, animated Sanctuary apprentices, 15:22 timer)
// with all Sorcery Ultra upgrades: 41 pre-baked 32-bit rooms (9 zone backdrops), 4x-supersampled sprites,
// bubbling cauldrons, in-game Play Guide (Select/F2), Cinematic Orchestral vs Original CPC title music
// toggle (E/Y), 60s medieval gameplay music, and 1x-memcpy static BSS room cache for locked 60 FPS!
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

static constexpr int VIEW_SC = 2;
static constexpr int RM_W = 320;
static constexpr int RM_H = 144;

struct StartLoc { int room; float x, y; };
static const StartLoc START_LOCS[5] = {
    {0, 128, 0}, {24, 152, 0}, {29, 248, 32}, {15, 232, 56}, {22, 128, 16}
};
static const int POISON_SETS[5][2] = {
    {22, 4}, {13, 33}, {19, 23}, {23, 27}, {19, 31}
};
static const int SANCTUARY_PILLARS[8][2] = {
    {8, 104}, {280, 104}, {40, 88}, {248, 88},
    {72, 72}, {216, 72}, {104, 56}, {184, 56}
};

static AudioMixer g_audio;
static std::string g_base;
static std::unordered_map<int, Sprite> g_spr;
static Sprite g_cover, g_guide, g_cur_room;
static Sprite g_water[4], g_waterfall[4], g_torch[2], g_cauldron[4];
static int g_cached_room_id = -1;
// Static BSS room cache (NEVER on ARMv7 stack!)
static uint32_t g_bg_cache[FB_W * 288];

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
    g_base = base;
    load_png(base + "/assets/backgrounds/cover_ultra.png", g_cover);
    load_png(base + "/assets/backgrounds/play_guide.png", g_guide);
    char buf[160];
    for (int i = 0; i < 4; ++i) {
        std::snprintf(buf, sizeof(buf), "%s/assets/anim/water_%d.png", base.c_str(), i); load_png(buf, g_water[i]);
        std::snprintf(buf, sizeof(buf), "%s/assets/anim/waterfall_%d.png", base.c_str(), i); load_png(buf, g_waterfall[i]);
        std::snprintf(buf, sizeof(buf), "%s/assets/anim/cauldron_%d.png", base.c_str(), i); load_png(buf, g_cauldron[i]);
    }
    for (int i = 0; i < 2; ++i) {
        std::snprintf(buf, sizeof(buf), "%s/assets/anim/torch_%d.png", base.c_str(), i); load_png(buf, g_torch[i]);
    }
    for (int sid = 0; sid < 96; ++sid) {
        Sprite s;
        std::snprintf(buf, sizeof(buf), "%s/assets/sprites/spr_%02X.png", base.c_str(), sid);
        if (load_png(buf, s)) g_spr[sid] = std::move(s);
    }
    const char* sfx[] = {
        "door_open","door_close","door_locked","item_pickup","unlock","magic_cast",
        "explosion","splash","cauldron_good","cauldron_poison","damage","rescue",
        "start_game","game_over","victory","title_music_cpc","title_music_cinematic","gameplay_music"
    };
    for (auto* n : sfx) g_audio.load_wav(n, base + "/assets/audio/" + n + ".wav");
}

static void load_room_png(int rid) {
    if (g_cached_room_id == rid) return;
    g_cached_room_id = rid;
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%s/assets/rooms/room_%02d.png", g_base.c_str(), rid);
    if (load_png(buf, g_cur_room) && g_cur_room.w == FB_W && g_cur_room.h == 288) {
        std::memcpy(g_bg_cache, g_cur_room.px.data(), (size_t)FB_W * 288 * 4);
    }
}

enum class SState { SPLASH, TITLE, PLAYING, GAME_OVER, VICTORY };
struct SEnemy { int idx = 0, base_sid = 0, behavior = 1; float x = 0, y = 0, vx = 0, vy = 0, think = 0; };
struct SProj  { float x = 0, y = 0, vx = 0, vy = 0; bool eight_way = false; };
struct SFx    { float x = 0, y = 0, t = 0; bool rescue = false; };
struct AnimSpot { int tx = 0, ty = 0, kind = 0; }; // 0=water, 1=waterfall, 2=torch

struct SorceryUltraMister {
    json data;
    json rooms;
    std::vector<std::string> sorc_names;

    SState state = SState::SPLASH;
    bool show_guide = false;
    bool use_cinematic_music = true;
    bool music_off = false;
    int cur_room = 0;
    int cur_tiles[720]{};
    int poison_rooms[2] = {-1, -1};

    float px = 128, py = 32, vx = 0, vy = 0;
    int facing = 1;
    float anim_t = 0, clock = 0;
    int carried_id = 0;
    std::string carried_name;
    float energy = 99.0f, time_left = 922.0f;
    int score = 0, rescued = 0;
    float door_cd = 0, dmg_cd = 0, msg_timer = 0, caul_cd = 0;
    std::string message;

    bool in_door = false;
    float door_timer = 0, door_sx = 0, door_sy = 0, door_ex = 0, door_ey = 0;
    int door_target_room = 0, door_target_slot = 0, door_slot = 0;
    std::string door_side;

    std::vector<SEnemy> enemies;
    std::vector<SProj> projs;
    std::vector<SFx> fxs;
    std::vector<AnimSpot> anim_spots;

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

    const Sprite* get_spr(int sid) const {
        auto it = g_spr.find(sid); return (it != g_spr.end()) ? &it->second : nullptr;
    }

    void set_msg(const std::string& m, float d = 2.4f) { message = m; msg_timer = d; }

    void load_json(const std::string& path) {
        std::ifstream f(path); if (!f) return;
        f >> data;
        if (data.contains("sorcerer_names"))
            for (const auto& s : data["sorcerer_names"]) sorc_names.push_back(s.get<std::string>());
    }

    void play_title_music() {
        g_audio.stop_music();
        if (!music_off) g_audio.play(use_cinematic_music ? "title_music_cinematic" : "title_music_cpc", 1.0f, 0.52f, true, true);
    }

    void show_splash() {
        state = SState::SPLASH; show_guide = false;
        play_title_music();
    }

    void show_title() {
        state = SState::TITLE; show_guide = false;
        load_room_png(40);
        if (data.contains("title_screen_tiles")) collect_anim_spots(data["title_screen_tiles"]);
        play_title_music();
    }

    int room_tile(int c, int r) const {
        if (c < 0 || c >= 40 || r < 0 || r >= 18) return 0x3A;
        return cur_tiles[r * 40 + c];
    }
    // Exact tile solidity classification from &0EB4 in SORCERY.BIN!
    bool is_solid_tile(int tid) const {
        if (tid == 0 || tid >= 0xDF) return false;
        if (tid == 0x1E || tid == 0x1F || tid == 0x46 || tid == 0x47 || tid == 0x6E || tid == 0x6F) return false;
        return true;
    }
    bool is_water_tile(int tid) const {
        return tid == 0x1E || tid == 0x1F; // River water ONLY (waterfalls 0x46/0x47 are harmless pass-through!)
    }

    static bool rects_overlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
        return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
    }

    bool collides_solid(float x, float y, bool check_objs = true) const {
        int c0 = std::clamp((int)((x + 4) / 8), 0, 39), c1 = std::clamp((int)((x + 19) / 8), 0, 39);
        int r0 = std::clamp((int)((y + 4) / 8), 0, 17), r1 = std::clamp((int)((y + 21) / 8), 0, 17);
        for (int r = r0; r <= r1; ++r)
            for (int c = c0; c <= c1; ++c)
                if (is_solid_tile(room_tile(c, r))) return true;
        if (!check_objs || !rooms.is_array() || cur_room >= (int)rooms.size()) return false;
        const auto& rm = rooms[cur_room];
        float rx = x + 4.0f, ry = y + 4.0f, rw = 16.0f, rh = 18.0f;
        for (const auto& d : rm["doors"])
            if (rects_overlap(rx, ry, rw, rh, d.value("x", 0.0f), d.value("y", 0.0f), 24.0f, 24.0f)) return true;
        for (const auto& c : rm["cauldrons"])
            if (rects_overlap(rx, ry, rw, rh, c.value("x", 0.0f), c.value("y", 0.0f) + 8.0f, 24.0f, 16.0f)) return true;
        for (const auto& obs : rm["obstacles"]) {
            if (obs.value("opened", false)) continue;
            float ox = obs.value("x", 0.0f), oy = obs.value("y", 0.0f);
            bool is_bar = (obs.value("kind", std::string("barrier")) == "barrier");
            if (is_bar ? rects_overlap(rx, ry, rw, rh, ox + 8.0f, oy, 8.0f, 24.0f)
                       : rects_overlap(rx, ry, rw, rh, ox, oy + 16.0f, 24.0f, 8.0f)) return true;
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

    void enter_room(int rid, float sx, float sy) {
        cur_room = std::clamp(rid, 0, (int)rooms.size() - 1);
        vx = vy = 0; door_cd = 0.35f;
        load_room_png(cur_room);
        enemies.clear(); projs.clear(); fxs.clear();
        const auto& rm = rooms[cur_room];
        std::memset(cur_tiles, 0, sizeof(cur_tiles));
        if (rm.contains("tiles") && rm["tiles"].is_array()) {
            size_t n = std::min<size_t>(720, rm["tiles"].size());
            for (size_t i = 0; i < n; ++i) cur_tiles[i] = rm["tiles"][i].get<int>();
            collect_anim_spots(rm["tiles"]);
        }
        find_safe_spawn(sx, sy, px, py);
        if (rm.contains("enemies")) {
            for (int i = 0; i < (int)rm["enemies"].size(); ++i) {
                const auto& e = rm["enemies"][i];
                if (e.value("dead", false)) continue;
                int b = e.value("behavior_type", 1);
                enemies.push_back({i, e.value("sprite_id", 0x04), b, e.value("x", 120.0f), e.value("y", 64.0f), (b == 2 ? 32.0f : 0.0f), 0.0f, 0.2f});
            }
        }
    }

    void start_new_game() {
        g_audio.stop_music();
        g_audio.play("start_game");
        if (!music_off) g_audio.play("gameplay_music", 1.0f, 0.28f, true, true);
        rooms = data["rooms"];
        int seed = std::rand() % 5;
        poison_rooms[0] = POISON_SETS[seed][0];
        poison_rooms[1] = POISON_SETS[seed][1];
        for (int r = 0; r < (int)rooms.size(); ++r) {
            if (r == poison_rooms[0] || r == poison_rooms[1])
                for (auto& c : rooms[r]["cauldrons"]) c["is_poison"] = true;
        }
        carried_id = 0; carried_name.clear();
        energy = 99.0f; time_left = 922.0f; score = 0; rescued = 0;
        in_door = false; show_guide = false;
        state = SState::PLAYING;
        enter_room(START_LOCS[seed].room, START_LOCS[seed].x, START_LOCS[seed].y);
        set_msg("Rescue the 8 trapped sorcerers!");
    }

    void kill_enemy(SEnemy& e) {
        rooms[cur_room]["enemies"][e.idx]["dead"] = true;
        fxs.push_back({e.x, e.y, 0.0f, false});
        score += 500;
        g_audio.play("explosion");
        set_msg("Enemy vanquished! +500");
    }

    void fire_bolts(bool eight) {
        float cx = px + 12.0f, cy = py + 12.0f;
        const float d4[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
        const float d8[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{0.7f,0.7f},{-0.7f,0.7f},{0.7f,-0.7f},{-0.7f,-0.7f}};
        int n = eight ? 8 : 4;
        for (int i = 0; i < n; ++i) {
            float dx = eight ? d8[i][0] : d4[i][0], dy = eight ? d8[i][1] : d4[i][1];
            projs.push_back({cx, cy, dx * 165.0f, dy * 165.0f, eight});
        }
    }

    void handle_action() {
        auto& rm = rooms[cur_room];
        float pcx = px + 12.0f, pcy = py + 12.0f;

        // 1. Pickup / swap item
        for (auto& it : rm["items"]) {
            if (it.value("taken", false)) continue;
            if (std::hypot(pcx - (it.value("x", 0.0f) + 12.0f), pcy - (it.value("y", 0.0f) + 12.0f)) < 22.0f) {
                int new_id = it.value("sprite_id", 0);
                std::string new_name = it.value("name", std::string("Item"));
                if (carried_id != 0) {
                    it["sprite_id"] = carried_id; it["name"] = carried_name; it["x"] = (int)px; it["y"] = (int)py;
                } else it["taken"] = true;
                carried_id = new_id; carried_name = new_name;
                g_audio.play("item_pickup");
                set_msg("Picked up " + carried_name);
                return;
            }
        }

        // 3. Weapon counter-attack
        int ct = (carried_id == 0x2D) ? 1 : (carried_id == 0x41 ? 2 : (carried_id == 0x2C ? 3 : 0));
        if (ct != 0) {
            for (auto& e : enemies) {
                if (rooms[cur_room]["enemies"][e.idx].value("dead", false)) continue;
                if (e.behavior == ct && std::hypot(pcx - (e.x + 12), pcy - (e.y + 12)) < 36.0f) { kill_enemy(e); return; }
            }
        }

        // 4. Spell items
        if (carried_id == 0x37 || carried_id == 0x46) {
            bool eight = (carried_id == 0x37);
            g_audio.play("magic_cast"); fire_bolts(eight);
            set_msg(eight ? "Shooting Star Unleashed!" : "Sack of Spells Cast!");
            carried_id = 0; carried_name.clear();
            return;
        }
    }

    void update(float dt, CommonInput& inp) {
        clock += dt; anim_t += dt * 8.0f;
        if (msg_timer > 0) { msg_timer -= dt; if (msg_timer <= 0) message.clear(); }

        if (inp.pressed_mute || inp.pressed_prev) {
            music_off = !music_off;
            if (music_off) { g_audio.stop_music(); set_msg("Music OFF (SFX Only)", 1.8f); }
            else {
                if (state == SState::SPLASH || state == SState::TITLE) play_title_music();
                else if (state == SState::PLAYING) g_audio.play("gameplay_music", 1.0f, 0.28f, true, true);
                set_msg("Music ON", 1.8f);
            }
        }
        if (inp.pressed_esc) {
            if (show_guide) { show_guide = false; return; }
            if (state == SState::SPLASH || state == SState::TITLE) inp.quit = true;
            else show_title();
            return;
        }
        if (inp.pressed_f2) {
            show_guide = !show_guide;
            return;
        }
        if (show_guide) { if (inp.pressed_fire) show_guide = false; return; }

        if (state == SState::SPLASH) {
            if (inp.pressed_e) { use_cinematic_music = !use_cinematic_music; if (!g_audio.muted.load()) play_title_music(); return; }
            if (inp.pressed_fire) show_title();
            return;
        }
        if (state == SState::TITLE) {
            if (inp.pressed_e) { use_cinematic_music = !use_cinematic_music; if (!g_audio.muted.load()) play_title_music(); return; }
            if (inp.pressed_fire) start_new_game();
            return;
        }
        if (state == SState::GAME_OVER || state == SState::VICTORY) {
            if (inp.pressed_fire) start_new_game();
            return;
        }

        if (in_door) {
            door_timer += dt;
            float t = std::clamp(door_timer / 0.35f, 0.0f, 1.0f);
            px = door_sx + (door_ex - door_sx) * t; py = door_sy + (door_ey - door_sy) * t;
            if (door_timer >= 0.38f) {
                in_door = false; g_audio.play("door_close");
                const auto& trm = rooms[door_target_room];
                float nx = 148, ny = 72;
                for (const auto& d : trm["doors"])
                    if (d.value("slot", -1) == door_target_slot) {
                        nx = d.value("x", 148.0f) + (d.value("side", std::string("left")) == "left" ? 24.0f : -24.0f);
                        ny = d.value("y", 72.0f); break;
                    }
                enter_room(door_target_room, std::clamp(nx, 8.0f, 288.0f), std::clamp(ny, 8.0f, 112.0f));
            }
            return;
        }

        if (door_cd > 0) door_cd -= dt;
        if (dmg_cd > 0) dmg_cd -= dt;
        if (caul_cd > 0) caul_cd -= dt;
        time_left = std::max(0.0f, time_left - dt);
        if (time_left <= 0.0f) { g_audio.stop_music(); g_audio.play("game_over"); state = SState::GAME_OVER; return; }

        if (inp.pressed_fire) handle_action();

        // Authentic Sorcery flight gravity: push Up to rise/hover, drifts gently down when Up isn't held!
        float ax = (inp.right ? 1.0f : 0.0f) - (inp.left ? 1.0f : 0.0f);
        if (ax < 0) facing = -1; else if (ax > 0) facing = 1; else facing = 0;
        vx = vx * 0.80f + ax * 86.0f * 0.20f;
        float target_vy = inp.up ? -72.0f : (inp.down ? 74.0f : 28.0f);
        vy = vy * 0.80f + target_vy * 0.20f;

        float nx = std::clamp(px + vx * dt, 0.0f, (float)(RM_W - 24));
        if (!collides_solid(nx, py)) px = nx; else vx = 0;
        float ny = std::clamp(py + vy * dt, 0.0f, (float)(RM_H - 24));
        if (!collides_solid(px, ny)) py = ny; else vy = 0;

        // River water drowning (0x1E..0x1F = instant drown; waterfalls 0x46..0x47 are completely harmless!)
        int wc = std::clamp((int)((px + 12.0f) / 8.0f), 0, 39), wr = std::clamp((int)((py + 22.0f) / 8.0f), 0, 17);
        if (is_water_tile(room_tile(wc, wr))) {
            g_audio.stop_music(); g_audio.play("splash");
            set_msg("YOU DROWNED IN THE RIVER!", 3.0f);
            state = SState::GAME_OVER; return;
        }
        // Burning torch flame damage (0x6E..0x6F)
        int mc = std::clamp((int)((px + 12.0f) / 8.0f), 0, 39), mr = std::clamp((int)((py + 12.0f) / 8.0f), 0, 17);
        int mt = room_tile(mc, mr);
        if ((mt == 0x6E || mt == 0x6F) && dmg_cd <= 0.0f) {
            energy = std::max(0.0f, energy - 3.0f); dmg_cd = 0.35f; g_audio.play("damage");
            if (energy <= 0.0f) { g_audio.stop_music(); g_audio.play("game_over"); state = SState::GAME_OVER; return; }
        }

        float pcx = px + 12.0f, pcy = py + 12.0f;
        for (auto& e : enemies) {
            if (rooms[cur_room]["enemies"][e.idx].value("dead", false)) continue;
            if (e.behavior == 2) {
                float enx = e.x + e.vx * dt;
                if (enx < 8 || enx > RM_W - 32 || collides_solid(enx, e.y)) e.vx = -e.vx; else e.x = enx;
            } else {
                e.think -= dt;
                if (e.think <= 0.0f) {
                    e.think = 0.25f;
                    float dx = px - e.x, dy = py - e.y, d = std::max(1.0f, std::hypot(dx, dy));
                    float spd = (e.behavior == 3) ? 38.0f : 32.0f;
                    e.vx = (dx / d) * spd; e.vy = (dy / d) * spd;
                }
                float enx = std::clamp(e.x + e.vx * dt, 4.0f, (float)(RM_W - 28));
                float eny = std::clamp(e.y + e.vy * dt, 4.0f, (float)(RM_H - 28));
                if (e.behavior == 3 || !collides_solid(enx, e.y)) e.x = enx;
                if (e.behavior == 3 || !collides_solid(e.x, eny)) e.y = eny;
            }
            if (dmg_cd <= 0.0f && std::hypot(pcx - (e.x + 12), pcy - (e.y + 12)) < 17.0f) {
                energy -= 8.0f; dmg_cd = 0.55f; g_audio.play("damage");
                if (energy <= 0.0f) { g_audio.stop_music(); g_audio.play("game_over"); state = SState::GAME_OVER; return; }
            }
        }

        for (int i = (int)projs.size() - 1; i >= 0; --i) {
            auto& p = projs[i]; p.x += p.vx * dt; p.y += p.vy * dt;
            if (p.x < -8 || p.x > RM_W + 8 || p.y < -8 || p.y > RM_H + 8) { projs.erase(projs.begin() + i); continue; }
            for (auto& e : enemies)
                if (!rooms[cur_room]["enemies"][e.idx].value("dead", false) && std::hypot(p.x - (e.x + 12), p.y - (e.y + 12)) < 22.0f) kill_enemy(e);
        }

        for (int i = (int)fxs.size() - 1; i >= 0; --i) {
            if (fxs[i].rescue) {
                fxs[i].t += dt * 14.0f;
                fxs[i].y -= 78.0f * dt; // Spinning rescue star shoots straight up to top of screen!
                if (fxs[i].y < -24.0f) fxs.erase(fxs.begin() + i);
            } else {
                fxs[i].t += dt * 10.0f;
                if ((int)fxs[i].t >= 4) fxs.erase(fxs.begin() + i);
            }
        }

        auto& rm = rooms[cur_room];

        // Authentic Amstrad CPC automatic door opening (&0F40..&0FBE & &1332):
        // Pushing Left into a left door or Right into a right door opens it automatically (no Fire button needed).
        if (door_cd <= 0.0f && (ax < -0.1f || ax > 0.1f)) {
            for (auto& d : rm["doors"]) {
                std::string side = d.value("side", std::string("left"));
                bool pushing_in = (side == "left" && ax < -0.1f) || (side == "right" && ax > 0.1f);
                if (!pushing_in) continue;
                float dx = d.value("x", 0.0f), dy = d.value("y", 0.0f);
                float probe_x = (side == "left") ? (px + 4.0f - 4.0f) : (px + 4.0f);
                bool touching = rects_overlap(probe_x, py + 4.0f, 20.0f, 18.0f, dx, dy, 24.0f, 24.0f);
                if (touching && std::fabs(pcy - (dy + 12.0f)) < 14.0f) {
                    int lock = d.value("lock_type", 0);
                    if (lock == 1 && carried_id != 0x3B) {
                        g_audio.play("door_locked");
                        set_msg("Locked! Requires Coat of Arms.");
                        door_cd = 0.6f;
                        break;
                    } else if (lock == 2 && carried_id != 0x2B) {
                        g_audio.play("door_locked");
                        set_msg("Locked! Requires Fleur de Lys.");
                        door_cd = 0.6f;
                        break;
                    }
                    if (lock > 0) {
                        d["lock_type"] = 0;
                        g_audio.play("unlock");
                        set_msg("Unlocked door!");
                    }
                    in_door = true; door_timer = 0.0f;
                    door_target_room = d.value("target_room", 0);
                    door_target_slot = d.value("target_door_slot", 0);
                    door_slot = d.value("slot", 0);
                    door_side = side;
                    door_sx = px; door_sy = py;
                    door_ex = dx; door_ey = dy;
                    g_audio.play("door_open");
                    return;
                }
            }
        }

        for (const auto& c : rm["cauldrons"]) {
            if (caul_cd <= 0.0f && std::hypot(pcx - (c.value("x", 0.0f) + 12), pcy - (c.value("y", 0.0f) + 12)) < 20.0f) {
                caul_cd = 0.6f;
                if (c.value("is_poison", false)) {
                    energy = std::max(0.0f, energy - 15.0f); g_audio.play("cauldron_poison");
                    set_msg("POISONED CAULDRON! -15 ENERGY");
                    if (energy <= 0.0f) { g_audio.stop_music(); g_audio.play("game_over"); state = SState::GAME_OVER; return; }
                } else {
                    energy = std::min(99.0f, energy + 15.0f); g_audio.play("cauldron_good");
                    set_msg("Magic Cauldron! +15 Energy");
                }
            }
        }

        // Locked Barriers & Trapdoors (blocking items & trapped apprentices!)
        for (auto& obs : rm["obstacles"]) {
            if (obs.value("opened", false)) continue;
            float ox = obs.value("x", 0.0f), oy = obs.value("y", 0.0f);
            if (std::hypot(pcx - (ox + 12.0f), pcy - (oy + 12.0f)) < 26.0f) {
                int req_id = obs.value("required_item_id", -1);
                std::string req_name = obs.value("required_item_name", std::string("Item"));
                if (carried_id == req_id) {
                    obs["opened"] = true;
                    carried_id = 0; carried_name.clear();
                    g_audio.play("unlock");
                    set_msg("Opened with " + req_name + "!");
                    break;
                } else if (door_cd <= 0.0f) {
                    door_cd = 0.65f;
                    g_audio.play("door_locked");
                    set_msg("Locked! Needs " + req_name);
                }
            }
        }

        if (!rm["sorcerer"].is_null() && !rm["sorcerer"].value("rescued", false)) {
            float sx = rm["sorcerer"].value("x", 0.0f), sy = rm["sorcerer"].value("y", 0.0f);
            if (std::hypot(pcx - (sx + 12), pcy - (sy + 12)) < 20.0f) {
                rm["sorcerer"]["rescued"] = true;
                fxs.push_back({sx, sy, 0.0f, true});
                std::string sn = sorc_names.empty() ? "Apprentice" : sorc_names[rescued % sorc_names.size()];
                rescued++; score += 2000; g_audio.play("rescue");
                set_msg("Rescued " + sn + "! (" + std::to_string(rescued) + "/8) +2000");
            }
        }

        if (cur_room == 28 && rescued >= 8 && std::hypot(pcx - 156.0f, pcy - 36.0f) < 28.0f) {
            score += 10000; g_audio.stop_music(); g_audio.play("victory"); state = SState::VICTORY;
        }
    }

    void render() const {
        if (show_guide) {
            blit_sprite(&g_guide, 0, 0, FB_W, FB_H);
            fill_rect(0, 382, FB_W, 18, pack_col(8, 6, 18, 220));
            draw_text(320, 386, "PRESS SEL/F2 OR FIRE TO CLOSE PLAY GUIDE", pack_col(255, 238, 110), 1, true);
            return;
        }
        if (state == SState::SPLASH) {
            blit_sprite(&g_cover, 0, 0, FB_W, FB_H);
            fill_rect(0, 338, FB_W, 62, pack_col(8, 5, 20, 215));
            char mb[96]; std::snprintf(mb, sizeof(mb), "TITLE MUSIC [E/Y]: %s  |  PRESS FIRE TO CONTINUE", use_cinematic_music ? "CINEMATIC ORCHESTRAL" : "1985 CPC");
            draw_text(320, 348, mb, pack_col(255, 242, 120), 1, true);
            draw_text(320, 370, "SEL/F2: Play Guide | M: Mute | ESC: Quit  (SORCERY ULTRA MiSTer ARMv7)", pack_col(185, 208, 242), 1, true);
            return;
        }

        // 1x memcpy of pre-baked 640x288 Ultra room!
        std::memcpy(g_fb, g_bg_cache, (size_t)FB_W * 288 * 4);

        // Animated water, waterfalls, and flickering torches across every room!
        int fw = ((int)(anim_t * 1.1f)) & 3;
        int ff = ((int)(anim_t * 1.4f)) & 3;
        int ft = ((int)(anim_t * 1.0f)) & 1;
        for (const auto& sp : anim_spots) {
            const Sprite* s = (sp.kind == 0) ? &g_water[fw] : (sp.kind == 1 ? &g_waterfall[ff] : &g_torch[ft]);
            blit_sprite(s, sp.tx * 8 * VIEW_SC, sp.ty * 8 * VIEW_SC, 16 * VIEW_SC, 8 * VIEW_SC);
        }

        int frame = ((int)anim_t) % 4;
        if (state != SState::TITLE) {
            const auto& rm = rooms[cur_room];
            for (const auto& d : rm["doors"]) {
                int sid = (d.value("side", std::string("left")) == "left") ? 0x31 : 0x35;
                if (in_door && d.value("slot", -1) == door_slot) sid = (door_side == "left") ? 0x2E : 0x32;
                blit_sprite(get_spr(sid), d.value("x", 0) * VIEW_SC, d.value("y", 0) * VIEW_SC, 48, 48);
            }
            for (const auto& c : rm["cauldrons"]) {
                int cx = c.value("x", 0) * VIEW_SC, cy = c.value("y", 0) * VIEW_SC;
                if (!g_cauldron[frame].px.empty()) blit_sprite(&g_cauldron[frame], cx, cy, 48, 48);
                else blit_sprite(get_spr(0x36), cx, cy, 48, 48);
            }
            // Locked Barriers (0x43) & Trapdoors (0x42)
            for (const auto& obs : rm["obstacles"]) {
                if (obs.value("opened", false)) continue;
                int osid = (obs.value("kind", std::string("barrier")) == "barrier") ? 0x43 : 0x42;
                blit_sprite(get_spr(osid), obs.value("x", 0) * VIEW_SC, obs.value("y", 0) * VIEW_SC, 48, 48);
            }
            for (const auto& it : rm["items"])
                if (!it.value("taken", false)) blit_sprite(get_spr(it.value("sprite_id", 0)), it.value("x", 0) * VIEW_SC, it.value("y", 0) * VIEW_SC, 48, 48);
            if (!rm["sorcerer"].is_null() && !rm["sorcerer"].value("rescued", false))
                blit_sprite(get_spr(0x54 + frame), rm["sorcerer"].value("x", 0) * VIEW_SC, rm["sorcerer"].value("y", 0) * VIEW_SC, 48, 48);
            if (cur_room == 28 && rescued > 0) {
                int pbase = (state == SState::VICTORY) ? 0x20 : 0x54;
                for (int i = 0; i < std::min(rescued, 8); ++i)
                    blit_sprite(get_spr(pbase + ((frame + i) % 4)), SANCTUARY_PILLARS[i][0] * VIEW_SC, SANCTUARY_PILLARS[i][1] * VIEW_SC, 48, 48);
            }
            for (const auto& e : enemies) {
                if (rooms[cur_room]["enemies"][e.idx].value("dead", false)) continue;
                int anim_base = e.base_sid & 0xFC;
                if (e.base_sid >= 0x04 && e.base_sid <= 0x0F)
                    anim_base = (e.vx < -6.0f) ? 0x04 : (e.vx > 6.0f ? 0x0C : 0x08);
                else if (e.base_sid >= 0x10 && e.base_sid <= 0x1B)
                    anim_base = (e.vx < -6.0f) ? 0x10 : (e.vx > 6.0f ? 0x18 : 0x14);
                blit_sprite(get_spr(anim_base + frame), (int)(e.x * VIEW_SC), (int)(e.y * VIEW_SC), 48, 48);
            }
            int pbase = (facing < 0) ? 0x1C : (facing > 0 ? 0x24 : 0x20);
            if (state == SState::VICTORY) pbase = 0x20;
            blit_sprite(get_spr(pbase + frame), (int)(px * VIEW_SC), (int)(py * VIEW_SC), 48, 48);
            bool flash = (((int)(anim_t * 1.5f)) & 1) == 0;
            for (const auto& p : projs)
                fill_rect((int)((p.x - 3) * VIEW_SC), (int)((p.y - 3) * VIEW_SC), 8, 8, flash ? pack_col(255, 255, 185) : pack_col(140, 242, 255));
            for (const auto& fx : fxs) {
                int fi = (int)fx.t;
                int sid = fx.rescue ? (0x50 + (fi % 4)) : (0x4C + std::min(3, fi));
                blit_sprite(get_spr(sid), (int)(fx.x * VIEW_SC), (int)(fx.y * VIEW_SC), 48, 48);
            }
        } else {
            draw_text(320, 200, "PRESS FIRE / SPACE TO PLAY", pack_col(255, 245, 115), 1, true);
            draw_text(320, 224, "SEL/F2: Play Guide | E/Y: Music Toggle | M: Mute", pack_col(215, 230, 255), 1, true);
        }

        // Bottom HUD (288..400)
        fill_rect(0, 288, FB_W, 112, pack_col(12, 12, 28));
        fill_rect(0, 288, FB_W, 3, pack_col(210, 175, 76));
        char hb[128];
        if (state == SState::TITLE) {
            draw_text(14, 300, "SORCERY ULTRA (MiSTer ARMv7 60FPS)", pack_col(255, 236, 115), 1);
            draw_text(14, 322, "PROGRAMMED BY THE GANG OF FIVE / VIRGIN GAMES (1985)", pack_col(190, 210, 240), 1);
        } else {
            draw_text(14, 300, "YOU ARE " + rooms[cur_room].value("location_name", std::string("IN THE CASTLE")), pack_col(240, 244, 255), 1);
            draw_text(14, 322, "CARRYING: " + (carried_id ? carried_name : std::string("NOTHING")), pack_col(200, 235, 255), 1);
            draw_text(14, 346, message, pack_col(255, 225, 115), 1);
            int mins = (int)time_left / 60, secs = (int)time_left % 60;
            bool low_e = (energy <= 5.0f);
            bool flash_r = low_e && ((((int)(clock * 10.0f)) & 1) == 0);
            std::snprintf(hb, sizeof(hb), "ENERGY:%02d SCORE:%06d", (int)energy, score);
            draw_text(384, 300, hb, flash_r ? pack_col(255, 58, 58) : pack_col(240, 244, 255), 1);
            fill_rect(382, 318, 244, 16, flash_r ? pack_col(255, 48, 48) : pack_col(45, 20, 26));
            fill_rect(384, 320, 240, 12, pack_col(45, 20, 26));
            int bw = (int)(240.0f * std::clamp(energy / 99.0f, 0.0f, 1.0f));
            if (low_e) bw = std::max(bw, 10);
            fill_rect(384, 320, bw, 12, low_e ? (flash_r ? pack_col(255, 42, 42) : pack_col(140, 16, 16)) : pack_col(64, 224, 122));
            std::snprintf(hb, sizeof(hb), "RESCUED:%d/8 TIME:%02d:%02d %s", rescued, mins, secs, music_off ? "[SFX]" : "[MUS]");
            draw_text(384, 344, hb, pack_col(190, 235, 210), 1);
        }
        draw_text(14, 376, "Stick: Fly | Fire: Items/Cast | SEL/F2: Guide | LB/M: Music On/Off | ESC: Title", pack_col(165, 180, 210), 1);

        if (state == SState::GAME_OVER || state == SState::VICTORY) {
            fill_rect(0, 0, FB_W, 288, pack_col(0, 0, 0, 175));
            draw_text(320, 116, state == SState::VICTORY ? "VICTORY! ALL 8 SORCERERS RESCUED!" : "GAME OVER",
                state == SState::VICTORY ? pack_col(255, 235, 95) : pack_col(255, 85, 85), 2, true);
            std::snprintf(hb, sizeof(hb), "FINAL SCORE: %06d - PRESS FIRE TO PLAY AGAIN", score);
            draw_text(320, 158, hb, pack_col(240, 244, 255), 1, true);
        }
    }
};

int main(int argc, char** argv) {
    std::srand((unsigned)std::chrono::system_clock::now().time_since_epoch().count());
    std::string base = (argc > 1) ? argv[1] : ".";
    PlatformFB plat;
    if (!plat.init("Sorcery Ultra (MiSTer ARMv7)")) return 1;
    load_assets(base);
    g_audio.init();

    SorceryUltraMister game;
    game.load_json(base + "/data/sorcery_data.json");
    game.show_splash();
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
