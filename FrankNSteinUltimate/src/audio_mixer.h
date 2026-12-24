#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <thread>
#include <atomic>

#ifdef MISTER_FBDEV
#include <chrono>
#include <fcntl.h>
#include <signal.h>
#ifndef F_SETPIPE_SZ
#define F_SETPIPE_SZ 1031
#endif
#else
#include <SDL2/SDL.h>
#endif

struct WavClip {
    std::vector<int16_t> samples;
    int sample_rate = 22050;
};

struct ActiveVoice {
    const WavClip* clip = nullptr;
    double pos = 0.0;
    double pitch = 1.0;
    float gain = 1.0f;
    bool loop = false;
    bool is_music = false;
};

class AudioMixer {
public:
    static constexpr int OUT_RATE = 22050;
    std::unordered_map<std::string, WavClip> clips;
    std::vector<ActiveVoice> voices;
    std::mutex mtx;
    std::atomic<bool> muted{false};
    std::atomic<bool> running{false};

#ifdef MISTER_FBDEV
    std::thread audio_thread;
    FILE* aplay_pipe = nullptr;
#else
    SDL_AudioDeviceID dev_id = 0;
#endif

    bool load_wav(const std::string& name, const std::string& path) {
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return false;
        uint8_t hdr[44];
        if (std::fread(hdr, 1, 44, f) != 44) { std::fclose(f); return false; }
        // Find 'data' chunk robustly
        uint32_t sr = hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | (hdr[27] << 24);
        std::fseek(f, 12, SEEK_SET);
        WavClip clip;
        clip.sample_rate = (int)sr;
        while (!std::feof(f)) {
            char cid[4];
            uint32_t csz = 0;
            if (std::fread(cid, 1, 4, f) != 4) break;
            if (std::fread(&csz, 4, 1, f) != 1) break;
            if (std::memcmp(cid, "data", 4) == 0) {
                clip.samples.resize(csz / 2);
                std::fread(clip.samples.data(), 2, clip.samples.size(), f);
                break;
            } else {
                std::fseek(f, (long)csz, SEEK_CUR);
            }
        }
        std::fclose(f);
        if (clip.samples.empty()) return false;
        clips[name] = std::move(clip);
        return true;
    }

    void play(const std::string& name, float pitch = 1.0f, float gain = 0.85f, bool loop = false, bool is_music = false) {
        if (muted.load() && !is_music) return;
        auto it = clips.find(name);
        if (it == clips.end()) return;
        std::lock_guard<std::mutex> lk(mtx);
        if (is_music) {
            for (auto& v : voices) {
                if (v.is_music) return; // already playing
            }
        }
        ActiveVoice v;
        v.clip = &it->second;
        v.pos = 0.0;
        v.pitch = pitch * (double)v.clip->sample_rate / (double)OUT_RATE;
        v.gain = gain;
        v.loop = loop;
        v.is_music = is_music;
        voices.push_back(v);
    }

    void stop_music() {
        std::lock_guard<std::mutex> lk(mtx);
        std::vector<ActiveVoice> keep;
        for (auto& v : voices) if (!v.is_music) keep.push_back(v);
        voices.swap(keep);
    }

    void mix(int16_t* out, int frames) {
        std::memset(out, 0, frames * sizeof(int16_t));
        if (muted.load()) return;
        std::lock_guard<std::mutex> lk(mtx);
        for (int i = 0; i < frames; ++i) {
            float acc = 0.0f;
            for (auto& v : voices) {
                if (!v.clip) continue;
                int idx = (int)v.pos;
                if (idx >= (int)v.clip->samples.size()) {
                    if (v.loop) {
                        v.pos = std::fmod(v.pos, (double)v.clip->samples.size());
                        idx = (int)v.pos;
                    } else {
                        v.clip = nullptr;
                        continue;
                    }
                }
                acc += (v.clip->samples[idx] / 32768.0f) * v.gain;
                v.pos += v.pitch;
            }
            if (acc > 0.98f) acc = 0.98f;
            if (acc < -0.98f) acc = -0.98f;
            out[i] = (int16_t)(acc * 32767.0f);
        }
        std::vector<ActiveVoice> keep;
        for (auto& v : voices) if (v.clip != nullptr) keep.push_back(v);
        voices.swap(keep);
    }

#ifdef MISTER_FBDEV
    bool init() {
        signal(SIGPIPE, SIG_IGN);
        aplay_pipe = popen("aplay -q -t raw -f S16_LE -r 22050 -c 1 --buffer-time=35000 --period-time=10000 2>/dev/null", "w");
        if (!aplay_pipe) return false;
        // Shrink kernel pipe buffer from 64KB (~1.5s!) to 4KB (~45ms max) and disable stdio buffering
        fcntl(fileno(aplay_pipe), F_SETPIPE_SZ, 4096);
        setvbuf(aplay_pipe, nullptr, _IONBF, 0);
        running.store(true);
        audio_thread = std::thread([this]() {
            int16_t buf[256];
            auto next_tick = std::chrono::steady_clock::now();
            const auto chunk_dur = std::chrono::microseconds(11610); // 256 / 22050 s
            while (running.load()) {
                mix(buf, 256);
                if (std::fwrite(buf, sizeof(int16_t), 256, aplay_pipe) != 256) {
                    break;
                }
                next_tick += chunk_dur;
                auto now = std::chrono::steady_clock::now();
                if (next_tick > now) {
                    std::this_thread::sleep_until(next_tick);
                } else if (now - next_tick > std::chrono::milliseconds(40)) {
                    next_tick = now;
                }
            }
        });
        return true;
    }

    void shutdown() {
        running.store(false);
        if (audio_thread.joinable()) audio_thread.join();
        if (aplay_pipe) { pclose(aplay_pipe); aplay_pipe = nullptr; }
    }
#else
    static void sdl_cb(void* userdata, uint8_t* stream, int len) {
        auto* self = (AudioMixer*)userdata;
        self->mix((int16_t*)stream, len / 2);
    }
    bool init() {
        SDL_AudioSpec want{}, have{};
        want.freq = OUT_RATE;
        want.format = AUDIO_S16LSB;
        want.channels = 1;
        want.samples = 512;
        want.callback = sdl_cb;
        want.userdata = this;
        dev_id = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (dev_id == 0) return false;
        SDL_PauseAudioDevice(dev_id, 0);
        return true;
    }
    void shutdown() {
        if (dev_id) { SDL_CloseAudioDevice(dev_id); dev_id = 0; }
    }
#endif
};
