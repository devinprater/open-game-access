/*
 * systems_test.cpp — host test for the system registry.
 *
 * The rules worth pinning are the ones that would fail SILENTLY: an unknown
 * extension resolving to a real console (a .gba booting melonDS), an extension
 * matching the wrong system (.iso is both a PSP and a PS1 container), a
 * console advertising buttons it does not have, or a system being listed as
 * runnable when no core in this build can load it.
 *
 * No emulator, no ROM, no platform.
 */
#include "systems.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>
#include <sys/stat.h>

/* The C-ABI accessors Swift reads through CPokeCore (Sources/CPokeCore/include/
 * pokecore.h). Declared HERE rather than included, because this test compiles
 * only Core/systems.{cpp,h}. The duplication is deliberate: if the Swift-facing
 * signature drifts from these, this test stops linking, which is exactly when a
 * silent UI mismatch would otherwise ship. */
extern "C" {
int         oga_system_id(const void* sys);
const char* oga_system_name(const void* sys);
int         oga_system_face_buttons(const void* sys,
                                    const char** titles, const char** symbols,
                                    const char** hints, int* raws, int max);
int         oga_system_screen_count(const void* sys);
bool        oga_system_has_shoulders(const void* sys);
int         oga_system_analog_sticks(const void* sys);
const void* const* oga_all_system_handles(int* out_count);
}

static int g_fail = 0;
static int g_checks = 0;

static void ok(const char* what)  { g_checks++; printf("  ok   %s\n", what); }
static void bad(const char* what, const std::string& got)
{
    g_checks++; g_fail++;
    printf("  FAIL %s  (got: %s)\n", what, got.c_str());
}

static void ExpectSys(const char* path, OgaSystemId want, const char* what)
{
    const OgaSystem* s = oga_system_for_path(path);
    if (s && s->id == want) ok(what);
    else bad(what, s ? std::string(s->name) : std::string("null"));
}

static void ExpectNull(const char* path, const char* what)
{
    const OgaSystem* s = oga_system_for_path(path);
    if (!s) ok(what);
    else bad(what, std::string(s->name));
}


/* ---- synthetic disc headers (no real disc, no Sony data) ---- */

/* An ISO 9660 primary volume descriptor with the given system id. */
static void PutPvd(std::vector<uint8_t>& d, size_t off, const char* sysid, uint32_t sectors)
{
    if (d.size() < off + 2048) d.resize(off + 2048, 0);
    d[off] = 1;
    memcpy(&d[off + 1], "CD001", 5);
    d[off + 6] = 1;
    memset(&d[off + 8], ' ', 32);
    memcpy(&d[off + 8], sysid, strlen(sysid));
    for (int i = 0; i < 4; i++) d[off + 80 + i] = (uint8_t) (sectors >> (8 * i));
}

static std::vector<uint8_t> CookedIso(const char* sysid, uint32_t sectors = 300000)
{
    std::vector<uint8_t> d(0x8000, 0);
    PutPvd(d, 0x8000, sysid, sectors);
    return d;
}

/* A raw 2352-byte-sector image: sector 16 carries the sync, a mode byte and
 * the descriptor at 24 (mode 2) or 16 (mode 1). */
static std::vector<uint8_t> RawImage(const char* sysid, int mode)
{
    const size_t s16 = 16 * 2352;
    std::vector<uint8_t> d(s16, 0);
    d.resize(s16 + 2352, 0);
    d[s16] = 0; memset(&d[s16 + 1], 0xFF, 10); d[s16 + 11] = 0;
    d[s16 + 15] = (uint8_t) mode;
    PutPvd(d, s16 + (mode == 2 ? 24 : 16), sysid, 300000);
    d.resize(s16 + 2352);
    return d;
}

/* A PBP whose PARAM.SFO holds one key, CATEGORY = `cat`. */
static std::vector<uint8_t> Pbp(const char* cat)
{
    std::vector<uint8_t> d(0x28, 0);
    d[1] = 'P'; d[2] = 'B'; d[3] = 'P';
    auto put32 = [&](size_t o, uint32_t v) { for (int i = 0; i < 4; i++) d[o + i] = (uint8_t) (v >> (8 * i)); };
    const uint32_t sfo = 0x28;
    /* SFO: header 20, one 16-byte entry, key table "CATEGORY\0" (pad to 12), data 4 */
    std::vector<uint8_t> f(20 + 16 + 12 + 4, 0);
    f[0] = 0; f[1] = 'P'; f[2] = 'S'; f[3] = 'F';
    auto f32 = [&](size_t o, uint32_t v) { for (int i = 0; i < 4; i++) f[o + i] = (uint8_t) (v >> (8 * i)); };
    f32(8, 36);           /* key table */
    f32(12, 48);          /* data table */
    f32(16, 1);           /* one entry */
    f[20] = 0; f[21] = 0; /* key offset 0 */
    f32(24, 3); f32(28, 4); f32(32, 0);   /* len, max len, data offset 0 */
    memcpy(&f[36], "CATEGORY", 9);
    memcpy(&f[48], cat, 2);
    put32(8, sfo);
    put32(12, sfo + (uint32_t) f.size());
    for (int i = 4; i < 8; i++) put32(8 + 4 * (i - 2), sfo + (uint32_t) f.size());
    put32(8, sfo);
    d.insert(d.end(), f.begin(), f.end());
    return d;
}

static std::string WriteTemp(const std::vector<uint8_t>& d, const char* name)
{
    std::string dir = "/tmp/oga-systems-sniff";
    mkdir(dir.c_str(), 0755);
    std::string p = dir + "/" + name;
    FILE* f = fopen(p.c_str(), "wb");
    if (f) { fwrite(d.data(), 1, d.size(), f); fclose(f); }
    return p;
}

static void ExpectFile(const std::vector<uint8_t>& d, const char* name, OgaSystemId want, const char* what)
{
    std::string p = WriteTemp(d, name);
    const OgaSystem* s = oga_system_for_file(p.c_str());
    if (s && s->id == want) ok(what);
    else bad(what, s ? std::string(s->name) : std::string("null"));
    unlink(p.c_str());
}

int main()
{
    printf("== extension -> system\n");

    ExpectSys("/roms/pokemon.nds",        OGA_SYS_DS,  "a .nds is the DS");
    ExpectSys("/roms/pokemon.gba",        OGA_SYS_GBA, "a .gba is the Game Boy Advance");
    ExpectSys("/roms/tetris.gb",          OGA_SYS_GB,  "a .gb is the Game Boy");
    ExpectSys("/roms/zelda.gbc",          OGA_SYS_GB,  "a .gbc is the Game Boy");
    ExpectSys("/roms/dissidia.iso",       OGA_SYS_PSP, "a .iso is a disc image");
    ExpectSys("/roms/mario64.z64",        OGA_SYS_N64, "a .z64 is the Nintendo 64");
    ExpectSys("/roms/smb.nes",            OGA_SYS_NES, "a .nes is the NES");
    ExpectSys("/roms/sonic.md",           OGA_SYS_GENESIS, "a .md is a Genesis ROM");
    ExpectSys("/roms/sonic.gen",          OGA_SYS_GENESIS, "a .gen is a Genesis ROM");
    ExpectSys("/roms/sonic.smd",          OGA_SYS_GENESIS, "a .smd is a Genesis ROM");
    ExpectSys("/roms/sonic.bin",          OGA_SYS_GENESIS, "a .bin is a Genesis ROM (the Genesis claims it ahead of the PlayStation: first match, and the only .bin backend)");
    ExpectSys("/roms/shenmue.cdi",        OGA_SYS_DREAMCAST, "a .cdi is a Dreamcast disc");
    ExpectSys("/roms/shenmue.gdi",        OGA_SYS_DREAMCAST, "a .gdi is a Dreamcast disc");
    ExpectSys("/roms/fe-awakening.3ds",   OGA_SYS_3DS, "a .3ds is a 3DS ROM");
    ExpectSys("/roms/fe-fates.cia",       OGA_SYS_3DS, "a .cia is a 3DS title");
    /* ⛔ A disc-image extension shared by two consoles must resolve to ONE of
     * them, deterministically, and that one must be the console whose core
     * actually reads it. .chd is listed for PS1 and NOT for Dreamcast for this
     * reason: first match in the table wins, so listing it twice would promise
     * Dreamcast support that can never be reached. */
    ExpectSys("/roms/ff7.chd",            OGA_SYS_PS1, "a .chd resolves to the PlayStation, not the Dreamcast");
    /* The PlayStation's own extensions: the ones no other row claims, which
     * are also the ones the backend resolver routes to PCSX ReARMed. */
    ExpectSys("/roms/ff7.cue",            OGA_SYS_PS1, "a .cue sheet is a PlayStation disc");
    ExpectSys("/roms/ff7.m3u",            OGA_SYS_PS1, "a .m3u multi-disc list is a PlayStation game");
    ExpectSys("/roms/ff7.ccd",            OGA_SYS_PS1, "a CloneCD .ccd is a PlayStation disc");

    printf("\n== case and path handling\n");
    ExpectSys("/roms/POKEMON.NDS",         OGA_SYS_DS,  "uppercase extensions match");
    ExpectSys("/roms/Pokemon.GbA",         OGA_SYS_GBA, "mixed case matches");
    ExpectSys("C:\\roms\\pokemon.nds",    OGA_SYS_DS,  "a Windows path matches");
    ExpectSys("pokemon.nds",              OGA_SYS_DS,  "a bare filename matches");
    ExpectSys("/a.nds.dir/pokemon.gba",   OGA_SYS_GBA, "the LAST dot wins over an earlier one");
    /* ⛔ This is the case the separator rule actually exists for. The rule is
     * `if (dot < lastSep) return`, which only fires when the LAST dot in the
     * path is BEFORE the last separator -- that is, the file has no extension of
     * its own and the only dot belongs to a directory name. Without it, a file
     * called "save" inside "/roms/pokemon.nds.dir/" resolves to the DS from the
     * DIRECTORY name and boots the wrong console. */
    ExpectNull("/roms/pokemon.nds.dir/save", "a file with no extension does not inherit one from its directory");

    printf("\n== the silent-wrong-console rule\n");
    /* The bug this whole file exists to prevent: an unrecognised file must NOT
     * resolve to a console, or it gets loaded into the wrong emulator. */
    ExpectNull("/roms/save.sav",     "a .sav is not a console");
    ExpectNull("/roms/notes.txt",    "a .txt is not a console");
    ExpectNull("/roms/image.png",    "a .png is not a console");
    ExpectNull("/roms/noext",        "a file with no extension is not a console");
    ExpectNull("/roms/trailingdot.", "a trailing dot is not an extension");
    ExpectNull("",                   "an empty path is not a console");
    ExpectNull(nullptr,              "a null path is not a console");

    printf("\n== by-extension form, with and without the dot\n");
    {
        const OgaSystem* a = oga_system_for_extension("nds");
        const OgaSystem* b = oga_system_for_extension(".nds");
        const OgaSystem* c = oga_system_for_extension("NDS");
        if (a && b && c && a->id == OGA_SYS_DS && b->id == OGA_SYS_DS && c->id == OGA_SYS_DS)
            ok("both forms and either case give the DS");
        else
            bad("both forms and either case give the DS", "one of them did not");
    }
    if (!oga_system_for_extension("zzz")) ok("an unknown extension is null");
    else bad("an unknown extension is null", "it matched something");

    printf("\n== hardware facts\n");
    {
        const OgaSystem* ds = oga_system_by_id(OGA_SYS_DS);
        if (ds && ds->screenCount == 2) ok("the DS has two screens");
        else bad("the DS has two screens", ds ? std::to_string(ds->screenCount) : "null");
        if (ds && ds->hasTouch) ok("the DS has a touchscreen");
        else bad("the DS has a touchscreen", "no");
        if (ds && ds->faceButtonCount == 4) ok("the DS has four face buttons");
        else bad("the DS has four face buttons", ds ? std::to_string(ds->faceButtonCount) : "null");

        /* A blind player cannot tell a greyed-out button from a broken one, so
         * a console must not advertise a button its hardware lacks. */
        const OgaSystem* gb = oga_system_by_id(OGA_SYS_GB);
        if (gb && gb->faceButtonCount == 2)
            ok("the Game Boy lists two face buttons, no X/Y");
        else
            bad("the Game Boy lists two face buttons, no X/Y",
                gb ? std::to_string(gb->faceButtonCount) : "null");
        if (gb && !gb->hasShoulders) ok("the Game Boy has no shoulder buttons");
        else bad("the Game Boy has no shoulder buttons", "it claimed shoulders");
        if (gb && gb->screenCount == 1) ok("the Game Boy has one screen");
        else bad("the Game Boy has one screen", gb ? std::to_string(gb->screenCount) : "null");

        const OgaSystem* gba = oga_system_by_id(OGA_SYS_GBA);
        if (gba && gba->hasShoulders && gba->faceButtonCount == 2)
            ok("the GBA has shoulders but still only two face buttons");
        else
            bad("the GBA has shoulders but still only two face buttons", "wrong");

        const OgaSystem* psp = oga_system_by_id(OGA_SYS_PSP);
        if (psp && psp->faceButtonCount == 4 && !psp->hasTouch)
            ok("the PSP has four face buttons and no touchscreen");
        else
            bad("the PSP has four face buttons and no touchscreen", "wrong");
    }

    printf("\n== the two-screen consoles are exactly the DS family\n");
    {
        int count = 0;
        const OgaSystem* const* all = oga_all_systems(&count);
        if (count > 0 && all) ok("the registry is not empty");
        else bad("the registry is not empty", "empty");

        /* Two screens is a real hardware fact of a small set of consoles --
         * the DS and the 3DS -- and it is what the screen picker keys on. A
         * third console claiming two screens is a bug, and so is one of these
         * two LOSING a screen. */
        bool dsHas2 = false, threeDsHas2 = false;
        bool extraTwoScreen = false;
        for (int i = 0; i < count; i++)
        {
            if (all[i]->screenCount != 2) continue;
            if (all[i]->id == OGA_SYS_DS) dsHas2 = true;
            else if (all[i]->id == OGA_SYS_3DS) threeDsHas2 = true;
            else extraTwoScreen = true;
        }
        if (dsHas2 && threeDsHas2 && !extraTwoScreen)
            ok("the DS and the 3DS are the two-screen consoles, and only they are");
        else
            bad("the DS and the 3DS are the two-screen consoles, and only they are",
                extraTwoScreen ? "a third console claims two screens" : "one of them lost a screen");

        /* Every system must have a usable row: a name, and extensions. */
        bool wellFormed = true;
        std::string why;
        for (int i = 0; i < count; i++)
        {
            const OgaSystem* s = all[i];
            if (!s->name || !*s->name) { wellFormed = false; why = "unnamed system"; }
            if (!s->extensions || !s->extensions[0]) { wellFormed = false; why = "no extensions"; }
            if (s->faceButtonCount > 0 && !s->faceButtons) { wellFormed = false; why = "count without a table"; }
            if (s->id == OGA_SYS_UNKNOWN) { wellFormed = false; why = "UNKNOWN in the table"; }
        }
        if (wellFormed) ok("every row has a name, extensions and a coherent button table");
        else bad("every row has a name, extensions and a coherent button table", why);

        /* Ids must be unique: a duplicate would make oga_system_by_id return
         * the first and silently mislabel the second. */
        bool uniqueIds = true;
        for (int i = 0; i < count && uniqueIds; i++)
            for (int j = i + 1; j < count; j++)
                if (all[i]->id == all[j]->id) { uniqueIds = false; break; }
        if (uniqueIds) ok("every system id is unique");
        else bad("every system id is unique", "a duplicate was found");
    }

    printf("\n== consoles with a core that is not linked in yet\n");
    {
        /* These rows exist so the picker can NAME the console. They must not
         * claim to be playable, or a blind player gets a game that boots to
         * nothing. */
        /* ⛔ NES IS OUT OF THIS LIST ON PURPOSE. The assertion below is that none of
         * these is runnable, and the NES now is: the Mesen core is linked in, a real
         * ROM boots, and its reader set is wired. Leaving it here would make this
         * test fail for the right reason and block the change that fixed it. */
        /* ⛔ SNES IS OUT OF THIS LIST FOR THE SAME REASON THE NES IS: the Mesen
         * core is linked in (Core/snes_core.cpp), a real ROM boots, and the row
         * now says READY. Leaving it here would make this test fail for the
         * right reason and block the change that fixed it. */
        /* ⛔ GENESIS IS OUT OF THIS LIST FOR THE SAME REASON THE NES AND SNES
         * ARE: the Genesis Plus GX core is linked in (Core/genesis_core.cpp),
         * a real ROM boots, and the row now says READY. */
        /* ⛔ N64 IS OUT TOO: Mupen64Plus-Next is linked in (Core/n64_core.cpp)
         * and the host proof boots a cartridge through it. */
        /* ⛔ PS1 IS OUT OF THIS LIST TOO: PCSX ReARMed is linked in
         * (Core/ps1_core.cpp) and scripts/ps1-core-test.sh boots a program. */
        const OgaSystemId planned[] = {
                                        OGA_SYS_DREAMCAST, OGA_SYS_3DS,
                                        OGA_SYS_MASTER, OGA_SYS_PCE,
                                        OGA_SYS_WONDERSWAN };
        bool anyRunnable = false;
        for (OgaSystemId id : planned)
        {
            const OgaSystem* s = oga_system_by_id(id);
            if (!s) { anyRunnable = true; break; }   /* missing row = fail below */
            if (oga_system_is_runnable(s)) anyRunnable = true;
        }
        if (!anyRunnable) ok("every console listed with a chosen core is not yet playable");
        else bad("every console listed with a chosen core is not yet playable",
                 "one claimed to be runnable");

        const OgaSystem* gen = oga_system_by_id(OGA_SYS_GENESIS);
        if (gen && gen->faceButtonCount == 6 && !gen->hasShoulders)
            ok("the Genesis has six face buttons and no shoulders");
        else bad("the Genesis has six face buttons and no shoulders", "wrong");

        /* The N64 row names what each slot does on this console. Nine buttons
         * (A, B, Z, R, all four C buttons, the N64's own L), no generic L/R
         * shoulders (Z and R are listed by name), one stick, every slot
         * distinct. C-up and L ride the extended slots 12 and 13
         * (POKE_BTN_N64_C_UP / POKE_BTN_N64_L) — the pad grew for them, so the
         * row lists them; Core/oga_core.cpp's kN64Button maps them. */
        const OgaSystem* n64row = oga_system_by_id(OGA_SYS_N64);
        bool n64ok = n64row && n64row->faceButtonCount == 9 && !n64row->hasShoulders &&
                     n64row->analogSticks == 1 && n64row->faceButtons;
        bool sawZ = false, sawCUp = false, sawL = false;
        if (n64ok)
        {
            for (int i = 0; i < n64row->faceButtonCount; i++)
            {
                const OgaButton& b = n64row->faceButtons[i];
                if (strcmp(b.title, "Z") == 0) sawZ = true;
                if (strcmp(b.title, "C up") == 0 && b.raw == 12) sawCUp = true;
                if (strcmp(b.title, "L") == 0 && b.raw == 13) sawL = true;
                for (int j = 0; j < i; j++)
                    if (n64row->faceButtons[j].raw == b.raw) n64ok = false;
            }
        }
        if (n64ok && sawZ && sawCUp && sawL)
            ok("the N64 lists A, B, Z, R, all four C buttons and L on distinct slots (C-up 12, L 13), and one stick");
        else bad("the N64 lists A, B, Z, R, all four C buttons and L on distinct slots (C-up 12, L 13), and one stick", "wrong");

        const OgaSystem* dc = oga_system_by_id(OGA_SYS_DREAMCAST);
        if (dc && dc->analogSticks == 1 && dc->faceButtonCount == 4)
            ok("the Dreamcast has four face buttons and one analog stick");
        else bad("the Dreamcast has four face buttons and one analog stick", "wrong");

        const OgaSystem* n3 = oga_system_by_id(OGA_SYS_3DS);
        if (n3 && n3->screenCount == 2 && n3->hasTouch && n3->analogSticks == 1)
            ok("the 3DS has two screens, a touch screen and a stick");
        else bad("the 3DS has two screens, a touch screen and a stick", "wrong");
    }

    printf("\n== runnable means a core is actually in this build\n");
    {
        const OgaSystem* ds = oga_system_by_id(OGA_SYS_DS);
        const OgaSystem* gba = oga_system_by_id(OGA_SYS_GBA);
        const OgaSystem* psp = oga_system_by_id(OGA_SYS_PSP);
        const OgaSystem* n64 = oga_system_by_id(OGA_SYS_N64);

        const OgaSystem* snes = oga_system_by_id(OGA_SYS_SNES);

        if (oga_system_is_runnable(ds) && oga_system_is_runnable(gba) &&
            oga_system_is_runnable(psp))
            ok("DS, GBA and PSP report their cores present");
        else
            bad("DS, GBA and PSP report their cores present", "one reported not ready");

        /* The SNES row is READY only because Core/snes_core.cpp exists and the
         * host proof boots the USA dump. No other console may borrow that. */
        if (snes && oga_system_is_runnable(snes))
            ok("the SNES reports its core present");
        else
            bad("the SNES reports its core present", "the row still says PLANNED");

        /* The Genesis row is READY only because Core/genesis_core.cpp exists
         * and the host proof (a synthetic ROM: frames, audio, states, SRAM
         * round-trip) passes. No other console may borrow that. */
        const OgaSystem* genesis = oga_system_by_id(OGA_SYS_GENESIS);
        if (genesis && oga_system_is_runnable(genesis))
            ok("the Genesis reports its core present");
        else
            bad("the Genesis reports its core present", "the row still says PLANNED");

        /* The N64 row is READY only because Core/n64_core.cpp exists and
         * scripts/n64-host-proof.sh boots a cartridge through it. */
        if (n64 && oga_system_is_runnable(n64))
            ok("the N64 reports its core present");
        else
            bad("the N64 reports its core present", "the row still says PLANNED");

        /* The PlayStation row is READY only because Core/ps1_core.cpp exists
         * and its host test (a synthetic PS-EXE under the HLE BIOS: frames,
         * audio, RAM reads, states) passes. */
        const OgaSystem* ps1 = oga_system_by_id(OGA_SYS_PS1);
        if (ps1 && oga_system_is_runnable(ps1))
            ok("the PlayStation reports its core present");
        else
            bad("the PlayStation reports its core present", "the row still says PLANNED");

        if (!oga_system_is_runnable(nullptr))
            ok("a null system is not runnable");
        else
            bad("a null system is not runnable", "it claimed runnable");
    }

    printf("\n== the C ABI the UI reads through (CPokeCore)\n");
    {
        /* The iOS pad renders from this list, so a console that reports four
         * buttons when it has two puts dead buttons in front of a blind player
         * who cannot tell a dead button from a broken one. */
        const OgaSystem* gb = oga_system_by_id(OGA_SYS_GB);
        const char* titles[8]; const char* symbols[8]; const char* hints[8];
        int raws[8];
        int n = oga_system_face_buttons(gb, titles, symbols, hints, raws, 8);
        if (n == 2 && titles[0] && strcmp(titles[0], "A") == 0)
            ok("the Game Boy's C-ABI button list is A and B, and nothing else");
        else
            bad("the Game Boy's C-ABI button list is A and B, and nothing else",
                std::to_string(n));

        const OgaSystem* psp = oga_system_by_id(OGA_SYS_PSP);
        n = oga_system_face_buttons(psp, titles, symbols, hints, raws, 8);
        if (n == 4 && titles[0] && strcmp(titles[0], "Cross") == 0 && raws[0] == 0)
            ok("the PSP's C-ABI buttons are the Sony names, mapped to the shared pads");
        else
            bad("the PSP's C-ABI buttons are the Sony names, mapped to the shared pads",
                std::to_string(n));

        /* A short buffer must TRUNCATE, not overflow: the UI passes its own
         * array and a console could grow past it. */
        n = oga_system_face_buttons(psp, titles, symbols, hints, raws, 2);
        if (n == 2) ok("a short button buffer truncates instead of overflowing");
        else bad("a short button buffer truncates instead of overflowing", std::to_string(n));

        /* The accessors must survive a NULL handle: the UI holds one across a
         * ROM change and Swift will happily send nil. */
        if (oga_system_screen_count(nullptr) == 0 &&
            oga_system_analog_sticks(nullptr) == 0 &&
            !oga_system_has_shoulders(nullptr) &&
            oga_system_id(nullptr) == OGA_SYS_UNKNOWN &&
            oga_system_name(nullptr) && oga_system_name(nullptr)[0] == '\0')
            ok("every C-ABI accessor is safe on a NULL handle");
        else
            bad("every C-ABI accessor is safe on a NULL handle", "one misbehaved");

        /* The opaque mirror must agree with the table it mirrors, count and all.
         * Casting a struct array to a pointer array is the bug that already cost
         * this file once, so the two are cross-checked rather than assumed. */
        int tableCount = 0;
        const OgaSystem* const* table = oga_all_systems(&tableCount);
        int abiCount = 0;
        const void* const* abi = oga_all_system_handles(&abiCount);
        bool same = (abiCount == tableCount) && abi && table;
        for (int i = 0; same && i < abiCount; i++)
            if (abi[i] != (const void*) table[i]) same = false;
        if (same) ok("the C-ABI handle list matches the registry, entry for entry");
        else bad("the C-ABI handle list matches the registry, entry for entry",
                 std::to_string(abiCount) + " vs " + std::to_string(tableCount));

        /* The iOS default pad before a ROM is loaded is the DS, by id. */
        const OgaSystem* byId = oga_system_by_id(OGA_SYS_DS);
        if (byId && oga_system_id(byId) == 1 && oga_system_screen_count(byId) == 2)
            ok("the DS resolves by id 1 with two screens, for the pre-load default");
        else
            bad("the DS resolves by id 1 with two screens, for the pre-load default", "wrong");
    }

    printf("\n== Mesen's 8-bit set: listed, and none of it claimed playable\n");
    {
        /* These rows exist because Mesen's core set is MEASURED to build for
         * this project's target (scripts/mesen-feasibility.sh, seven cores, all
         * passing) while no host glue exists yet. The extension mapping is what
         * the ROM picker speaks from, so a wrong one is a blind player being
         * told the wrong console name. */
        ExpectSys("/roms/sonic.sms",       OGA_SYS_MASTER, "a .sms is the Master System");
        ExpectSys("/roms/sonic.gg",        OGA_SYS_MASTER, "a .gg is the Game Gear, same core");
        ExpectSys("/roms/sg1000.sg",       OGA_SYS_MASTER, "a .sg is the SG-1000, same core");
        ExpectSys("/roms/rondo.pce",       OGA_SYS_PCE,    "a .pce is the PC Engine");
        ExpectSys("/roms/aldynes.sgx",     OGA_SYS_PCE,    "a .sgx is the SuperGrafx, same core");
        ExpectSys("/roms/gunpey.ws",       OGA_SYS_WONDERSWAN, "a .ws is the WonderSwan");
        ExpectSys("/roms/ff1.wsc",         OGA_SYS_WONDERSWAN, "a .wsc is the WonderSwan Color");
        ExpectSys("/roms/final-fight2.sfc", OGA_SYS_SNES,  "a .sfc is the Super Nintendo");

        /* Hardware facts the UI reads for the pad it draws. A console with
         * buttons it does not have is the rule this file already guards for the
         * Game Boy; these three are the same claim. */
        bool padsOk = true;
        const OgaSystemId twoButton[] = { OGA_SYS_MASTER, OGA_SYS_PCE,
                                          OGA_SYS_WONDERSWAN };
        for (OgaSystemId id : twoButton)
        {
            const OgaSystem* s = oga_system_by_id(id);
            if (!s || s->faceButtonCount != 2 || s->hasShoulders ||
                s->screenCount != 1 || s->analogSticks != 0) padsOk = false;
        }
        if (padsOk)
            ok("the Master System, PC Engine and WonderSwan are two-button, one-screen, no sticks");
        else
            bad("the Master System, PC Engine and WonderSwan are two-button, one-screen, no sticks",
                "wrong");
    }

    printf("\n== a PlayStation disc under a shared name is read, not named\n");
    {
        auto ps1 = CookedIso("PLAYSTATION");
        auto psp = CookedIso("PSP GAME");
        if (oga_disc_header_is_ps1(ps1.data(), ps1.size())) ok("a cooked PS1 .iso header is the PlayStation");
        else bad("a cooked PS1 .iso header is the PlayStation", "no");
        if (!oga_disc_header_is_ps1(psp.data(), psp.size())) ok("a PSP UMD header is not");
        else bad("a PSP UMD header is not", "it claimed PS1");
        auto ps2 = CookedIso("PLAYSTATION", 2000000);
        if (!oga_disc_header_is_ps1(ps2.data(), ps2.size())) ok("a DVD-sized PLAYSTATION volume (a PS2 disc) is not");
        else bad("a DVD-sized PLAYSTATION volume (a PS2 disc) is not", "it claimed PS1");
        auto raw2 = RawImage("PLAYSTATION", 2);
        if (oga_disc_header_is_ps1(raw2.data(), raw2.size())) ok("a raw mode-2 PS1 .bin is the PlayStation");
        else bad("a raw mode-2 PS1 .bin is the PlayStation", "no");
        auto raw1 = RawImage("PLAYSTATION", 1);
        if (oga_disc_header_is_ps1(raw1.data(), raw1.size())) ok("a raw mode-1 PLAYSTATION image is the PlayStation");
        else bad("a raw mode-1 PLAYSTATION image is the PlayStation", "no");
        auto pbpMe = Pbp("ME"), pbpEg = Pbp("EG");
        if (oga_disc_header_is_ps1(pbpMe.data(), pbpMe.size())) ok("a PSone-classic .pbp (CATEGORY ME) is the PlayStation");
        else bad("a PSone-classic .pbp (CATEGORY ME) is the PlayStation", "no");
        if (!oga_disc_header_is_ps1(pbpEg.data(), pbpEg.size())) ok("a PSP game .pbp (CATEGORY EG) is not");
        else bad("a PSP game .pbp (CATEGORY EG) is not", "it claimed PS1");
        std::vector<uint8_t> genesis(0x10000, 0);
        memcpy(&genesis[0x100], "SEGA GENESIS    ", 16);
        if (!oga_disc_header_is_ps1(genesis.data(), genesis.size())) ok("a Genesis ROM is not");
        else bad("a Genesis ROM is not", "it claimed PS1");
        if (!oga_disc_header_is_ps1(ps1.data(), 0x8000) && !oga_disc_header_is_ps1(nullptr, 99))
            ok("a header cut short, or none, is not");
        else bad("a header cut short, or none, is not", "it claimed PS1");

        ExpectFile(ps1, "ff7.iso", OGA_SYS_PS1, "a PS1 .iso file goes to the PlayStation");
        ExpectFile(raw2, "ff7.BIN", OGA_SYS_PS1, "a PS1 .bin file goes to the PlayStation (any case)");
        ExpectFile(pbpMe, "ff7.pbp", OGA_SYS_PS1, "a PS1 .pbp file goes to the PlayStation");
        ExpectFile(psp, "dissidia.iso", OGA_SYS_PSP, "a PSP .iso file stays the PSP's");
        ExpectFile(pbpEg, "eboot.pbp", OGA_SYS_PSP, "a PSP .pbp file stays the PSP's");
        ExpectFile(genesis, "sonic.bin", OGA_SYS_GENESIS, "a Genesis .bin file stays the Genesis's");
        ExpectFile(raw2, "ff7.cso", OGA_SYS_PSP, "only .iso/.pbp/.bin are sniffed: a .cso is the PSP's by name");
        const OgaSystem* gone = oga_system_for_file("/no/such/dir/ff7.iso");
        if (gone && gone->id == OGA_SYS_PSP) ok("a file that cannot be read falls back to its name");
        else bad("a file that cannot be read falls back to its name", gone ? gone->name : "null");

        const OgaSystem* row = oga_system_by_id(OGA_SYS_PS1);
        if (row && row->analogSticks == 2 && row->hasShoulders) ok("the PlayStation pad is a DualShock: two sticks and shoulders");
        else bad("the PlayStation pad is a DualShock: two sticks and shoulders", "wrong");
    }

    printf("\n== the refusal explains itself\n");
    {
        /* An unknown file names the extension. */
        const char* r = oga_unsupported_reason("/roms/thing.xyz");
        if (r && strstr(r, "xyz")) ok("an unknown extension is named in the message");
        else bad("an unknown extension is named in the message", r ? r : "null");

        /* A known console with no core says WHICH console. */
        const char* n = oga_unsupported_reason("/roms/sonic.gdi");
        if (n && strstr(n, "Dreamcast")) ok("a not-yet-playable console is named");
        else bad("a not-yet-playable console is named", n ? n : "null");

        /* Always a string, never null, for any input. */
        if (oga_unsupported_reason(nullptr) && oga_unsupported_reason("")) ok("always returns a string");
        else bad("always returns a string", "null");
    }

    printf("\n%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
