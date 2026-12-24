#!/usr/bin/env python3
"""cue-field-analyze.py -- measure the field cue's audio encoding from a capture.

Reads the cue-only WAV (written beside the mixed render by cue-field-capture.sh) and the
per-frame trace CSV. Proves what the capture can prove:
  * ahead vs behind pitch: frames with the bearing ahead vs behind are measured at the
    expected shifted timbres (Goertzel), and the other kinds' bins stay quiet;
  * altitude chirp: each chirp period is split early/late and measured in the high and low
    bands, so a rising (above) or falling (below) glide is a number, not a claim.
No thresholds are baked in as pass/fail facts about the game; the script prints the
measurements and exits nonzero only when the inputs are missing or unreadable.
"""
import csv, math, struct, sys

rate = 32768.0

def read_wav(path):
    d = open(path, "rb").read()
    assert d[:4] == b"RIFF" and d[8:12] == b"WAVE"
    pos = 12
    fmt = None; data = None
    while pos + 8 <= len(d):
        tag = d[pos:pos+4]; size = struct.unpack_from("<I", d, pos+4)[0]
        body = d[pos+8:pos+8+size]
        if tag == b"fmt ":
            fmt = struct.unpack_from("<HHIIHH", body, 0)
        elif tag == b"data":
            data = body
        pos += 8 + size + (size & 1)
    assert fmt and data, "missing fmt/data"
    ch = fmt[1]; bits = fmt[5]
    assert bits == 16, "expected 16-bit PCM"
    n = len(data) // 2
    samples = struct.unpack_from("<%dh" % n, data, 0)
    if ch == 2:
        mono = [(samples[i] + samples[i+1]) * 0.5 for i in range(0, n-1, 2)]
    else:
        mono = list(samples)
    return mono

def goertzel(samples, start, count, hz):
    if start < 0: start = 0
    if start + count > len(samples): count = len(samples) - start
    if count <= 0: return 0.0
    w = 2.0 * math.pi * hz / rate
    coeff = 2.0 * math.cos(w)
    s0 = s1 = s2 = 0.0
    for i in range(start, start + count):
        s0 = samples[i] + coeff * s1 - s2
        s2 = s1; s1 = s0
    power = s1*s1 + s2*s2 - coeff*s1*s2
    return math.sqrt(max(0.0, power)) / count

def main():
    wav = sys.argv[1]; trace = sys.argv[2]
    rows = list(csv.DictReader(open(trace)))
    rows = [r for r in rows if r.get("t")]
    samples = read_wav(wav)
    print("wav samples=%d (%.2f s), trace frames=%d" % (len(samples), len(samples)/rate, len(rows)))
    rows = [r for r in rows if r.get("kind") not in (None, "", "0")]
    if not rows:
        print("no cued frames in trace -- nothing to measure")
        return 0
    # Frame-to-sample mapping: trace t = frame/60, audio runs at 32768 Hz.
    def frame_start(r):
        return int(round(float(r["t"]) * rate))
    win = 512

    # ---- 1. ahead/behind pitch, per kind timbre ----
    kinds = sorted(set(int(r["kind"]) for r in rows))
    base = {1: 520.0, 2: 780.0, 3: 1120.0}
    alive = [r for r in rows if int(r["live"]) != 0]
    ahead = [r for r in alive if abs(((float(r["bearing"]) + 180) % 360) - 180) <= 45]
    behind = [r for r in alive if abs(((float(r["bearing"]) + 180) % 360) - 180) >= 135]
    print("kind(s) seen: %s   live frames=%d ahead=%d behind=%d" %
          (kinds, len(alive), len(ahead), len(behind)))
    for k in kinds:
        b = base[k]
        others = [x for x in base if x != k]
        def measure(group):
            if not group: return None
            bins = {"ahead_tone": b*1.10, "mid_tone": b, "behind_tone": b*0.90}
            for ok in others:
                bins["other_enemy" if ok == 1 else ("other_city" if ok == 2 else "other_ally")] = base[ok]
            totals = {name: 0.0 for name in bins}
            for r in group:
                if int(r["kind"]) != k: continue
                st = frame_start(r)
                for name, hz in bins.items():
                    totals[name] += goertzel(samples, st, win, hz)
            return totals
        ta, tb = measure(ahead), measure(behind)
        if ta and tb:
            print("kind %d (base %.0f Hz):" % (k, b))
            print("  ahead frames : ahead_tone %.1f  mid %.1f  behind_tone %.1f  other kinds %.1f" %
                  (ta["ahead_tone"], ta["mid_tone"], ta["behind_tone"],
                   sum(v for n, v in ta.items() if n.startswith("other"))))
            print("  behind frames: ahead_tone %.1f  mid %.1f  behind_tone %.1f  other kinds %.1f" %
                  (tb["ahead_tone"], tb["mid_tone"], tb["behind_tone"],
                   sum(v for n, v in tb.items() if n.startswith("other"))))
            print("  ratio behind_tone/other %.2f ; ahead_tone vs behind_tone %.2f / %.2f" %
                  (tb["behind_tone"] / max(1e-9, sum(v for n, v in tb.items() if n.startswith("other"))),
                   ta["ahead_tone"], tb["behind_tone"]))

    # ---- 2. altitude chirp direction ----
    signs = set(int(r["elevation"]) for r in rows if int(r["elevation"]) != 0)
    print("elevation sign(s) in trace: %s" % (sorted(signs) or "none (level)"))
    if signs:
        # The chirp starts at sample 0 and repeats every 1.4 s, sounding 0.14 s.
        lowbins = [1575, 1650, 1725, 1800]
        highbins = [1800, 1875, 1950, 2025]
        total_s = len(samples) / rate
        summary = {1: [], -1: []}
        k = 0
        while k * 1.4 + 0.14 <= total_s:
            st = int(round(k * 1.4 * rate))
            n_half = int(round(0.07 * rate))
            # Which sign was in force at this time (trace t nearest the chirp start)?
            r = min(rows, key=lambda rr: abs(float(rr["t"]) - k * 1.4))
            sign = int(r["elevation"])
            if sign == 0:
                # look around the chirp window for a nonzero elevation sample
                near = [int(rr["elevation"]) for rr in rows
                        if k*1.4 <= float(rr["t"]) <= k*1.4 + 0.14 and int(rr["elevation"]) != 0]
                sign = near[0] if near else 0
            early = sum(goertzel(samples, st, n_half, hz) for hz in lowbins+highbins)
            early_low = sum(goertzel(samples, st, n_half, hz) for hz in lowbins)
            early_high = sum(goertzel(samples, st, n_half, hz) for hz in highbins)
            late_low = sum(goertzel(samples, st+n_half, n_half, hz) for hz in lowbins)
            late_high = sum(goertzel(samples, st+n_half, n_half, hz) for hz in highbins)
            if sign != 0:
                summary[sign].append((early_low, early_high, late_low, late_high))
            k += 1
        for sign, vals in summary.items():
            if not vals: continue
            avg = [sum(v[i] for v in vals)/len(vals) for i in range(4)]
            dirname = "rising (target above)" if sign > 0 else "falling (target below)"
            print("chirps %s over %d periods: early low %.1f high %.1f | late low %.1f high %.1f" %
                  (dirname, len(vals), *avg))
            ok = (avg[0] > avg[1] and avg[3] > avg[2]) if sign > 0 else (avg[1] > avg[0] and avg[2] > avg[3])
            print("  direction check: %s" % ("PASS" if ok else "FAIL"))
    return 0

if __name__ == "__main__":
    sys.exit(main())
