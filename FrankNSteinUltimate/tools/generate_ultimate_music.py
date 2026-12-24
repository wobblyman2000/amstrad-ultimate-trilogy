#!/usr/bin/env python3
"""Generate Gothic Pipe-Organ Ultimate Title Theme + Spooky-Upbeat Lab Gameplay Music for Frank 'N' Stein Ultimate."""
import math
import os
import struct
import wave

OUT_DIR = "/home/dave/cpp_projects/FrankNSteinUltimate/assets/audio"
os.makedirs(OUT_DIR, exist_ok=True)
SR = 44100

def midi_hz(m):
    return 440.0 * (2.0 ** ((m - 69) / 12.0))

def write_stereo_wav(path, buf_l, buf_r):
    peak = max(1e-6, max(max(abs(x) for x in buf_l), max(abs(x) for x in buf_r)))
    scale = 0.88 / peak
    with wave.open(path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        frames = bytearray()
        for l, r in zip(buf_l, buf_r):
            frames += struct.pack("<hh",
                                  int(max(-32767, min(32767, l * scale * 32767))),
                                  int(max(-32767, min(32767, r * scale * 32767))))
        wf.writeframes(frames)

def render_track(path, bpm, chords, melody, organ_mode=True):
    step = 60.0 / bpm / 4.0
    bars = len(chords)
    dur = bars * 16 * step
    n = int(SR * dur)
    bl = [0.0] * n
    br = [0.0] * n

    def add_note(t0, d_s, hz, amp, timbre, pan=0.0):
        i0 = int(t0 * SR)
        i1 = min(n, int((t0 + d_s) * SR))
        if i1 <= i0:
            return
        gl = math.sqrt(0.5 * (1.0 - pan))
        gr = math.sqrt(0.5 * (1.0 + pan))
        ln = i1 - i0
        for i in range(i0, i1):
            t = (i - i0) / SR
            u = (i - i0) / max(1, ln)
            if timbre == "organ":
                env = min(1.0, t / 0.025) * (1.0 - max(0.0, (u - 0.82) / 0.18))
                ph = 2.0 * math.pi * hz * t
                v = 0.48 * math.sin(ph) + 0.30 * math.sin(2 * ph) + 0.18 * math.sin(3 * ph) + 0.12 * math.sin(4 * ph) + 0.06 * math.sin(6 * ph)
            elif timbre == "harpsichord":
                env = min(1.0, t / 0.004) * math.exp(-t * 6.5)
                ph = 2.0 * math.pi * hz * t
                v = 0.45 * math.sin(ph) + 0.35 * math.sin(2 * ph) + 0.22 * math.sin(3 * ph) + 0.14 * math.sin(4 * ph)
            elif timbre == "bass":
                env = min(1.0, t / 0.01) * math.exp(-t * 3.2)
                ph = 2.0 * math.pi * hz * t
                v = 0.72 * math.sin(ph) + 0.28 * math.sin(2 * ph) + 0.12 * math.sin(3 * ph)
            else:  # strings pad
                env = math.sin(math.pi * u)
                ph = 2.0 * math.pi * hz * t
                v = 0.55 * math.sin(ph) + 0.32 * math.sin(ph * 1.004) + 0.15 * math.sin(2 * ph)
            s = v * env * amp
            bl[i] += s * gl
            br[i] += s * gr

    def add_perc(t0, kind):
        i0 = int(t0 * SR)
        d_s = 0.24 if kind == "timpani" else 0.06
        i1 = min(n, int((t0 + d_s) * SR))
        seed = (i0 * 1103515245 + 12345) & 0x7FFFFFFF
        for i in range(i0, i1):
            t = (i - i0) / SR
            if kind == "timpani":
                f = 92.0 * math.exp(-t * 14.0) + 52.0
                s = math.sin(2.0 * math.pi * f * t) * math.exp(-t * 10.0) * 0.28
            else:
                seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
                nz = (seed / 0x7FFFFFFF) * 2.0 - 1.0
                s = nz * math.exp(-t * 58.0) * 0.08
            bl[i] += s
            br[i] += s

    for b, ch in enumerate(chords):
        tb = b * 16 * step
        for note in ch:
            add_note(tb, 16 * step, midi_hz(note), 0.08 if organ_mode else 0.055, "strings", 0.0)
        root = ch[0] - 12
        fifth = root + 7
        for st in range(16):
            t = tb + st * step
            an = ch[st % len(ch)] + (12 if (st // len(ch)) % 2 == 1 else 0)
            add_note(t, step * 1.5, midi_hz(an), 0.11 if organ_mode else 0.095, "harpsichord", -0.35 if (st % 2 == 0) else 0.35)
            if st in (0, 4, 8, 12):
                add_note(t, step * 2.2, midi_hz(root if st in (0, 8) else fifth), 0.20, "bass", 0.0)
            if st in (0, 8):
                add_perc(t, "timpani")
            if st % 4 == 2:
                add_perc(t, "tick")

    i = 0
    while i < len(melody):
        m = melody[i]
        if m > 0:
            j = i + 1
            while j < len(melody) and melody[j] == -1:
                j += 1
            timb = "organ" if organ_mode else "harpsichord"
            add_note(i * step, (j - i) * step * 0.95, midi_hz(m), 0.24 if organ_mode else 0.20, timb, 0.08)
            if organ_mode:
                add_note(i * step, (j - i) * step * 0.95, midi_hz(m - 12), 0.12, "organ", -0.14)
            i = j
        else:
            i += 1

    # Cathedral reverb echo
    d1, d2 = int(SR * 0.21), int(SR * 0.37)
    for i in range(d2, n):
        bl[i] += br[i - d1] * 0.22 + bl[i - d2] * 0.12
        br[i] += bl[i - d1] * 0.22 + br[i - d2] * 0.12

    write_stereo_wav(path, bl, br)
    print(f"Wrote {path} ({dur:.2f}s)")

# 1. Dramatic Gothic Pipe-Organ Title Theme (D minor harmonic — Bach-meets-Frankenstein!)
TITLE_CHORDS = [
    [50, 53, 57], [50, 53, 57], [55, 58, 62], [57, 61, 64],
    [50, 53, 57], [58, 62, 65], [55, 58, 62], [57, 61, 64],
    [50, 53, 57], [57, 61, 64], [58, 62, 65], [55, 58, 62],
    [53, 57, 60], [55, 58, 62], [57, 61, 64], [50, 53, 57],
]
TITLE_MELODY = [
    74, -1, 73, 74, 77, -1, 74, -1, 69, -1, 70, 69, 65, -1,  0,  0,
    74, -1, 77, 81, 82, -1, 81, -1, 77, -1, 74, -1, 73, -1,  0,  0,
    79, -1, 77, 74, 70, -1, 74, -1, 79, -1, 82, -1, 81, -1,  0,  0,
    81, -1, 79, 77, 76, -1, 73, -1, 69, -1, -1, -1,  0,  0, 73, 76,
    74, -1, 77, 81, 86, -1, 81, -1, 77, -1, 74, -1, 70, -1,  0,  0,
    82, -1, 81, 79, 77, -1, 74, -1, 79, -1, 77, 74, 70, -1,  0,  0,
    79, -1, 77, 76, 74, -1, 73, -1, 76, -1, 79, -1, 81, -1,  0,  0,
    85, -1, 81, 79, 76, -1, 73, -1, 69, -1, 73, 76, 81, -1,  0,  0,
    86, -1, 84, 82, 81, -1, 79, -1, 77, -1, 76, 74, 73, -1,  0,  0,
    76, -1, 79, 81, 85, -1, 81, -1, 79, -1, 76, -1, 73, -1,  0,  0,
    82, -1, 86, 82, 81, -1, 77, -1, 79, -1, 82, 79, 77, -1,  0,  0,
    79, -1, 77, 74, 70, -1, 74, -1, 76, -1, 79, -1, 81, -1,  0,  0,
    77, -1, 81, 84, 81, -1, 77, -1, 74, -1, 77, -1, 81, -1,  0,  0,
    79, -1, 82, 86, 82, -1, 79, -1, 74, -1, 79, -1, 82, -1,  0,  0,
    81, -1, 85, 81, 79, -1, 76, -1, 73, -1, 76, 79, 85, -1, 81, -1,
    86, -1, -1, -1, 81, -1, 74, -1, 86, -1, -1, -1,  0,  0,  0,  0,
]

# 2. Spooky-Upbeat 45s Gothic Laboratory Gameplay Music (A minor quirky arcade-harpsichord)
GAME_CHORDS = [
    [57, 60, 64], [57, 60, 64], [53, 57, 60], [52, 56, 59],
    [57, 60, 64], [50, 53, 57], [52, 56, 59], [57, 60, 64],
    [60, 64, 67], [55, 59, 62], [57, 60, 64], [52, 56, 59],
    [53, 57, 60], [50, 53, 57], [52, 56, 59], [57, 60, 64],
    [57, 60, 64], [55, 59, 62], [53, 57, 60], [52, 56, 59],
    [50, 53, 57], [52, 56, 59], [57, 60, 64], [52, 56, 59],
]
GAME_MELODY = []
motifs = [
    [69, 72, 76, 72, 69, 71, 72, 0,  76, 75, 76, 79, 76, 72, 69, 0],
    [69, 72, 76, 81, 79, 76, 72, 0,  71, 74, 76, 74, 71, 68, 64, 0],
    [77, 76, 72, 69, 72, 76, 77, 0,  76, 74, 71, 68, 71, 74, 76, 0],
    [76, 79, 81, 79, 76, 72, 69, 0,  71, 68, 64, 68, 71, 76, 69, 0],
]
for b in range(len(GAME_CHORDS)):
    GAME_MELODY.extend(motifs[b % len(motifs)])

if __name__ == "__main__":
    render_track(os.path.join(OUT_DIR, "title_music_ultimate.wav"), 124.0, TITLE_CHORDS, TITLE_MELODY, organ_mode=True)
    render_track(os.path.join(OUT_DIR, "gameplay_music.wav"), 128.0, GAME_CHORDS, GAME_MELODY, organ_mode=False)
