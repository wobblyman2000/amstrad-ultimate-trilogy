#pragma once
// Shared ultra-fast 640x400 software renderer + MiSTer FPGA (/dev/fb0, KD_GRAPHICS, evdev)
// and Desktop SDL2 platform backend for 60 FPS on DE10-Nano Cortex-A9.
#include "font8x8.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifdef MISTER_FBDEV
#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#else
#include <SDL2/SDL.h>
#endif

static constexpr int FB_W = 640;
static constexpr int FB_H = 400;
static uint32_t g_fb[FB_W * FB_H];

struct Sprite {
    int w = 0, h = 0;
    std::vector<uint32_t> px; // 0xAARRGGBB
};

static inline uint32_t pack_col(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

static inline void blend_px(int x, int y, uint32_t src) {
    if ((unsigned)x >= FB_W || (unsigned)y >= FB_H) return;
    uint32_t sa = src >> 24;
    if (sa == 0) return;
    if (sa == 255) { g_fb[y * FB_W + x] = src; return; }
    uint32_t dst = g_fb[y * FB_W + x];
    uint32_t ia = 255 - sa;
    uint32_t r = (((src >> 16) & 0xFF) * sa + ((dst >> 16) & 0xFF) * ia) >> 8;
    uint32_t g = (((src >>  8) & 0xFF) * sa + ((dst >>  8) & 0xFF) * ia) >> 8;
    uint32_t b = (( src        & 0xFF) * sa + ( dst        & 0xFF) * ia) >> 8;
    g_fb[y * FB_W + x] = 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void fill_rect(int x, int y, int w, int h, uint32_t col) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(FB_W, x + w), y1 = std::min(FB_H, y + h);
    uint8_t a = col >> 24;
    if (a == 255) {
        for (int yy = y0; yy < y1; ++yy) {
            uint32_t* row = &g_fb[yy * FB_W + x0];
            for (int xx = x0; xx < x1; ++xx) *row++ = col;
        }
    } else if (a > 0) {
        for (int yy = y0; yy < y1; ++yy)
            for (int xx = x0; xx < x1; ++xx)
                blend_px(xx, yy, col);
    }
}

static void draw_line(int x0, int y0, int x1, int y1, uint32_t col, int thickness = 2) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        fill_rect(x0, y0, thickness, thickness, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void blit_sprite(const Sprite* sp, int dx, int dy, int dw = -1, int dh = -1, int src_y0 = 0, int src_h = -1, uint8_t alpha_mul = 255) {
    if (!sp || sp->px.empty()) return;
    if (dw <= 0) dw = sp->w;
    if (dh <= 0) dh = sp->h;
    if (src_h <= 0 || src_y0 + src_h > sp->h) src_h = sp->h - src_y0;
    if (src_h <= 0) return;

    // Fast 1:1 path (zero division per pixel!)
    if (dw == sp->w && dh == src_h && alpha_mul == 255) {
        int y0 = std::max(0, -dy), y1 = std::min(dh, FB_H - dy);
        int x0 = std::max(0, -dx), x1 = std::min(dw, FB_W - dx);
        for (int y = y0; y < y1; ++y) {
            const uint32_t* srow = &sp->px[(src_y0 + y) * sp->w];
            uint32_t* drow = &g_fb[(dy + y) * FB_W + dx];
            for (int x = x0; x < x1; ++x) {
                uint32_t p = srow[x];
                uint32_t a = p >> 24;
                if (a == 255) drow[x] = p;
                else if (a > 0) blend_px(dx + x, dy + y, p);
            }
        }
        return;
    }

    // Fast 2x integer path (zero division per pixel!)
    if (dw == sp->w * 2 && dh == src_h * 2 && alpha_mul == 255) {
        for (int sy = 0; sy < src_h; ++sy) {
            int ty0 = dy + sy * 2;
            const uint32_t* srow = &sp->px[(src_y0 + sy) * sp->w];
            for (int sx = 0; sx < sp->w; ++sx) {
                uint32_t p = srow[sx];
                uint32_t a = p >> 24;
                if (a == 0) continue;
                int tx = dx + sx * 2;
                if (a == 255) {
                    if ((unsigned)ty0 < FB_H) {
                        if ((unsigned)tx < FB_W) g_fb[ty0 * FB_W + tx] = p;
                        if ((unsigned)(tx + 1) < FB_W) g_fb[ty0 * FB_W + tx + 1] = p;
                    }
                    if ((unsigned)(ty0 + 1) < FB_H) {
                        if ((unsigned)tx < FB_W) g_fb[(ty0 + 1) * FB_W + tx] = p;
                        if ((unsigned)(tx + 1) < FB_W) g_fb[(ty0 + 1) * FB_W + tx + 1] = p;
                    }
                } else {
                    blend_px(tx, ty0, p); blend_px(tx + 1, ty0, p);
                    blend_px(tx, ty0 + 1, p); blend_px(tx + 1, ty0 + 1, p);
                }
            }
        }
        return;
    }

    uint16_t xlut[FB_W];
    int lim_w = std::min(dw, FB_W);
    for (int x = 0; x < lim_w; ++x) xlut[x] = (uint16_t)((x * sp->w) / dw);
    for (int y = 0; y < dh; ++y) {
        int ty = dy + y;
        if (ty < 0 || ty >= FB_H) continue;
        int sy = src_y0 + (y * src_h) / dh;
        const uint32_t* srow = &sp->px[sy * sp->w];
        for (int x = 0; x < lim_w; ++x) {
            int tx = dx + x;
            if (tx < 0 || tx >= FB_W) continue;
            uint32_t p = srow[xlut[x]];
            if (alpha_mul < 255) {
                uint32_t a = ((p >> 24) * alpha_mul) >> 8;
                p = (p & 0x00FFFFFFu) | (a << 24);
            }
            blend_px(tx, ty, p);
        }
    }
}

static void draw_text(int x, int y, const std::string& s, uint32_t col, int scale = 1, bool centered = false) {
    int tw = (int)s.size() * 8 * scale;
    if (centered) x -= tw / 2;
    for (size_t i = 0; i < s.size(); ++i) {
        int c = (unsigned char)s[i];
        if (c < 32 || c > 126) continue;
        const uint8_t* glyph = FONT8X8[c - 32];
        for (int gy = 0; gy < 8; ++gy) {
            uint8_t bits = glyph[gy];
            if (!bits) continue;
            for (int gx = 0; gx < 8; ++gx) {
                if (bits & (0x80 >> gx)) {
                    fill_rect(x + (int)i * 8 * scale + gx * scale, y + gy * scale, scale, scale, col);
                }
            }
        }
    }
}

struct CommonInput {
    bool up = false, down = false, left = false, right = false, fire = false;
    bool pressed_fire = false, pressed_f2 = false, pressed_mute = false;
    bool pressed_esc = false, pressed_h = false, pressed_e = false;
    bool pressed_prev = false, pressed_next = false;
    bool quit = false;
    void clear_edges() {
        pressed_fire = pressed_f2 = pressed_mute = pressed_esc = false;
        pressed_h = pressed_e = pressed_prev = pressed_next = false;
    }
};

#ifdef MISTER_FBDEV
struct PlatformFB {
    int fb_fd = -1, tty_fd = -1;
    uint8_t* fb_mem = nullptr;
    size_t fb_size = 0;
    fb_var_screeninfo vinfo{};
    fb_fix_screeninfo finfo{};
    std::vector<int> ev_fds;
    int dst_w = 0, dst_h = 0, off_x = 0, off_y = 0, int_scale = 0;
    std::vector<uint16_t> x_lut, y_lut;
    std::vector<uint32_t> line32;
    std::vector<uint16_t> line16;

    bool init(const char* /*title*/) {
        tty_fd = open("/dev/tty1", O_RDWR);
        if (tty_fd >= 0) ioctl(tty_fd, KDSETMODE, KD_GRAPHICS);
        fb_fd = open("/dev/fb0", O_RDWR);
        if (fb_fd < 0) return false;
        if (ioctl(fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0) return false;
        if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0) return false;
        fb_size = finfo.smem_len;
        fb_mem = (uint8_t*)mmap(nullptr, fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
        if (fb_mem == MAP_FAILED) { fb_mem = nullptr; return false; }
        std::memset(fb_mem, 0, fb_size);

        int fw = (int)vinfo.xres, fh = (int)vinfo.yres;
        // 8% overscan-safe margin (4% each side) so TV overscan never clips top/bottom HUD text!
        int safe_w = (fw * 92) / 100;
        int safe_h = (fh * 92) / 100;
        if (safe_w >= FB_W * 2 && safe_h >= FB_H * 2) {
            int_scale = 2; dst_w = FB_W * 2; dst_h = FB_H * 2;
        } else {
            int_scale = 0;
            float sc = std::min((float)safe_w / (float)FB_W, (float)safe_h / (float)FB_H);
            dst_w = std::max(1, std::min(safe_w, (int)(FB_W * sc)));
            dst_h = std::max(1, std::min(safe_h, (int)(FB_H * sc)));
        }
        off_x = std::max(0, (fw - dst_w) / 2) + (int)vinfo.xoffset;
        off_y = std::max(0, (fh - dst_h) / 2) + (int)vinfo.yoffset;
        x_lut.resize(dst_w); y_lut.resize(dst_h);
        for (int x = 0; x < dst_w; ++x) x_lut[x] = (uint16_t)((x * FB_W) / dst_w);
        for (int y = 0; y < dst_h; ++y) y_lut[y] = (uint16_t)((y * FB_H) / dst_h);
        line32.resize(dst_w); line16.resize(dst_w);

        DIR* dir = opendir("/dev/input");
        if (dir) {
            while (auto* ent = readdir(dir)) {
                if (std::strncmp(ent->d_name, "event", 5) == 0) {
                    int fd = open((std::string("/dev/input/") + ent->d_name).c_str(), O_RDONLY | O_NONBLOCK);
                    if (fd >= 0) ev_fds.push_back(fd);
                }
            }
            closedir(dir);
        }
        return true;
    }

    void poll(CommonInput& inp) {
        inp.clear_edges();
        input_event ev{};
        for (int fd : ev_fds) {
            while (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                if (ev.type == EV_KEY) {
                    bool dn = (ev.value != 0), edge = (ev.value == 1);
                    switch (ev.code) {
                        case KEY_UP: case KEY_W: case BTN_DPAD_UP: inp.up = dn; break;
                        case KEY_DOWN: case KEY_S: case BTN_DPAD_DOWN: inp.down = dn; break;
                        case KEY_LEFT: case KEY_A: case KEY_O: case BTN_DPAD_LEFT: inp.left = dn; break;
                        case KEY_RIGHT: case KEY_D: case KEY_P: case BTN_DPAD_RIGHT: inp.right = dn; break;
                        case KEY_SPACE: case KEY_ENTER: case KEY_KPENTER:
                        case BTN_SOUTH: case BTN_EAST: case BTN_WEST: case BTN_NORTH:
                        case BTN_TRIGGER: case BTN_THUMB: case BTN_START:
                            inp.fire = dn; if (edge) inp.pressed_fire = true;
                            if (edge && (ev.code == BTN_WEST || ev.code == BTN_NORTH)) inp.pressed_h = true;
                            if (edge && ev.code == BTN_NORTH) inp.pressed_e = true;
                            break;
                        case KEY_F2: case BTN_SELECT: if (edge) inp.pressed_f2 = true; break;
                        case KEY_M: if (edge) inp.pressed_mute = true; break;
                        case KEY_H: if (edge) inp.pressed_h = true; break;
                        case KEY_E: if (edge) inp.pressed_e = true; break;
                        case KEY_LEFTBRACE: case KEY_PAGEUP: case BTN_TL: if (edge) inp.pressed_prev = true; break;
                        case KEY_RIGHTBRACE: case KEY_PAGEDOWN: case BTN_TR: if (edge) inp.pressed_next = true; break;
                        case KEY_ESC: case KEY_Q: if (edge) inp.pressed_esc = true; break;
                        default: break;
                    }
                } else if (ev.type == EV_ABS) {
                    if (ev.code == ABS_HAT0X) { inp.left = (ev.value < 0); inp.right = (ev.value > 0); }
                    else if (ev.code == ABS_HAT0Y) { inp.up = (ev.value < 0); inp.down = (ev.value > 0); }
                    else if (ev.code == ABS_X) {
                        if (ev.value >= 0 && ev.value <= 255) { inp.left = (ev.value < 64); inp.right = (ev.value > 192); }
                        else { inp.left = (ev.value < -14000); inp.right = (ev.value > 14000); }
                    } else if (ev.code == ABS_Y) {
                        if (ev.value >= 0 && ev.value <= 255) { inp.up = (ev.value < 64); inp.down = (ev.value > 192); }
                        else { inp.up = (ev.value < -14000); inp.down = (ev.value > 14000); }
                    }
                }
            }
        }
    }

    void present() {
        if (!fb_mem || fb_size == 0 || dst_w <= 0 || dst_h <= 0) return;
        int bpp = (int)vinfo.bits_per_pixel, stride = (int)finfo.line_length;
        if (stride <= 0) return;
        if (bpp == 32) {
            if (int_scale == 2) {
                const size_t rb = (size_t)dst_w * 4;
                for (int sy = 0; sy < FB_H; ++sy) {
                    const uint32_t* srow = &g_fb[sy * FB_W];
                    uint32_t* dst = line32.data();
                    for (int sx = 0; sx < FB_W; ++sx) { uint32_t p = srow[sx]; dst[sx * 2] = p; dst[sx * 2 + 1] = p; }
                    size_t off0 = (size_t)(off_y + sy * 2) * (size_t)stride + (size_t)off_x * 4;
                    size_t off1 = off0 + (size_t)stride;
                    if (off0 + rb <= fb_size) std::memcpy(fb_mem + off0, line32.data(), rb);
                    if (off1 + rb <= fb_size) std::memcpy(fb_mem + off1, line32.data(), rb);
                }
            } else {
                const size_t rb = (size_t)dst_w * 4;
                int last_sy = -1;
                for (int y = 0; y < dst_h; ++y) {
                    size_t ro = (size_t)(off_y + y) * (size_t)stride + (size_t)off_x * 4;
                    if (ro + rb > fb_size) break;
                    int sy = y_lut[y];
                    if (sy != last_sy) {
                        const uint32_t* srow = &g_fb[sy * FB_W];
                        uint32_t* dst = line32.data();
                        for (int x = 0; x < dst_w; ++x) dst[x] = srow[x_lut[x]];
                        last_sy = sy;
                    }
                    std::memcpy(fb_mem + ro, line32.data(), rb);
                }
            }
        } else if (bpp == 16) {
            const size_t rb = (size_t)dst_w * 2;
            int last_sy = -1;
            for (int y = 0; y < dst_h; ++y) {
                size_t ro = (size_t)(off_y + y) * (size_t)stride + (size_t)off_x * 2;
                if (ro + rb > fb_size) break;
                int sy = y_lut[y];
                if (sy != last_sy) {
                    const uint32_t* srow = &g_fb[sy * FB_W];
                    uint16_t* dst = line16.data();
                    for (int x = 0; x < dst_w; ++x) {
                        uint32_t p = srow[x_lut[x]];
                        dst[x] = (uint16_t)((((p >> 16) & 0xF8) << 8) | (((p >> 8) & 0xFC) << 3) | ((p & 0xF8) >> 3));
                    }
                    last_sy = sy;
                }
                std::memcpy(fb_mem + ro, line16.data(), rb);
            }
        }
    }

    void shutdown() {
        for (int fd : ev_fds) close(fd);
        ev_fds.clear();
        if (fb_mem) { std::memset(fb_mem, 0, fb_size); munmap(fb_mem, fb_size); fb_mem = nullptr; }
        if (fb_fd >= 0) { close(fb_fd); fb_fd = -1; }
        if (tty_fd >= 0) { ioctl(tty_fd, KDSETMODE, KD_TEXT); close(tty_fd); tty_fd = -1; }
    }
};
#else
struct PlatformFB {
    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    SDL_Texture* tex = nullptr;
    bool init(const char* title) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) return false;
        win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, FB_W * 2, FB_H * 2, SDL_WINDOW_RESIZABLE);
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        SDL_RenderSetLogicalSize(ren, FB_W, FB_H);
        tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, FB_W, FB_H);
        return true;
    }
    void poll(CommonInput& inp) {
        inp.clear_edges();
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) { inp.quit = true; continue; }
            if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                switch (ev.key.keysym.sym) {
                    case SDLK_SPACE: case SDLK_RETURN: case SDLK_KP_ENTER: inp.pressed_fire = true; break;
                    case SDLK_F2: inp.pressed_f2 = true; break;
                    case SDLK_m: inp.pressed_mute = true; break;
                    case SDLK_h: inp.pressed_h = true; break;
                    case SDLK_e: inp.pressed_e = true; break;
                    case SDLK_LEFTBRACKET: case SDLK_PAGEUP: inp.pressed_prev = true; break;
                    case SDLK_RIGHTBRACKET: case SDLK_PAGEDOWN: inp.pressed_next = true; break;
                    case SDLK_ESCAPE: case SDLK_q: inp.pressed_esc = true; break;
                    default: break;
                }
            }
        }
        const uint8_t* ks = SDL_GetKeyboardState(nullptr);
        inp.up = ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W];
        inp.down = ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S];
        inp.left = ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A] || ks[SDL_SCANCODE_O];
        inp.right = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D] || ks[SDL_SCANCODE_P];
        inp.fire = ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_RETURN];
    }
    void present() {
        SDL_UpdateTexture(tex, nullptr, g_fb, FB_W * 4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, nullptr, nullptr);
        SDL_RenderPresent(ren);
    }
    void shutdown() {
        if (tex) SDL_DestroyTexture(tex);
        if (ren) SDL_DestroyRenderer(ren);
        if (win) SDL_DestroyWindow(win);
        SDL_Quit();
    }
};
#endif
