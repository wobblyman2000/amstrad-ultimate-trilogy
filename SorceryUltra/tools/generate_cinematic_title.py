#!/usr/bin/env python3
"""
Sorcery Ultra — Faithful Cinematic Orchestral Reimagining of the 1985 Sorcery Title Theme!
Reads the EXACT 3-channel streams from SORCERY.BIN (&24B2, &2572, &25F4, &2736):
  - Ch0 (&2572): The iconic C-minor Sorcery lead melody (G-A-B-C-Eb-C-Eb-D-C-B-C...)
                 -> Bold heroic French Horns + Symphonic Strings (+ soaring octave Violins in Act 2!)
  - Ch2 (&2736): Exact 4-tick (80ms) echo/canon of Ch0
                 -> Stereo-panned warm orchestral strings & woodwinds for haunting cathedral depth
  - Ch1 (&25F4): Rapid 4-tick (80ms) descending chromatic octave-jumping arpeggio
                 -> Crisp concert harp & celesta plucks (fast 4ms attack, zero muddiness!)
  - Foundation:  Deep orchestral contrabass & timpani accents locked to the exact melody downbeats,
                 plus a light, clear concert-hall stereo reverb.
Leaves assets/audio/title_music_cpc.wav 100% untouched.
"""
import math
import os
import struct
import wave

RAM_PATH = "/home/dave/.gemini/antigravity/brain/2744728c-3d0d-45e3-8478-f2933b4a5131/scratch/sorcery_ram.bin"
OUT_WAV  = "/home/dave/cpp_projects/SorceryUltra/assets/audio/title_music_cinematic.wav"

with open(RAM_PATH, "rb") as f:
    mem = f.read()

SR = 44100
TICK_DUR = 1.0 / 50.0  # Exact 50Hz PAL timing
AY_CLOCK = 1000000.0
TOTAL_TICKS = 640
CYCLE_SEC = TOTAL_TICKS * TICK_DUR  # 12.80s exact original loop length
NUM_CYCLES = 2                      # 25.60s (Act 1: Crisp Chamber Orchestra -> Act 2: Full Epic Symphony!)
TOTAL_SAMPLES = int(round(NUM_CYCLES * CYCLE_SEC * SR))

# Decode exact (start_sec, dur_sec, freq_hz) note events for Ch0, Ch1, Ch2
ch_starts = [0x2572, 0x25F4, 0x2736]
ch_notes = []
for ch, start in enumerate(ch_starts):
    notes = []
    t_tick = 0
    p = start
    while t_tick < TOTAL_TICKS:
        note_idx = mem[p]
        dur = mem[p + 1]
        p += 2
        if note_idx > 0x80:
            break
        dur = min(dur, TOTAL_TICKS - t_tick)
        if note_idx != 0x80:
            tp = struct.unpack_from("<H", mem, 0x24B2 + note_idx * 2)[0]
            freq = AY_CLOCK / (16.0 * tp) if tp > 0 else 0.0
            if freq > 20.0:
                notes.append((t_tick * TICK_DUR, dur * TICK_DUR, freq))
        t_tick += dur
    ch_notes.append(notes)

buf_l = [0.0] * TOTAL_SAMPLES
buf_r = [0.0] * TOTAL_SAMPLES

def add_horn_lead(t0, dur, hz, vel=0.28, pan=0.15):
    """Crisp, bold cinematic French Horn + Solo Cello/Brass lead with punchy 8ms attack so every note is unmistakable!"""
    i0 = int(t0 * SR)
    tail = 0.06
    n = int((dur + tail) * SR)
    gl = vel * math.sqrt(0.5 * (1.0 - pan))
    gr = vel * math.sqrt(0.5 * (1.0 + pan))
    w1 = 2.0 * math.pi * hz / SR
    w2 = 2.0 * math.pi * (hz * 1.0022) / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        # Punchy, crisp staccato-friendly envelope matching original 1985 rhythm!
        if t < 0.008:
            env = t / 0.008
        elif t < dur * 0.90:
            env = 1.0 - 0.12 * (t / max(0.05, dur))
        else:
            env = 0.88 * math.exp(-(t - dur * 0.90) * 24.0)
        p1, p2 = w1 * k, w2 * k
        # Rich heroic horn/strings timbre: strong fundamental + warm 2nd/3rd/4th harmonics
        sl = 0.50 * math.sin(p1) + 0.30 * math.sin(2.0 * p1) + 0.16 * math.sin(3.0 * p2) + 0.08 * math.sin(4.0 * p1)
        sr = 0.50 * math.sin(p2) + 0.30 * math.sin(2.0 * p2) + 0.16 * math.sin(3.0 * p1) + 0.08 * math.sin(4.0 * p2)
        buf_l[idx] += sl * env * gl
        buf_r[idx] += sr * env * gr

def add_violin_octave(t0, dur, hz, vel=0.16, pan=-0.12):
    """Soaring crisp orchestral violins an octave above the melody for Act 2 epic swell."""
    i0 = int(t0 * SR)
    n = int((dur + 0.08) * SR)
    gl = vel * math.sqrt(0.5 * (1.0 - pan))
    gr = vel * math.sqrt(0.5 * (1.0 + pan))
    w1 = 2.0 * math.pi * hz / SR
    w2 = 2.0 * math.pi * (hz * 1.003) / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        if t < 0.015:
            env = t / 0.015
        elif t < dur * 0.92:
            env = 1.0
        else:
            env = math.exp(-(t - dur * 0.92) * 18.0)
        vib = 1.0 + 0.004 * math.sin(2.0 * math.pi * 5.8 * t) * min(1.0, t / 0.10)
        p1, p2 = w1 * k * vib, w2 * k * vib
        sl = 0.58 * math.sin(p1) + 0.26 * math.sin(2.0 * p1) + 0.12 * math.sin(3.0 * p2)
        sr = 0.58 * math.sin(p2) + 0.26 * math.sin(2.0 * p2) + 0.12 * math.sin(3.0 * p1)
        buf_l[idx] += sl * env * gl
        buf_r[idx] += sr * env * gr

def add_harp_pluck(t0, dur, hz, vel=0.15, pan=0.0):
    """Razor-crisp concert harp & celesta pluck for Ch1's rapid 4-tick octave-jumping arpeggio!"""
    i0 = int(t0 * SR)
    n = int(min(dur + 0.18, 0.35) * SR)
    gl = vel * math.sqrt(0.5 * (1.0 - pan))
    gr = vel * math.sqrt(0.5 * (1.0 + pan))
    w = 2.0 * math.pi * hz / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        # Fast 3ms pluck attack + crisp decay so 80ms rapid notes NEVER blur together!
        env = min(1.0, t / 0.003) * math.exp(-t * 11.5)
        ph = w * k
        s = (0.68 * math.sin(ph) + 0.24 * math.sin(2.0 * ph) * math.exp(-t * 8.0) + 0.08 * math.sin(3.0 * ph) * math.exp(-t * 16.0)) * env
        buf_l[idx] += s * gl
        buf_r[idx] += s * gr

def add_contrabass(t0, dur, hz, vel=0.20):
    """Deep, tight orchestral contrabass & cello foundation one octave below Ch0."""
    i0 = int(t0 * SR)
    n = int((dur + 0.07) * SR)
    w = 2.0 * math.pi * hz / SR
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        env = min(1.0, t / 0.012) * (1.0 if t < dur * 0.90 else math.exp(-(t - dur * 0.90) * 18.0))
        ph = w * k
        s = (0.72 * math.sin(ph) + 0.22 * math.sin(2.0 * ph) + 0.06 * math.sin(3.0 * ph)) * env * vel
        buf_l[idx] += s
        buf_r[idx] += s

def add_timpani(t0, hz=65.4, vel=0.22):
    """Punchy cinematic timpani hit on major accents (C2 / G2)."""
    i0 = int(t0 * SR)
    n = int(0.45 * SR)
    ph = 0.0
    for k in range(n):
        idx = (i0 + k) % TOTAL_SAMPLES
        t = k / float(SR)
        f = hz * (1.0 + 0.18 * math.exp(-t * 32.0))
        ph += 2.0 * math.pi * f / SR
        env = min(1.0, t / 0.004) * math.exp(-t * 6.5)
        s = (0.82 * math.sin(ph) + 0.18 * math.sin(1.5 * ph) * math.exp(-t * 12.0)) * env * vel
        buf_l[idx] += s
        buf_r[idx] += s

for cyc in range(NUM_CYCLES):
    off = cyc * CYCLE_SEC
    epic = (cyc == 1)

    # 1. Ch0 (&2572): THE ICONIC SORCERY MELODY — loud, proud, crisp, and unmistakable!
    for t0, dur, f in ch_notes[0]:
        add_horn_lead(off + t0, dur, f, vel=0.30 if not epic else 0.34, pan=0.14)
        # Tight contrabass doubling one octave down for rich cinematic weight
        add_contrabass(off + t0, dur, f * 0.5, vel=0.17 if not epic else 0.22)
        # In Act 2, soaring violins join an octave above the melody!
        if epic:
            add_violin_octave(off + t0, dur, f * 2.0, vel=0.16, pan=-0.16)

    # 2. Ch2 (&2736): THE CLASSIC 4-TICK ECHO OF THE MELODY — panned opposite for wide orchestral stereo!
    for t0, dur, f in ch_notes[2]:
        add_horn_lead(off + t0, dur, f, vel=0.14 if not epic else 0.16, pan=-0.38)

    # 3. Ch1 (&25F4): THE RAPID 4-TICK DESCENDING OCTAVE ARPEGGIO — razor-crisp concert harp & celesta!
    for idx, (t0, dur, f) in enumerate(ch_notes[1]):
        pan = -0.32 if (idx % 2 == 0) else 0.32
        add_harp_pluck(off + t0, dur, f, vel=0.14 if not epic else 0.16, pan=pan)

    # 4. Crisp cinematic timpani accents on major 16-tick (0.32s) structural beats in Act 2
    if epic:
        for t0, dur, f in ch_notes[0]:
            if dur >= 0.30:  # 16-tick accented notes in the exact melody!
                tf = f * 0.25
                while tf < 55.0: tf *= 2.0
                add_timpani(off + t0, hz=tf, vel=0.20)

# Clean, light concert-hall stereo ambience (16% wet — adds lush space WITHOUT blurring fast notes!)
taps_l = [(int(0.029 * SR), 0.11), (int(0.067 * SR), 0.08), (int(0.119 * SR), 0.05)]
taps_r = [(int(0.033 * SR), 0.11), (int(0.073 * SR), 0.08), (int(0.127 * SR), 0.05)]
wet_l = [0.0] * TOTAL_SAMPLES
wet_r = [0.0] * TOTAL_SAMPLES
for i in range(TOTAL_SAMPLES):
    sl, sr = buf_l[i], buf_r[i]
    for dly, g in taps_l: sl += buf_r[(i - dly) % TOTAL_SAMPLES] * g
    for dly, g in taps_r: sr += buf_l[(i - dly) % TOTAL_SAMPLES] * g
    wet_l[i], wet_r[i] = sl, sr

peak = max(max(abs(x) for x in wet_l), max(abs(x) for x in wet_r), 1e-6)
scale = 0.82 / peak
raw = bytearray()
for i in range(TOTAL_SAMPLES):
    vl = max(-32767, min(32767, int(wet_l[i] * scale * 32767)))
    vr = max(-32767, min(32767, int(wet_r[i] * scale * 32767)))
    raw += struct.pack("<hh", vl, vr)

os.makedirs(os.path.dirname(OUT_WAV), exist_ok=True)
with wave.open(OUT_WAV, "wb") as wf:
    wf.setnchannels(2)
    wf.setsampwidth(2)
    wf.setframerate(SR)
    wf.writeframes(raw)

print(f"Generated faithful cinematic Sorcery title theme: {OUT_WAV} ({TOTAL_SAMPLES/SR:.2f}s stereo, {len(raw)/1024/1024:.1f} MB)")
