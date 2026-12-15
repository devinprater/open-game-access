// Host unit tests for Core/cc_adapter.cpp (Chrono Cross SLUS-01041 / SLUS-01080).
// Uses a synthetic 2 MiB PS1 RAM buffer and stub Host callbacks (no ROM, no emulator).

#include "adapter.h"
#include "cc_adapter.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace oga {
// Registry stand-ins matching Core/adapters.cpp (same pattern as mkt_adapter_test.cpp).
// `extern` keeps external linkage for `const` globals in C++.
extern const Adapter kFireEmblemShadowDragon;
extern const Adapter kGameBoyAdvance;
const Adapter kFireEmblemShadowDragon = {"fe11", "Fire Emblem: Shadow Dragon", "AFEE"};
const Adapter kGameBoyAdvance = {"gba", "Game Boy Advance", nullptr};
}  // namespace oga

namespace {

constexpr uint32_t kRamBase = 0x80000000u;
constexpr uint32_t kRamSize = 0x00200000u;

struct SpeechItem {
    std::string text;
    bool interrupt = false;
};

struct FakeHost {
    std::vector<uint8_t> ram;
    std::vector<uint8_t> card;
    std::vector<SpeechItem> speech;
    std::vector<std::string> logs;

    FakeHost() : ram(kRamSize, 0) {}

    void ClearOut() {
        speech.clear();
        logs.clear();
    }

    uint32_t Off(uint32_t addr) const {
        if (addr < kRamBase || addr - kRamBase >= kRamSize) return 0xFFFFFFFFu;
        return addr - kRamBase;
    }

    void W8(uint32_t addr, uint8_t v) {
        uint32_t o = Off(addr);
        if (o < kRamSize) ram[o] = v;
    }

    void W16(uint32_t addr, uint16_t v) {
        uint32_t o = Off(addr);
        if (o < kRamSize && (kRamSize - o) >= 2u) {
            ram[o] = static_cast<uint8_t>(v & 0xFFu);
            ram[o + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
        }
    }

    void W32(uint32_t addr, uint32_t v) {
        uint32_t o = Off(addr);
        if (o < kRamSize && (kRamSize - o) >= 4u) {
            ram[o] = static_cast<uint8_t>(v & 0xFFu);
            ram[o + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
            ram[o + 2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
            ram[o + 3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
        }
    }

    static uint8_t R8(void* ctx, uint32_t addr) {
        auto* h = static_cast<FakeHost*>(ctx);
        uint32_t o = h->Off(addr);
        return (o < kRamSize) ? h->ram[o] : 0;
    }

    static uint16_t R16(void* ctx, uint32_t addr) {
        auto* h = static_cast<FakeHost*>(ctx);
        uint32_t o = h->Off(addr);
        if (o + 2 > kRamSize) return 0;
        return static_cast<uint16_t>(h->ram[o]) |
               (static_cast<uint16_t>(h->ram[o + 1]) << 8);
    }

    static uint32_t R32(void* ctx, uint32_t addr) {
        auto* h = static_cast<FakeHost*>(ctx);
        uint32_t o = h->Off(addr);
        if (o + 4 > kRamSize) return 0;
        return static_cast<uint32_t>(h->ram[o]) |
               (static_cast<uint32_t>(h->ram[o + 1]) << 8) |
               (static_cast<uint32_t>(h->ram[o + 2]) << 16) |
               (static_cast<uint32_t>(h->ram[o + 3]) << 24);
    }

    static void Speak(void* ctx, const char* utf8, bool interrupt) {
        auto* h = static_cast<FakeHost*>(ctx);
        if (utf8) h->speech.push_back({utf8, interrupt});
    }

    static void Log(void* ctx, const char* utf8) {
        auto* h = static_cast<FakeHost*>(ctx);
        if (utf8) h->logs.emplace_back(utf8);
    }

    static uint32_t ReadCard(void* ctx, uint8_t* buf, uint32_t cap) {
        auto* h = static_cast<FakeHost*>(ctx);
        if (h->card.empty() || !buf) return 0;
        uint32_t n = static_cast<uint32_t>(h->card.size());
        if (n > cap) n = cap;
        std::memcpy(buf, h->card.data(), n);
        return n;
    }

    oga::Host MakeHost() {
        oga::Host h = {};
        h.read8 = R8;
        h.read16 = R16;
        h.read32 = R32;
        h.speak = Speak;
        h.log = Log;
        h.read_save_card = ReadCard;
        h.ctx = this;
        return h;
    }
};

int g_checks = 0;
int g_fails = 0;

void check_impl(bool cond, const char* expr, int line) {
    ++g_checks;
    if (!cond) {
        ++g_fails;
        std::fprintf(stderr, "FAIL line %d: %s\n", line, expr);
    }
}

#define check(cond) check_impl(static_cast<bool>(cond), #cond, __LINE__)

bool HasSpeechContaining(const FakeHost& fh, const char* sub) {
    for (const auto& s : fh.speech) {
        if (s.text.find(sub) != std::string::npos) return true;
    }
    return false;
}

bool HasLogContaining(const FakeHost& fh, const char* sub) {
    for (const auto& l : fh.logs) {
        if (l.find(sub) != std::string::npos) return true;
    }
    return false;
}

uint8_t EncodeCcChar(char c) {
    if (c == ' ') return 0x20u;
    if (c == '-') return 0x23u;
    if (c == '.') return 0x26u;
    if (c == '/') return 0x27u;
    if (c == '!') return 0x67u;
    if (c == '%') return 0x6Au;
    if (c == '&') return 0x6Bu;
    if (c == ':') return 0x6Du;
    if (c == '?') return 0x6Eu;
    if (c == '\'') return 0x73u;
    if (c == ',') return 0xDBu;
    if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - 8);
    if (c >= 'A' && c <= 'Z') return static_cast<uint8_t>(c - 0x0F);
    if (c >= 'a' && c <= 'z') return static_cast<uint8_t>(c - 0x15);
    return 0x20u;
}

void WriteCcAscii(FakeHost& fh, uint32_t addr, const char* ascii) {
    uint32_t cur = addr;
    for (size_t i = 0; ascii[i] != '\0'; ++i) {
        fh.W8(cur++, EncodeCcChar(ascii[i]));
    }
    fh.W8(cur, 0x00u);
}

void WriteCcBytes(FakeHost& fh, uint32_t addr, const std::vector<uint8_t>& bytes) {
    for (size_t i = 0; i < bytes.size(); ++i) {
        fh.W8(addr + static_cast<uint32_t>(i), bytes[i]);
    }
}

void StepFrames(int n) {
    for (int i = 0; i < n; ++i) oga::kChronoCross.on_frame();
}

void SetModeWords(FakeHost& fh, uint8_t mode, uint32_t ov, uint32_t sub, uint32_t fsid, uint32_t tsub = 0) {
    const auto& m = oga::CcCurrentMap();
    fh.W8(m.mode_byte, mode);
    fh.W32(m.overlay_base, ov);
    fh.W32(m.sub_mode, sub);
    fh.W32(m.field_screen_id, fsid);
    fh.W32(m.title_sub_screen, tsub);
}

// Populate miniature string archive at 0x8005783C + live names + char records + party slots.
void SeedArchiveAndParty(FakeHost& fh) {
    const auto& m = oga::CcCurrentMap();
    constexpr uint32_t kArch = 0x8005783Cu;
    fh.W32(m.string_archive_ptr, kArch);
    fh.W32(kArch, 44u);  // table count

    // Allocate non-overlapping table headers + string pools starting inside archive space.
    const uint32_t tp0 = kArch + 0x200u;  // Equip (0)   [hdr <0x200, str 0x200..0x3FF]
    const uint32_t tp1 = kArch + 0x600u;  // Chars (1)   [hdr <0x200, str 0x200..0x3FF]
    const uint32_t tp2 = kArch + 0xA00u;  // Elem desc(2)[hdr <0x400, str 0x400..0x5FF]
    const uint32_t tp3 = kArch + 0x1000u; // Buttons (3) [hdr <0x200, str 0x200..0x3FF]
    const uint32_t tp4 = kArch + 0x1400u; // Elements(4) [hdr <0x200, str 0x200..0x3FF]
    const uint32_t tp5 = kArch + 0x1800u; // KeyItems(5) [hdr <0x200, str 0x200..0x3FF]
    const uint32_t tp6 = kArch + 0x1C00u; // Enemies (6) [hdr <0x200, str 0x200..0x3FF]
    const uint32_t tp38 = kArch + 0x2000u;// Dialect(38) [hdr <0x200, str 0x200..0x3FF]

    auto set_tbl = [&](uint32_t tid, uint32_t tp) {
        fh.W32(kArch + 4u + tid * 4u, tp - kArch);
    };
    set_tbl(0, tp0);
    set_tbl(1, tp1);
    set_tbl(2, tp2);
    set_tbl(3, tp3);
    set_tbl(4, tp4);
    set_tbl(5, tp5);
    set_tbl(6, tp6);
    set_tbl(38, tp38);

    auto add_entry = [&](uint32_t tp, uint16_t idx, uint16_t str_off, const std::vector<uint8_t>& raw) {
        fh.W16(tp + idx * 2u, str_off);
        WriteCcBytes(fh, tp + str_off, raw);
    };
    auto str_vec = [](const char* s, uint8_t prefix = 0) {
        std::vector<uint8_t> v;
        if (prefix != 0) v.push_back(prefix);
        for (size_t i = 0; s[i]; ++i) v.push_back(EncodeCcChar(s[i]));
        v.push_back(0x00u);
        return v;
    };

    // Table 0: Equip/Materials (strings at >= 0x200 so max idx 200*2=0x190 never overlaps)
    add_entry(tp0, 1, 0x200, str_vec("Bone", 0x83u));
    add_entry(tp0, 32, 0x220, str_vec("Sea Swallow"));
    add_entry(tp0, 35, 0x240, str_vec("Silver Swallow"));
    add_entry(tp0, 39, 0x260, str_vec("Ivory Dagger"));
    add_entry(tp0, 117, 0x300, str_vec("Bone Glove"));
    add_entry(tp0, 150, 0x280, str_vec("Ivory Mail"));
    add_entry(tp0, 153, 0x2A0, str_vec("Mythril Mail"));
    add_entry(tp0, 156, 0x2C0, str_vec("Ivory Vest"));
    add_entry(tp0, 200, 0x2E0, str_vec("Power Glove"));
    add_entry(tp0, 13, 0x320, str_vec("Fang", 0x83u));
    add_entry(tp0, 12, 0x340, str_vec("Leather", 0x83u));

    // Table 1: fallback Char names + out-of-range combat label at id=45
    add_entry(tp1, 45, 0x220, str_vec("Enemy:"));
    add_entry(tp1, 49, 0x200, str_vec("Lynx"));

    // Table 2: Element descriptions (3 entries per elem_id; max idx 257*2=0x202 < 0x400)
    add_entry(tp2, 7u * 3u + 0u, 0x400, str_vec("Single Enemy:"));
    add_entry(tp2, 7u * 3u + 1u, 0x420, str_vec("Hurls a fiery ball"));
    add_entry(tp2, 7u * 3u + 2u, 0x440, str_vec("at one foe"));
    add_entry(tp2, 25u * 3u + 0u, 0x4C0, str_vec("Single Enemy:"));
    add_entry(tp2, 25u * 3u + 1u, 0x4E0, str_vec("Shoots white beam."));
    add_entry(tp2, 85u * 3u + 0u, 0x480, str_vec("Single Ally:"));
    add_entry(tp2, 85u * 3u + 1u, 0x4A0, str_vec("Restores HP"));

    // Table 3: Buttons
    add_entry(tp3, 0, 0x200, str_vec(" button", 0xCCu));
    add_entry(tp3, 1, 0x220, str_vec(" button", 0xB6u));

    // Table 4: Elements/Techs/Consumables
    add_entry(tp4, 7, 0x200, str_vec("Fireball"));
    add_entry(tp4, 25, 0x320, str_vec("PhotonRay"));
    add_entry(tp4, 10, 0x220, str_vec("MagmaBomb"));
    add_entry(tp4, 13, 0x240, str_vec("Bushwhacker"));
    add_entry(tp4, 85, 0x260, str_vec("Cure"));
    add_entry(tp4, 97, 0x280, str_vec("Medicine", 0x80u));
    add_entry(tp4, 105, 0x2A0, str_vec("Tablet", 0x80u));
    add_entry(tp4, 108, 0x2C0, str_vec("Inferno", 0x82u));
    add_entry(tp4, 136, 0x2E0, str_vec("Z-Slash", 0x81u));
    add_entry(tp4, 37, 0x300, str_vec("FrogPrince", 0xB8u));

    // Table 5: Key Items
    add_entry(tp5, 1, 0x240, str_vec("Tele-Porter"));
    add_entry(tp5, 5, 0x200, str_vec("Astral Amulet"));
    add_entry(tp5, 25, 0x260, str_vec("White Relic"));

    // Table 6: Monsters
    add_entry(tp6, 86, 0x200, str_vec("Alphabat"));

    // Table 38 (tok = 0x20): Zappa (cid 14 => idx 15), Kid (cid 1 => idx 2), Serge (cid 0 => idx 1)
    add_entry(tp38, 1, 0x200, str_vec("your"));
    add_entry(tp38, 2, 0x220, str_vec("yer"));
    add_entry(tp38, 15, 0x240, str_vec("yer"));

    // Live names at 0x800719B0 (Serge=0, Kid=1, Zappa=14)
    WriteCcAscii(fh, m.live_names_base + 0u * 16u, "Serge");
    WriteCcAscii(fh, m.live_names_base + 1u * 16u, "Kid");
    WriteCcAscii(fh, m.live_names_base + 14u * 16u, "Zappa");

    // Party slots [0, 1, 14] + Gold + Star Level
    fh.W32(m.party_slots + 0u, 0u);
    fh.W32(m.party_slots + 4u, 1u);
    fh.W32(m.party_slots + 8u, 14u);
    if (m.gold != 0) fh.W32(m.gold, 100u);
    if (m.star_level != 0) fh.W16(m.star_level, 20u);
    if (m.star_max != 0) fh.W16(m.star_max, 20u);

    // Char records (0x8006EBC8, stride 0xCC)
    auto set_char = [&](uint32_t cid, uint16_t hp, uint16_t mhp, uint8_t str_v, uint8_t res_v,
                        uint8_t acc_v, uint8_t agi_v, uint8_t mag_v, uint8_t mres_v,
                        uint16_t wpn, uint16_t arm) {
        uint32_t r = m.char_records + cid * 0xCCu;
        fh.W16(r + 0x16u, hp);
        fh.W8(r + 0x18u, str_v);
        fh.W8(r + 0x19u, res_v);
        fh.W8(r + 0x1Au, acc_v);
        fh.W8(r + 0x1Bu, agi_v);
        fh.W8(r + 0x1Cu, mag_v);
        fh.W8(r + 0x1Du, mres_v);
        fh.W16(r + 0x20u, wpn);
        fh.W16(r + 0x22u, arm);
        fh.W16(r + 0xB8u, mhp);
    };
    set_char(0, 243, 243, 26, 21, 87, 11, 16, 13, 32, 150);
    set_char(1, 214, 214, 20, 15, 91, 14, 14, 14, 39, 156);
    set_char(14, 235, 235, 24, 19, 83, 8, 8, 5, 32, 150);

    // Actor array for dialogue speaker & field position
    constexpr uint32_t kActors = 0x8010A0D8u;
    fh.W32(m.actor_array_ptr, kActors);
    // Actor 1 = Serge pos (-432, 0, 268)
    fh.W16(kActors + 1u * 0x278u + 0xFEu, 0u);
    fh.W16(kActors + 1u * 0x278u + 0x3Eu, static_cast<uint16_t>(int16_t(-432)));
    fh.W16(kActors + 1u * 0x278u + 0x42u, 0u);
    fh.W16(kActors + 1u * 0x278u + 0x46u, 268u);
    // Actor 2 = Kid (cid 1), Actor 3 = Zappa (cid 14)
    fh.W16(kActors + 2u * 0x278u + 0xFEu, 1u);
    fh.W16(kActors + 3u * 0x278u + 0xFEu, 14u);
}

void TestIdentityAndAttach() {
    check(std::strcmp(oga::kChronoCross.id, "cc") == 0);
    check(std::strcmp(oga::kChronoCross.display_name, "Chrono Cross") == 0);
    check(std::strcmp(oga::kChronoCross.game_code, "SLUS01041") == 0);
    check(oga::find_by_game_code("SLUS01041") == &oga::kChronoCross);
    check(oga::find_by_game_code("SLUS01080") == &oga::kChronoCross);
    check(oga::find_by_game_code("SLUS0108") == nullptr);
    check(oga::kChronoCross.ready() == false);
    check(oga::kChronoCross.attach(nullptr) == false);

    FakeHost fh;
    auto h = fh.MakeHost();
    check(oga::kChronoCross.attach(&h) == true);
    check(oga::kChronoCross.ready() == true);
    check(HasLogContaining(fh, "UNREAD cc:"));

    oga::kChronoCross.detach();
    check(oga::kChronoCross.ready() == false);
}

void TestScreenDebounceAndModes() {
    FakeHost fh;
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);

    // 3 frames should NOT announce (debounce = 4)
    SetModeWords(fh, 0, 0, 0x11u, 0x09DFu);
    StepFrames(3);
    check(!HasSpeechContaining(fh, "Cutscene"));

    // 4th frame triggers announcement
    StepFrames(1);
    check(HasSpeechContaining(fh, "Cutscene"));
    check(!fh.speech.back().interrupt);

    // Transient single-frame blip shouldn't break out of steady state
    fh.ClearOut();
    SetModeWords(fh, 0, 0, 0x01u, 0x0943u);
    StepFrames(2);
    check(fh.speech.empty());
    StepFrames(2);
    check(HasSpeechContaining(fh, "Title, press Start"));

    // Title Menu vs Vibration Menu via 0x801F4110 (live Disc 1 runs mode == 2; mode == 0 also works)
    fh.ClearOut();
    SetModeWords(fh, 2, 0, 0x27u, 0x0025u, 0u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "New Game or Continue"));

    fh.ClearOut();
    SetModeWords(fh, 2, 0, 0x27u, 0x0025u, 1u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Vibration Function"));

    fh.ClearOut();
    SetModeWords(fh, 0, 0, 0x27u, 0x0025u, 0u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "New Game or Continue"));

    oga::kChronoCross.detach();
}

void TestNameEntry() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 2, 0, 0x26u, 0x0025u);
    fh.W32(m.name_mode, 1u);
    fh.W32(m.name_side_cursor, 0u);
    WriteCcAscii(fh, m.name_buf, "Serge");
    StepFrames(4);
    check(HasSpeechContaining(fh, "Change name, 1 of 3, name Serge"));

    fh.ClearOut();
    fh.W32(m.name_side_cursor, 1u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Confirm, 2 of 3"));

    fh.ClearOut();
    fh.W32(m.name_side_cursor, 2u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Default, 3 of 3"));

    // Switch to letter grid (col=0, row=0 -> A)
    fh.ClearOut();
    fh.W32(m.name_mode, 0u);
    fh.W32(m.name_grid_col, 0u);
    fh.W32(m.name_grid_row, 0u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "A, row 1 column 1, name Serge"));

    fh.ClearOut();
    fh.W32(m.name_grid_row, 6u);  // digit row is the last one before the side menu
    fh.W32(m.name_grid_col, 0u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Down again for Confirm"));

    // Move across grid including lowercase, digit, and blank cell (row 2 col 6)
    fh.ClearOut();
    fh.W32(m.name_grid_row, 2u);
    fh.W32(m.name_grid_col, 5u);  // Z
    StepFrames(1);
    check(HasSpeechContaining(fh, "Z"));

    fh.ClearOut();
    fh.W32(m.name_grid_col, 6u);  // blank
    StepFrames(1);
    check(HasSpeechContaining(fh, "blank"));

    fh.ClearOut();
    fh.W32(m.name_grid_row, 6u);
    fh.W32(m.name_grid_col, 9u);  // 9
    StepFrames(1);
    check(HasSpeechContaining(fh, "9"));

    // Edit name buffer ("Aerge")
    fh.ClearOut();
    WriteCcAscii(fh, m.name_buf, "Aerge");
    StepFrames(1);
    check(HasSpeechContaining(fh, "Name Aerge"));

    // Command query
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::WhereAmI);
    check(fh.speech.size() == 1 && fh.speech[0].interrupt);
    check(HasSpeechContaining(fh, "name Aerge"));

    oga::kChronoCross.detach();
}

void TestDialogueAndDecoder() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 0, 0, 0x01u, 0x00EDu);
    check(m.room_id == 0x8007E6E8u);
    check(m.camp_memcard_slot == 0x801F3CB0u);
    check(m.dialogue_choice_cursor == 0x0548u);
    check(m.shop_cursor == 0x801DFD28u);
    check(m.world_map_mode == 0x8007E6E8u);
    check(m.title_menu_cursor == 0u);
    check(m.vib_cursor == 0u);
    check(m.area_id == 0u);
    check(m.battle_elem_lv == 0u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Field"));

    // Build valid dialogue window struct at 0x8010D000
    constexpr uint32_t kWin = 0x8010D000u;
    constexpr uint32_t kStr = 0x80105A20u;
    fh.W32(m.dialogue_win_ptr, kWin);
    fh.W32(kWin + 0x04u, 0xE100000Au);
    fh.W32(kWin + 0x08u, 0xE2000000u);
    fh.W16(kWin + 0x496u, 0x0280u);
    fh.W16(kWin + 0x4BAu, 3u);  // Actor 3 = Zappa (cid 14)

    // Test string using opcodes 0x1C cap, 0x12 0x20 dialect ("yer"), 0x08 0x00 ("Serge"),
    // 0x18 0x01 ("Kid"), 0x07 01 00 ("Material Bone"), 0x1B 0x00 ("Circle button"), 0x80..0x82, 0xB8!
    std::vector<uint8_t> dlg = {
        0x1Cu, 0x00u, 0x12u, 0x20u, 0x20u,  // "Yer "
    };
    for (char c : std::string("friend ")) dlg.push_back(EncodeCcChar(c));
    dlg.push_back(0x08u); dlg.push_back(0x00u); dlg.push_back(0x20u);  // "Serge "
    dlg.push_back(0x18u); dlg.push_back(0x01u); dlg.push_back(0x20u);  // "Kid "
    dlg.push_back(0x07u); dlg.push_back(0x01u); dlg.push_back(0x00u); dlg.push_back(0x20u);  // "Material Bone "
    dlg.push_back(0x1Bu); dlg.push_back(0x00u); dlg.push_back(0x20u);  // "Circle button "
    dlg.push_back(0x80u); dlg.push_back(0x81u); dlg.push_back(0x82u); dlg.push_back(0xB8u);
    dlg.push_back(0x67u);  // '!'
    dlg.push_back(0x00u);
    WriteCcBytes(fh, kStr, dlg);
    uint32_t kEnd = kStr + static_cast<uint32_t>(dlg.size());
    fh.W32(kWin + 0x49Cu, kStr);
    fh.W32(kWin + 0x4A4u, kStr);
    fh.W32(kWin + 0x4A0u, kEnd);
    fh.W32(kWin + 0x4A8u, kEnd);

    fh.ClearOut();
    StepFrames(1);
    check(HasSpeechContaining(fh, "Zappa:"));
    check(HasSpeechContaining(fh, "Yer friend Serge Kid"));
    check(HasSpeechContaining(fh, "Material Bone"));
    check(HasSpeechContaining(fh, "Circle button"));
    check(HasSpeechContaining(fh, "Item Tech Trap Summon!"));
    check(!fh.speech.back().interrupt);

    // Same box next frame does not repeat
    fh.ClearOut();
    StepFrames(1);
    check(fh.speech.empty());

    // Scroll tail (1 char '!') at same kEnd must not stutter
    fh.ClearOut();
    fh.W32(kWin + 0x4A4u, kEnd - 2u);
    StepFrames(1);
    check(fh.speech.empty());

    // Stale window signature check -> MenuState ignores closed dialogue
    fh.ClearOut();
    fh.W32(kWin + 0x04u, 0x12345678u);
    StepFrames(1);
    oga::kChronoCross.command(oga::Command::MenuState);
    check(HasSpeechContaining(fh, "Field, no menu open"));

    // OOB pointer safety
    fh.W32(m.dialogue_win_ptr, 0x80500000u);
    StepFrames(2);
    check(oga::kChronoCross.ready());

    // Party queries & enemy check outside battle
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::WhereAmI);
    check(HasSpeechContaining(fh, "Field, position -432, 0, 268"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Status);
    check(HasSpeechContaining(fh, "Serge 243 of 243, Kid 214 of 214, Zappa 235 of 235, 100 gold, Star 20 of 20"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::NextAlly);
    check(HasSpeechContaining(fh, "Kid, 214 of 214 HP, STR 20, RES 15, MAG 14, Weapon Ivory Dagger, Armor Ivory Vest"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::PrevAlly);
    check(HasSpeechContaining(fh, "Serge, 243 of 243 HP, STR 26"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::NextEnemy);
    check(HasSpeechContaining(fh, "Not in battle"));

    oga::kChronoCross.detach();
}

void TestCampMenu() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 2, 0x8017766Cu, 0x26u, 0x0025u);
    fh.W32(m.camp_top_cursor, 0u);
    StepFrames(6);
    check(HasSpeechContaining(fh, "Camp menu"));
    check(HasSpeechContaining(fh, "Status, 1 of 6"));

    // Status char select & details (3-frame Camp debounce)
    fh.ClearOut();
    fh.W32(m.camp_status_state, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Status, character select"));

    fh.ClearOut();
    fh.W32(m.camp_status_state, 0x10u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Status, character details"));

    // Back out -> Elements -> Allocate -> Element Grid
    fh.W32(m.camp_status_state, 0u);
    fh.W32(m.camp_top_cursor, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Elements, 2 of 6"));

    fh.ClearOut();
    fh.W32(m.camp_sub_screen, 0x0Fu);
    fh.W32(m.camp_elem_tab, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Elements, Allocate grid"));

    // Items subscreen transient loader flicker (0x0F -> 0x11) must be suppressed before settling on 0x15
    fh.ClearOut();
    fh.W32(m.camp_top_cursor, 3u);
    fh.W32(m.camp_sub_screen, 0x0Fu);
    StepFrames(1);
    fh.W32(m.camp_sub_screen, 0x11u);
    StepFrames(1);
    check(fh.speech.empty());
    fh.W32(m.camp_sub_screen, 0x15u);
    fh.W32(m.camp_items_cursor, 0u);
    StepFrames(2);
    check(fh.speech.empty());
    StepFrames(1);
    check(HasSpeechContaining(fh, "Items screen"));

    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Key Items empty, slot 2"));

    // Save/Load ring & Memory card slot prompt
    fh.ClearOut();
    fh.W32(m.camp_sub_screen, 0u);
    fh.W32(m.camp_top_cursor, 5u);
    fh.W32(m.camp_save_cursor, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Save or Load, Save, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_save_cursor, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Save or Load, Load, 2 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_status_state, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card slot select"));

    oga::kChronoCross.detach();
}

void TestBattleAndCues() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 1, 0x8016C0ACu, 0x01u, 0x0C77u);
    fh.W16(m.room_id, 23u);   // Fort Dragonia, Second Story Teleporter Room
    fh.W8(m.battle_phase, 1u);
    fh.W8(m.battle_cmd_mode, 0u);
    fh.W8(m.battle_cursor, 0u);
    fh.W8(m.battle_active_slot, 0u);

    // Seed 3 allies (Serge, Kid, Zappa) & 3 enemies (Alphabat A, B, C)
    auto seed_ent = [&](int slot, bool ally, uint16_t mhp, uint16_t hp, int16_t sta, uint16_t id) {
        uint32_t b = m.battle_entities + static_cast<uint32_t>(slot) * 0x438u;
        fh.W8(b + 0x14u, ally ? 1u : 0u);
        fh.W16(b + 0x16u, mhp);
        fh.W16(b + 0xB8u, hp);
        fh.W16(b + 0x19Eu, static_cast<uint16_t>(sta));
        if (ally) {
            fh.W8(b + 0x2Du, static_cast<uint8_t>(id));
        } else {
            fh.W16(b + 0xA0u, id);
        }
    };
    seed_ent(0, true, 243, 243, 70, 0);
    seed_ent(1, true, 214, 214, 70, 1);
    seed_ent(2, true, 235, 235, 70, 14);
    seed_ent(3, false, 95, 95, 0, 86);
    seed_ent(4, false, 105, 105, 0, 86);
    seed_ent(5, false, 95, 95, 0, 86);

    // Action points until each enemy's next turn (measured at +0x16C).
    fh.W16(m.battle_entities + 3u * 0x438u + 0x16Cu, 5u);
    fh.W16(m.battle_entities + 4u * 0x438u + 0x16Cu, 2u);
    fh.W16(m.battle_entities + 5u * 0x438u + 0x16Cu, 9u);

    // Kid Lv1 & Lv2 Element grid entries
    uint32_t kid_base = m.battle_entities + 1u * 0x438u + 0xD6u;
    fh.W16(kid_base + 0u * 0x14u + 0u, 105u);  // Tablet
    fh.W16(kid_base + 0u * 0x14u + 2u, 7u);    // Fireball
    fh.W16(kid_base + 0u * 0x14u + 4u, 13u);   // Bushwhacker
    fh.W16(kid_base + 1u * 0x14u + 0u, 85u);   // Cure

    // Field Effect rings: Black(2), Red(3), Yellow(4)
    fh.W16(m.battle_field_rings + 0u, 2u);
    fh.W16(m.battle_field_rings + 2u, 3u);
    fh.W16(m.battle_field_rings + 4u, 4u);

    StepFrames(4);
    check(HasSpeechContaining(fh, "Battle at Fort Dragonia"));
    check(HasSpeechContaining(fh, "Serge, Attack, 1 of 4, Alphabat B in 2"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Status);
    check(HasSpeechContaining(fh, "next enemy Alphabat B in 2"));

    // A buff sets one measured bit in the 64-bit status mask at +0xB0:
    // Ninety-Nine is bit 44 (byte +0xB5, 0x10).
    fh.ClearOut();
    fh.W8(m.battle_entities + 0xB5u, 0x10u);
    StepFrames(2);
    check(HasSpeechContaining(fh, "Serge: Hit 99"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Status);
    check(HasSpeechContaining(fh, "Serge 243 of 243, Sta 7.0, Hit 99"));

    // Ailment bits share the same +0xB0 mask's low 32 bits (measured):
    // Poison byte0 0x01, Burns 0x08, Sprain 0x10, Flu 0x20, Afraid byte1
    // 0x01, Fatigued byte1 0x20, Confused byte2 0x10, Dizzy byte3 0x02,
    // Frozen byte3 0x20.
    fh.ClearOut();
    fh.W8(m.battle_entities + 0xB0u, 0x01u);  // Poison
    fh.W8(m.battle_entities + 0xB3u, 0x20u);  // Frozen
    StepFrames(2);
    check(HasSpeechContaining(fh, "Serge: Poison, Frozen"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Status);
    check(HasSpeechContaining(fh, "Poison, Frozen"));

    fh.ClearOut();
    fh.W8(m.battle_entities + 0xB0u, 0x00u);
    fh.W8(m.battle_entities + 0xB3u, 0x00u);
    fh.W8(m.battle_entities + 0xB1u, 0x01u);  // Afraid
    fh.W8(m.battle_entities + 0xB2u, 0x10u);  // Confused
    StepFrames(2);
    check(HasSpeechContaining(fh, "Serge: Afraid, Confused"));

    fh.ClearOut();
    fh.W8(m.battle_entities + 0xB1u, 0x00u);
    fh.W8(m.battle_entities + 0xB2u, 0x00u);
    StepFrames(2);

    // Asleep byte1 0x40 (bit 14), Darkness byte2 0x02 (bit 17) and Cursed
    // byte2 0x04 (bit 18), measured from StarBurst, DarkBreath/DarkMist and
    // VoodooDance.
    fh.ClearOut();
    fh.W8(m.battle_entities + 0xB1u, 0x40u);  // Asleep
    fh.W8(m.battle_entities + 0xB2u, 0x06u);  // Darkness + Cursed
    StepFrames(2);
    check(HasSpeechContaining(fh, "Serge: Asleep, Darkness, Cursed"));

    fh.ClearOut();
    fh.W8(m.battle_entities + 0xB1u, 0x00u);
    fh.W8(m.battle_entities + 0xB2u, 0x00u);
    StepFrames(2);

    // Move Top Command cursor: Element, Defend, Run Away
    fh.ClearOut();
    fh.W8(m.battle_cursor, 1u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Serge, Element, 2 of 4"));

    fh.ClearOut();
    fh.W8(m.battle_cursor, 3u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Serge, Run Away, 4 of 4"));

    // Switch active actor to Kid & pick Attack -> Target selection (Alphabat A -> B)
    fh.ClearOut();
    fh.W8(m.battle_active_slot, 1u);
    fh.W8(m.battle_phase, 2u);
    fh.W8(m.battle_cmd_mode, 0u);
    fh.W8(m.battle_target_slot, 3u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Target Alphabat A, 95 of 95"));

    oga::CueSnapshot cs = {};
    check(oga::kChronoCross.cue_snapshot(&cs));
    check(cs.battle);
    check(cs.locked);
    check(!cs.foe_beep);
    check(!cs.own_beep);

    fh.ClearOut();
    fh.W8(m.battle_target_slot, 4u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Target Alphabat B, 105 of 105"));

    // Attack Level submenu & exact hit %
    fh.ClearOut();
    fh.W8(m.battle_phase, 3u);
    fh.W8(m.battle_cursor, 0u);
    fh.W8(m.battle_hit_lv1, 93u);
    fh.W8(m.battle_hit_lv2, 79u);
    fh.W8(m.battle_hit_lv3, 69u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Level 1, 93%"));

    fh.ClearOut();
    fh.W8(m.battle_cursor, 2u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Level 3, 69%"));

    // Element Grid cursor: 0xFF column sentinel must not speak "Level 256", then valid col speaks Cure -> Tablet -> Fireball
    fh.ClearOut();
    fh.W8(m.battle_phase, 2u);
    fh.W8(m.battle_cmd_mode, 1u);
    fh.W8(m.battle_elem_lv_col, 0xFFu);
    fh.W8(m.battle_cursor, 5u);
    StepFrames(1);
    check(fh.speech.empty());
    oga::kChronoCross.command(oga::Command::MenuState);
    check(!HasSpeechContaining(fh, "Level 256"));
    check(HasSpeechContaining(fh, "Element menu"));

    fh.ClearOut();
    fh.W8(m.battle_elem_lv_col, 1u);
    fh.W8(m.battle_cursor, 5u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Kid Level 2 row 1, Cure"));

    fh.ClearOut();
    fh.W8(m.battle_elem_lv_col, 0u);
    fh.W8(m.battle_cursor, 5u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Kid Level 1 row 1, Item Tablet"));

    fh.ClearOut();
    fh.W8(m.battle_cursor, 6u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Kid Level 1 row 2, Fireball"));

    // Element Target selection
    fh.ClearOut();
    fh.W8(m.battle_phase, 3u);
    fh.W8(m.battle_cmd_mode, 1u);
    fh.W8(m.battle_target_slot, 4u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Cast on Alphabat B"));

    // Cycle allies in battle & check negative stamina / Out -0.8
    fh.ClearOut();
    fh.W16(m.battle_entities + 2u * 0x438u + 0x19Eu, static_cast<uint16_t>(int16_t(-8)));
    oga::kChronoCross.command(oga::Command::NextAlly);
    check(HasSpeechContaining(fh, "of 2"));  // just assert HP phrasing below
    oga::kChronoCross.command(oga::Command::NextAlly);
    oga::kChronoCross.command(oga::Command::PrevAlly);
    check(HasSpeechContaining(fh, "HP, Sta "));
    fh.W16(m.battle_entities + 2u * 0x438u + 0x19Eu, 70u);

    // Hit cue hold expiry check (after 6 frames beeps clear)
    StepFrames(7);
    check(oga::kChronoCross.cue_snapshot(&cs));
    check(!cs.foe_beep && !cs.own_beep);

    // Enemy hit + CueSnapshot foe_beep (+0.8 pan)
    fh.ClearOut();
    fh.W16(m.battle_entities + 3u * 0x438u + 0xB8u, 48u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Alphabat A took 47, 48 left"));
    check(oga::kChronoCross.cue_snapshot(&cs));
    check(cs.foe_beep);
    check(cs.foe_beep_pan > 0.7f);
    check(cs.foe_beep_hz > 220.0f && cs.foe_beep_hz < 880.0f);

    // Ally hit + negative stamina (-20 => Out -2.0) + own_beep (-0.8 pan)
    fh.ClearOut();
    fh.W16(m.battle_entities + 1u * 0x438u + 0xB8u, 205u);
    fh.W16(m.battle_entities + 1u * 0x438u + 0x19Eu, static_cast<uint16_t>(int16_t(-20)));
    StepFrames(1);
    check(HasSpeechContaining(fh, "An enemy attacks Kid, 9 damage, 205 left"));
    check(oga::kChronoCross.cue_snapshot(&cs));
    check(cs.own_beep);
    check(cs.own_beep_pan < -0.7f);

    // Negative stamina formatting on Status
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Status);
    check(HasSpeechContaining(fh, "Kid 205 of 214, Sta Out -2.0"));

    // Field Effect ring shifts + monochrome Red callout
    fh.ClearOut();
    fh.W16(m.battle_field_rings + 0u, 3u);
    fh.W16(m.battle_field_rings + 2u, 4u);
    fh.W16(m.battle_field_rings + 4u, 3u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Field Red, Yellow, Red"));

    fh.ClearOut();
    fh.W16(m.battle_field_rings + 0u, 3u);
    fh.W16(m.battle_field_rings + 2u, 3u);
    fh.W16(m.battle_field_rings + 4u, 3u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Field all Red"));

    // Enemy defeat & NextEnemy skips dead enemy
    fh.ClearOut();
    fh.W16(m.battle_entities + 3u * 0x438u + 0xB8u, 0u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Alphabat A defeated"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Enemies);
    check(HasSpeechContaining(fh, "Alphabat B 105 of 105, in 2, Alphabat C 95 of 95, in 9"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::NextEnemy);
    check(HasSpeechContaining(fh, "Alphabat C, 95 of 95 HP, in 9, 2 of 2"));

    // Transition to Victory
    fh.ClearOut();
    fh.W8(m.battle_phase, 12u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Victory results"));

    oga::kChronoCross.detach();
}

void TestDeepCamp() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 2, 0x8017766Cu, 0x26u, 0x0025u);
    fh.W32(m.camp_party_count, 3u);
    fh.W32(m.camp_top_cursor, 0u);
    fh.W32(m.camp_status_state, 1u);
    fh.W32(m.camp_char_cursor, 0u);
    StepFrames(6);
    check(HasSpeechContaining(fh, "Status, character select, Serge, 243 of 243 HP, 1 of 3"));

    // Cycle RIGHT across character select (0 -> 1 -> 2)
    fh.ClearOut();
    fh.W32(m.camp_char_cursor, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Status, character select, Kid, 214 of 214 HP, 2 of 3"));

    fh.ClearOut();
    fh.W32(m.camp_char_cursor, 2u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Status, character select, Zappa, 235 of 235 HP, 3 of 3"));

    // Enter Serge Status details with all 3 Accessory slots seeded
    fh.ClearOut();
    uint32_t srec = m.char_records;
    fh.W16(srec + 0x24u, 200u);  // Power Glove
    fh.W32(m.camp_char_cursor, 0u);
    fh.W32(m.camp_active_slot, 0u);
    fh.W32(m.camp_status_state, 0x10u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Status, character details: Serge, 243 of 243 HP, STR 26, RES 21, ACC 87, AGI 11, MAG 16, M.RES 13, Weapon Sea Swallow, Armor Ivory Mail, Accessories Power Glove"));

    // Elements Use / Allocate submenu choice & grid inspection via mask+0x40
    fh.ClearOut();
    fh.W32(m.camp_top_cursor, 1u);
    fh.W32(m.camp_entered_sub, 1u);
    fh.W32(m.camp_status_state, 2u);
    fh.W32(m.camp_elem_action, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Elements, Use, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_elem_action, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Elements, Allocate, 2 of 2"));

    // Seed Serge's Elements grid mask (col 0 bits 5,6,7; col 1 bits 5,6,7) + packed IDs
    fh.W16(srec + 0x30u, 0x00E0u);
    fh.W16(srec + 0x32u, 0x00E0u);
    fh.W16(srec + 0x40u, 105u);  // c0r0: Tablet
    fh.W16(srec + 0x42u, 7u);    // c0r1: Fireball
    fh.W16(srec + 0x44u, 13u);   // c0r2: Bushwhacker
    fh.W16(srec + 0x46u, 85u);   // c1r0: Cure
    fh.W16(srec + 0x48u, 10u);   // c1r1: MagmaBomb
    fh.W16(srec + 0x4Au, 0x4000u);

    fh.ClearOut();
    fh.W32(m.camp_status_state, 0u);
    fh.W32(m.camp_sub_screen, 0x0Fu);
    fh.W32(m.camp_elem_grid_col, 0u);
    fh.W32(m.camp_items_cursor, 1u);  // row 1 => Fireball
    StepFrames(3);
    check(HasSpeechContaining(fh, "Elements, Allocate grid, Serge, Level 1 slot 2, Fireball"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::MenuState);
    check(HasSpeechContaining(fh, "Single Enemy: Hurls a fiery ball at one foe"));

    fh.ClearOut();
    fh.W32(m.camp_elem_grid_col, 1u);
    fh.W32(m.camp_items_cursor, 0u);  // col 1 row 0 => Cure
    StepFrames(3);
    check(HasSpeechContaining(fh, "Elements, Allocate grid, Serge, Level 2 slot 1, Cure"));

    // Equip screen: Weapon -> Accessory 1 -> Replacement list with stat delta!
    fh.W16(srec + 0x24u, 0u);  // Clear Acc 1 for exact baseline weapon diff
    constexpr uint32_t kStatTbl = 0x80181FC4u;
    constexpr uint32_t kListBuf = 0x80187184u;
    fh.W32(m.camp_equip_stat_ptr, kStatTbl);
    fh.W32(m.camp_list_buf_ptr, kListBuf);
    // Row 32 (Sea Swallow): +4=10, +5=0, +6=90
    fh.W8(kStatTbl + 32u * 0x1Cu + 4u, 10u);
    fh.W8(kStatTbl + 32u * 0x1Cu + 6u, 90u);
    // Row 35 (Silver Swallow): +4=16, +5=0, +6=95
    fh.W8(kStatTbl + 35u * 0x1Cu + 4u, 16u);
    fh.W8(kStatTbl + 35u * 0x1Cu + 6u, 95u);
    // Row 150 (Ivory Mail): +4=8, +5=5
    fh.W8(kStatTbl + 150u * 0x1Cu + 4u, 8u);
    fh.W8(kStatTbl + 150u * 0x1Cu + 5u, 5u);
    // Row 200 (Power Glove): +4=3, +6=6, flags=0x20
    fh.W8(kStatTbl + 200u * 0x1Cu + 4u, 3u);
    fh.W8(kStatTbl + 200u * 0x1Cu + 6u, 6u);
    fh.W16(kStatTbl + 200u * 0x1Cu + 8u, 0x0020u);

    fh.W16(m.owned_equip_ids + 2u * 2u, 35u);   // slot 2 => Silver Swallow
    fh.W16(m.owned_equip_ids + 3u * 2u, 200u);  // slot 3 => Power Glove
    fh.W16(kListBuf + 0u, 0x4000u);             // Remove entry
    fh.W16(kListBuf + 2u, 2u);                  // owned slot 2

    fh.ClearOut();
    fh.W32(m.camp_top_cursor, 2u);
    fh.W32(m.camp_sub_screen, 0x11u);
    fh.W32(m.camp_status_state, 0u);
    fh.W32(m.camp_items_cursor, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Equip screen, Serge, Weapon, Sea Swallow"));

    // Transient 4-frame sub=0 redraw reset between Equip slots must not emit "Equip, 3 of 6"
    fh.ClearOut();
    fh.W32(m.camp_sub_screen, 0u);
    StepFrames(4);
    check(fh.speech.empty());
    fh.W32(m.camp_sub_screen, 0x11u);
    fh.W32(m.camp_items_cursor, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Equip screen, Serge, Armor, Ivory Mail"));

    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 2u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Equip screen, Serge, Accessory 1, None"));

    // Enter Replacement list for Weapon -> Remove (-10 ATK, -30% HIT) -> Silver Swallow (+6 ATK, +1% HIT)
    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 0u);
    fh.W32(m.camp_status_state, 1u);
    fh.W32(m.camp_list_count, 2u);
    fh.W32(m.camp_list2_cursor, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Equip, Weapon, Remove, ATK -10, HIT -30%, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_list2_cursor, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Equip, Weapon, Silver Swallow, ATK +6, HIT +1%, 2 of 2"));

    // Enter Replacement list for Accessory 1 -> Power Glove (+3 ATK, +1% HIT)
    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 2u);
    fh.W16(kListBuf + 2u, 3u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Equip, Accessory 1, Power Glove, ATK +3, HIT +1%, 2 of 2"));

    // Items / Key Items: empty vs populated
    fh.ClearOut();
    fh.W32(m.camp_top_cursor, 3u);
    fh.W32(m.camp_sub_screen, 0x15u);
    fh.W32(m.camp_status_state, 0u);
    fh.W32(m.camp_items_cursor, 0u);
    fh.W32(m.camp_list_buf_ptr, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Items screen, Key Items empty"));

    fh.ClearOut();
    fh.W32(m.camp_list_buf_ptr, kListBuf);
    fh.W16(kListBuf + 0u, 5u);  // Key item 5 => Astral Amulet
    fh.W32(m.camp_items_cursor, 1u);
    StepFrames(1);
    fh.W32(m.camp_items_cursor, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Items screen, Astral Amulet, slot 1"));

    // Leaving Camp (raw=Field) must not run HandleCampFrame on stale RAM during the 4-frame switch
    fh.ClearOut();
    SetModeWords(fh, 0, 0, 0x01u, 0x00EDu);
    fh.W32(m.camp_top_cursor, 0u);
    fh.W32(m.camp_sub_screen, 0u);
    fh.W32(m.camp_status_state, 0u);
    StepFrames(3);
    check(fh.speech.empty());
    StepFrames(1);
    check(HasSpeechContaining(fh, "Field"));

    oga::kChronoCross.detach();
}

void TestPhase2BattleAndVictory() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    // Start on Field (Gold=100, Serge MaxHP=243, Kid MaxHP=214)
    SetModeWords(fh, 0, 0, 0x01u, 0x00EDu);
    StepFrames(4);

    // Transition to Battle
    fh.ClearOut();
    SetModeWords(fh, 1, 0x8016C0ACu, 0x01u, 0x0C77u);
    fh.W8(m.battle_phase, 1u);
    fh.W8(m.battle_active_slot, 1u);  // Kid
    uint32_t kid_ent = m.battle_entities + 1u * 0x438u;
    fh.W8(kid_ent + 0x14u, 1u);
    fh.W16(kid_ent + 0x16u, 214u);
    fh.W16(kid_ent + 0xB8u, 214u);
    fh.W8(kid_ent + 0x2Du, 1u);
    fh.W16(kid_ent + 0x16Eu, 0u);     // Charge = Lv 1 (0+1)
    fh.W16(kid_ent + 0x1BCu, 4u);     // Max Grid = Lv 5 (4+1)
    fh.W16(kid_ent + 0xD6u + 2u, 7u); // c0r1 = Fireball (used!)
    fh.W16(kid_ent + 0x1DEu + 2u, 0x0005u);
    fh.W16(kid_ent + 0xD6u + 0x14u, 85u);  // c1r0 = Cure (needs level 2)
    fh.W16(kid_ent + 0x1DEu + 0x14u, 0x8104u);

    StepFrames(4);
    check(HasSpeechContaining(fh, "Battle"));

    // Status & NextAlly report Charge 1 of 5
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Status);
    check(HasSpeechContaining(fh, "Kid 214 of 214, Sta 0.0, Charge 1 of 5"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::NextAlly);
    check(HasSpeechContaining(fh, "Kid, 214 of 214 HP, Sta 0.0, Charge 1 of 5"));

    // Element menu announces "Charge 1 of 5" on open, "used" on c0r1, and "needs level 2" on c1r0
    fh.ClearOut();
    fh.W8(m.battle_phase, 2u);
    fh.W8(m.battle_cmd_mode, 1u);
    fh.W8(m.battle_elem_lv_col, 0u);
    fh.W8(m.battle_cursor, 6u);  // c0r1 Fireball (used)
    StepFrames(1);
    check(HasSpeechContaining(fh, "Kid Level 1 row 2, Fireball, used, Charge 1 of 5"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::MenuState);
    check(HasSpeechContaining(fh, "Single Enemy: Hurls a fiery ball at one foe"));

    fh.ClearOut();
    fh.W8(m.battle_elem_lv_col, 1u);
    fh.W8(m.battle_cursor, 5u);  // c1r0 Cure (needs level 2)
    StepFrames(1);
    check(HasSpeechContaining(fh, "Kid Level 2 row 1, Cure, needs level 2"));

    // Transition Battle -> Victory -> Post-battle Field (with stale ov=0x8016C0AC, fsid=0x0943, actors>=2!)
    fh.ClearOut();
    fh.W8(m.battle_phase, 12u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Victory results"));

    fh.ClearOut();
    fh.W32(m.gold, 307u);
    fh.W16(m.char_records + 0xB8u, 244u);
    fh.W16(m.char_records + 0xCCu + 0xB8u, 215u);
    fh.W8(m.actor_count, 18u);
    SetModeWords(fh, 0, 0x8016C0ACu, 0x01u, 0x0943u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Field"));
    check(HasSpeechContaining(fh, "Victory summary: gained 207 gold, total 307; Serge max HP +1; Kid max HP +1"));

    // Command::Objective repeats post-battle Victory summary on Field
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Objective);
    check(HasSpeechContaining(fh, "Explore Field, 307 gold, Star 20 of 20. Victory summary: gained 207 gold, total 307"));

    oga::kChronoCross.detach();
}

void TestFieldNearbyScanner() {
    const oga::CcMap saved = oga::CcCurrentMap();
    oga::CcMap custom = saved;
    custom.room_id = 0x8006E8CCu;
    oga::CcSetMap(custom);

    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 0, 0, 0x01u, 0x00EDu);
    fh.W16(m.room_id, 34u);
    fh.W8(m.actor_count, 6u);
    constexpr uint32_t kActors = 0x8010A0D8u;
    auto set_actor = [&](int idx, int16_t x, int16_t z, uint32_t f38) {
        uint32_t ap = kActors + static_cast<uint32_t>(idx) * 0x278u;
        fh.W16(ap + 0x3Eu, static_cast<uint16_t>(x));
        fh.W16(ap + 0x42u, 0u);
        fh.W16(ap + 0x46u, static_cast<uint16_t>(z));
        fh.W32(ap + 0x38u, f38);
    };
    set_actor(0, 810, -2589, 0x0000400Cu);   // origin dummy -> filtered
    set_actor(1, 0, 0, 0x0040000Du);         // Serge
    set_actor(2, 50, 50, 0x004000CCu);       // Kid -> party filtered
    set_actor(3, 300, 200, 0x00220108u);     // Active enemy (closer)
    set_actor(4, -500, 0, 0x00200438u);      // Active object (farther)
    fh.W16(kActors + 4u * 0x278u + 0xFEu, 1u);  // carry Kid's char id, so Guide names her
    set_actor(5, 10, 10, 0x00044248u);       // Prop dummy -> filtered

    // Identity camera: +X = right, +Z = up
    auto set_cam = [&](std::array<int16_t, 9> vals) {
        for (int i = 0; i < 9; ++i) {
            fh.W16(m.camera_matrix + static_cast<uint32_t>(i) * 2u,
                   static_cast<uint16_t>(vals[i]));
        }
    };
    set_cam({4096, 0, 0,  0, 4096, 0,  0, 0, 4096});

    StepFrames(4);
    check(HasSpeechContaining(fh, "Arni, Chief's Meadow, Another World"));

    // Room change 34 -> 42
    fh.ClearOut();
    fh.W16(m.room_id, 42u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Arni, Cafe Fleur Bed, Another World"));

    // Command::Guide scans active actors sorted nearest-first & cycles 1 of 2 -> 2 of 2 -> 1 of 2
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Guide);
    check(HasSpeechContaining(fh, "1 of 2, enemy, 3 steps right and 2 steps up"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Guide);
    check(HasSpeechContaining(fh, "2 of 2, Kid, 5 steps left"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Guide);
    check(HasSpeechContaining(fh, "1 of 2, enemy, 3 steps right and 2 steps up"));

    // Rotated camera 90 degrees + timeout reset: r0=(0,0,-4096) [right=-Z], r2=(4096,0,0) [up=+X]
    set_cam({0, 0, -4096,  0, 4096, 0,  4096, 0, 0});
    StepFrames(305);
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Guide);
    check(HasSpeechContaining(fh, "1 of 2, enemy, 2 steps left and 3 steps up"));

    oga::kChronoCross.detach();
    oga::CcSetMap(saved);
}

void TestZeroedMapFailClosed() {
    const oga::CcMap saved = oga::CcCurrentMap();
    oga::CcSetMap(oga::CcMap{});

    FakeHost fh;
    auto h = fh.MakeHost();
    check(oga::kChronoCross.attach(&h) == true);
    StepFrames(10);

    oga::kChronoCross.command(oga::Command::WhereAmI);
    oga::kChronoCross.command(oga::Command::Status);
    oga::kChronoCross.command(oga::Command::NextAlly);
    oga::kChronoCross.command(oga::Command::NextEnemy);
    oga::kChronoCross.command(oga::Command::MenuState);
    oga::kChronoCross.command(oga::Command::Guide);
    oga::kChronoCross.command(oga::Command::Objective);
    oga::kChronoCross.command(oga::Command::DumpState);

    oga::CueSnapshot cs = {};
    check(oga::kChronoCross.cue_snapshot(&cs));
    check(!cs.battle);
    check(!cs.foe_beep && !cs.own_beep);
    check(HasSpeechContaining(fh, "Party status unmapped"));
    check(HasSpeechContaining(fh, "Party roster unmapped"));

    oga::kChronoCross.detach();
    oga::CcSetMap(saved);
}


void TestPhase3ScreenDetectionAndRooms() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    // Dynamic heap watermark ov=0x80172DE8 in Arni Village (room 0x001B = 27)
    SetModeWords(fh, 0, 0x80172DE8u, 0x01u, 0x00EDu);
    fh.W16(m.room_id, 0x001Bu);
    fh.W8(m.actor_count, 10u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Field"));
    check(HasSpeechContaining(fh, "Arni, Home World"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::WhereAmI);
    check(HasSpeechContaining(fh, "Field, Arni, Home World, position -432, 0, 268"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Objective);
    check(HasSpeechContaining(fh, "Explore Field, Arni, Home World, 100 gold, Star 20 of 20"));

    // Transition to Serge's House (0x001D = 29)
    fh.ClearOut();
    fh.W16(m.room_id, 0x001Du);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Arni, Serge's House Living Room, Home World"));

    // The game's own name for 45 is Leena's House; the old hand-written table
    // called it Arni Cafe. The debug list is the source now.
    fh.ClearOut();
    fh.W16(m.room_id, 45u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Arni, Leena's House, Home World"));

    // 328 is the one gap in the debug list, so an unnamed room still fails
    // closed to "Room N" rather than borrowing a neighbour's name.
    fh.ClearOut();
    fh.W16(m.room_id, 328u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Room 328"));

    // Room-independent Camp detection across Arni (ov=0x8017F81C) & Save/Load (sub=0x27)
    fh.ClearOut();
    SetModeWords(fh, 2, 0x8017F81Cu, 0x26u, 0x0025u);
    fh.W32(m.menu_overlay_sig0, 0x000511C3u);
    fh.W32(m.menu_overlay_sig1, 0x96220000u);
    fh.W32(m.camp_top_cursor, 0u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Camp menu"));

    fh.ClearOut();
    fh.W32(m.sub_mode, 0x27u);
    fh.W32(m.camp_top_cursor, 5u);
    fh.W32(m.camp_save_cursor, 1u);
    StepFrames(4);
    check(!HasSpeechContaining(fh, "Title"));  // ov != 0 keeps CampMenu on sub=0x27

    // Clear sigs + ov=0 returns to TitleMenu on sub=0x27
    fh.ClearOut();
    fh.W32(m.menu_overlay_sig0, 0u);
    fh.W32(m.menu_overlay_sig1, 0u);
    SetModeWords(fh, 2, 0u, 0x27u, 0x0025u, 0u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "New Game or Continue"));

    oga::kChronoCross.detach();
}

void TestPhase3DialogueChoicesAndNpcGuard() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 0, 0x80172DE8u, 0x01u, 0x00EDu);
    fh.W16(m.room_id, 0x001Bu);
    fh.W8(m.actor_count, 10u);
    StepFrames(4);

    // Build dialogue window with choice options at w+0x4A8 (NUL + 0x01 + 3x0x75 indent!)
    constexpr uint32_t kWin = 0x8017F7E4u;
    constexpr uint32_t kText = 0x80109159u;
    constexpr uint32_t kChoiceStart = 0x801091BDu;
    fh.W32(m.dialogue_win_ptr, kWin);
    fh.W32(kWin + 0x04u, 0xE100000Au);
    fh.W32(kWin + 0x08u, 0xE2000000u);
    fh.W16(kWin + 0x496u, 0x0280u);
    fh.W16(kWin + 0x4BAu, 4u);  // Actor 4 has id=45 (>=44 -> must NOT resolve Archive 1 "Enemy:")
    fh.W16(0x8010A0D8u + 4u * 0x278u + 0xFEu, 45u);

    WriteCcAscii(fh, kText, "Take a look?");
    std::vector<uint8_t> choices = {0x00u, 0x01u, 0x75u, 0x75u, 0x75u};
    for (char c : std::string("No, thank you")) choices.push_back(EncodeCcChar(c));
    choices.push_back(0x01u); choices.push_back(0x75u); choices.push_back(0x75u); choices.push_back(0x75u);
    for (char c : std::string("Show me your Elements")) choices.push_back(EncodeCcChar(c));
    choices.push_back(0x01u); choices.push_back(0x75u); choices.push_back(0x75u); choices.push_back(0x75u);
    for (char c : std::string("Show me your Weapons/Armor")) choices.push_back(EncodeCcChar(c));
    choices.push_back(0x00u);
    WriteCcBytes(fh, kChoiceStart, choices);

    fh.W32(kWin + 0x4A4u, kText);
    fh.W32(kWin + 0x49Cu, kChoiceStart + static_cast<uint32_t>(choices.size()) - 2u);
    fh.W32(kWin + 0x4A0u, kChoiceStart + static_cast<uint32_t>(choices.size()));
    fh.W32(kWin + 0x4A8u, kChoiceStart);

    // First verify normal dialogue skips cid>=44 speaker
    fh.ClearOut();
    StepFrames(1);
    check(HasSpeechContaining(fh, "Take a look?"));
    check(!HasSpeechContaining(fh, "Enemy:"));

    // Activate 3-choice prompt: min=0, max=2, bit 0x00010000 set, cursor = (bits 1..9) >> 1
    fh.ClearOut();
    fh.W8(kWin + 0x546u, 0u);
    fh.W8(kWin + 0x547u, 2u);
    fh.W32(kWin + 0x548u, 0x00610000u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "No, thank you, 1 of 3"));

    fh.ClearOut();
    fh.W32(kWin + 0x548u, 0x00610002u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Show me your Elements, 2 of 3"));

    fh.ClearOut();
    fh.W32(kWin + 0x548u, 0x00610004u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Show me your Weapons/Armor, 3 of 3"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::MenuState);
    check(HasSpeechContaining(fh, "Show me your Weapons/Armor, 3 of 3"));

    // Fail closed when dialogue_choice_cursor == 0
    oga::CcMap saved = oga::CcCurrentMap();
    oga::CcMap zmap = saved;
    zmap.dialogue_choice_cursor = 0u;
    oga::CcSetMap(zmap);
    fh.ClearOut();
    StepFrames(1);
    check(!HasSpeechContaining(fh, "Show me your Weapons/Armor"));
    oga::CcSetMap(saved);

    oga::kChronoCross.detach();
}

void TestPhase3CampPickListAndMemCard() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 2, 0x8017766Cu, 0x26u, 0x0025u);
    fh.W32(m.camp_party_count, 3u);
    fh.W32(m.camp_top_cursor, 1u);
    fh.W32(m.camp_sub_screen, 0x0Fu);
    fh.W32(m.camp_status_state, 1u);
    fh.W32(m.camp_active_slot, 0u);
    fh.W16(m.camp_elem_pick_ids + 5u * 2u, 105u);  // Item Tablet
    fh.W16(m.camp_elem_pick_ids + 6u * 2u, 25u);   // PhotonRay
    fh.W32(m.camp_list2_cursor, 5u);
    StepFrames(6);
    check(HasSpeechContaining(fh, "Elements, Allocate grid, Serge, Item Tablet"));

    fh.ClearOut();
    fh.W32(m.camp_list2_cursor, 6u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Elements, Allocate grid, Serge, PhotonRay"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::MenuState);
    check(HasSpeechContaining(fh, "PhotonRay. Single Enemy: Shoots white beam."));

    // Fail-closed pick-list fallback when pick addresses = 0 -> "pick item"
    oga::CcMap saved = oga::CcCurrentMap();
    oga::CcMap zmap = saved;
    zmap.camp_elem_pick_ids = 0u;
    zmap.camp_elem_pick_ptr = 0u;
    oga::CcSetMap(zmap);
    fh.ClearOut();
    fh.W32(m.camp_list2_cursor, 7u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "pick item 8"));
    oga::CcSetMap(saved);

    // Memory Card slot 1 <-> slot 2
    fh.ClearOut();
    fh.W32(m.camp_sub_screen, 0u);
    fh.W32(m.camp_top_cursor, 5u);
    fh.W32(m.sub_mode, 0x27u);
    fh.W32(m.camp_save_cursor, 1u);
    fh.W32(m.camp_status_state, 1u);
    fh.W32(m.camp_memcard_slot, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card slot select, slot 1, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_memcard_slot, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card slot select, slot 2, 2 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_memcard_slot, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card slot select, slot 1, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_status_state, 0x50u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card status"));

    // Fail-closed memcard slot = 0
    zmap = saved;
    zmap.camp_memcard_slot = 0u;
    oga::CcSetMap(zmap);
    fh.ClearOut();
    fh.W32(m.camp_status_state, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card slot select"));
    check(!HasSpeechContaining(fh, "slot 1"));
    oga::CcSetMap(saved);

    oga::kChronoCross.detach();
}

void TestPhase3ShopAndBlacksmith() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    // Seed Element Shop overlay + list + price table
    SetModeWords(fh, 2, 0x80172DE8u, 0x26u, 0x0025u);
    fh.W32(m.menu_overlay_sig0, 0x9442E9EAu);
    fh.W32(m.menu_overlay_sig1, 0x24020002u);
    fh.W32(m.shop_elem_active, 1u);
    fh.W32(m.shop_elem_top, 0u);
    fh.W32(m.shop_elem_depth, 0u);

    constexpr uint32_t kShopList = 0x801A187Cu;
    constexpr uint32_t kElemTbl = 0x801A74A4u;
    fh.W32(m.shop_elem_list_ptr, kShopList);
    fh.W32(m.shop_elem_table_ptr, kElemTbl);
    fh.W16(kShopList + 0u, 105u);  // Item Tablet
    fh.W16(kShopList + 2u, 85u);   // Cure
    fh.W16(kShopList + 4u, 7u);    // Fireball
    fh.W16(kElemTbl + 105u * 16u + 8u, 10u);
    fh.W16(kElemTbl + 85u * 16u + 8u, 100u);
    fh.W16(kElemTbl + 7u * 16u + 8u, 50u);

    // 4 frames screen debounce + 2 more for 3-frame Shop menu debounce
    StepFrames(6);
    check(HasSpeechContaining(fh, "Shop"));
    check(HasSpeechContaining(fh, "Element shop, Buy, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.shop_elem_top, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Sell, 2 of 2"));

    fh.ClearOut();
    fh.W32(m.shop_elem_top, 0u);
    fh.W32(m.shop_elem_depth, 1u);
    fh.W32(m.shop_cursor, 0u);
    fh.W32(m.shop_elem_alloc_cnt, 5u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Buy, Item Tablet, 10 gold, 5 allocated"));

    fh.ClearOut();
    fh.W32(m.shop_cursor, 1u);
    fh.W32(m.shop_elem_alloc_cnt, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Buy, Cure, 100 gold, 1 allocated"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Objective);
    check(HasSpeechContaining(fh, "Element shop, Buy, Cure, 100 gold, 1 allocated"));
    check(HasSpeechContaining(fh, ", 100 gold"));

    fh.ClearOut();
    fh.W32(m.shop_elem_depth, 2u);
    fh.W32(m.shop_cursor, 0u);
    fh.W32(m.shop_elem_alloc_cnt, 5u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Sell, Item Tablet, 2 gold, 5 allocated"));

    // Switch to Blacksmith UI inside same Shop overlay
    fh.ClearOut();
    fh.W32(m.shop_elem_active, 0u);
    fh.W32(m.shop_smith_active, 1u);
    fh.W32(m.shop_smith_top, 0u);
    fh.W32(m.shop_smith_depth, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Blacksmith, Forge, 1 of 3"));

    fh.ClearOut();
    fh.W32(m.shop_smith_depth, 1u);
    fh.W32(m.shop_smith_cat, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Blacksmith, Forge, Weapons, 1 of 3"));

    fh.W32(m.shop_smith_list_ptr, 0x801A2800u);
    fh.W16(0x801A2800u + 0u, 39u);   // Ivory Dagger
    fh.W16(0x801A2800u + 2u, 117u);  // Bone Glove

    fh.ClearOut();
    fh.W32(m.shop_smith_depth, 16u);
    fh.W32(m.shop_smith_cursor, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Blacksmith, Weapons, Ivory Dagger"));

    fh.ClearOut();
    fh.W32(m.shop_smith_cursor, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Blacksmith, Weapons, Bone Glove"));

    // Forge needed/stock rows and fee: recipe table u8[256][32] behind
    // 0x801E02B4, tier base value in item attr table (+8) behind 0x801E02B8,
    // stock from owned_equip_ids/owned_equip_qty. Bone tier base 10 => unit
    // fee 20, two materials => Fee 40, matching the screen for Ivory Dagger.
    fh.W32(m.shop_smith_recipe_ptr, 0x801A2B8Cu);
    fh.W32(m.shop_smith_attr_ptr, 0x801A4B94u);
    fh.W8(0x801A2B8Cu + 39u * 32u + 1u, 1u);   // Ivory Dagger: Bone 1
    fh.W8(0x801A2B8Cu + 39u * 32u + 13u, 1u);  // Fang 1
    fh.W16(0x801A4B94u + 1u * 12u + 8u, 10u);  // Bone base value 10
    fh.W16(m.owned_equip_ids + 0u, 1u);        // Bone owned, qty 1
    fh.W8(m.owned_equip_qty + 0u, 1u);
    fh.W16(m.owned_equip_ids + 2u, 13u);       // Fang owned, qty 0
    fh.ClearOut();
    fh.W32(m.shop_smith_cursor, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Blacksmith, Weapons, Ivory Dagger, Bone 1 needed, 1 in stock, Fang 1 needed, 0 in stock, Fee 40 gold"));

    // Fail-closed shop_cursor == 0 disables CcScreen::Shop (falls back cleanly)
    oga::CcMap saved = oga::CcCurrentMap();
    oga::CcMap zmap = saved;
    zmap.shop_cursor = 0u;
    oga::CcSetMap(zmap);
    fh.ClearOut();
    StepFrames(4);
    check(!HasSpeechContaining(fh, "Blacksmith"));
    oga::CcSetMap(saved);

    oga::kChronoCross.detach();
}

void TestPhase4ConfigShopQuantityAndBlocks() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    // --- Configuration screen (Camp -> Customize) ---
    SetModeWords(fh, 2, 0x8017766Cu, 0x26u, 0x0025u);
    fh.W32(m.camp_top_cursor, 4u);
    fh.W32(m.camp_sub_screen, 0u);
    fh.W32(m.camp_status_state, 0u);
    fh.W32(m.camp_items_cursor, 0u);
    fh.W32(m.config_active, 8u);  // Configuration screen window is open
    fh.W16(m.config_bits, 0x0402u);  // Accuracy=Auto (bit1), Vibration=On (bit10)
    for (uint32_t i = 0; i < 8u; ++i) {
        fh.W32(m.config_row_masks + i * 4u,
               (i == 0u) ? 0x004u : (i == 1u) ? 0x008u : (i == 2u) ? 0x001u :
               (i == 3u) ? 0x002u : (i == 4u) ? 0x100u : (i == 5u) ? 0x200u :
               (i == 6u) ? 0x400u : 0x800u);
    }
    StepFrames(6);
    check(HasSpeechContaining(fh, "Configuration, Sound, Stereo, 1 of 8"));

    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 3u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Configuration, Accuracy Selection, Auto, 4 of 8"));

    // Toggling the row clears its bit: Auto -> Manual
    fh.ClearOut();
    fh.W16(m.config_bits, 0x0400u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Configuration, Accuracy Selection, Manual, 4 of 8"));

    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 6u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Configuration, Vibration Function, On, 7 of 8"));

    // Fail-closed: with config_bits == 0, name the row but claim no value
    oga::CcMap saved = oga::CcCurrentMap();
    oga::CcMap zmap = saved;
    zmap.config_bits = 0u;
    oga::CcSetMap(zmap);
    fh.ClearOut();
    StepFrames(4);
    check(HasSpeechContaining(fh, "Configuration, Vibration Function, 7 of 8"));
    check(!HasSpeechContaining(fh, "Configuration, Vibration Function, On"));
    oga::CcSetMap(saved);

    // The camp top menu with Customize highlighted (window not open) stays a menu line
    fh.ClearOut();
    fh.W32(m.config_active, 0u);
    fh.W32(m.camp_items_cursor, 0u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Customize, 5 of 6"));
    check(!HasSpeechContaining(fh, "Configuration, Sound"));
    fh.W32(m.config_active, 8u);

    // --- Memory card block list (8 x 2 grid, 15 blocks) ---
    fh.ClearOut();
    fh.W32(m.camp_top_cursor, 5u);
    fh.W32(m.camp_status_state, 0x10u);  // Save card list
    fh.W32(m.memcard_block, 0u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Memory card blocks, Save, block 1 of 15"));

    fh.ClearOut();
    fh.W32(m.memcard_block, 9u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card blocks, Save, block 10 of 15"));

    fh.ClearOut();
    fh.W32(m.camp_status_state, 0x20u);  // Load card list
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card blocks, Load, block 10 of 15"));

    fh.ClearOut();
    fh.W32(m.memcard_block, 15u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card blocks, Load, no block"));

    // --- Element Shop quantity prompt (Buy and Sell) ---
    fh.ClearOut();
    SetModeWords(fh, 2, 0x80172DE8u, 0x26u, 0x0025u);
    fh.W32(m.menu_overlay_sig0, 0x9442E9EAu);
    fh.W32(m.menu_overlay_sig1, 0x24020002u);
    fh.W32(m.shop_elem_active, 1u);
    fh.W32(m.shop_smith_active, 0u);
    fh.W32(m.shop_elem_top, 0u);
    fh.W32(m.shop_elem_depth, 1u);
    fh.W32(m.shop_cursor, 0u);
    constexpr uint32_t kShopList2 = 0x801A187Cu;
    constexpr uint32_t kElemTbl2 = 0x801A74A4u;
    fh.W32(m.shop_elem_list_ptr, kShopList2);
    fh.W32(m.shop_elem_table_ptr, kElemTbl2);
    fh.W16(kShopList2 + 0u, 105u);  // Item Tablet
    fh.W16(kElemTbl2 + 105u * 16u + 8u, 10u);
    fh.W32(m.shop_elem_alloc_cnt, 5u);
    fh.W32(m.shop_elem_qty, 1u);
    fh.W32(m.shop_elem_confirm, 1u);
    fh.ClearOut();
    StepFrames(6);
    check(HasSpeechContaining(fh, "Element shop, Buy quantity, Item Tablet, quantity 1, 10 gold each, total 10 gold"));

    fh.ClearOut();
    fh.W32(m.shop_elem_qty, 3u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Buy quantity, Item Tablet, quantity 3, 10 gold each, total 30 gold"));

    fh.ClearOut();
    fh.W32(m.shop_elem_depth, 2u);
    fh.W32(m.shop_elem_confirm, 2u);
    fh.W32(m.shop_elem_qty, 2u);
    fh.W32(m.shop_elem_stock, 5u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Sell quantity, Item Tablet, quantity 2, 2 gold each, total 4 gold"));

    // Leaving the quantity prompt returns to the plain list line
    fh.ClearOut();
    fh.W32(m.shop_elem_confirm, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Sell, Item Tablet, 2 gold"));

    // Stockpiled count joins the list line; a completed Buy confirms itself
    fh.ClearOut();
    fh.W32(m.shop_elem_depth, 1u);
    fh.W32(m.shop_elem_top, 0u);
    fh.W32(m.shop_elem_stock, 3u);
    fh.W32(m.gold, 100u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Buy, Item Tablet, 10 gold, 5 allocated, 3 stockpiled"));

    fh.ClearOut();
    fh.W32(m.shop_elem_qty, 2u);
    fh.W32(m.shop_elem_confirm, 1u);
    StepFrames(3);  // latch the pending purchase
    fh.ClearOut();
    fh.W32(m.shop_elem_confirm, 0u);
    fh.W32(m.gold, 80u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Bought Item Tablet, 2, 10 gold, 80 gold left"));

    // A completed Sell reports the gold received
    fh.ClearOut();
    fh.W32(m.shop_elem_depth, 2u);
    fh.W32(m.shop_elem_confirm, 2u);
    fh.W32(m.shop_elem_qty, 1u);
    StepFrames(3);
    fh.ClearOut();
    fh.W32(m.shop_elem_confirm, 0u);
    fh.W32(m.gold, 82u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Sold Item Tablet, 1, 2 gold, 82 gold total"));

    // Selling with nothing stockpiled says so instead of "quantity 0"
    fh.ClearOut();
    fh.W32(m.shop_elem_confirm, 2u);
    fh.W32(m.shop_elem_stock, 0u);
    fh.W32(m.shop_elem_qty, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Element shop, Sell quantity, Item Tablet, no stockpiled copies"));

    // --- Blacksmith empty filter list ---
    fh.ClearOut();
    fh.W32(m.shop_elem_active, 0u);
    fh.W32(m.shop_smith_active, 1u);
    fh.W32(m.shop_smith_top, 1u);   // Disassemble
    fh.W32(m.shop_smith_depth, 0x20u);
    fh.W32(m.shop_smith_cat, 0u);
    fh.W32(m.shop_smith_cursor, 0u);
    fh.W32(m.shop_smith_scroll, 0u);
    fh.W32(m.shop_smith_list_ptr, 0x801A2800u);
    fh.W16(0x801A2800u, 0xFFFFu);
    StepFrames(6);
    check(HasSpeechContaining(fh, "Blacksmith, Weapons, list empty"));
    check(!HasSpeechContaining(fh, "slot 1"));

    oga::kChronoCross.detach();
}

void TestPhase5BattleNarration() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 1, 0x8016C0ACu, 0x01u, 0x0C77u);
    fh.W8(m.battle_phase, 1u);
    fh.W8(m.battle_cmd_mode, 0u);
    fh.W8(m.battle_cursor, 0u);
    fh.W8(m.battle_active_slot, 1u);  // Kid

    auto seed_ent = [&](int slot, bool ally, uint16_t mhp, uint16_t hp, int16_t sta, uint16_t id) {
        uint32_t b = m.battle_entities + static_cast<uint32_t>(slot) * 0x438u;
        fh.W8(b + 0x14u, ally ? 1u : 0u);
        fh.W16(b + 0x16u, mhp);
        fh.W16(b + 0xB8u, hp);
        fh.W16(b + 0x19Eu, static_cast<uint16_t>(sta));
        if (ally) {
            fh.W8(b + 0x2Du, static_cast<uint8_t>(id));
        } else {
            fh.W16(b + 0xA0u, id);
        }
    };
    seed_ent(0, true, 243, 243, 70, 0);
    seed_ent(1, true, 214, 214, 70, 1);
    seed_ent(2, true, 235, 235, 70, 14);
    seed_ent(3, false, 95, 95, 0, 86);
    seed_ent(4, false, 105, 105, 0, 86);
    seed_ent(5, false, 95, 95, 0, 86);

    uint32_t kid_base = m.battle_entities + 1u * 0x438u + 0xD6u;
    fh.W16(kid_base + 0u * 0x14u + 0u, 105u);  // Lv1 row 1: Tablet
    fh.W16(kid_base + 0u * 0x14u + 2u, 7u);    // Lv1 row 2: Fireball
    fh.W16(kid_base + 1u * 0x14u + 0u, 85u);   // Lv2 row 1: Cure

    StepFrames(4);

    // Target select then attack level 1: the hit names the attacker, target and level
    fh.ClearOut();
    fh.W8(m.battle_phase, 2u);
    fh.W8(m.battle_cmd_mode, 0u);
    fh.W8(m.battle_target_slot, 3u);
    StepFrames(1);
    fh.W8(m.battle_phase, 3u);
    fh.W8(m.battle_cursor, 0u);
    StepFrames(1);
    fh.ClearOut();
    fh.W16(m.battle_entities + 3u * 0x438u + 0xB8u, 48u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Kid attacks Alphabat A, 47 damage, 48 left"));

    // The second hit of the same action stays a terse delta
    fh.ClearOut();
    fh.W16(m.battle_entities + 3u * 0x438u + 0xB8u, 38u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Alphabat A took 10, 38 left"));
    check(!HasSpeechContaining(fh, "Kid attacks Alphabat A, 10 damage"));

    // Element grid -> target -> damage names the spell
    fh.ClearOut();
    fh.W8(m.battle_phase, 2u);
    fh.W8(m.battle_cmd_mode, 1u);
    fh.W8(m.battle_elem_lv_col, 0u);
    fh.W8(m.battle_cursor, 6u);  // Fireball
    StepFrames(1);
    fh.W8(m.battle_phase, 3u);
    fh.W8(m.battle_target_slot, 4u);
    StepFrames(1);
    fh.ClearOut();
    fh.W16(m.battle_entities + 4u * 0x438u + 0xB8u, 60u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Kid casts Fireball on Alphabat B, 45 damage, 60 left"));

    // Cure on an ally reads as a restore, not damage
    fh.ClearOut();
    fh.W8(m.battle_phase, 3u);
    fh.W8(m.battle_cmd_mode, 0u);
    fh.W8(m.battle_phase, 2u);
    fh.W16(m.battle_entities + 0u * 0x438u + 0xB8u, 200u);
    StepFrames(1);
    fh.ClearOut();
    fh.W8(m.battle_phase, 2u);
    fh.W8(m.battle_cmd_mode, 1u);
    fh.W8(m.battle_elem_lv_col, 1u);
    fh.W8(m.battle_cursor, 5u);  // Cure
    StepFrames(1);
    fh.W8(m.battle_phase, 3u);
    fh.W8(m.battle_target_slot, 0u);
    StepFrames(1);
    fh.ClearOut();
    fh.W16(m.battle_entities + 0u * 0x438u + 0xB8u, 243u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Cure restores 43 to Serge, 243 of 243"));

    // With one enemy left the enemy turn names it; with two it stays "An enemy"
    SetModeWords(fh, 0, 0, 0x01u, 0x00EDu);
    StepFrames(4);
    SetModeWords(fh, 1, 0x8016C0ACu, 0x01u, 0x0C77u);
    StepFrames(4);
    fh.ClearOut();
    fh.W16(m.battle_entities + 3u * 0x438u + 0xB8u, 0u);
    fh.W16(m.battle_entities + 4u * 0x438u + 0xB8u, 0u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Alphabat A defeated"));
    fh.ClearOut();
    fh.W16(m.battle_entities + 1u * 0x438u + 0xB8u, 205u);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Alphabat C attacks Kid, 9 damage, 205 left"));

    // Victory reports every stat that moved, plus the star level
    fh.ClearOut();
    fh.W8(m.battle_phase, 12u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Victory results"));
    fh.ClearOut();
    fh.W32(m.gold, 307u);
    fh.W16(m.char_records + 0xB8u, 244u);
    fh.W8(m.char_records + 0x18u, 27u);
    fh.W16(m.star_level, 21u);
    SetModeWords(fh, 0, 0x8016C0ACu, 0x01u, 0x0943u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Victory summary: gained 207 gold, total 307; Star level 21; Serge max HP +1, STR +1"));

    oga::kChronoCross.detach();
}

void TestSaveBlockDetails() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    // A card the game itself would write: "SC", one block, name at +0x28,
    // play time in frames at +0x37, gold at +0x3B (measured from a real card).
    fh.card.assign(0x20000u, 0);
    const uint32_t off = 0x2000u;
    fh.card[off + 0u] = 'S';
    fh.card[off + 1u] = 'C';
    fh.card[off + 2u] = 0x11u;
    fh.card[off + 3u] = 1u;
    const char* nm = "Serge";
    for (uint32_t i = 0; nm[i] != '\0'; ++i) {
        fh.card[off + 0x28u + i] = EncodeCcChar(nm[i]);
    }
    const char* fname = "BASLUSP01041USCHRO00";
    for (uint32_t i = 0; fname[i] != '\0'; ++i) {
        fh.card[0x80u + 0x0Au + i] = static_cast<uint8_t>(fname[i]);
    }
    uint32_t frames = 653u * 60u;  // 10 minutes 53 seconds
    fh.card[off + 0x37u] = static_cast<uint8_t>(frames & 0xFFu);
    fh.card[off + 0x38u] = static_cast<uint8_t>((frames >> 8) & 0xFFu);
    fh.card[off + 0x3Bu] = 100u;

    SetModeWords(fh, 2, 0x8017766Cu, 0x26u, 0x0025u);
    fh.W32(m.camp_top_cursor, 5u);
    fh.W32(m.camp_status_state, 0x10u);
    fh.W32(m.memcard_block, 0u);
    StepFrames(6);
    check(HasSpeechContaining(
        fh, "Memory card blocks, Save, Chrono Cross block 1 of 1, Serge, 10 minutes 53 seconds, 100 gold"));

    fh.ClearOut();
    fh.W32(m.memcard_block, 1u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card blocks, Save, card slot 2, empty"));

    fh.ClearOut();
    fh.W32(m.camp_status_state, 0x20u);  // Load mode
    fh.W32(m.memcard_block, 0u);
    StepFrames(3);
    check(HasSpeechContaining(fh, "Memory card blocks, Load, Chrono Cross block 1 of 1, Serge"));

    oga::kChronoCross.detach();
}

void TestFieldInteractionCue() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 0, 0, 0x01u, 0x00EDu);
    fh.W16(m.room_id, 27u);
    fh.W8(m.actor_count, 3u);
    fh.W32(m.actor_array_ptr, 0x8010A0D8u);
    auto set_actor = [&](int idx, int16_t x, int16_t z, uint32_t flags, int16_t cid,
                         uint16_t face) {
        uint32_t a = 0x8010A0D8u + static_cast<uint32_t>(idx) * 0x278u;
        fh.W16(a + 0x3Eu, static_cast<uint16_t>(x));
        fh.W16(a + 0x46u, static_cast<uint16_t>(z));
        fh.W32(a + 0x38u, flags);
        fh.W16(a + 0xFEu, static_cast<uint16_t>(cid));
        fh.W16(a + 0xFAu, face);
    };
    set_actor(0, 0, 0, 0x0000400Cu, -1, 0);
    set_actor(1, 0, 0, 0x0040000Du, 0, 0);      // Serge, facing East
    set_actor(2, 100, 0, 0x00220104u, -1, 0);   // active NPC, 100 units ahead

    StepFrames(16);
    check(HasSpeechContaining(fh, "Press Cross here"));

    // The same actor behind the player is not cued
    fh.ClearOut();
    set_actor(2, -100, 0, 0x00220104u, -1, 0);
    StepFrames(12);
    check(!HasSpeechContaining(fh, "Press Cross here"));

    // Nor is one outside the measured 120-unit talk radius
    fh.ClearOut();
    set_actor(2, 200, 0, 0x00220104u, -1, 0);
    StepFrames(12);
    check(!HasSpeechContaining(fh, "Press Cross here"));

    // Walking keeps quiet; stopping in front of the NPC cues once
    fh.ClearOut();
    set_actor(2, 100, 0, 0x00220104u, -1, 0);
    for (int i = 1; i <= 20; ++i) {
        set_actor(1, static_cast<int16_t>(i * 3), 0, 0x0040000Du, 0, 0);
        oga::kChronoCross.on_frame();
    }
    check(!HasSpeechContaining(fh, "Press Cross here"));
    StepFrames(14);
    check(HasSpeechContaining(fh, "Press Cross here"));

    oga::kChronoCross.detach();
}

void TestLateGameScreens() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    // Another World's sea map uses room 0x00FF, not Home's 0x00FC
    SetModeWords(fh, 0, 0, 0x01u, 0x00EDu);
    fh.W16(m.room_id, 0x00FFu);
    fh.W8(m.actor_count, 3u);
    fh.W32(m.actor_array_ptr, 0x8010A0D8u);
    StepFrames(8);
    check(HasSpeechContaining(fh, "World map"));

    // Title menu: New Game or Continue
    fh.ClearOut();
    SetModeWords(fh, 2, 0, 0x27u, 0x0025u);
    fh.W32(m.title_sub_screen, 0u);
    fh.W32(m.camp_entered_sub, 0u);
    fh.W32(m.title_cursor, 0u);
    StepFrames(6);
    check(HasSpeechContaining(fh, "Title menu, New Game or Continue"));
    check(HasSpeechContaining(fh, "Title menu, New Game, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.title_cursor, 1u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Title menu, Continue, 2 of 2"));

    // Continue's card-slot chooser shares title_sub==1 with the vibration prompt;
    // the card path is the one with 0x801F4108 == 1.
    fh.ClearOut();
    fh.W32(m.title_sub_screen, 1u);
    fh.W32(m.camp_entered_sub, 1u);
    fh.W32(m.camp_memcard_slot, 0u);
    StepFrames(8);
    check(HasSpeechContaining(fh, "Memory card slot select, slot 1, 1 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_memcard_slot, 1u);
    StepFrames(8);
    check(HasSpeechContaining(fh, "Memory card slot select, slot 2, 2 of 2"));

    fh.ClearOut();
    fh.W32(m.camp_entered_sub, 0u);
    StepFrames(6);
    check(HasSpeechContaining(fh, "Vibration Function menu"));

    // A card with one Chrono Cross save, read from the title's block list
    fh.card.assign(0x20000u, 0);
    const uint32_t off = 0x2000u;
    fh.card[off + 0u] = 'S';
    fh.card[off + 1u] = 'C';
    fh.card[off + 2u] = 0x11u;
    fh.card[off + 3u] = 1u;
    const char* nm = "Serge";
    for (uint32_t i = 0; nm[i] != '\0'; ++i) fh.card[off + 0x28u + i] = EncodeCcChar(nm[i]);
    const char* fname = "BASLUSP01041USCHRO00";
    for (uint32_t i = 0; fname[i] != '\0'; ++i) fh.card[0x80u + 0x0Au + i] = static_cast<uint8_t>(fname[i]);
    fh.card[off + 0x37u] = 0x0Cu;
    fh.card[off + 0x38u] = 0x99u;
    fh.card[off + 0x3Bu] = 0x64u;

    fh.ClearOut();
    fh.W32(m.title_sub_screen, 0x20u);
    fh.W32(m.camp_entered_sub, 1u);
    fh.W32(m.memcard_block, 0u);
    StepFrames(10);
    check(HasSpeechContaining(fh, "Memory card blocks, Load, Chrono Cross block 1 of 1, Serge, 10 minutes 53 seconds, 100 gold"));

    // Items screen, Key Items tab: the list pointer is separate (0x801F4444)
    fh.ClearOut();
    SetModeWords(fh, 2, 0x8017766Cu, 0x26u, 0x0025u);
    fh.W32(m.camp_top_cursor, 3u);
    fh.W32(m.camp_sub_screen, 0x15u);
    fh.W32(m.camp_status_state, 0u);
    fh.W32(m.camp_items_cursor, 0u);
    fh.W32(m.camp_list_scroll, 0u);
    fh.W32(m.camp_list_count, 3u);
    fh.W32(m.camp_list_buf_ptr, 0u);
    fh.W32(m.camp_key_item_ptr, 0x801A3000u);
    fh.W16(0x801A3000u, 1u);   // Tele-Porter
    fh.W16(0x801A3002u, 25u);  // White Relic
    fh.W16(0x801A3004u, 0u);   // empty slot
    StepFrames(8);
    check(HasSpeechContaining(fh, "Key items, Tele-Porter, 1 of 3"));

    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 1u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Key items, White Relic, 2 of 3"));

    fh.ClearOut();
    fh.W32(m.camp_items_cursor, 2u);
    StepFrames(4);
    check(HasSpeechContaining(fh, "Key items, empty slot, 3 of 3"));

    oga::kChronoCross.detach();
}

void TestPhase3WorldMap() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    // Another World's sea map reports 0x00FB and Home's 0x00FC; both are the
    // world map, not a field room.
    SetModeWords(fh, 0, 0x80172DE8u, 0x01u, 0x0943u);
    fh.W16(m.world_map_mode, 0x00FBu);
    fh.W8(m.actor_count, 10u);
    constexpr uint32_t kAct1 = 0x8010A0D8u + 1u * 0x278u;
    fh.W16(kAct1 + 0x3Eu, static_cast<uint16_t>(int16_t(-1064)));
    fh.W16(kAct1 + 0x46u, static_cast<uint16_t>(int16_t(-1097)));
    fh.W16(kAct1 + 0xFAu, 0x0C00u);  // North

    StepFrames(4);
    check(HasSpeechContaining(fh, "World map"));

    fh.ClearOut();
    fh.W16(m.world_map_mode, 0x00FCu);
    StepFrames(4);
    // WhereAmI below still expects "World map", so Home's 0x00FC is exercised
    // too; the duplicate-line guard suppresses the repeat announcement.

    // Seed floating location table & banner pointer (p0 invalid, end inside string)
    constexpr uint32_t kWmStr = 0x8010A048u;
    std::vector<uint8_t> arni = {0x05u, 0xFFu};
    for (char c : std::string("Arni Village")) arni.push_back(EncodeCcChar(c));
    uint32_t arni_end = kWmStr + static_cast<uint32_t>(arni.size());
    arni.push_back(0x06u); arni.push_back(0xFFu); arni.push_back(0x01u); arni.push_back(0x05u); arni.push_back(0xFFu);
    for (char c : std::string("Fossil Valley")) arni.push_back(EncodeCcChar(c));
    arni.push_back(0x01u); arni.push_back(0x20u); arni.push_back(0x20u);
    for (char c : std::string("- South -")) arni.push_back(EncodeCcChar(c));
    uint32_t fv_end = kWmStr + static_cast<uint32_t>(arni.size());
    arni.push_back(0x06u); arni.push_back(0xFFu); arni.push_back(0x00u);
    WriteCcBytes(fh, kWmStr, arni);

    constexpr uint32_t kWin = 0x8016EAF4u;
    fh.W32(m.dialogue_win_ptr, kWin);
    fh.W32(kWin + 0x04u, 0xE100000Au);
    fh.W32(kWin + 0x08u, 0xE2000000u);
    fh.W16(kWin + 0x496u, 0x0280u);
    fh.W32(kWin + 0x4A4u, 0xFFFFFC13u);  // invalid RAM ptr (World Map banner convention)
    fh.W32(kWin + 0x4A0u, arni_end);

    fh.ClearOut();
    StepFrames(1);
    check(HasSpeechContaining(fh, "Arni Village"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::WhereAmI);
    check(HasSpeechContaining(fh, "World map, near Arni Village, facing North, position -1064, -1097"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Guide);
    check(HasSpeechContaining(fh, "Near Arni Village"));

    // The banner's position is remembered; after moving away and losing the
    // banner, Guide points back to the nearest known destination.
    fh.ClearOut();
    fh.W16(kAct1 + 0x3Eu, static_cast<uint16_t>(int16_t(-500)));
    fh.W16(kAct1 + 0x46u, static_cast<uint16_t>(int16_t(-500)));
    fh.W32(kWin + 0x4A0u, 0u);
    StepFrames(6);
    oga::kChronoCross.command(oga::Command::Guide);
    check(HasSpeechContaining(fh, "Destination 1 of 1, Arni Village, 821 units northwest"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::MenuState);
    check(HasSpeechContaining(fh, "World map, 1 destination known, nearest Arni Village"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::Objective);
    check(HasSpeechContaining(fh, "Sailing the world map, 1 destination known"));

    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::WhereAmI);
    check(HasSpeechContaining(fh, "World map, facing North, position -500, -500, 1 destination known"));

    // Destinations are kept per world: Another World's map has none recorded yet.
    fh.ClearOut();
    fh.W16(m.world_map_mode, 0x00FBu);
    StepFrames(6);
    oga::kChronoCross.command(oga::Command::Guide);
    check(HasSpeechContaining(fh, "no destinations recorded in this world"));
    fh.W16(m.world_map_mode, 0x00FCu);
    StepFrames(4);

    // Facing South
    fh.W16(kAct1 + 0xFAu, 0x0400u);
    fh.ClearOut();
    oga::kChronoCross.command(oga::Command::WhereAmI);
    check(HasSpeechContaining(fh, "facing South"));

    // Walk onto Fossil Valley - South -
    fh.ClearOut();
    fh.W32(kWin + 0x4A0u, fv_end);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Fossil Valley - South -"));

    // Clear banner for 4 frames then return to Arni Village -> announces again
    fh.ClearOut();
    fh.W32(kWin + 0x4A0u, 0u);
    StepFrames(4);
    check(fh.speech.empty());
    fh.W32(kWin + 0x4A0u, arni_end);
    StepFrames(1);
    check(HasSpeechContaining(fh, "Arni Village"));

    // Fail-closed world_map_mode = 0 falls back to Field instead of WorldMap
    oga::CcMap saved = oga::CcCurrentMap();
    oga::CcMap zmap = saved;
    zmap.world_map_mode = 0u;
    oga::CcSetMap(zmap);
    fh.ClearOut();
    StepFrames(4);
    check(HasSpeechContaining(fh, "Field"));
    oga::CcSetMap(saved);

    oga::kChronoCross.detach();
}

void TestSaveBlockChapterTitle() {
    // The save panel's own chapter table, measured from the card screen:
    // entries of [id] "Location -\rSubtitle" 00 00 in ascending id order,
    // beginning with "An Ancient Fort -". It moves with the overlay
    // (0x80171818 on disc 1, 0x80185818 on disc 2), so the adapter finds it
    // by its first string.
    const uint32_t bank = 0x80180000u;
    auto seed = [&](FakeHost& fh) {
        auto entry = [&](uint32_t at, uint8_t id, const char* text) {
            fh.W8(at, id);
            uint32_t p = at + 1u;
            for (const char* s = text; *s != '\0'; ++s) fh.W8(p++, static_cast<uint8_t>(*s));
            fh.W8(p++, 0u);
            fh.W8(p, 0u);
            return p + 1u;
        };
        uint32_t p = bank;
        p = entry(p, 0x00u, "An Ancient Fort -\rChasing phantoms in one's dreams...");
        p = entry(p, 0xB8u, "The Arbiter of Time -\rOn whom the three Fates smile...");
        (void) entry(p, 0xC3u, "Terra Tower -\rCaught in an echo of time...");
    };
    auto make_card = [](FakeHost& fh, uint8_t chapter) {
        fh.card.assign(0x20000u, 0);
        const uint32_t off = 0x2000u;
        fh.card[off + 0u] = 'S';
        fh.card[off + 1u] = 'C';
        fh.card[off + 2u] = 0x11u;
        fh.card[off + 3u] = 1u;
        const char* nm = "Serge";
        for (uint32_t i = 0; nm[i] != '\0'; ++i) fh.card[off + 0x28u + i] = EncodeCcChar(nm[i]);
        const char* fname = "BASLUSP01080USCHRO00";
        for (uint32_t i = 0; fname[i] != '\0'; ++i) fh.card[0x80u + 0x0Au + i] = static_cast<uint8_t>(fname[i]);
        uint32_t frames = (7u * 3600u + 34u * 60u + 24u) * 60u;
        fh.card[off + 0x37u] = static_cast<uint8_t>(frames & 0xFFu);
        fh.card[off + 0x38u] = static_cast<uint8_t>((frames >> 8) & 0xFFu);
        fh.card[off + 0x39u] = static_cast<uint8_t>((frames >> 16) & 0xFFu);
        fh.card[off + 0x3Au] = static_cast<uint8_t>((frames >> 24) & 0xFFu);
        uint32_t gold = 258606u;
        fh.card[off + 0x3Bu] = static_cast<uint8_t>(gold & 0xFFu);
        fh.card[off + 0x3Cu] = static_cast<uint8_t>((gold >> 8) & 0xFFu);
        fh.card[off + 0x3Du] = static_cast<uint8_t>((gold >> 16) & 0xFFu);
        fh.card[off + 0x40u] = chapter;
    };
    auto speak_block = [](FakeHost& fh) {
        auto h = fh.MakeHost();
        oga::kChronoCross.attach(&h);
        const auto& m = oga::CcCurrentMap();
        SetModeWords(fh, 2, 0x8017766Cu, 0x26u, 0x0025u);
        fh.W32(m.camp_top_cursor, 5u);
        fh.W32(m.camp_status_state, 0x20u);  // Load mode
        fh.W32(m.memcard_block, 0u);
        StepFrames(6);
        oga::kChronoCross.detach();
    };

    {
        FakeHost fh;
        seed(fh);
        make_card(fh, 0xC3u);  // Terra Tower
        speak_block(fh);
        check(HasSpeechContaining(
            fh, "Memory card blocks, Load, Chrono Cross block 1 of 1, Terra Tower, Serge, 7 hours 34 minutes, 258606 gold"));
    }
    {
        // 0xBC is the same chapter with a low flag bit set; the panel reads the
        // entry at or below it, "The Arbiter of Time".
        FakeHost fh;
        seed(fh);
        make_card(fh, 0xBCu);
        speak_block(fh);
        check(HasSpeechContaining(
            fh, "Memory card blocks, Load, Chrono Cross block 1 of 1, The Arbiter of Time, Serge"));
    }
}

void TestEnemyAttackerAttribution() {
    FakeHost fh;
    SeedArchiveAndParty(fh);
    auto h = fh.MakeHost();
    oga::kChronoCross.attach(&h);
    const auto& m = oga::CcCurrentMap();

    SetModeWords(fh, 1, 0x8016C0ACu, 0x01u, 0x0C77u);
    fh.W16(m.room_id, 23u);
    fh.W8(m.battle_phase, 1u);
    auto ent = [&](int slot, bool ally, uint16_t mhp, uint16_t hp, uint8_t cid,
                   uint16_t mid, int16_t ap) {
        uint32_t b = m.battle_entities + static_cast<uint32_t>(slot) * 0x438u;
        fh.W8(b + 0x14u, ally ? 1u : 0u);
        fh.W16(b + 0x16u, mhp);
        fh.W16(b + 0xB8u, hp);
        if (ally) fh.W8(b + 0x2Du, cid);
        else fh.W16(b + 0xA0u, mid);
        fh.W16(b + 0x16Cu, static_cast<uint16_t>(ap));
    };
    ent(0, true, 243, 243, 0, 0, 7);
    ent(1, true, 214, 214, 1, 0, 7);
    ent(2, true, 235, 235, 14, 0, 7);
    ent(3, false, 95, 95, 0, 86, 4);
    ent(4, false, 105, 105, 0, 86, 6);
    ent(5, false, 95, 95, 0, 86, 9);

    StepFrames(4);
    // Alphabat A's countdown reaches zero and its attack lands on Serge while
    // two other Alphabats still stand. The AP edge names the attacker.
    fh.ClearOut();
    fh.W16(m.battle_entities + 3u * 0x438u + 0x16Cu, 0u);
    fh.W16(m.battle_entities + 0xB8u, 236u);
    StepFrames(2);
    check(HasSpeechContaining(fh, "Alphabat A attacks Serge, 7 damage, 236 left"));

    oga::kChronoCross.detach();
}

}  // namespace

int main() {
    TestIdentityAndAttach();
    TestScreenDebounceAndModes();
    TestNameEntry();
    TestDialogueAndDecoder();
    TestCampMenu();
    TestBattleAndCues();
    TestEnemyAttackerAttribution();
    TestDeepCamp();
    TestPhase2BattleAndVictory();
    TestFieldNearbyScanner();
    TestZeroedMapFailClosed();
    TestPhase3ScreenDetectionAndRooms();
    TestPhase3DialogueChoicesAndNpcGuard();
    TestPhase3CampPickListAndMemCard();
    TestPhase3ShopAndBlacksmith();
    TestPhase3WorldMap();
    TestPhase4ConfigShopQuantityAndBlocks();
    TestPhase5BattleNarration();
    TestSaveBlockDetails();
    TestSaveBlockChapterTitle();
    TestFieldInteractionCue();
    TestLateGameScreens();
    std::printf("cc_adapter_test: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}
