/*
 * dbztt_adapter.cpp — Dragon Ball Z: Tenkaichi Tag Team (PSP, ULUS10537).
 *
 * FOUNDATION CARD. This is the first adapter code for this title: it registers the
 * game, proves the live build from RAM, classifies the screen phase from the
 * measured signatures, and answers the foundation commands. It says only what it
 * has measured; everywhere else it refuses in words.
 *
 * READ-ONLY. Like every adapter here it only inspects memory; it never writes RAM.
 * Speech goes through the core's announcement queue (Host::announce_q), with the
 * direct Host::speak fallback for hosts that predate the queue.
 *
 * MEASURED MAP (docs/design/dbztt-memory.md is the record; verify there before
 * changing a constant):
 *
 *   fighter structs, four slots (tag team — the active pair DIFFERS BY MODE, so all
 *   four are read and none is assumed to be the player's):
 *     base   0x0973CEE0, stride 0x1A90
 *     +0x14  u32 HP current      +0x18  u32 HP max (~30000 in every battle measured)
 *     +0x20  u32 gauge current   +0x24  u32 gauge max (100000)
 *     In a battle: max ~= 30000 and cur <= max. At boot/title/cutscene: 0/0.
 *     At character select / lobby: the slots hold float 1.0 (0x3F800000).
 *
 *   battle stats block 0x08B49000
 *     +0x44  u32 Max Damage   +0x54  u32 Max Hit   (matched two result screens)
 *
 *   field (Dragon Walker flight) position triple, rest-to-rest cross-validated:
 *     0x08B6A08C (phase gate; off-field it reads exponent garbage or zeros)
 *     0x08B69E0C (a second copy in the same cluster; logged by DumpState only)
 *
 *   build fingerprints (resident EBOOT strings, read live):
 *     0x08A73AD0  ASCII  "40_stage_select_cursor_%02d"
 *     0x08C85C82  UTF-16 "Goku"  (the roster text table opening)
 *
 * ⛔ WHAT THIS ADAPTER DOES NOT DO YET (be honest about all of it):
 *   - menus: the Main Menu list is known but no cursor address is confirmed, so
 *     the four menu commands refuse ("Menu rows are not tracked yet.") rather than
 *     pretend to step a cursor nobody has located;
 *   - fighter identity: which character sits in which slot is unresolved, so slots
 *     are spoken by number, never by name;
 *   - story dialogue: the script corpus is resident in RAM but the current-line
 *     cursor is not found, so nothing is spoken from the text regions;
 *   - sides: which pair is the player's team is not stable across modes, so no
 *     slot is called "ally" or "enemy".
 */
#include "adapter.h"

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace oga {
namespace dbztt {

static const Host* g_host = nullptr;

// ---- the measured map ------------------------------------------------------
constexpr uint32_t FIGHTER_BASE   = 0x0973CEE0u;
constexpr uint32_t FIGHTER_STRIDE = 0x1A90u;
constexpr int      FIGHTER_SLOTS  = 4;
constexpr uint32_t OFF_HP_CUR     = 0x14u;
constexpr uint32_t OFF_HP_MAX     = 0x18u;
constexpr uint32_t OFF_GAUGE_CUR  = 0x20u;
constexpr uint32_t OFF_GAUGE_MAX  = 0x24u;

constexpr uint32_t BATTLE_STATS   = 0x08B49000u;
constexpr uint32_t OFF_MAX_DAMAGE = 0x44u;
constexpr uint32_t OFF_MAX_HIT    = 0x54u;

constexpr uint32_t FIELD_POS      = 0x08B6A08Cu;
constexpr uint32_t FIELD_POS_ALT  = 0x08B69E0Cu;

// The build fingerprints: resident strings from this EBOOT. A different build (or a
// different disc image) fails closed, exactly like the Dissidia 012 instruction-word
// fingerprint, and the registry falls through without speaking a word.
constexpr uint32_t FP_UI_NAME     = 0x08A73AD0u;
constexpr uint32_t FP_ROSTER      = 0x08C85C82u;
static const char kFpUiName[]     = "40_stage_select_cursor_%02d";

constexpr uint32_t MENU_SENTINEL  = 0x3F800000u;  // float 1.0, measured in the slots

static uint8_t  R8(uint32_t a)  { return g_host ? g_host->read8(g_host->ctx, a) : 0; }
static uint16_t R16(uint32_t a) { return g_host ? g_host->read16(g_host->ctx, a) : 0; }
static uint32_t R32(uint32_t a) { return g_host ? g_host->read32(g_host->ctx, a) : 0; }
static float    Rf(uint32_t a)  { uint32_t u = R32(a); float f; memcpy(&f, &u, sizeof f); return f; }

/// True when the live RAM carries this build's resident strings. Both are EBOOT data
/// confirmed live in PPSSPP (docs/design/dbztt-memory.md), so a mismatch means the
/// addresses below belong to some other image.
static bool BuildOk(void)
{
    if (!g_host) return false;
    for (size_t i = 0; i < sizeof(kFpUiName); i++) {        // includes the NUL
        if (R8(FP_UI_NAME + (uint32_t) i) != (uint8_t) kFpUiName[i]) return false;
    }
    static const uint16_t kRoster[] = { 'G', 'o', 'k', 'u', 0 };
    for (size_t i = 0; i < sizeof(kRoster) / sizeof(kRoster[0]); i++) {
        if (R16(FP_ROSTER + (uint32_t) (i * 2)) != kRoster[i]) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// screen phase: the measured signatures only
// ---------------------------------------------------------------------------
enum Phase {
    kPhaseNone = 0,   // slots hold unrecognised data and no field triple
    kPhaseBattle,     // a populated fighter slot (max ~30000, cur <= max)
    kPhaseField,      // the field position triple is a plausible world triple
    kPhaseMenu,       // the float-1.0 menu/character-select sentinel in the slots
    kPhaseInactive,   // every slot reads 0/0 (boot, title, attract, cutscene)
};

struct Fighter {
    uint32_t cur, max, gauge, gaugeMax;
    bool populated;
};

struct Snap {
    Phase phase;
    Fighter f[FIGHTER_SLOTS];
    bool posOk;
    float px, py, pz;
    uint32_t maxDamage, maxHit;
};

static const char* PhaseName(Phase p)
{
    switch (p) {
        case kPhaseBattle:   return "battle";
        case kPhaseField:    return "field";
        case kPhaseMenu:     return "menu";
        case kPhaseInactive: return "inactive";
        default:             return "none";
    }
}

/// A plausible world position triple. The measured field values are hundreds to
/// thousands; off-field states read zeros, denormals, NaN or exponent garbage
/// (e.g. -2.2e12), so finite, bounded, and not both horizontal axes tiny.
static bool WorldTriple(uint32_t addr, float* x, float* y, float* z)
{
    float a = Rf(addr), b = Rf(addr + 4u), c = Rf(addr + 8u);
    if (!isfinite(a) || !isfinite(b) || !isfinite(c)) return false;
    if (fabsf(a) > 100000.0f || fabsf(b) > 100000.0f || fabsf(c) > 100000.0f) return false;
    if (fabsf(a) < 1.0f && fabsf(c) < 1.0f) return false;
    *x = a; *y = b; *z = c;
    return true;
}

static void ReadSnap(Snap* s)
{
    memset(s, 0, sizeof *s);
    bool anyPopulated = false, anySentinel = false, allZero = true;
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        uint32_t base = FIGHTER_BASE + (uint32_t) i * FIGHTER_STRIDE;
        Fighter& f = s->f[i];
        f.cur      = R32(base + OFF_HP_CUR);
        f.max      = R32(base + OFF_HP_MAX);
        f.gauge    = R32(base + OFF_GAUGE_CUR);
        f.gaugeMax = R32(base + OFF_GAUGE_MAX);
        if (f.cur || f.max || f.gauge || f.gaugeMax) allZero = false;
        if (f.cur == MENU_SENTINEL || f.max == MENU_SENTINEL ||
            f.gauge == MENU_SENTINEL || f.gaugeMax == MENU_SENTINEL) anySentinel = true;
        // A measured battle HP pair: the max is ~30000 and cur never exceeds it.
        // Garbage and the float-1.0 sentinel both fail this.
        if (f.max >= 100u && f.max <= 1000000u && f.cur <= f.max) {
            f.populated = true;
            anyPopulated = true;
        }
    }
    s->maxDamage = R32(BATTLE_STATS + OFF_MAX_DAMAGE);
    s->maxHit    = R32(BATTLE_STATS + OFF_MAX_HIT);
    s->posOk = WorldTriple(FIELD_POS, &s->px, &s->py, &s->pz);

    if (anyPopulated)      s->phase = kPhaseBattle;
    else if (anySentinel)  s->phase = kPhaseMenu;
    else if (s->posOk)     s->phase = kPhaseField;
    else if (allZero)      s->phase = kPhaseInactive;
    else                   s->phase = kPhaseNone;
}

// ---------------------------------------------------------------------------
// speech
// ---------------------------------------------------------------------------
static void Say(const char* text, const char* group, oga::Priority prio)
{
    if (!text || !*text || !g_host) return;
    if (g_host->announce_q) {
        oga::Announcement a{};
        a.text = text;
        a.priority = prio;
        a.group = group;
        a.dedup_key = nullptr;
        a.expiry_ms = oga::kAnnounceDefault;
        a.min_interval_ms = oga::kAnnounceDefault;
        a.player = -1;
        oga::announce(g_host->announce_q, a, g_host->now_ms);
    } else if (g_host->speak) {
        // Host-test stubs (and hosts that predate the queue) speak synchronously.
        g_host->speak(g_host->ctx, text, prio == oga::Priority::High);
    }
}

static unsigned Percent(uint32_t cur, uint32_t max)
{
    if (!max) return 0;
    unsigned long long p = (unsigned long long) cur * 100ull / (unsigned long long) max;
    return p > 100 ? 100u : (unsigned)p;
}

/// Append text to a line buffer, never past the end. Returns the new length.
static size_t Append(char* buf, size_t cap, size_t n, const char* fmt, ...)
{
    if (n >= cap) return n;
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(buf + n, cap - n, fmt, ap);
    va_end(ap);
    if (w < 0) return n;
    n += (size_t) w;
    return n < cap ? n : cap - 1;
}

static void Coord(char* out, size_t cap, float v)
{
    long r = lroundf(v);
    if (r < 0) snprintf(out, cap, "minus %ld", -r);
    else snprintf(out, cap, "%ld", r);
}

// ---------------------------------------------------------------------------
// commands
// ---------------------------------------------------------------------------
static void CmdWhereAmI(void)
{
    Snap s;
    ReadSnap(&s);
    char line[256];
    switch (s.phase) {
        case kPhaseBattle: {
            size_t n = Append(line, sizeof line, 0, "Battle.");
            // All four slots are read; only the populated ones are spoken. Slots are
            // numbered, never named: fighter identity is unresolved and the player's
            // pair differs by mode.
            for (int i = 0; i < FIGHTER_SLOTS; i++) {
                if (!s.f[i].populated) continue;
                n = Append(line, sizeof line, n, " Fighter %d, %u percent.",
                           i + 1, Percent(s.f[i].cur, s.f[i].max));
            }
            Say(line, "whereami", oga::Priority::High);
            return;
        }
        case kPhaseField:
            Say("Field.", "whereami", oga::Priority::High);
            return;
        case kPhaseMenu:
            Say("Menu.", "whereami", oga::Priority::High);
            return;
        case kPhaseInactive:
            Say("Not in a battle.", "whereami", oga::Priority::High);
            return;
        default:
            Say("Screen not recognized.", "whereami", oga::Priority::High);
            return;
    }
}

static void CmdStatus(void)
{
    Snap s;
    ReadSnap(&s);
    char line[512];
    switch (s.phase) {
        case kPhaseBattle: {
            size_t n = 0;
            for (int i = 0; i < FIGHTER_SLOTS; i++) {
                if (!s.f[i].populated) continue;
                n = Append(line, sizeof line, n,
                           "%sFighter %d: %u of %u health", n ? " " : "",
                           i + 1, s.f[i].cur, s.f[i].max);
                if (s.f[i].gaugeMax) {
                    n = Append(line, sizeof line, n, ", %u of %u gauge",
                               s.f[i].gauge, s.f[i].gaugeMax);
                }
                n = Append(line, sizeof line, n, ".");
            }
            if (s.maxDamage || s.maxHit) {
                n = Append(line, sizeof line, n, " Max damage %u, %u hits.",
                           s.maxDamage, s.maxHit);
            }
            Say(line, "status", oga::Priority::High);
            return;
        }
        case kPhaseField: {
            char x[24], y[24], z[24];
            Coord(x, sizeof x, s.px);
            Coord(y, sizeof y, s.py);
            Coord(z, sizeof z, s.pz);
            snprintf(line, sizeof line, "Field. Position X %s, Y %s, Z %s.", x, y, z);
            Say(line, "status", oga::Priority::High);
            return;
        }
        case kPhaseMenu:
            Say("Menu.", "status", oga::Priority::High);
            return;
        case kPhaseInactive:
            Say("Not in a battle.", "status", oga::Priority::High);
            return;
        default:
            Say("Screen not recognized.", "status", oga::Priority::High);
            return;
    }
}

static void CmdDump(void)
{
    // Diagnostics go to the LOG channel, never to speech: this is for a bug report,
    // and a blind player should not have to hear it.
    if (!g_host || !g_host->log) return;
    Snap s;
    ReadSnap(&s);
    char line[256];
    snprintf(line, sizeof line, "DBZTT phase=%s fingerprint=%d", PhaseName(s.phase), BuildOk() ? 1 : 0);
    g_host->log(g_host->ctx, line);
    for (int i = 0; i < FIGHTER_SLOTS; i++) {
        snprintf(line, sizeof line,
                 "DBZTT slot[%d] cur=%u max=%u gauge=%u gaugeMax=%u populated=%d",
                 i, s.f[i].cur, s.f[i].max, s.f[i].gauge, s.f[i].gaugeMax,
                 s.f[i].populated ? 1 : 0);
        g_host->log(g_host->ctx, line);
    }
    snprintf(line, sizeof line, "DBZTT stats maxDamage=%u maxHit=%u", s.maxDamage, s.maxHit);
    g_host->log(g_host->ctx, line);
    {
        float ax = Rf(FIELD_POS), ay = Rf(FIELD_POS + 4u), az = Rf(FIELD_POS + 8u);
        float bx = Rf(FIELD_POS_ALT), by = Rf(FIELD_POS_ALT + 4u), bz = Rf(FIELD_POS_ALT + 8u);
        snprintf(line, sizeof line,
                 "DBZTT field 0x%08X=%.2f %.2f %.2f plausible=%d alt 0x%08X=%.2f %.2f %.2f",
                 (unsigned) FIELD_POS, ax, ay, az, s.posOk ? 1 : 0,
                 (unsigned) FIELD_POS_ALT, bx, by, bz);
        g_host->log(g_host->ctx, line);
    }
}

// ---------------------------------------------------------------------------
// the frame watch: announce the phase on entry and on every change
// ---------------------------------------------------------------------------
static bool  g_havePhase = false;
static Phase g_lastPhase = kPhaseNone;

static void SayPhase(Phase p)
{
    switch (p) {
        case kPhaseBattle:   Say("Battle.", "screen", oga::Priority::Normal); break;
        case kPhaseField:    Say("Field.", "screen", oga::Priority::Normal); break;
        case kPhaseMenu:     Say("Menu.", "screen", oga::Priority::Normal); break;
        case kPhaseInactive: Say("Not in a battle.", "screen", oga::Priority::Normal); break;
        default:             Say("Screen not recognized.", "screen", oga::Priority::Normal); break;
    }
}

static void OnFrame(void)
{
    if (!g_host || !BuildOk()) return;
    Snap s;
    ReadSnap(&s);
    if (!g_havePhase || s.phase != g_lastPhase) {
        g_havePhase = true;
        g_lastPhase = s.phase;
        SayPhase(s.phase);
    }
}

static void Command(Command cmd)
{
    if (!g_host || !BuildOk()) return;
    switch (cmd) {
        case Command::WhereAmI: CmdWhereAmI(); break;
        case Command::Status:   CmdStatus();   break;
        case Command::DumpState: CmdDump();    break;
        // Menus: no cursor address is confirmed for this game yet, so a menu command
        // refuses in words rather than stepping a guessed cursor.
        case Command::MenuNext:
        case Command::MenuPrev:
        case Command::MenuLeft:
        case Command::MenuRight:
            Say("Menu rows are not tracked yet.", "menu", oga::Priority::High);
            break;
        default:
            break;   // every other command is silently not ours
    }
}

// ---------------------------------------------------------------------------
// adapter plumbing
// ---------------------------------------------------------------------------
static bool Attach(const Host* host)
{
    g_host = host;
    g_havePhase = false;
    g_lastPhase = kPhaseNone;
    if (!host || !BuildOk()) {
        if (host && host->log) host->log(host->ctx, "dbztt: build fingerprint mismatch");
        g_host = nullptr;
        return false;
    }
    if (host->log) host->log(host->ctx, "dbztt: attached (ULUS10537)");
    return true;
}

static void Detach(void)
{
    g_host = nullptr;
    g_havePhase = false;
    g_lastPhase = kPhaseNone;
}

static bool Ready(void)
{
    return g_host && BuildOk();
}

} // namespace dbztt

// NOTE: the instance lives at oga scope (like kDragonBallZSaiyans and kDissidiaFinalFantasy).
extern const Adapter kDbztt;   // extern first: namespace-scope const is otherwise internal
const Adapter kDbztt = {
    "dbztt",
    "Dragon Ball Z: Tenkaichi Tag Team",
    "ULUS10537",
    dbztt::Attach,
    dbztt::OnFrame,
    dbztt::Command,
    dbztt::Ready,
    dbztt::Detach,
    nullptr,   // no host-side cue snapshot yet
    "Battle health and gauges, the field position, and screen changes",
    "Dragon Ball Z: Tenkaichi Tag Team, USA (ULUS10537). This first version reads the "
    "screen phase, the four tag-team fighter slots' health and gauges, the battle's "
    "max damage and hits, and the field position. Where Am I says which phase you are "
    "in: Battle with each populated fighter's health percent, Field, Menu, or Not in a "
    "battle. Status gives each fighter's health and gauge numbers and the battle's max "
    "damage and hits, or the field position. Changes between battle, field, menu and "
    "no battle are announced once when they happen.\n"
    "Not read yet: fighter names (slots are numbered one to four), which pair is your "
    "team, menu rows and cursors, and story dialogue. The four menu keys answer that "
    "menu rows are not tracked yet."
};

} // namespace oga
