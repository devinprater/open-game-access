/*
 * dbztt-cue-render.cpp — render the dbztt CueSnapshot through a C++ mirror of the host cue
 * synth (Sources/OpenGameAccess/CueSynth.swift; app/.../PspCueSynth.kt uses the same
 * numbers) into WAV files, over a scripted synthetic-RAM timeline, so the cue's ACTUAL
 * BYTES can be measured (Goertzel carrier, stereo balance, pulse rate, level).
 *
 * WHAT THIS PROVES: the adapter's snapshot values on the scripted states, and what the
 * shipped synth encoding sounds like when fed those values (carrier, pan, rate, gain).
 * WHAT IT CANNOT: byte-identical output from the Swift/Kotlin synth (needs a device); the
 * mirror is the cue-field-capture.sh precedent, and the shipped synths are the reference —
 * if their constants drift, this analysis must be re-run.
 *
 * Build:
 *   g++ -std=c++17 -O1 -I Core -o ~/dbztt-cue-render scripts/dbztt-cue-render.cpp \
 *       Core/dbztt_adapter.cpp Core/adapters.cpp Core/announce.cpp
 * Run in a scratch dir (writes battle-cue.wav / field-cue.wav + .csv traces there):
 *   ~/dbztt-cue-render
 */
#include "adapter.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <vector>
#include <string>

// ---- synthetic RAM (same layout constants as Core/dbztt_adapter_test.cpp) ---------------
static uint8_t RAM[0x01800000];
static const uint32_t RAMBASE = 0x08800000u;
static inline size_t OFF(uint32_t a) { size_t o = (size_t)(a - RAMBASE); return o < sizeof(RAM) ? o : 0; }
static void put8 (uint32_t a, uint8_t v)  { RAM[OFF(a)] = v; }
static void put16(uint32_t a, uint16_t v) { memcpy(&RAM[OFF(a)], &v, 2); }
static void put32(uint32_t a, uint32_t v) { memcpy(&RAM[OFF(a)], &v, 4); }
static void putf (uint32_t a, float v)    { uint32_t u; memcpy(&u, &v, 4); put32(a, u); }
static void putstr(uint32_t a, const char* s) { while (*s) put8(a++, (uint8_t)*s++); put8(a, 0); }
static void pututf16(uint32_t a, const char* s) { while (*s) { put16(a, (uint16_t)(uint8_t)*s++); a += 2; } put16(a, 0); }
static uint8_t  r8 (void*, uint32_t a) { return RAM[OFF(a)]; }
static uint16_t r16(void*, uint32_t a) { uint16_t v; memcpy(&v, &RAM[OFF(a)], 2); return v; }
static uint32_t r32(void*, uint32_t a) { uint32_t v; memcpy(&v, &RAM[OFF(a)], 4); return v; }
static void spk(void*, const char*, bool) {}
static void lg (void*, const char*) {}

namespace oga {
static bool NoAttach(const Host*) { return false; }
static void NoFrame(void) {}
static void NoCommand(Command) {}
static bool NoReady(void) { return false; }
static void NoDetach(void) {}
extern const Adapter kFireEmblemShadowDragon, kGameBoyAdvance, kDragonBallZSaiyans,
    kDissidiaFinalFantasy, kDissidia012, kDragonBallZAnotherRoad, kDragonQuestIX,
    kMortalKombatUnchained, kKingdomHeartsBirthBySleep, kZeldaLinkToThePast,
    kChronoTrigger, kNintendoEntertainmentSystem, kNintendo64, kPokemonStadium,
    kSegaGenesis, kSonyPlayStation, kMortalKombatTrilogy, kChronoCross,
    kSonyPlayStation2, kDbztt;
const Adapter kFireEmblemShadowDragon = { "fe11", "stub", "B2FE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kGameBoyAdvance = { "gba", "stub", "AGB", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonBallZSaiyans = { "dbz", "stub", "BRPE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDissidiaFinalFantasy = { "dissidia", "stub", "ULUS10437", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDissidia012 = { "dissidia012", "stub", "ULUS10566", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonBallZAnotherRoad = { "dbzar", "stub", "ULUS10234", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kDragonQuestIX = { "dq9", "stub", "YDQE", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kMortalKombatUnchained = { "mku", "stub", "ULUS10102", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kKingdomHeartsBirthBySleep = { "khbbs", "stub", "ULUS10505", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kZeldaLinkToThePast = { "alttp", "stub", "crc:777aac2f", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kChronoTrigger = { "ct", "stub", "crc:2d206bf7", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kNintendoEntertainmentSystem = { "nes", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kNintendo64 = { "n64", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kPokemonStadium = { "pokestad", "stub", "n64:NPOE:2", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kSegaGenesis = { "genesis", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kSonyPlayStation = { "ps1", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kMortalKombatTrilogy = { "mkt", "stub", "SLUS00330", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kChronoCross = { "cc", "stub", "SLUS01041", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
const Adapter kSonyPlayStation2 = { "ps2", "stub", "", NoAttach, NoFrame, NoCommand, NoReady, NoDetach };
}

static const uint32_t FP_UI_NAME = 0x08A73AD0u, FP_ROSTER = 0x08C85C82u;
static void setFingerprints(void) {
    putstr(FP_UI_NAME, "40_stage_select_cursor_%02d");
    pututf16(FP_ROSTER, "Goku");
}
static void clearRam(void) { memset(RAM, 0, sizeof RAM); }

// ---- battle fixture ----------------------------------------------------------------------
static const uint32_t CTX_PTR = 0x08A7B854u, CTX = 0x09CD4C00u, BTL_BASE = 0x0973CF20u, FSTRIDE = 0x1A90u;
static void setCtx(uint32_t state, uint32_t timer) {
    put32(CTX_PTR, CTX); put32(CTX + 0x80, state); put32(CTX + 0x194, timer);
}
static void setFighter(int i, uint32_t cur, uint32_t max, uint32_t ki, uint32_t kiMax, float x, float z) {
    uint32_t b = BTL_BASE + (uint32_t) i * FSTRIDE;
    put32(b + 0x08, 0x09000000u + (uint32_t) i * 0x1000u);
    put32(b + 0x14, cur); put32(b + 0x18, max);
    put32(b + 0x20, ki);  put32(b + 0x24, kiMax);
    put32(b + 0x70, (uint32_t) (i + 1));
    putf(b + 0xB0, x); putf(b + 0xB4, 0.0f); putf(b + 0xB8, z);
    put32(b + 0x610, 0);
}
static void setTarget(uint32_t t) {
    put32(BTL_BASE - FSTRIDE + 0x80, t);
    put32(BTL_BASE - FSTRIDE + 0x84, t);
}

// ---- field fixture -----------------------------------------------------------------------
static const uint32_t FIELD_LAYER_PTR = 0x08B63CD8u, FIELD_LAYER = 0x08F004C0u, FIELD_VTABLE = 0x08AEC540u;
static const uint32_t FIELD_POS = 0x08B6A08Cu;
static const uint32_t F_OBJ_MGR = 0x09750000u, F_WORLD_MGR_PTR = 0x08AEF73Cu;
static const uint32_t F_WORLD_MGR = 0x09760000u, F_PLAYER = 0x09761000u;
static void buildField(void) {
    clearRam(); setFingerprints();
    put32(FIELD_LAYER_PTR, FIELD_LAYER); put32(FIELD_LAYER + 0x40u, FIELD_VTABLE);
    putf(FIELD_POS, 1565.0f); putf(FIELD_POS + 4u, -13.0f); putf(FIELD_POS + 8u, 1153.0f);
    put32(0x08A7F708u, F_OBJ_MGR);
    putf(F_OBJ_MGR + 0xA8E0u, 1020.0f); putf(F_OBJ_MGR + 0xA8E4u, 0.0f);
    putf(F_OBJ_MGR + 0xA8E8u, 700.0f);  putf(F_OBJ_MGR + 0xA8ECu, 1.0f);
    put32(F_OBJ_MGR + 0xA8F0u, 1u);
    put32(F_WORLD_MGR_PTR, F_WORLD_MGR);
    put32(F_WORLD_MGR + 0x78u, F_PLAYER);
    put32(F_PLAYER + 0x08u, 0x08AEA6C0u);
}
static void setPlayer(float x, float z) {
    putf(F_PLAYER + 0x14u, x); putf(F_PLAYER + 0x18u, 0.0f); putf(F_PLAYER + 0x1Cu, z);
}

// ---- the host cue synth mirror (CueSynth.swift / PspCueSynth.kt constants) ---------------
static const double kRate = 32768.0;
static const int kFrameSamples = (int)(kRate / 60.0);   // 546

struct Voice {
    double freq = 900, gain = 0, pulseHz = 0, duty = 0.5, pan = 0;
    double phase = 0, pulsePhase = 0;
    double shotLeft = 0, shotTotal = 1, shotCurve = 2, partial = 0, partialPhase = 0;
};
static Voice vBeacon, vFoe, vOwn, vFocus;

static void trigger(Voice& v, double hz, double pan, double seconds, double gain, double curve, double partial) {
    v.freq = hz; v.pan = pan < -1 ? -1 : (pan > 1 ? 1 : pan);
    v.pulseHz = 0; v.phase = 0; v.partialPhase = 0;
    v.shotCurve = curve; v.partial = partial;
    v.shotTotal = seconds * kRate; if (v.shotTotal < 1) v.shotTotal = 1;
    v.shotLeft = v.shotTotal; v.gain = gain;
}
static double normBearing(double deg) {
    while (deg > 180) deg -= 360;
    while (deg < -180) deg += 360;
    return deg;
}
// battle lock beacon (state 2) — centred, rate = distance on the synth's 4..45 band
static void updateBeacon(bool locked, double dist) {
    Voice& v = vBeacon;
    if (!locked) { v.gain = 0; return; }
    v.freq = 660;
    double d = dist < 4 ? 4 : (dist > 45 ? 45 : dist);
    double t = (d - 4) / (45 - 4);
    v.pulseHz = 11.0 + (1.6 - 11.0) * t;
    v.duty = 0.5;
    v.pan = 0;
    v.gain = 0.18 + 0.12 * (1 - t);
}
// field beacon (updateFieldBeacon)
static double updateFieldBeacon(int kind, double bearingDeg, double distance, bool headingLive, int elevation) {
    Voice& v = vBeacon;
    if (kind == 0) { v.gain = 0; v.pan = 0; return 0; }
    double baseHz = kind == 1 ? 520.0 : (kind == 2 ? 780.0 : 1120.0);
    double liveBearing = headingLive ? normBearing(bearingDeg) : 0.0;
    double ahead = cos(liveBearing * M_PI / 180.0);
    v.freq = baseHz * (1.0 + 0.10 * ahead);
    double bearing = headingLive ? bearingDeg : 180.0;
    v.pan = sin(bearing * M_PI / 180.0);
    double d = distance < 60 ? 60 : (distance > 2500 ? 2500 : distance);
    double t = (d - 60) / (2500 - 60);
    double behind = (headingLive && fabs(liveBearing) > 90.0) ? 0.35 : 1.0;
    v.pulseHz = (9.0 + (1.2 - 9.0) * t) * behind;
    v.duty = 0.5;
    v.gain = (0.18 + 0.12 * (1 - t)) * (1.0 + 0.20 * ahead);
    (void) elevation;   // scenario has y = 0 everywhere (level); no altitude chirp
    return v.pan;
}
static void updateOneShots(const oga::CueSnapshot& cs) {
    if (cs.foe_beep) trigger(vFoe, cs.foe_beep_hz, cs.foe_beep_pan, 0.035, 0.5, 2.2, 0.0);
    if (cs.own_beep) trigger(vOwn, cs.own_beep_hz, cs.own_beep_pan, 0.055, 0.55, 1.6, 0.35);
    if (cs.focus_cue) trigger(vFocus, 1560.0, 0.0, 0.060, 0.4, 1.4, 0.0);
}
static double voiceSample(Voice& v, double g) {
    double env = 1.0, freq = v.freq;
    if (v.shotLeft > 0) {
        double frac = v.shotLeft / v.shotTotal;
        double attack = (v.shotTotal - v.shotLeft) / (kRate * 0.001);
        if (attack > 1.0) attack = 1.0;
        env = attack * pow(frac, v.shotCurve);
        v.shotLeft -= 1;
        if (v.shotLeft <= 0) { v.shotLeft = 0; v.gain = 0; }
    } else if (v.pulseHz > 0) {
        double period = kRate / v.pulseHz;
        double pos = fmod(v.pulsePhase, period) / period;
        double duty = v.duty < 0.05 ? 0.05 : (v.duty > 1.0 ? 1.0 : v.duty);
        double ramp = 0.06;
        if (pos < duty) {
            double into = pos, out = duty - pos;
            env = into / ramp < out / ramp ? into / ramp : out / ramp;
            if (env > 1.0) env = 1.0;
        } else env = 0.0;
        v.pulsePhase += 1;
        if (v.pulsePhase >= period) v.pulsePhase -= period;
    }
    double s = sin(v.phase * 2 * M_PI) * g * env;
    if (v.partial > 0) {
        double frac = v.shotLeft / v.shotTotal; if (frac < 0) frac = 0;
        s += sin(v.partialPhase * 2 * M_PI) * g * env * v.partial * frac;
        v.partialPhase += v.freq * 2.0 / kRate;
        if (v.partialPhase >= 1) v.partialPhase -= 1;
    }
    v.phase += freq / kRate;
    if (v.phase >= 1) v.phase -= 1;
    return s;
}
static void renderCues(std::vector<int16_t>& out) {
    const double k = 0.3535534;   // 0.5 * equal-power centre gain
    out.resize((size_t) kFrameSamples * 2);
    for (int i = 0; i < kFrameSamples; i++) {
        double mixL = 0, mixR = 0;
        Voice* all[4] = { &vBeacon, &vFoe, &vOwn, &vFocus };
        for (int v = 0; v < 4; v++) {
            Voice& vo = *all[v];
            if (vo.gain <= 0 && vo.shotLeft <= 0) continue;
            double s = voiceSample(vo, vo.gain);
            double angle = (vo.pan + 1.0) * M_PI / 4.0;
            mixL += s * cos(angle);
            mixR += s * sin(angle);
        }
        double l = mixL * k, r = mixR * k;
        if (l > 1) l = 1; if (l < -1) l = -1;
        if (r > 1) r = 1; if (r < -1) r = -1;
        out[(size_t) i * 2] = (int16_t) (l * 32767);
        out[(size_t) i * 2 + 1] = (int16_t) (r * 32767);
    }
}
static void writeWav(const char* path, const std::vector<int16_t>& pcm) {
    FILE* fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "cannot write %s\n", path); return; }
    uint32_t dataBytes = (uint32_t)(pcm.size() * 2), rate = 32768;
    uint16_t ch = 2, bits = 16;
    uint32_t byteRate = rate * ch * bits / 8; uint16_t align = ch * bits / 8;
    uint32_t riffSz = 36 + dataBytes;
    fwrite("RIFF", 1, 4, fp); fwrite(&riffSz, 4, 1, fp); fwrite("WAVE", 1, 4, fp);
    fwrite("fmt ", 1, 4, fp); uint32_t fmtSz = 16; fwrite(&fmtSz, 4, 1, fp);
    uint16_t pcmFmt = 1; fwrite(&pcmFmt, 2, 1, fp);
    fwrite(&ch, 2, 1, fp); fwrite(&rate, 4, 1, fp);
    fwrite(&byteRate, 4, 1, fp); fwrite(&align, 2, 1, fp); fwrite(&bits, 2, 1, fp);
    fwrite("data", 1, 4, fp); fwrite(&dataBytes, 4, 1, fp);
    fwrite(pcm.data(), 2, pcm.size(), fp);
    fclose(fp);
    printf("wrote %s: %u frames, %.2f s\n", path, (unsigned)(pcm.size() / 2),
           (double)(pcm.size() / 2) / kRate);
}

int main(void) {
    oga::Host h{};
    h.read8 = r8; h.read16 = r16; h.read32 = r32; h.speak = spk; h.log = lg;
    oga::Host* hp = &h;
    const oga::Adapter* a = oga::find_by_game_code("ULUS10537");
    if (!a || !a->cue_snapshot) { fprintf(stderr, "no dbztt cue\n"); return 1; }

    // ================= battle cue render =================
    {
        clearRam(); setFingerprints(); setCtx(4, 60);
        setFighter(0, 29060, 30000, 50000, 100000, 100.0f, -100.0f);
        setFighter(1, 15000, 30000, 1000, 100000, 200.0f, -100.0f);
        setFighter(2, 28690, 30000, 86060, 100000, 300.0f, -100.0f);
        setFighter(3, 12840, 30000, 79920, 100000, 400.0f, -100.0f);
        setTarget(2);
        h.now_ms = 1000;
        if (!a->attach(&h)) { fprintf(stderr, "attach failed (battle)\n"); return 1; }
        FILE* tr = fopen("battle-cue.csv", "w");
        fprintf(tr, "f,t,rc,battle,locked,dist,state,pulseHz,freq,gain,foeHz,ownHz,focus\n");
        std::vector<int16_t> pcm, frame;
        for (int f = 0; f < 300; f++) {
            // scripted state changes
            if (f == 20) setFighter(2, 15000, 30000, 86060, 100000, 300.0f, -100.0f);   // foe hit
            if (f == 40) setFighter(0, 7500, 30000, 50000, 100000, 100.0f, -100.0f);    // own hit
            if (f == 50) setFighter(0, 7500, 30000, 100000, 100000, 100.0f, -100.0f);   // ki full
            if (f == 60) setFighter(2, 15000, 30000, 86060, 100000, 110.0f, -100.0f);   // close: 10 units
            if (f == 120) put32(BTL_BASE + 0x610u, 8);                                   // pause
            if (f == 180) put32(BTL_BASE + 0x610u, 0);                                   // resume
            if (f == 195) setFighter(2, 15000, 30000, 86060, 100000, 300.0f, -100.0f);  // back to 200
            if (f == 200) setFighter(2, 0, 30000, 86060, 100000, 300.0f, -100.0f);      // KO: floor
            h.now_ms += 16;
            a->on_frame();
            oga::CueSnapshot cs{};
            bool ok = a->cue_snapshot(&cs);
            int state = !ok ? 0 : (cs.locked ? 2 : 1);
            updateBeacon(ok && cs.locked, cs.dist);
            if (!ok) vBeacon.gain = 0;
            updateOneShots(cs);
            renderCues(frame);
            pcm.insert(pcm.end(), frame.begin(), frame.end());
            fprintf(tr, "%d,%.4f,%d,%d,%d,%.3f,%d,%.3f,%.1f,%.3f,%.1f,%.1f,%d\n",
                    f, f / 60.0, ok ? 1 : 0, cs.battle ? 1 : 0, cs.locked ? 1 : 0, cs.dist,
                    state, vBeacon.pulseHz, vBeacon.freq, vBeacon.gain,
                    cs.foe_beep ? cs.foe_beep_hz : 0.0, cs.own_beep ? cs.own_beep_hz : 0.0,
                    cs.focus_cue ? 1 : 0);
        }
        fclose(tr);
        writeWav("battle-cue.wav", pcm);
    }

    // ================= field cue render =================
    {
        buildField();
        setPlayer(1000.0f, 1000.0f);
        h.now_ms = 1000;
        if (!a->attach(&h)) { fprintf(stderr, "attach failed (field)\n"); return 1; }
        FILE* tr = fopen("field-cue.csv", "w");
        fprintf(tr, "f,t,rc,kind,dist,bearing,live,freq,gain,pan,pulseHz,px,pz\n");
        std::vector<int16_t> pcm, frame;
        float px = 1000.0f, pz = 1000.0f;
        for (int f = 0; f < 400; f++) {
            // Scripted flight past a fixed objective at (1020, 700):
            //   f 0..44    still at (1000,1000)         no heading yet
            //   f 45..104  east 1000 -> 1020             heading east commits
            //   f 105..194 north z 1000 -> 730           heading north commits, target ahead
            //   f 195..300 east x 1020 -> 1080           heading east, target behind-left
            //   f 301..399 still at (1080,730)           heading goes stale at ~f 390
            if (f >= 45 && f <= 104) px = 1000.0f + 20.0f * (float)(f - 45) / 59.0f;
            if (f >= 105 && f <= 194) pz = 1000.0f - 270.0f * (float)(f - 105) / 89.0f;
            if (f >= 195 && f <= 300) px = 1020.0f + 60.0f * (float)(f - 195) / 105.0f;
            setPlayer(px, pz);
            h.now_ms += 16;
            a->on_frame();
            oga::CueSnapshot cs{};
            bool ok = a->cue_snapshot(&cs);
            if (ok && cs.field) updateFieldBeacon(cs.kind, cs.bearing_deg, cs.dist, cs.heading_live, cs.elevation);
            else { vBeacon.gain = 0; vBeacon.pan = 0; }
            renderCues(frame);
            pcm.insert(pcm.end(), frame.begin(), frame.end());
            fprintf(tr, "%d,%.4f,%d,%d,%.1f,%.1f,%d,%.1f,%.3f,%+.3f,%.3f,%.1f,%.1f\n",
                    f, f / 60.0, ok ? 1 : 0, cs.kind, cs.dist, cs.bearing_deg,
                    cs.heading_live ? 1 : 0, vBeacon.freq, vBeacon.gain, vBeacon.pan,
                    vBeacon.pulseHz, px, pz);
        }
        fclose(tr);
        writeWav("field-cue.wav", pcm);
    }
    return 0;
}
