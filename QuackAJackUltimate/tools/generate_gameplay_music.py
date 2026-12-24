#!/usr/bin/env python3
"""
Quack-A-Jack Ultimate — Upbeat 45-Second Playful Arcade-Fantasy Gameplay Soundtrack!
Bouncy marimba/harpsichord groove, walking pizzicato bass, and cheerful flute melody
in G Major / E Minor (gentle background level so authentic 1984 SFX pop clearly).
"""
import math
import os
import struct
import wave

OUT_WAV = "/home/dave/cpp_projects/QuackAJackUltimate/assets/audio/gameplay_music.wav"
SR = 44100
BPM = 128.0
BEAT = 60.0 / BPM
BAR = BEAT * 4.0
NUM_BARS = 24  # 45.0s seamless loop
TOTAL_SAMPLES = int(round(NUM_BARS * BAR * SR))

def m2hz(m): return 440.0 * (2.0 ** ((m - 69) / 12.0))

buf_l = [0.0] * TOTAL_SAMPLES
buf_r = [0.0] * TOTAL_SAMPLES

def add_marimba(t0, dur, midi, vel=0.14, pan=0.0):
    hz = m2hz(midi)
    i0 = int(t0 * SR)
    n = int(min(dur + 0.25, 0.7) * SR)
    gl = vel * math.sqrt(0.5 * (1.0 - pan))
    gr = vel * math.sqrt(0.5 * (1.0 + pan))
    w = 2.0 * math.pi * hz / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        env = min(1.0, t / 0.003) * math.exp(-t * 8.5)
        s = (0.76 * math.sin(w * k) + 0.20 * math.sin(4.0 * w * k) * math.exp(-t * 18.0)) * env
        buf_l[idx] += s * gl
        buf_r[idx] += s * gr

def add_bass(t0, dur, midi, vel=0.18):
    hz = m2hz(midi)
    i0 = int(t0 * SR)
    n = int(min(dur + 0.12, 0.5) * SR)
    w = 2.0 * math.pi * hz / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        env = min(1.0, t / 0.005) * math.exp(-t * 6.5)
        s = (0.75 * math.sin(w * k) + 0.25 * math.sin(2.0 * w * k)) * env * vel
        buf_l[idx] += s; buf_r[idx] += s

def add_lead(t0, dur, midi, vel=0.11, pan=0.12):
    hz = m2hz(midi)
    i0 = int(t0 * SR)
    n = int(dur * SR)
    gl = vel * math.sqrt(0.5 * (1.0 - pan))
    gr = vel * math.sqrt(0.5 * (1.0 + pan))
    w = 2.0 * math.pi * hz / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        env = min(1.0, t / 0.025) * min(1.0, max(0.0, (dur - t) / 0.06))
        s = (0.68 * math.sin(w * k) + 0.22 * math.sin(2.0 * w * k) + 0.10 * math.sin(3.0 * w * k)) * env
        buf_l[idx] += s * gl; buf_r[idx] += s * gr

CHORDS = [
    (55, [55, 59, 62, 67]), (52, [52, 55, 59, 64]), (48, [48, 52, 55, 60]), (50, [50, 54, 57, 62]),
    (55, [55, 59, 62, 67]), (57, [57, 60, 64, 69]), (48, [48, 52, 55, 60]), (50, [50, 54, 57, 62]),
    (52, [52, 55, 59, 64]), (55, [55, 59, 62, 67]), (48, [48, 52, 55, 60]), (50, [50, 54, 57, 62]),
    (52, [52, 55, 59, 64]), (57, [57, 60, 64, 69]), (48, [48, 52, 55, 60]), (50, [50, 54, 57, 62]),
    (48, [48, 52, 55, 60]), (50, [50, 54, 57, 62]), (55, [55, 59, 62, 67]), (52, [52, 55, 59, 64]),
    (57, [57, 60, 64, 69]), (50, [50, 54, 57, 62]), (55, [55, 59, 62, 67]), (50, [50, 54, 57, 62]),
]
MEL_PAT = [
    (0.0, 0.5, 0), (0.5, 0.5, 1), (1.0, 1.0, 2), (2.0, 0.5, 3), (2.5, 0.5, 2), (3.0, 1.0, 1),
]
for bi, (bass, notes) in enumerate(CHORDS):
    bt = bi * BAR
    for b in range(4):
        add_bass(bt + b * BEAT, BEAT * 0.8, bass - 12 if (b % 2 == 0) else bass - 5, vel=0.17)
        add_marimba(bt + b * BEAT + BEAT * 0.5, BEAT * 0.45, notes[b % 4] + 12, vel=0.10, pan=-0.3 if (b % 2 == 0) else 0.3)
    for bo, db, ni in MEL_PAT:
        shift = 12 if (bi % 4 != 3) else 12
        add_lead(bt + bo * BEAT, db * BEAT * 0.9, notes[ni] + shift, vel=0.10, pan=0.15)

peak = max(max(abs(x) for x in buf_l), max(abs(x) for x in buf_r), 1e-6)
scale = 0.62 / peak
raw = bytearray()
for i in range(TOTAL_SAMPLES):
    raw += struct.pack("<hh", max(-32767, min(32767, int(buf_l[i] * scale * 32767))),
                             max(-32767, min(32767, int(buf_r[i] * scale * 32767))))
with wave.open(OUT_WAV, "wb") as wf:
    wf.setnchannels(2); wf.setsampwidth(2); wf.setframerate(SR); wf.writeframes(raw)
print(f"Generated 45s Quack-A-Jack gameplay soundtrack: {OUT_WAV}")
