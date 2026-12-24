#!/usr/bin/env python3
"""
Sorcery Ultra — 60-Second Dark-Fantasy Medieval Gameplay Soundtrack Generator!
Synthesizes a lush, atmospheric, seamlessly looping stereo WAV (44100Hz 16-bit)
with baroque harpsichord arpeggios, warm cathedral strings, deep cello bass, and
a mystical Renaissance flute melody in D Dorian / D Minor (zero harshness, gentle
background volume so original CPC SFX cut through clearly).
"""
import math
import os
import struct
import wave

OUT_WAV = "/home/dave/cpp_projects/SorceryUltra/assets/audio/gameplay_music.wav"
SR = 44100
BPM = 96.0
BEAT = 60.0 / BPM         # 0.625s per beat
BAR  = BEAT * 4.0         # 2.50s per bar
NUM_BARS = 24             # 24 bars = 60.0 seconds seamless loop!
TOTAL_SAMPLES = int(NUM_BARS * BAR * SR)

def midi_to_hz(m):
    return 440.0 * (2.0 ** ((m - 69) / 12.0))

buf_l = [0.0] * TOTAL_SAMPLES
buf_r = [0.0] * TOTAL_SAMPLES

def add_harpsichord(t0, dur, midi, vel=0.14, pan=0.0):
    hz = midi_to_hz(midi)
    i0 = int(t0 * SR)
    n = int(min(dur + 0.45, 2.5) * SR)
    gl = vel * math.sqrt(0.5 * (1.0 - pan))
    gr = vel * math.sqrt(0.5 * (1.0 + pan))
    w1 = 2.0 * math.pi * hz / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        # Crisp plucked attack + warm exponential decay
        env = min(1.0, t / 0.004) * math.exp(-t * 3.6)
        ph = w1 * k
        # Rich harpsichord harmonics (bright early, mellow later)
        br = math.exp(-t * 5.0)
        s = (0.58 * math.sin(ph) +
             0.30 * math.sin(2.0 * ph) * (0.5 + 0.5 * br) +
             0.18 * math.sin(3.0 * ph) * br +
             0.09 * math.sin(4.0 * ph) * br) * env
        buf_l[idx] += s * gl
        buf_r[idx] += s * gr

def add_pad(t0, dur, midis, vel=0.055):
    i0 = int(t0 * SR)
    n = int(dur * SR)
    ws = [2.0 * math.pi * midi_to_hz(m) / SR for m in midis]
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        # Soft swell in and fade out
        env = min(1.0, t / 0.45) * min(1.0, (dur - t) / 0.55)
        if env <= 0.0:
            continue
        sl = 0.0
        sr = 0.0
        for wi, w in enumerate(ws):
            # Gentle stereo detune for lush cathedral string choir
            a = math.sin(w * k) + 0.22 * math.sin(2.0 * w * k)
            b = math.sin(w * 1.0025 * k + wi) + 0.22 * math.sin(2.0 * w * 1.0025 * k)
            sl += a
            sr += b
        buf_l[idx] += (sl / len(ws)) * vel * env
        buf_r[idx] += (sr / len(ws)) * vel * env

def add_flute(t0, dur, midi, vel=0.11, pan=0.15):
    hz = midi_to_hz(midi)
    i0 = int(t0 * SR)
    n = int(dur * SR)
    gl = vel * math.sqrt(0.5 * (1.0 - pan))
    gr = vel * math.sqrt(0.5 * (1.0 + pan))
    w = 2.0 * math.pi * hz / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        env = min(1.0, t / 0.08) * min(1.0, max(0.0, (dur - t) / 0.14))
        vib = 1.0 + 0.004 * math.sin(2.0 * math.pi * 5.2 * t) * min(1.0, t / 0.25)
        ph = w * k * vib
        s = (0.82 * math.sin(ph) + 0.14 * math.sin(2.0 * ph) + 0.04 * math.sin(3.0 * ph)) * env
        buf_l[idx] += s * gl
        buf_r[idx] += s * gr

# 24-bar medieval dark-fantasy progression (A: 8 bars Dm/C/Bb/A, B: 8 bars Gm/F/C/Dm, C: 8 bars Bb/C/Dm/A)
CHORDS = [
    # Section A — Mysterious Castle Courtyard (Bars 0..7)
    (50, [50, 57, 62, 65]), # Dm
    (48, [48, 55, 60, 64]), # C
    (46, [46, 53, 58, 62]), # Bb
    (45, [45, 52, 57, 61]), # A
    (50, [50, 57, 62, 65]), # Dm
    (53, [53, 57, 60, 65]), # F
    (55, [55, 58, 62, 67]), # Gm
    (45, [45, 52, 57, 61]), # A
    # Section B — Enchanted Woods & Sanctuary (Bars 8..15)
    (55, [55, 58, 62, 67]), # Gm
    (53, [53, 57, 60, 65]), # F
    (48, [48, 55, 60, 64]), # C
    (50, [50, 57, 62, 65]), # Dm
    (46, [46, 53, 58, 62]), # Bb
    (55, [55, 58, 62, 67]), # Gm
    (48, [48, 55, 60, 64]), # C
    (45, [45, 52, 57, 61]), # A
    # Section C — Ancient Dungeons & Return (Bars 16..23)
    (46, [46, 53, 58, 62]), # Bb
    (48, [48, 55, 60, 64]), # C
    (50, [50, 57, 62, 65]), # Dm
    (53, [53, 57, 60, 65]), # F
    (55, [55, 58, 62, 67]), # Gm
    (50, [50, 57, 62, 65]), # Dm
    (46, [46, 53, 58, 62]), # Bb
    (45, [45, 52, 57, 61]), # A (resolves cleanly back to bar 0 Dm!)
]

# Delicate Renaissance flute melody phrases (bar, beat_off, dur_beats, midi)
MELODY = [
    # Section A
    (0, 0.0, 1.5, 74), (0, 1.5, 0.5, 76), (0, 2.0, 1.0, 77), (0, 3.0, 1.0, 76),
    (1, 0.0, 2.0, 72), (1, 2.0, 1.0, 74), (1, 3.0, 1.0, 72),
    (2, 0.0, 1.5, 70), (2, 1.5, 0.5, 72), (2, 2.0, 2.0, 74),
    (3, 0.0, 3.0, 69),
    (4, 0.0, 1.5, 74), (4, 1.5, 0.5, 77), (4, 2.0, 1.0, 81), (4, 3.0, 1.0, 79),
    (5, 0.0, 2.0, 77), (5, 2.0, 2.0, 76),
    (6, 0.0, 1.5, 74), (6, 1.5, 0.5, 72), (6, 2.0, 2.0, 70),
    (7, 0.0, 3.5, 69),
    # Section B (soaring mystical theme)
    (8,  0.0, 1.5, 79), (8,  1.5, 0.5, 77), (8,  2.0, 2.0, 74),
    (9,  0.0, 1.5, 77), (9,  1.5, 0.5, 76), (9,  2.0, 2.0, 72),
    (10, 0.0, 1.0, 72), (10, 1.0, 1.0, 74), (10, 2.0, 2.0, 76),
    (11, 0.0, 3.0, 74),
    (12, 0.0, 1.5, 77), (12, 1.5, 0.5, 79), (12, 2.0, 1.0, 81), (12, 3.0, 1.0, 79),
    (13, 0.0, 2.0, 77), (13, 2.0, 2.0, 74),
    (14, 0.0, 1.5, 76), (14, 1.5, 0.5, 74), (14, 2.0, 2.0, 72),
    (15, 0.0, 3.5, 73),
    # Section C (gentle reflective descent)
    (16, 0.0, 2.0, 74), (16, 2.0, 2.0, 77),
    (17, 0.0, 2.0, 76), (17, 2.0, 2.0, 72),
    (18, 0.0, 1.5, 74), (18, 1.5, 0.5, 76), (18, 2.0, 2.0, 77),
    (19, 0.0, 3.0, 81),
    (20, 0.0, 1.5, 79), (20, 1.5, 0.5, 77), (20, 2.0, 2.0, 74),
    (21, 0.0, 2.0, 76), (21, 2.0, 2.0, 74),
    (22, 0.0, 2.0, 70), (22, 2.0, 2.0, 72),
    (23, 0.0, 3.5, 69),
]

arp_pattern = [0, 1, 2, 3, 2, 1, 3, 2]
for bi, (bass, notes) in enumerate(CHORDS):
    bt = bi * BAR
    # Warm string pad & deep cello root
    add_pad(bt, BAR + 0.15, [bass - 12] + notes, vel=0.065)
    # Baroque harpsichord 8th-note arpeggio
    for step in range(8):
        m = notes[arp_pattern[step]]
        pan = -0.35 if (step % 2 == 0) else 0.35
        add_harpsichord(bt + step * (BEAT * 0.5), BEAT * 0.55, m, vel=0.105, pan=pan)
    # Deep plucked lute/bass pulse on beats 1 & 3
    add_harpsichord(bt, BEAT * 1.5, bass - 12, vel=0.14, pan=-0.1)
    add_harpsichord(bt + BEAT * 2.0, BEAT * 1.5, bass, vel=0.11, pan=0.1)

for bar_i, b_off, d_b, m in MELODY:
    add_flute(bar_i * BAR + b_off * BEAT, d_b * BEAT, m, vel=0.105, pan=0.12)

# Gentle master normalize & write 16-bit stereo WAV
peak = max(max(abs(x) for x in buf_l), max(abs(x) for x in buf_r), 1e-6)
scale = 0.62 / peak
raw = bytearray()
for i in range(TOTAL_SAMPLES):
    vl = max(-32767, min(32767, int(buf_l[i] * scale * 32767)))
    vr = max(-32767, min(32767, int(buf_r[i] * scale * 32767)))
    raw += struct.pack("<hh", vl, vr)

os.makedirs(os.path.dirname(OUT_WAV), exist_ok=True)
with wave.open(OUT_WAV, "wb") as wf:
    wf.setnchannels(2)
    wf.setsampwidth(2)
    wf.setframerate(SR)
    wf.writeframes(raw)

print(f"Generated 60s medieval gameplay soundtrack: {OUT_WAV} ({len(raw)/1024/1024:.1f} MB)")
