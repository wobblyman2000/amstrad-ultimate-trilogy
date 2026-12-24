#!/usr/bin/env python3
"""Generate an upbeat, lush 32-bit Synth-Arcade Ultimate Title Theme for Quack-A-Jack Ultimate."""
import math
import os
import struct
import wave

OUT = "/home/dave/cpp_projects/QuackAJackUltimate/assets/audio/title_music_ultimate.wav"
SR = 44100
BPM = 136.0
STEP = 60.0 / BPM / 4.0  # 16th note
BARS = 16
TOTAL_STEPS = BARS * 16
DUR = TOTAL_STEPS * STEP
N = int(SR * DUR)

def midi_hz(m):
    return 440.0 * (2.0 ** ((m - 69) / 12.0))

# Cheerful heroic arcade-fantasy chord progression (C major / A minor / F / G7 -> modulation)
CHORDS = [
    [60, 64, 67], [60, 64, 67], [57, 60, 64], [57, 60, 64],
    [53, 57, 60], [55, 59, 62], [60, 64, 67], [55, 59, 62],
    [62, 65, 69], [55, 59, 62], [60, 64, 67], [57, 60, 64],
    [53, 57, 60], [55, 59, 62], [55, 59, 62, 65], [60, 64, 67],
]

# Bouncy heroic 16-bar lead melody (MIDI notes, 0 = rest, -1 = sustain)
MELODY = [
    # Bar 1-4
    72, -1, 76, 79, 84, -1, 79, -1, 76, -1, 79, 76, 72, -1,  0,  0,
    72, -1, 76, 79, 84, -1, 86, -1, 84, -1, 79, -1, 76, -1,  0,  0,
    81, -1, 79, 76, 72, -1, 76, -1, 79, -1, 76, 72, 69, -1,  0,  0,
    72, -1, 74, 76, 79, -1, 76, -1, 74, -1, -1, -1,  0,  0, 74, 76,
    # Bar 5-8
    77, -1, 81, 84, 86, -1, 84, -1, 81, -1, 77, -1, 72, -1,  0,  0,
    79, -1, 83, 86, 88, -1, 86, -1, 83, -1, 79, -1, 74, -1,  0,  0,
    84, -1, 79, 76, 72, -1, 76, 79, 84, -1, 86, 84, 79, -1,  0,  0,
    79, -1, 83, 86, 83, -1, 79, -1, 74, -1, -1, -1,  0,  0, 72, 74,
    # Bar 9-12 (playful bridge)
    74, -1, 77, 81, 86, -1, 81, -1, 77, -1, 74, -1, 77, 81,  0,  0,
    79, -1, 83, 86, 91, -1, 86, -1, 83, -1, 79, -1, 74, -1,  0,  0,
    84, -1, 86, 88, 84, -1, 79, -1, 76, -1, 79, 84, 79, -1,  0,  0,
    81, -1, 79, 76, 72, -1, 76, -1, 81, -1, 79, -1, 76, -1,  0,  0,
    # Bar 13-16 (big finale cadence)
    77, -1, 81, 84, 89, -1, 86, -1, 84, -1, 81, -1, 77, -1,  0,  0,
    79, -1, 83, 86, 89, -1, 86, -1, 83, -1, 79, -1, 83, -1,  0,  0,
    86, -1, 83, 79, 83, -1, 86, -1, 89, -1, 86, 83, 79, -1, 83, -1,
    84, -1, -1, -1, 79, -1, 84, -1, 96, -1, -1, -1,  0,  0,  0,  0,
]

buf_l = [0.0] * N
buf_r = [0.0] * N

def add_note(start_s, dur_s, hz, amp, timbre="brass", pan=0.0):
    i0 = int(start_s * SR)
    i1 = min(N, int((start_s + dur_s) * SR))
    if i1 <= i0:
        return
    gl = math.sqrt(0.5 * (1.0 - pan))
    gr = math.sqrt(0.5 * (1.0 + pan))
    ln = i1 - i0
    for i in range(i0, i1):
        t = (i - i0) / SR
        u = (i - i0) / max(1, ln)
        if timbre == "brass":
            env = min(1.0, t / 0.018) * (1.0 - max(0.0, (u - 0.72) / 0.28))
            vib = 1.0 + 0.004 * math.sin(2.0 * math.pi * 5.8 * t)
            ph = 2.0 * math.pi * hz * vib * t
            v = (0.55 * math.sin(ph) + 0.28 * math.sin(2 * ph) + 0.14 * math.sin(3 * ph) + 0.07 * math.sin(4 * ph))
        elif timbre == "arp":
            env = min(1.0, t / 0.006) * math.exp(-t * 8.5)
            ph = 2.0 * math.pi * hz * t
            v = 0.65 * math.sin(ph) + 0.25 * math.sin(2 * ph) + 0.10 * math.sin(3 * ph)
        elif timbre == "bass":
            env = min(1.0, t / 0.008) * math.exp(-t * 3.8)
            ph = 2.0 * math.pi * hz * t
            v = 0.70 * math.sin(ph) + 0.25 * math.sin(2 * ph) + 0.12 * math.sin(3 * ph)
        else:  # pad
            env = math.sin(math.pi * u)
            ph = 2.0 * math.pi * hz * t
            v = 0.6 * math.sin(ph) + 0.3 * math.sin(ph * 1.003) + 0.1 * math.sin(2 * ph)
        s = v * env * amp
        buf_l[i] += s * gl
        buf_r[i] += s * gr

def add_drum(start_s, kind):
    i0 = int(start_s * SR)
    dur = 0.14 if kind == "kick" else (0.11 if kind == "snare" else 0.04)
    i1 = min(N, int((start_s + dur) * SR))
    seed = (i0 * 1103515245 + 12345) & 0x7FFFFFFF
    for i in range(i0, i1):
        t = (i - i0) / SR
        if kind == "kick":
            f = 135.0 * math.exp(-t * 28.0) + 42.0
            s = math.sin(2.0 * math.pi * f * t) * math.exp(-t * 22.0) * 0.28
        elif kind == "snare":
            seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
            nz = (seed / 0x7FFFFFFF) * 2.0 - 1.0
            s = (nz * 0.65 + math.sin(2.0 * math.pi * 190.0 * t) * 0.35) * math.exp(-t * 26.0) * 0.16
        else:
            seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
            nz = (seed / 0x7FFFFFFF) * 2.0 - 1.0
            s = nz * math.exp(-t * 75.0) * 0.07
        buf_l[i] += s
        buf_r[i] += s

# Render pads, arpeggios, bass, and drums
for bar in range(BARS):
    ch = CHORDS[bar]
    t_bar = bar * 16 * STEP
    for n in ch:
        add_note(t_bar, 16 * STEP, midi_hz(n), 0.075, "pad", 0.0)
    root = ch[0] - 12
    fifth = root + 7
    for st in range(16):
        t = t_bar + st * STEP
        # Sparkling arcade arpeggio
        an = ch[st % len(ch)] + (12 if (st // len(ch)) % 2 == 1 else 0)
        pan = -0.35 if (st % 2 == 0) else 0.35
        add_note(t, STEP * 1.4, midi_hz(an), 0.10, "arp", pan)
        # Bouncy octave bass
        if st in (0, 3, 6, 8, 10, 14):
            bn = root if st in (0, 6, 8) else (fifth if st == 10 else root + 12)
            add_note(t, STEP * 1.8, midi_hz(bn), 0.22, "bass", 0.0)
        # Crisp arcade percussion
        if st in (0, 8, 10):
            add_drum(t, "kick")
        if st in (4, 12):
            add_drum(t, "snare")
        if st % 2 == 0:
            add_drum(t, "hat")

# Render heroic brass/synth lead
i = 0
while i < len(MELODY):
    m = MELODY[i]
    if m > 0:
        j = i + 1
        while j < len(MELODY) and MELODY[j] == -1:
            j += 1
        add_note(i * STEP, (j - i) * STEP * 0.94, midi_hz(m), 0.23, "brass", 0.08)
        add_note(i * STEP, (j - i) * STEP * 0.94, midi_hz(m - 12), 0.09, "brass", -0.15)
        i = j
    else:
        i += 1

# Soft stereo delay & normalization
delay = int(SR * 0.22)
for i in range(delay, N):
    buf_l[i] += buf_r[i - delay] * 0.18
    buf_r[i] += buf_l[i - delay] * 0.18

peak = max(1e-6, max(max(abs(x) for x in buf_l), max(abs(x) for x in buf_r)))
scale = 0.88 / peak

os.makedirs(os.path.dirname(OUT), exist_ok=True)
with wave.open(OUT, "wb") as wf:
    wf.setnchannels(2)
    wf.setsampwidth(2)
    wf.setframerate(SR)
    frames = bytearray()
    for l, r in zip(buf_l, buf_r):
        frames += struct.pack("<hh",
                              int(max(-32767, min(32767, l * scale * 32767))),
                              int(max(-32767, min(32767, r * scale * 32767))))
    wf.writeframes(frames)

print(f"Wrote {OUT} ({DUR:.2f}s, {N} samples)")
