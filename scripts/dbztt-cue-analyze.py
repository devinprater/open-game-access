#!/usr/bin/env python3
"""dbztt-cue-analyze.py -- measure the dbztt cue render's actual bytes.

Reads battle-cue.wav / field-cue.wav plus their per-frame CSV traces (written by
dbztt-cue-render.cpp, which mirrors the shipped CueSynth encoding) and reports, per named
window, the carrier frequency found by Goertzel, the left/right RMS balance, the pulse
rate from a 25 Hz envelope, and the peak level in dBFS. Windows match the render script's
scripted timeline; a control bin at 60% of the carrier shows the measurement is not
just noise.

This proves the ENCODING the adapter's snapshot values produce (frequencies, pan, rate,
level). It does not prove the Swift/Kotlin synth byte-for-byte; the shipped synths are
the reference and a drift in their constants means re-running this analysis.
"""
import math, struct, sys

rate = 32768.0
FRAME = 546  # samples per 60 fps frame (32768 / 60)

def read_wav(path):
    d = open(path, "rb").read()
    assert d[:4] == b"RIFF" and d[8:12] == b"WAVE", "not a wav"
    pos = 12; fmt = None; data = None
    while pos + 8 <= len(d):
        tag = d[pos:pos+4]; size = struct.unpack_from("<I", d, pos+4)[0]
        body = d[pos+8:pos+8+size]
        if tag == b"fmt ": fmt = struct.unpack_from("<HHIIHH", body, 0)
        elif tag == b"data": data = body
        pos += 8 + size + (size & 1)
    assert fmt and data
    ch, bits = fmt[1], fmt[5]
    assert bits == 16
    n = len(data) // 2
    s = struct.unpack_from("<%dh" % n, data, 0)
    L = s[0::2]; R = s[1::2] if ch == 2 else s[0::2]
    return L, R

def goertzel(x, start, count, hz):
    start = max(0, start); count = min(count, len(x) - start)
    if count <= 0: return 0.0
    w = 2.0 * math.pi * hz / rate
    coeff = 2.0 * math.cos(w)
    s1 = s2 = 0.0
    for i in range(start, start + count):
        s0 = x[i] + coeff * s1 - s2
        s2 = s1; s1 = s0
    power = s1*s1 + s2*s2 - coeff*s1*s2
    return math.sqrt(max(0.0, power)) / count

def rms(x, start, count):
    start = max(0, start); count = min(count, len(x) - start)
    if count <= 0: return 0.0
    return math.sqrt(sum(v*v for v in x[start:start+count]) / count) / 32768.0

def peak_dbfs(L, R, start, count):
    start = max(0, start); count = min(count, len(L) - start)
    m = 0
    for i in range(start, start + count):
        a = abs(L[i]); b = abs(R[i])
        if a > m: m = a
        if b > m: m = b
    return 20.0 * math.log10(m / 32768.0) if m else -999.0

def pulse_rate(L, R, start, count):
    # One-pole envelope at ~25 Hz over |L|+|R|, then the pulse period from the envelope's
    # autocorrelation peak over lags 0.04..1.0 s (a threshold counter double-counted the
    # carrier ripple on a pulsed sine; autocorrelation ignores it). Returns pulses/s, or 0
    # when the window has no repeating envelope.
    start = max(0, start); count = min(count, len(L) - start)
    if count <= 0: return 0.0
    alpha = 1.0 - math.exp(-2.0 * math.pi * 25.0 / rate)
    env = 0.0; values = []
    for i in range(start, start + count):
        amp = abs(L[i]) + abs(R[i])
        env += (amp - env) * alpha
        values.append(env)
    mean = sum(values) / len(values)
    if mean <= 0: return 0.0
    d = [v - mean for v in values]
    energy = sum(v * v for v in d)
    if energy <= 0: return 0.0
    lo = int(0.04 * rate); hi = min(len(d) - 1, int(0.8 * rate))
    best_lag, best_ac = 0, 0.0
    for lag in range(lo, hi):
        ac = 0.0
        for i in range(len(d) - lag):
            ac += d[i] * d[i + lag]
        ac /= energy
        if ac > best_ac:
            best_ac, best_lag = ac, lag
    if best_lag == 0 or best_ac < 0.2: return 0.0
    return rate / best_lag

def window(name, L, R, f0, f1, hz, note=""):
    a = int(f0 * FRAME); b = int(f1 * FRAME)
    n = b - a
    rl = rms(L, a, n); rr = rms(R, a, n)
    carrier = goertzel(L, a, n, hz) + goertzel(R, a, n, hz)
    ctrl = goertzel(L, a, n, hz * 0.6) + goertzel(R, a, n, hz * 0.6)
    # search a small grid around the expected carrier for the strongest bin
    best_hz, best = hz, carrier
    for d in (0.90, 0.95, 0.98, 1.0, 1.02, 1.05, 1.10):
        c = goertzel(L, a, n, hz * d) + goertzel(R, a, n, hz * d)
        if c > best: best, best_hz = c, hz * d
    bal = (rr - rl) / (rr + rl) if (rr + rl) > 0 else 0.0   # +1 = hard right, -1 = hard left
    pr = pulse_rate(L, R, a, n)
    print("%-26s f=%3d..%-3d  hz=%6.1f (best %6.1f, ctrl %6.1f)  L/R=%+.2f  "
          "rmsL=%.4f rmsR=%.4f  rate=%5.2f/s  peak=%6.1f dBFS  %s" %
          (name, f0, f1, hz, best_hz, ctrl, bal, rl, rr, pr,
           peak_dbfs(L, R, a, n), note))

def main():
    battle_L, battle_R = read_wav("battle-cue.wav")
    field_L, field_R = read_wav("field-cue.wav")
    print("== battle-cue.wav (%d frames, %.1f s) ==" % (len(battle_L), len(battle_L) / rate))
    window("beacon far (200u)",  battle_L, battle_R, 2, 19, 660.0)
    window("foe hit beep",       battle_L, battle_R, 20, 21.6, 600.0)
    window("own hit beep",       battle_L, battle_R, 40, 42.0, 282.8)
    window("ki-full earcon",     battle_L, battle_R, 50, 51.5, 1560.0)
    window("beacon near (10u)",  battle_L, battle_R, 65, 115, 660.0)
    window("paused (silence)",   battle_L, battle_R, 125, 175, 660.0, "(expect ~0 rms)")
    window("resumed beacon",     battle_L, battle_R, 182, 195, 660.0)
    window("KO beep (0 HP)",     battle_L, battle_R, 200, 201.6, 300.0)
    print("== field-cue.wav (%d frames, %.1f s) ==" % (len(field_L), len(field_L) / rate))
    window("still / no heading", field_L, field_R, 5, 44, 858.0, "(host stale pitch = ahead)")
    window("heading east, left", field_L, field_R, 92, 104, 781.0)
    window("heading north,ahead", field_L, field_R, 155, 194, 858.0)
    window("behind-left",        field_L, field_R, 230, 298, 716.0)
    window("stale heading",      field_L, field_R, 385, 399, 858.0, "(bearing 206.6 stale -> centre)")

if __name__ == "__main__":
    main()
