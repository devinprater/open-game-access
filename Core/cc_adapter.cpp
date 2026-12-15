// Chrono Cross (PS1, SLUS-01041 Disc 1 / SLUS-01080 Disc 2) Open Game Access adapter.
//
// Reads verified PS1 main RAM strictly read-only through Host::read8/16/32 and turns
// screen transitions, menus, Name Entry grids, Field/Dialogue (with choices, rooms, dialect &
// icons), El Nido World Map banners/headings, Element Shop & Blacksmith UIs, Camp Menu navigation
// (including Element Allocation pick-list & Memory Card slots), and Battle HUD/cues into
// priority-tagged speech and health-cue audio pulses.

#include "cc_adapter.h"
#include "adapter.h"
#include "announce.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace oga {
namespace {

constexpr uint32_t kPs1RamStart = 0x80000000u;
constexpr uint32_t kPs1RamEnd = 0x80200000u;
constexpr uint32_t kDebounceFrames = 4;
constexpr uint32_t kCampDebounceFrames = 3;
constexpr uint32_t kCampSubExitDebounceFrames = 12;
constexpr uint32_t kHitCueHoldFrames = 6;
constexpr uint32_t kCombatQuietFrames = 20;
constexpr uint32_t kCharRecordStride = 0xCCu;
constexpr uint32_t kFieldActorStride = 0x278u;
constexpr uint32_t kBattleEntityStride = 0x438u;
constexpr uint32_t kOverlayCamp = 0x8017766Cu;
constexpr uint32_t kOverlayBattle = 0x8016C0ACu;
constexpr uint32_t kCampSig0 = 0x000511C3u;
constexpr uint32_t kCampSig1 = 0x96220000u;
constexpr uint32_t kShopSig0 = 0x9442E9EAu;
constexpr uint32_t kShopSig1 = 0x24020002u;
constexpr uint16_t kWorldMapRoomId = 0x00FCu;

// Room names come from the game's own debug map list; the room word at
// 0x8007E6E8 matches its numbers where measured (Arni 27, Serge's House 29,
// Serge's Room 31, Arni Dock 37, Fort Dragonia 22-26, world maps 250-253/255).
struct CcRoomName {
    uint16_t id;
    const char* name;
};
#include "cc_room_names.inc"

// The world map's room word takes several values: the sea map reports
// 0x00FA/0x00FB (El Nido, Home/Another) and 0x00FC/0x00FD (El Nido Main
// Island, Home/Another); the Sea of Eden map reports 0x00FF.
bool IsWorldMapRoom(uint16_t room) {
    return room == 0x00FAu || room == 0x00FBu || room == kWorldMapRoomId ||
           room == 0x00FDu || room == 0x00FFu;
}

// Verified Disc 1 (SLUS-01041) / Disc 2 (SLUS-01080) map. Register-only/unconfirmed fields stay 0.
constexpr CcMap kShippedMap = {
    /*mode_byte=*/0x8006B479u,
    /*overlay_base=*/0x8006B438u,
    /*sub_mode=*/0x8006CEC0u,
    /*field_screen_id=*/0x800878F8u,
    /*title_sub_screen=*/0x801F4110u,
    /*title_cursor=*/0x801FFD5Cu,
    /*title_menu_cursor=*/0u,
    /*vib_cursor=*/0u,
    /*name_mode=*/0x801D621Cu,
    /*name_side_cursor=*/0x801D61ACu,
    /*name_grid_col=*/0x801D6220u,
    /*name_grid_row=*/0x801D6224u,
    /*name_caret=*/0x801D622Cu,
    /*name_buf=*/0x801D6400u,
    /*dialogue_win_ptr=*/0x800E4190u,
    /*string_archive_ptr=*/0x8007E6B4u,
    /*live_names_base=*/0x800719B0u,
    /*dialect_table=*/0x800E1D8Cu,
    /*party_slots=*/0x8007E6C0u,
    /*char_records=*/0x8006EBC8u,
    /*actor_array_ptr=*/0x800E257Cu,
    /*room_id=*/0x8007E6E8u,
    /*area_id=*/0u,
    /*gold=*/0x800719A8u,
    /*star_level=*/0x80071C76u,
    /*camp_top_cursor=*/0x801F31DCu,
    /*camp_sub_screen=*/0x801F4120u,
    /*camp_status_state=*/0x801F4110u,
    /*camp_elem_tab=*/0x801F31E4u,
    /*camp_save_cursor=*/0x801F31E8u,
    /*camp_items_cursor=*/0x801F4130u,
    /*battle_phase=*/0x800DB023u,
    /*battle_cmd_mode=*/0x800DB028u,
    /*battle_cursor=*/0x800DB026u,
    /*battle_active_slot=*/0x800DB021u,
    /*battle_target_slot=*/0x800DB01Au,
    /*battle_hit_lv1=*/0x800DB066u,
    /*battle_hit_lv2=*/0x800DB068u,
    /*battle_hit_lv3=*/0x800DB065u,
    /*battle_elem_lv_col=*/0x800DAF86u,
    /*battle_entities=*/0x800DB078u,
    /*battle_field_rings=*/0x80164F40u,
    /*battle_elem_lv=*/0u,
    /*star_max=*/0x80071C74u,
    /*actor_count=*/0x800E2578u,
    /*camera_matrix=*/0x800E253Cu,
    /*camp_party_count=*/0x801F3188u,
    /*camp_char_cursor=*/0x801F4100u,
    /*camp_elem_action=*/0x801F4104u,
    /*camp_entered_sub=*/0x801F4108u,
    /*camp_active_slot=*/0x801F4114u,
    /*camp_list_scroll=*/0x801F4128u,
    /*camp_list2_cursor=*/0x801F4134u,
    /*camp_list_count=*/0x801F4148u,
    /*camp_equip_stat_ptr=*/0x801F4280u,
    /*camp_list_buf_ptr=*/0x801F440Cu,
    /*camp_key_item_ptr=*/0x801F4444u,
    /*camp_elem_grid_col=*/0x801F3318u,
    /*owned_equip_ids=*/0x800712E0u,
    /*camp_memcard_slot=*/0x801F3CB0u,
    /*dialogue_choice_cursor=*/0x0548u,
    /*shop_cursor=*/0x801DFD28u,
    /*world_map_mode=*/0x8007E6E8u,
    /*camp_elem_pick_ids=*/0x801F4390u,
    /*camp_elem_pick_ptr=*/0x801F4358u,
    /*menu_overlay_sig0=*/0x801D6000u,
    /*menu_overlay_sig1=*/0x801DC000u,
    /*shop_elem_active=*/0x801DFD0Cu,
    /*shop_elem_top=*/0x801DFD08u,
    /*shop_elem_depth=*/0x801DFD1Cu,
    /*shop_elem_scroll=*/0x801DFEACu,
    /*shop_elem_list_ptr=*/0x801DFFB8u,
    /*shop_elem_table_ptr=*/0x801DFFC0u,
    /*shop_elem_alloc_cnt=*/0x801DFFCCu,
    /*shop_smith_active=*/0x801DFDA0u,
    /*shop_smith_top=*/0x801DFD9Cu,
    /*shop_smith_depth=*/0x801DFDC8u,
    /*shop_smith_cat=*/0x801DFDCCu,
    /*shop_smith_cursor=*/0x801DFDD8u,
    /*shop_smith_scroll=*/0x801E0350u,
    /*shop_smith_list_ptr=*/0x801E045Cu,
    /*config_bits=*/0x80071C78u,
    /*config_row_masks=*/0x801F246Cu,
    /*config_active=*/0x801F420Cu,
    /*shop_elem_qty=*/0x801DFD34u,
    /*shop_elem_confirm=*/0x801DFEA4u,
    /*shop_elem_stock=*/0x801DFFC8u,
    /*memcard_block=*/0x801F3C68u,
    /*owned_equip_qty=*/0x800715E0u,
    /*shop_smith_recipe_ptr=*/0x801E02B4u,
    /*shop_smith_attr_ptr=*/0x801E02B8u,
};

CcMap g_map = kShippedMap;
const Host* g_host = nullptr;

// Name Entry 7x10 grid visually confirmed from Disc 1 captures (`\0` = blank/unused col).
constexpr char kNameGrid[7][10] = {
    {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J'},
    {'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T'},
    {'U', 'V', 'W', 'X', 'Y', 'Z', 0, 0, 0, 0},
    {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j'},
    {'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't'},
    {'u', 'v', 'w', 'x', 'y', 'z', 0, 0, 0, 0},
    {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'},
};

const char* const kNameSideItems[3] = {
    "Change name",
    "Confirm",
    "Default",
};

const char* const kCampTopItems[6] = {
    "Status",
    "Elements",
    "Equip",
    "Items",
    "Customize",
    "Save or Load",
};

const char* const kEquipSlotNames[5] = {
    "Weapon",
    "Armor",
    "Accessory 1",
    "Accessory 2",
    "Accessory 3",
};

// Configuration screen (Camp -> Customize): eight two-value rows. A set bit picks the
// right-hand value; masks match the per-row toggle words at 0x801F246C.
const char* const kConfigRows[8] = {
    "Sound",
    "Window Frame",
    "Cursor Position",
    "Accuracy Selection",
    "Controller",
    "Circle button",
    "Vibration Function",
    "Left Stick Sensitivity",
};

const char* const kConfigValues[8][2] = {
    {"Stereo", "Monaural"},
    {"Default", "Custom"},
    {"Default", "Memorized"},
    {"Manual", "Auto"},
    {"Default", "Custom"},
    {"Run", "Walk"},
    {"Off", "On"},
    {"Digital", "Analog"},
};

constexpr uint32_t kConfigMasks[8] = {
    0x004u, 0x008u, 0x001u, 0x002u, 0x100u, 0x200u, 0x400u, 0x800u,
};

const char* const kBattleCmdItems[4] = {
    "Attack",
    "Element",
    "Defend",
    "Run Away",
};

// Element colors: 0,2,3,4,5 empirically observed on Field Effect rings; 1=White by elimination.
const char* const kElementColors[6] = {
    "Green",
    "White",
    "Black",
    "Red",
    "Yellow",
    "Blue",
};

const char* const kShopElemTopItems[2] = {
    "Buy",
    "Sell",
};

const char* const kShopSmithTopItems[3] = {
    "Forge",
    "Disassemble",
    "Sell",
};

const char* const kShopSmithCatItems[3] = {
    "Weapons",
    "Armor",
    "Accessories",
};

const char* const kHeadingNames[8] = {
    "East",
    "Southeast",
    "South",
    "Southwest",
    "West",
    "Northwest",
    "North",
    "Northeast",
};

struct BattleEntitySnap {
    bool valid = false;
    bool is_ally = false;
    uint16_t hp = 0;
    uint16_t max_hp = 0;
    int ap = 0;   // +0x16C: action points until this actor's next turn
    uint64_t status = 0;  // +0xB0: 64-bit battle status mask (also mirrored at +0x1B0)
    std::string label;
};

// Battle status bits, measured by casting each buff on a party member and
// reading the mask: +0xB0 sets exactly one bit per buff. The mirror at +0x1B0
// carries the same bits.
constexpr uint64_t kStHiRes = 1ull << 32;        // Defense up
constexpr uint64_t kStGenius = 1ull << 34;       // Magic up
constexpr uint64_t kStStrengthen = 1ull << 38;   // Attack up
constexpr uint64_t kStNimble = 1ull << 41;       // Evade up
constexpr uint64_t kStNinetyNine = 1ull << 44;   // Hit 99
constexpr uint64_t kStPhysNegate = 1ull << 47;   // Physical attacks nullified
constexpr uint64_t kStMagNegate = 1ull << 48;    // Magic nullified
constexpr uint64_t kStVigora = 1ull << 49;       // Stamina held

struct StatusBitName {
    uint64_t bit;
    const char* name;
};
constexpr StatusBitName kStatusNames[] = {
    {kStHiRes, "Defense up"},
    {kStGenius, "Magic up"},
    {kStStrengthen, "Attack up"},
    {kStNimble, "Evade up"},
    {kStNinetyNine, "Hit 99"},
    {kStPhysNegate, "Physical attacks nullified"},
    {kStMagNegate, "Magic nullified"},
    {kStVigora, "Stamina held"},
    {1ull << 39, "Hit down"},          // BatEye
    {1ull << 40, "Defense down"},      // LoRes
    {1ull << 42, "Magic down"},        // Imbecile
    {1ull << 43, "M. Defense down"},   // WeakMinded
    // Ailment bits share the same +0xB0 mask's low 32 bits. Each was measured
    // by casting an Element that lands it (element and target in the notes).
    {1ull << 0, "Poison"},
    {1ull << 3, "Burns"},
    {1ull << 4, "Sprain"},
    {1ull << 5, "Flu"},
    {1ull << 8, "Afraid"},
    {1ull << 13, "Fatigued"},
    {1ull << 14, "Asleep"},
    {1ull << 18, "Cursed"},
    {1ull << 20, "Confused"},
    {1ull << 25, "Dizzy"},
    {1ull << 29, "Frozen"},
};

std::string StatusNameList(uint64_t mask) {
    std::string out;
    for (const auto& s : kStatusNames) {
        if ((mask & s.bit) == 0) continue;
        if (!out.empty()) out += ", ";
        out += s.name;
    }
    return out;
}

struct NearbyTarget {
    int actor_idx = -1;
    uint32_t dist_sq = 0;
    int32_t dx = 0;
    int32_t dz = 0;
    bool is_enemy = false;
    std::string name;   // playable-character name when the actor carries a known char id
};

struct WmDestination {
    std::string name;
    int16_t x = 0;
    int16_t z = 0;
    uint16_t world = 0;   // world-map room word (Home/Another variants differ)
};

struct AdapterState {
    bool attached = false;
    uint64_t frames = 0;
    CcScreen raw_screen = CcScreen::Unknown;
    uint32_t raw_streak = 0;
    CcScreen screen = CcScreen::Unknown;

    // Name Entry tracking
    uint32_t last_name_mode = 0xFFFFFFFFu;
    uint32_t last_name_side = 0xFFFFFFFFu;
    uint32_t last_grid_col = 0xFFFFFFFFu;
    uint32_t last_grid_row = 0xFFFFFFFFu;
    std::string last_name_text;

    // Dialogue & choice tracking
    uint32_t last_dlg_p0 = 0;
    uint32_t last_dlg_end = 0;
    std::string last_dlg_spoken;
    std::string active_dlg_full;
    bool dlg_choice_active = false;
    uint32_t last_dlg_choice_cur = 0xFFFFFFFFu;
    uint32_t last_dlg_choice_cnt = 0;
    std::string last_dlg_choice_text;

    // World Map banner tracking
    std::string last_wm_banner;
    uint32_t wm_banner_clear_streak = 0;

    // Destinations seen on the world map, remembered with the position where
    // their banner appeared, so Guide can point back to one later.
    std::vector<WmDestination> wm_destinations;
    int wm_cursor = -1;
    int wm_last_count = 0;
    uint64_t wm_last_frame = 0;

    // Field & party query state
    uint16_t last_room = 0xFFFFu;
    uint16_t last_area = 0xFFFFu;
    int ally_cursor = 0;
    int enemy_cursor = 0;
    int nearby_cursor = -1;
    int nearby_last_count = 0;
    uint64_t nearby_last_frame = 0;
    int field_cue_actor = -1;
    uint32_t field_still_frames = 0;
    int16_t field_last_px = 0;
    int16_t field_last_pz = 0;
    bool field_pos_init = false;

    // Post-battle Victory summary tracking
    bool pre_battle_valid = false;
    uint32_t pre_battle_gold = 0;
    std::array<uint8_t, 3> pre_battle_cids = {0xFFu, 0xFFu, 0xFFu};
    std::array<uint16_t, 3> pre_battle_max_hp = {0, 0, 0};
    std::array<std::array<uint8_t, 6>, 3> pre_battle_stats = {};
    uint16_t pre_battle_star = 0;
    std::string last_victory_summary;

    // Camp tracking (raw values require kCampDebounceFrames consecutive identical samples)
    uint32_t raw_camp_top = 0xFFFFFFFFu;
    uint32_t raw_camp_sub = 0xFFFFFFFFu;
    uint32_t raw_camp_status = 0xFFFFFFFFu;
    uint32_t raw_camp_elem_tab = 0xFFFFFFFFu;
    uint32_t raw_camp_save_cur = 0xFFFFFFFFu;
    uint32_t raw_camp_items_cur = 0xFFFFFFFFu;
    uint32_t raw_camp_char_cur = 0xFFFFFFFFu;
    uint32_t raw_camp_elem_act = 0xFFFFFFFFu;
    uint32_t raw_camp_entered = 0xFFFFFFFFu;
    uint32_t raw_camp_active_slot = 0xFFFFFFFFu;
    uint32_t raw_camp_list_scroll = 0xFFFFFFFFu;
    uint32_t raw_camp_list2_cur = 0xFFFFFFFFu;
    uint32_t raw_camp_elem_col = 0xFFFFFFFFu;
    uint32_t raw_camp_list_buf = 0xFFFFFFFFu;
    uint32_t camp_streak = 0;
    uint32_t last_camp_top = 0xFFFFFFFFu;
    uint32_t last_camp_sub = 0xFFFFFFFFu;
    uint32_t last_camp_status = 0xFFFFFFFFu;
    uint32_t last_camp_elem_tab = 0xFFFFFFFFu;
    uint32_t last_camp_save_cur = 0xFFFFFFFFu;
    uint32_t last_camp_items_cur = 0xFFFFFFFFu;
    uint32_t last_camp_char_cur = 0xFFFFFFFFu;
    uint32_t last_camp_elem_act = 0xFFFFFFFFu;
    uint32_t last_camp_entered = 0xFFFFFFFFu;
    uint32_t last_camp_active_slot = 0xFFFFFFFFu;
    uint32_t last_camp_list_scroll = 0xFFFFFFFFu;
    uint32_t last_camp_list2_cur = 0xFFFFFFFFu;
    uint32_t last_camp_elem_col = 0xFFFFFFFFu;
    uint32_t last_camp_list_buf = 0xFFFFFFFFu;
    uint32_t raw_camp_mc_slot = 0xFFFFFFFFu;
    uint32_t last_camp_mc_slot = 0xFFFFFFFFu;
    uint32_t last_title_menu_cursor = 0xFFFFFFFFu;
    uint32_t raw_title_slot = 0xFFFFFFFFu;
    uint32_t last_title_slot = 0xFFFFFFFFu;
    uint32_t raw_title_block = 0xFFFFFFFFu;
    uint32_t last_title_block = 0xFFFFFFFFu;
    uint32_t title_card_streak = 0;
    uint32_t raw_camp_config = 0xFFFFFFFFu;
    uint32_t last_camp_config = 0xFFFFFFFFu;
    uint32_t raw_camp_block = 0xFFFFFFFFu;
    uint32_t last_camp_block = 0xFFFFFFFFu;

    // Save-card cache, refilled once per visit to the memory-card block list.
    std::vector<uint8_t> save_card;
    bool save_card_loaded = false;

    // The save panel's chapter list lives in the save/load overlay and moves with
    // it, so it is found by its first string once per visit to the card screens.
    uint32_t chapter_bank = 0;
    bool chapter_bank_searched = false;

    // Shop / Blacksmith tracking
    uint32_t raw_shop_kind = 0xFFFFFFFFu;
    uint32_t raw_shop_top = 0xFFFFFFFFu;
    uint32_t raw_shop_depth = 0xFFFFFFFFu;
    uint32_t raw_shop_cat = 0xFFFFFFFFu;
    uint32_t raw_shop_row = 0xFFFFFFFFu;
    uint32_t raw_shop_scr = 0xFFFFFFFFu;
    uint32_t raw_shop_list = 0xFFFFFFFFu;
    uint32_t raw_shop_qty = 0xFFFFFFFFu;
    uint32_t raw_shop_confirm = 0xFFFFFFFFu;
    uint32_t shop_streak = 0;
    uint32_t last_shop_kind = 0xFFFFFFFFu;
    uint32_t last_shop_top = 0xFFFFFFFFu;
    uint32_t last_shop_depth = 0xFFFFFFFFu;
    uint32_t last_shop_cat = 0xFFFFFFFFu;
    uint32_t last_shop_row = 0xFFFFFFFFu;
    uint32_t last_shop_scr = 0xFFFFFFFFu;
    uint32_t last_shop_list = 0xFFFFFFFFu;
    uint32_t last_shop_qty = 0xFFFFFFFFu;
    uint32_t last_shop_confirm = 0xFFFFFFFFu;
    uint32_t last_shop_gold = 0;
    bool shop_gold_init = false;
    struct PendingPurchase {
        bool valid = false;
        bool buy = false;
        uint32_t qty = 0;
        int32_t unit = 0;
        std::string name;
    } pending_purchase;

    // Battle tracking
    uint8_t last_b_phase = 0xFFu;
    uint8_t last_b_cmd_mode = 0xFFu;
    uint8_t last_b_cur = 0xFFu;
    uint8_t last_b_act = 0xFFu;
    uint8_t last_b_tgt = 0xFFu;
    uint8_t last_b_elem_col = 0xFFu;
    std::array<uint16_t, 3> last_rings = {0xFFFFu, 0xFFFFu, 0xFFFFu};
    bool rings_init = false;
    std::array<BattleEntitySnap, 6> last_entities;

    // Battle turn tracking: an enemy whose action-point count reaches zero is
    // the one acting, so its name can be attached to the next ally hit.
    std::array<int, 6> last_enemy_ap = {-1, -1, -1, -1, -1, -1};
    int acting_enemy = -1;
    uint32_t acting_enemy_frames = 0;

    // Phase 5: the command the player has selected but not yet seen resolve.
    struct PendingAction {
        bool valid = false;
        bool announced = false;
        uint8_t actor = 0xFFu;   // party slot 0..2
        uint8_t target = 0xFFu;  // entity slot 0..5
        uint8_t kind = 0u;       // 0 attack, 1 element
        uint8_t level = 0u;      // attack level 1..3
        uint16_t elem = 0u;
        std::string elem_name;
        uint8_t last_phase = 0xFFu;
        uint8_t last_mode = 0xFFu;
    } pending_action;

    // Cue snapshot hit pulses
    uint32_t foe_beep_frames = 0;
    float foe_beep_hz = 440.0f;
    uint32_t own_beep_frames = 0;
    float own_beep_hz = 220.0f;
    uint32_t combat_quiet_frames = 0;
};

AdapterState g_st;

bool IsRamAddr(uint32_t addr, uint32_t bytes = 1) {
    if (addr < kPs1RamStart || addr >= kPs1RamEnd) return false;
    return bytes <= (kPs1RamEnd - addr);
}

uint8_t R8(uint32_t addr) {
    if (!g_host || !g_host->read8 || !IsRamAddr(addr, 1)) return 0;
    return g_host->read8(g_host->ctx, addr);
}

uint16_t R16(uint32_t addr) {
    if (!g_host || !g_host->read16 || !IsRamAddr(addr, 2)) return 0;
    return g_host->read16(g_host->ctx, addr);
}

int16_t RS16(uint32_t addr) {
    return static_cast<int16_t>(R16(addr));
}

uint32_t R32(uint32_t addr) {
    if (!g_host || !g_host->read32 || !IsRamAddr(addr, 4)) return 0;
    return g_host->read32(g_host->ctx, addr);
}

void LogLine(const char* msg) {
    if (g_host && g_host->log) {
        g_host->log(g_host->ctx, msg);
    }
}

void Say(const char* s, const char* group, Priority pri) {
    if (!s || !*s) return;
    if (!AdapterNoteSpoken(s) && pri != Priority::High) return;
    if (g_host && g_host->announce_q) {
        announce(g_host->announce_q, Announcement{s, pri, group, nullptr, 0, 0, -1}, g_host->now_ms);
    } else if (g_host && g_host->speak) {
        g_host->speak(g_host->ctx, s, pri == Priority::High);
    }
}

std::string CleanSpaces(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool prev_space = true;
    for (unsigned char c : raw) {
        char ch = static_cast<char>(c);
        if (ch == '\n' || ch == '\r' || ch == '\t' || ch == ' ') {
            if (!prev_space) {
                out.push_back(' ');
                prev_space = true;
            }
        } else {
            out.push_back(ch);
            prev_space = false;
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

uint32_t ResolveArchiveString(uint32_t tid, uint32_t idx) {
    if (g_map.string_archive_ptr == 0) return 0;
    uint32_t base = R32(g_map.string_archive_ptr);
    if (!IsRamAddr(base, 8)) return 0;
    uint32_t num_tbls = R32(base);
    if (tid >= num_tbls || num_tbls > 128) return 0;
    uint32_t tp_off = R32(base + 4u + tid * 4u);
    if (tp_off >= (kPs1RamEnd - base)) return 0;
    uint32_t tp = base + tp_off;
    if (!IsRamAddr(tp + idx * 2u, 2)) return 0;
    uint16_t str_off = R16(tp + idx * 2u);
    uint32_t addr = tp + str_off;
    return IsRamAddr(addr, 1) ? addr : 0;
}

bool IsClosingPunctByte(uint8_t b) {
    return b == 0x26 || b == 0x67 || b == 0x6D || b == 0x6E || b == 0x73 || b == 0xDB ||
           b == 0x21 || b == 0x22 || b == 0x7E || b == 0x7F;
}

void ExpandIconOrGlyph(uint8_t b, std::string& out, bool& cap_next, bool& pending_icon_space) {
    const char* icon_word = nullptr;
    switch (b) {
        case 0x80: icon_word = "Item"; break;
        case 0x81: icon_word = "Tech"; break;
        case 0x82: icon_word = "Trap"; break;
        case 0x83: icon_word = "Material"; break;
        case 0xB8: icon_word = "Summon"; break;
        default: break;
    }
    if (icon_word) {
        if (pending_icon_space && !out.empty() && out.back() != ' ') {
            out.push_back(' ');
        }
        out += icon_word;
        pending_icon_space = true;
        return;
    }
    if (pending_icon_space) {
        if (!IsClosingPunctByte(b) && b != 0x1F && b != 0x20 && !out.empty() && out.back() != ' ') {
            out.push_back(' ');
        }
        pending_icon_space = false;
    }
    switch (b) {
        case 0xB6: out += "Cross"; break;
        case 0xCC: out += "Circle"; break;
        case 0xB9:
        case 0xBA: out += "Face"; break;
        case 0x1F:
        case 0x20: out.push_back(' '); break;
        case 0x23: out.push_back('-'); break;
        case 0x26: out.push_back('.'); break;
        case 0x27: out.push_back('/'); break;
        case 0x67: out.push_back('!'); break;
        case 0x6A: out.push_back('%'); break;
        case 0x6B: out.push_back('&'); break;
        case 0x6D: out.push_back(':'); break;
        case 0x6E: out.push_back('?'); break;
        case 0x73: out.push_back('\''); break;
        case 0x21:
        case 0x22:
        case 0x7E:
        case 0x7F: out.push_back('"'); break;
        case 0xDB: out.push_back(','); break;
        default:
            if (b >= 0x28 && b <= 0x31) {
                out.push_back(static_cast<char>(b + 8));
            } else if (b >= 0x32 && b <= 0x4B) {
                out.push_back(static_cast<char>(b + 0x0F));
                cap_next = false;
            } else if (b >= 0x4C && b <= 0x65) {
                char c = static_cast<char>(b + 0x15);
                if (cap_next) {
                    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                    cap_next = false;
                }
                out.push_back(c);
            }
            break;
    }
}

std::string DecodeCcText(uint32_t addr, int16_t char_id, int depth = 0, int max_bytes = 512,
                         bool stop_on_newline = false) {
    if (depth > 2 || !IsRamAddr(addr, 1)) return {};
    std::string out;
    bool cap_next = false;
    bool pending_icon_space = false;
    uint32_t cur = addr;

    auto append_sub = [&](std::string sub) {
        if (sub.empty()) return;
        if (pending_icon_space && !out.empty() && out.back() != ' ') {
            out.push_back(' ');
        }
        pending_icon_space = false;
        if (cap_next) {
            for (char& ch : sub) {
                if (std::isalpha(static_cast<unsigned char>(ch))) {
                    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                    break;
                }
            }
            cap_next = false;
        }
        out += sub;
    };

    for (int step = 0; step < max_bytes; ++step) {
        if (!IsRamAddr(cur, 1)) break;
        uint8_t b = R8(cur++);
        if (b == 0x00) break;

        if ((b == 0x05u || b == 0x06u) && IsRamAddr(cur, 1) && R8(cur) == 0xFFu) {
            break;
        }
        if (b == 0x01 || b == 0x02 || b == 0x03) {
            if (stop_on_newline && b == 0x01u) break;
            pending_icon_space = false;
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
            continue;
        }
        if (b == 0x07) {
            if (!IsRamAddr(cur, 2)) break;
            uint16_t idx = R16(cur);
            cur += 2;
            append_sub(DecodeCcText(ResolveArchiveString(0, idx), char_id, depth + 1, 64));
            continue;
        }
        if (b == 0x08) {
            if (!IsRamAddr(cur, 1)) break;
            uint8_t cid = R8(cur++);
            if (cid < 44 && g_map.live_names_base != 0) {
                append_sub(DecodeCcText(g_map.live_names_base + static_cast<uint32_t>(cid) * 16u,
                                        char_id, depth + 1, 16));
            } else {
                append_sub(DecodeCcText(ResolveArchiveString(1, cid), char_id, depth + 1, 24));
            }
            continue;
        }
        if (b == 0x12) {
            if (!IsRamAddr(cur, 1)) break;
            uint8_t tok = R8(cur++);
            uint32_t tid = static_cast<uint32_t>(tok) + 6u;
            int16_t eff_cid = char_id < 0 ? 0 : char_id;
            uint32_t idx = 0;
            if (tid == 38) {
                idx = static_cast<uint32_t>(eff_cid) + 1u;
            } else if (g_map.dialect_table != 0) {
                idx = static_cast<uint32_t>(R8(g_map.dialect_table + static_cast<uint32_t>(eff_cid))) + 1u;
            }
            append_sub(DecodeCcText(ResolveArchiveString(tid, idx), char_id, depth + 1, 128));
            continue;
        }
        if (b == 0x18) {
            if (!IsRamAddr(cur, 1)) break;
            uint8_t slot = R8(cur++);
            uint32_t cid = (slot < 3 && g_map.party_slots != 0) ? R32(g_map.party_slots + slot * 4u) : 0u;
            if (cid >= 44) cid = 0;
            if (g_map.live_names_base != 0) {
                append_sub(DecodeCcText(g_map.live_names_base + cid * 16u, char_id, depth + 1, 16));
            }
            continue;
        }
        if (b == 0x1B) {
            if (!IsRamAddr(cur, 1)) break;
            uint8_t btn = R8(cur++);
            append_sub(DecodeCcText(ResolveArchiveString(3, btn & 7u), char_id, depth + 1, 32));
            continue;
        }
        // 1-argument control opcodes (skip operand; 0x1C 00 capitalizes next letter).
        if (b == 0x04 || b == 0x05 || b == 0x06 || b == 0x0A || b == 0x0B || b == 0x0E ||
            b == 0x10 || b == 0x15 || b == 0x16 || b == 0x17 || b == 0x19 || b == 0x1C || b == 0x1E) {
            if (!IsRamAddr(cur, 1)) break;
            uint8_t arg = R8(cur++);
            if (b == 0x1C && arg == 0x00) cap_next = true;
            continue;
        }
        if (b < 0x1F) continue;
        ExpandIconOrGlyph(b, out, cap_next, pending_icon_space);
    }
    return CleanSpaces(out);
}

std::string DecodeCharName(uint32_t cid) {
    if (cid < 44 && g_map.live_names_base != 0) {
        std::string s = DecodeCcText(g_map.live_names_base + cid * 16u, 0, 1, 16);
        if (!s.empty()) return s;
    }
    std::string s = DecodeCcText(ResolveArchiveString(1, cid), 0, 1, 24);
    if (!s.empty()) return s;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "Character %u", cid);
    return buf;
}

std::string DecodeElementName(uint16_t elem_id) {
    if (elem_id == 0 || elem_id == 0x4000u) return "Empty";
    std::string s = DecodeCcText(ResolveArchiveString(4, elem_id), 0, 1, 48);
    if (!s.empty()) return s;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "Element %u", static_cast<unsigned>(elem_id));
    return buf;
}

std::string DecodeElementDesc(uint16_t elem_id) {
    if (elem_id == 0 || elem_id == 0x4000u) return {};
    std::string out;
    for (uint32_t k = 0; k < 3u; ++k) {
        uint32_t addr = ResolveArchiveString(2u, static_cast<uint32_t>(elem_id) * 3u + k);
        std::string line = DecodeCcText(addr, 0, 1, 80);
        if (line.empty()) continue;
        if (!out.empty()) out.push_back(' ');
        out += line;
    }
    return CleanSpaces(out);
}

std::string DecodeEquipName(uint16_t equip_id) {
    if (equip_id == 0) return "None";
    std::string s = DecodeCcText(ResolveArchiveString(0, equip_id), 0, 1, 48);
    return s.empty() ? "None" : s;
}

std::string DecodeKeyItemName(uint16_t key_id) {
    if (key_id == 0) return {};
    std::string s = DecodeCcText(ResolveArchiveString(5, key_id), 0, 1, 48);
    if (!s.empty()) return s;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "Key item %u", static_cast<unsigned>(key_id));
    return buf;
}

std::string DecodeEnemyBaseName(uint16_t monster_id) {
    std::string s = DecodeCcText(ResolveArchiveString(6, monster_id), 0, 1, 48);
    if (!s.empty()) return s;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "Enemy %u", static_cast<unsigned>(monster_id));
    return buf;
}

std::string ReadNameEntryBuffer() {
    if (g_map.name_buf == 0) return {};
    std::string s = DecodeCcText(g_map.name_buf, 0, 1, 10);
    return s;
}

const char* KnownRoomName(uint16_t room) {
    for (const CcRoomName& r : kCcRoomNames) {
        if (r.id == room) return r.name;
    }
    return nullptr;
}

// The part of a room name before the first comma is its area:
// "Fort Dragonia, Second Story Teleporter Room" -> "Fort Dragonia".
std::string RoomAreaName(uint16_t room) {
    const char* n = KnownRoomName(room);
    if (!n) return std::string();
    const char* comma = std::strchr(n, ',');
    return comma ? std::string(n, static_cast<size_t>(comma - n)) : std::string(n);
}

const char* HeadingName(uint16_t facing_angle) {
    uint32_t oct = (static_cast<uint32_t>((facing_angle + 0x0100u) & 0x0FFFu)) >> 9u;
    return kHeadingNames[oct & 7u];
}

CcScreen DetectRawScreen() {
    if (g_map.mode_byte == 0 && g_map.overlay_base == 0 && g_map.sub_mode == 0) {
        return CcScreen::Unknown;
    }
    uint8_t mode = g_map.mode_byte ? R8(g_map.mode_byte) : 0;
    uint32_t ov = g_map.overlay_base ? R32(g_map.overlay_base) : 0;
    uint32_t sub = g_map.sub_mode ? R32(g_map.sub_mode) : 0;
    uint32_t fsid = g_map.field_screen_id ? R32(g_map.field_screen_id) : 0;

    if (mode == 1) {
        if (g_map.battle_phase != 0 && R8(g_map.battle_phase) == 12) {
            return CcScreen::Victory;
        }
        if (ov == kOverlayBattle || ov != 0 || fsid == 0x0C77u || fsid == 0x0FD9u || fsid == 0x10E3u) {
            return CcScreen::Battle;
        }
    }

    uint32_t sig0 = g_map.menu_overlay_sig0 ? R32(g_map.menu_overlay_sig0) : 0u;
    uint32_t sig1 = g_map.menu_overlay_sig1 ? R32(g_map.menu_overlay_sig1) : 0u;
    bool has_shop_sig = (g_map.shop_cursor != 0 && sig0 == kShopSig0 && sig1 == kShopSig1);
    bool shop_live = (g_map.shop_elem_active != 0 && R32(g_map.shop_elem_active) == 1u) ||
                     (g_map.shop_smith_active != 0 && R32(g_map.shop_smith_active) == 1u);
    if (has_shop_sig && shop_live && ov != 0 && fsid == 0x0025u && (mode == 2 || mode == 0)) {
        return CcScreen::Shop;
    }

    bool has_camp_sig = (sig0 == kCampSig0 && sig1 == kCampSig1);
    if (ov != 0 && (ov == kOverlayCamp || (has_camp_sig && (mode == 2 || fsid == 0x0025u)))) {
        return CcScreen::CampMenu;
    }
    if (mode == 2 && ov == 0 && sub == 0x26u) {
        return CcScreen::NameEntry;
    }
    if ((mode == 0 || mode == 2) && ov == 0 && sub == 0x27u) {
        uint32_t tsub = g_map.title_sub_screen ? R32(g_map.title_sub_screen) : 0;
        uint32_t entered = g_map.camp_entered_sub ? R32(g_map.camp_entered_sub) : 0;
        if (tsub == 1u) {
            // 0x801F4110 == 1 is shared by the vibration prompt and the card-slot
            // chooser; the card path is the one with 0x801F4108 == 1 (measured).
            return entered == 1u ? CcScreen::CardSlot : CcScreen::VibrationMenu;
        }
        if (tsub == 0x20u) return CcScreen::CardBlocks;
        return CcScreen::TitleMenu;
    }
    if (mode == 0) {
        if (ov == 0 && sub == 0x11u) return CcScreen::Fmv;
        if (sub == 0x01u) {
            bool has_actors = (g_map.actor_count != 0 && R8(g_map.actor_count) >= 2 &&
                               g_map.actor_array_ptr != 0 &&
                               IsRamAddr(R32(g_map.actor_array_ptr), kFieldActorStride * 2u));
            if (has_actors || ov == kOverlayBattle || (ov == 0 && fsid == 0x00EDu)) {
                if (g_map.world_map_mode != 0) {
                    uint16_t wm_room = R16(g_map.world_map_mode);
                    if (IsWorldMapRoom(wm_room)) {
                        return CcScreen::WorldMap;
                    }
                }
                return CcScreen::Field;
            }
            if (ov == 0 && fsid == 0x0943u) return CcScreen::TitlePressStart;
        }
    }
    return CcScreen::Unknown;
}

const char* ScreenName(CcScreen s) {
    switch (s) {
        case CcScreen::Fmv: return "Cutscene";
        case CcScreen::TitlePressStart: return "Title, press Start";
        case CcScreen::TitleMenu: return "Title menu, New Game or Continue";
        case CcScreen::VibrationMenu: return "Vibration Function menu";
        case CcScreen::NameEntry: return "Name Entry";
        case CcScreen::Field: return "Field";
        case CcScreen::WorldMap: return "World map";
        case CcScreen::Shop: return "Shop";
        case CcScreen::CampMenu: return "Camp menu";
        case CcScreen::Battle: return "Battle";
        case CcScreen::Victory: return "Victory results";
        case CcScreen::CardSlot: return "Memory card slot select";
        case CcScreen::CardBlocks: return "Memory card blocks";
        default: return "Loading";
    }
}

bool IsDialogueWindowOpen(uint32_t& out_w) {
    if (g_map.dialogue_win_ptr == 0) return false;
    uint32_t w = R32(g_map.dialogue_win_ptr);
    if (!IsRamAddr(w, 0x54Cu)) return false;
    // Reject stale heap pointers once GPU command buffer / window dims are overwritten.
    if (R32(w + 0x04u) != 0xE100000Au) return false;
    if (R32(w + 0x08u) != 0xE2000000u) return false;
    if (R16(w + 0x496u) != 0x0280u) return false;
    out_w = w;
    return true;
}

bool ReadActiveDialogue(std::string& out_speaker, std::string& out_text, uint32_t& out_p0, uint32_t& out_end) {
    uint32_t w = 0;
    if (!IsDialogueWindowOpen(w)) return false;
    uint32_t p0 = R32(w + 0x4A4u);
    uint32_t cur = R32(w + 0x49Cu);
    uint32_t end = R32(w + 0x4A0u);
    if (!IsRamAddr(p0, 1) || !IsRamAddr(end, 1)) return false;
    if (!IsRamAddr(cur, 1)) return false;

    int16_t cid = 0;
    if (g_map.actor_array_ptr != 0) {
        uint32_t ab = R32(g_map.actor_array_ptr);
        int16_t aidx = RS16(w + 0x4BAu);
        if (IsRamAddr(ab, kFieldActorStride) && aidx >= 0 && aidx < 64) {
            uint32_t ap = ab + static_cast<uint32_t>(aidx) * kFieldActorStride;
            if (IsRamAddr(ap + 0x100u, 2)) {
                cid = RS16(ap + 0xFEu);
            }
        }
    }
    // Playable/named character IDs sit in 0..43; 44+ are status/combat labels or dialect IDs.
    std::string speaker;
    if (cid >= 0 && cid < 44) {
        speaker = DecodeCharName(static_cast<uint32_t>(cid));
    }

    std::string text = DecodeCcText(p0, cid < 0 ? 0 : cid, 0, 512);
    // Strip orphan leading ": " when speaker label sat just before p0.
    while (!text.empty() && (text.front() == ':' || text.front() == ' ')) {
        text.erase(text.begin());
    }
    if (text.empty()) return false;

    out_speaker = speaker;
    out_text = text;
    out_p0 = p0;
    out_end = end;
    return true;
}

bool ReadDialogueChoice(uint32_t& out_cur, uint32_t& out_count, std::string& out_label) {
    if (g_map.dialogue_choice_cursor == 0) return false;
    uint32_t w = 0;
    if (!IsDialogueWindowOpen(w)) return false;
    uint32_t off = g_map.dialogue_choice_cursor;
    if (off < 2u || !IsRamAddr(w + off, 4u)) return false;

    uint32_t flags = R32(w + off);
    if ((flags & 0x00010000u) == 0u) return false;
    uint8_t min_c = R8(w + off - 2u);
    uint8_t max_c = R8(w + off - 1u);
    uint32_t raw_cur = (flags & 0x03FEu) >> 1u;
    if (max_c < min_c || max_c >= 16u || raw_cur < min_c || raw_cur > max_c) return false;

    out_cur = raw_cur - min_c;
    out_count = static_cast<uint32_t>(max_c - min_c) + 1u;
    out_label.clear();

    // Choice lines live at *(w+0x4A8) (following a page NUL/newline + 0x75 indents) or fallback *(w+0x4A4).
    std::vector<std::string> options;
    auto collect_lines = [&](uint32_t start_addr, bool skip_leading_nul) {
        options.clear();
        if (!IsRamAddr(start_addr, 1u)) return;
        uint32_t cur = start_addr;
        if (skip_leading_nul && R8(cur) == 0x00u && IsRamAddr(cur + 1u, 1u)) ++cur;
        for (int guard = 0; guard < 16 && IsRamAddr(cur, 1u); ++guard) {
            while (IsRamAddr(cur, 1u)) {
                uint8_t b = R8(cur);
                if (b == 0x01u || b == 0x02u || b == 0x03u || b == 0x1Fu || b == 0x20u || b == 0x75u) {
                    ++cur;
                } else {
                    break;
                }
            }
            if (!IsRamAddr(cur, 1u) || R8(cur) == 0x00u) break;
            std::string opt = DecodeCcText(cur, 0, 0, 128, /*stop_on_newline=*/true);
            if (!opt.empty()) options.push_back(opt);
            while (IsRamAddr(cur, 1u)) {
                uint8_t b = R8(cur);
                if (b == 0x00u) break;
                if (b == 0x01u) { ++cur; break; }
                ++cur;
            }
            if (!IsRamAddr(cur, 1u) || R8(cur) == 0x00u) break;
        }
    };

    uint32_t a4a8 = R32(w + 0x4A8u);
    if (IsRamAddr(a4a8, 1u)) collect_lines(a4a8, true);
    if (out_cur < options.size()) {
        out_label = options[out_cur];
    } else {
        uint32_t a4a4 = R32(w + 0x4A4u);
        if (IsRamAddr(a4a4, 1u)) {
            collect_lines(a4a4, false);
            if (options.size() >= out_count) {
                size_t base = options.size() - out_count;
                out_label = options[base + out_cur];
            } else if (out_cur < options.size()) {
                out_label = options[out_cur];
            }
        }
    }
    if (out_label.empty()) {
        char fallback[32];
        std::snprintf(fallback, sizeof(fallback), "Choice %u", static_cast<unsigned>(out_cur + 1u));
        out_label = fallback;
    }
    return true;
}

bool ReadWorldMapBanner(std::string& out_banner) {
    out_banner.clear();
    uint32_t w = 0;
    if (!IsDialogueWindowOpen(w)) return false;
    // Floating World Map location banners leave p0 (+0x4A4) invalid while end (+0x4A0) points into the table.
    if (IsRamAddr(R32(w + 0x4A4u), 1u)) return false;
    uint32_t end = R32(w + 0x4A0u);
    if (!IsRamAddr(end, 1u)) return false;

    uint32_t start = end;
    for (int back = 0; back < 96 && IsRamAddr(start - 2u, 2u); ++back) {
        if ((R8(start - 2u) == 0x05u && R8(start - 1u) == 0xFFu) || R8(start - 1u) == 0x00u) {
            break;
        }
        --start;
    }
    out_banner = DecodeCcText(start, 0, 0, 96, /*stop_on_newline=*/false);
    return !out_banner.empty();
}

void ReadBattleEntities(std::array<BattleEntitySnap, 6>& out) {
    if (g_map.battle_entities == 0) return;
    // Count enemy base IDs first to attach A, B, C suffixes on duplicates.
    uint16_t base_ids[6] = {};
    int total_with_id[256] = {};
    for (int i = 0; i < 6; ++i) {
        uint32_t base = g_map.battle_entities + static_cast<uint32_t>(i) * kBattleEntityStride;
        if (!IsRamAddr(base + 0x1A0u, 2)) continue;
        uint16_t mhp = R16(base + 0x16u);
        if (mhp == 0 || mhp > 30000u) continue;
        out[i].valid = true;
        out[i].is_ally = (R8(base + 0x14u) != 0);
        out[i].max_hp = mhp;
        out[i].hp = std::min<uint16_t>(R16(base + 0xB8u), mhp);
        out[i].ap = RS16(base + 0x16Cu);
        out[i].status = static_cast<uint64_t>(R32(base + 0xB0u)) |
                        (static_cast<uint64_t>(R32(base + 0xB4u)) << 32);
        if (out[i].is_ally) {
            uint8_t cid = R8(base + 0x2Du);
            out[i].label = DecodeCharName(cid);
        } else {
            uint16_t mid = R16(base + 0xA0u);
            base_ids[i] = mid;
            if (mid < 256) total_with_id[mid]++;
        }
    }
    int seen_with_id[256] = {};
    for (int i = 0; i < 6; ++i) {
        if (!out[i].valid || out[i].is_ally) continue;
        uint16_t mid = base_ids[i];
        std::string name = DecodeEnemyBaseName(mid);
        if (mid < 256 && total_with_id[mid] > 1) {
            char suffix = static_cast<char>('A' + seen_with_id[mid]++);
            name += ' ';
            name.push_back(suffix);
        }
        out[i].label = name;
    }
}

// The nearest living enemy's remaining action points: +0x16C counts down by the
// action's cost (1 weak, 2 strong, 3 fierce, 1 per Element) and the enemy acts
// when it reaches 0, then resets to its own threshold. Measured on the Fort
// Dragonia battle: enemies read 6 and 3, a weak attack took them to 5 and 2, and
// the one that crossed 0 acted and reset to 21.
bool NextEnemyTurn(const std::array<BattleEntitySnap, 6>& ents, int& slot, int& ap) {
    slot = -1;
    ap = 0;
    for (int i = 3; i < 6; ++i) {
        if (!ents[i].valid || ents[i].is_ally || ents[i].hp == 0) continue;
        if (slot < 0 || ents[i].ap < ap) {
            slot = i;
            ap = ents[i].ap;
        }
    }
    return slot >= 0;
}

std::string NextEnemyTurnClause(const std::array<BattleEntitySnap, 6>& ents) {
    int slot = -1, ap = 0;
    if (!NextEnemyTurn(ents, slot, ap)) return std::string();
    // A living enemy at or below zero is mid-action; the command menu is the
    // wrong place to say so. Only a positive countdown is useful here.
    if (ap <= 0) return std::string();
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s in %d", ents[slot].label.c_str(), ap);
    return buf;
}

std::string FormatStaminaTenths(int16_t tenths) {
    char buf[24];
    int abs_t = tenths < 0 ? -tenths : tenths;
    const char* prefix = tenths < 0 ? "Out -" : "";
    std::snprintf(buf, sizeof(buf), "%s%d.%d", prefix, abs_t / 10, abs_t % 10);
    return buf;
}

float PitchForHp(uint16_t hp, uint16_t max_hp) {
    if (max_hp == 0) return 220.0f;
    float frac = static_cast<float>(hp) / static_cast<float>(max_hp);
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    return 220.0f + frac * 660.0f;
}

const char* ColorName(uint16_t id) {
    return id < 6 ? kElementColors[id] : "Unknown";
}

std::string FormatFieldRings() {
    if (g_map.battle_field_rings == 0) return {};
    uint16_t r0 = R16(g_map.battle_field_rings + 0u);
    uint16_t r1 = R16(g_map.battle_field_rings + 2u);
    uint16_t r2 = R16(g_map.battle_field_rings + 4u);
    char buf[96];
    if (r0 == r1 && r1 == r2 && r0 < 6) {
        std::snprintf(buf, sizeof(buf), "Field all %s", ColorName(r0));
    } else {
        std::snprintf(buf, sizeof(buf), "Field %s, %s, %s",
                      ColorName(r0), ColorName(r1), ColorName(r2));
    }
    return buf;
}

std::string CurrentBattleElementAtCursor(uint8_t act_slot, uint8_t col, uint8_t cur_row_raw,
                                           uint16_t* out_eid = nullptr, bool* out_used = nullptr) {
    if (out_eid) *out_eid = 0;
    if (out_used) *out_used = false;
    if (g_map.battle_entities == 0 || act_slot >= 3 || col >= 8 || cur_row_raw < 5) return {};
    uint8_t row = static_cast<uint8_t>(cur_row_raw - 5u);
    if (row >= 10) return {};
    uint32_t slot_addr = g_map.battle_entities + static_cast<uint32_t>(act_slot) * kBattleEntityStride;
    uint32_t elem_addr = slot_addr + 0xD6u + static_cast<uint32_t>(col) * 0x14u + static_cast<uint32_t>(row) * 2u;
    if (!IsRamAddr(elem_addr + 0x108u, 2)) return {};
    uint16_t eid = R16(elem_addr);
    if (eid == 0 || eid == 0x4000u) return "Empty";
    if (out_eid) *out_eid = eid;
    if (out_used) {
        // Verified via battle4 c01_after_blue / g02_after_green & MIPS 0x800C9514:
        // bit 0x0001 at elem_addr + 0x108 (+0x1DE + col*0x14 + row*2) indicates slot used.
        *out_used = (R16(elem_addr + 0x108u) & 0x0001u) != 0u;
    }
    return DecodeElementName(eid);
}

bool ReadBattleCharge(uint8_t act_slot, int& out_chg_raw, int& out_max_raw) {
    out_chg_raw = -1;
    out_max_raw = 0;
    if (g_map.battle_entities == 0 || act_slot >= 3) return false;
    uint32_t base = g_map.battle_entities + static_cast<uint32_t>(act_slot) * kBattleEntityStride;
    if (!IsRamAddr(base + 0x1BEu, 2)) return false;
    int chg = RS16(base + 0x16Eu);
    int maxg = RS16(base + 0x1BCu);
    if (maxg <= 0 || maxg >= 8 || chg < -1 || chg > maxg) return false;
    out_chg_raw = chg;
    out_max_raw = maxg;
    return true;
}

bool ReadCharGridElement(uint32_t cid, uint32_t col, uint32_t row_idx, uint16_t& out_eid) {
    out_eid = 0;
    if (g_map.char_records == 0 || cid >= 45u || col >= 8u) return false;
    uint32_t rec = g_map.char_records + cid * kCharRecordStride;
    if (!IsRamAddr(rec + 0xB8u, 2)) return false;
    uint32_t slot_idx = 0;
    for (uint32_t c = 0; c < 8u; ++c) {
        uint16_t mask = R16(rec + 0x30u + c * 2u);
        uint32_t seen_in_col = 0;
        for (uint32_t b = 0; b < 11u; ++b) {
            if ((mask & (1u << b)) == 0u) continue;
            if (c == col && seen_in_col == row_idx) {
                if (slot_idx >= 48u) return false;
                uint16_t raw = R16(rec + 0x40u + slot_idx * 2u);
                out_eid = (raw & 0x4000u) ? 0u : static_cast<uint16_t>(raw & 0x3FFFu);
                return true;
            }
            if (c == col) ++seen_in_col;
            ++slot_idx;
        }
    }
    return false;
}

struct EquipStats {
    int atk = 0;
    int def = 0;
    int mgc = 0;
    int mdef = 0;
    int hit = 0;
    int evd = 0;
};

bool ComputeEquipStats(uint32_t cid, uint16_t wpn, uint16_t arm, const uint16_t acc[3], EquipStats& out) {
    if (g_map.char_records == 0 || g_map.camp_equip_stat_ptr == 0 || cid >= 45u) return false;
    uint32_t tbl = R32(g_map.camp_equip_stat_ptr);
    if (!IsRamAddr(tbl, 0x1Cu)) return false;
    uint32_t rec = g_map.char_records + cid * kCharRecordStride;
    if (!IsRamAddr(rec + 0x2Au, 2)) return false;

    auto read_row = [&](uint16_t id, int& b4, int& b5, int& b6, uint16_t& fl) {
        b4 = b5 = b6 = 0;
        fl = 0;
        if (id == 0u) return;
        uint32_t row = tbl + static_cast<uint32_t>(id) * 0x1Cu;
        if (!IsRamAddr(row, 0x1Cu)) return;
        b4 = R8(row + 4u);
        b5 = R8(row + 5u);
        b6 = R8(row + 6u);
        fl = R16(row + 8u);
    };

    int w4 = 0, w5 = 0, w6 = 0, a4 = 0, a5 = 0, a6 = 0;
    uint16_t wf = 0, af = 0;
    read_row(wpn, w4, w5, w6, wf);
    read_row(arm, a4, a5, a6, af);

    int atk = static_cast<int>(R8(rec + 0x18u)) + w4;
    int def = static_cast<int>(R8(rec + 0x19u)) + a4;
    int acc_stat = static_cast<int>(R8(rec + 0x1Au));
    int evd = static_cast<int>(R8(rec + 0x1Bu)) + a6;
    int mgc = static_cast<int>(R8(rec + 0x1Cu)) + w5;
    int mdef = static_cast<int>(R8(rec + 0x1Du)) + a5;
    for (int k = 0; k < 3; ++k) {
        int r4 = 0, r5 = 0, r6 = 0;
        uint16_t rf = 0;
        read_row(acc[k], r4, r5, r6, rf);
        if (rf & 0x20u) { atk += r4; mgc += r5; acc_stat += r6 / 3; }
        if (rf & 0x40u) { def += r4; mdef += r5; evd += r6; }
    }
    out = {atk, def, mgc, mdef, (acc_stat * 2) / 3 + w6 / 3, evd};
    return true;
}

std::string FormatEquipStatDelta(const EquipStats& base, const EquipStats& cand) {
    struct Diff { const char* name; int val; const char* unit; };
    const Diff diffs[6] = {
        {"ATK", cand.atk - base.atk, ""},
        {"DEF", cand.def - base.def, ""},
        {"HIT", cand.hit - base.hit, "%"},
        {"EVD", cand.evd - base.evd, "%"},
        {"MGC", cand.mgc - base.mgc, ""},
        {"M.DEF", cand.mdef - base.mdef, ""},
    };
    std::string out;
    for (const auto& d : diffs) {
        if (d.val == 0) continue;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%s %+d%s", d.name, d.val, d.unit);
        if (!out.empty()) out += ", ";
        out += buf;
    }
    return out.empty() ? "no stat change" : out;
}

// ---- save-block details (Host::read_save_card) ---------------------------------
// The game's own save block starts with "SC", carries the CC-encoded leader name at
// +0x28, the play time in frames at +0x37 and gold at +0x3B. Verified against a card
// the game wrote itself (block 1: Serge, 10:53, 100G), and against the same bytes in
// the parsed copy the block-details panel uses at 0x801F4510.

std::string DecodeSaveName(const uint8_t* p, uint32_t n) {
    std::string out;
    for (uint32_t i = 0; i < n; ++i) {
        uint8_t b = p[i];
        if (b == 0x00u) break;
        if (b == 0x20u) out += ' ';
        else if (b >= 0x32u && b <= 0x4Bu) out += static_cast<char>('A' + (b - 0x32u));
        else if (b >= 0x4Cu && b <= 0x65u) out += static_cast<char>('a' + (b - 0x4Cu));
        else if (b >= 0x28u && b <= 0x31u) out += static_cast<char>('0' + (b - 0x28u));
        else if (b == 0x23u) out += '-';
        else if (b == 0x26u) out += '.';
        else if (b == 0x27u) out += '/';
        else if (b == 0x73u) out += '\'';
    }
    return out;
}

void LoadSaveCard() {
    if (g_st.save_card_loaded) return;
    g_st.save_card_loaded = true;
    g_st.save_card.clear();
    if (!g_host || !g_host->read_save_card) return;
    std::vector<uint8_t> buf(0x20000u, 0);
    uint32_t n = g_host->read_save_card(g_host->ctx, buf.data(),
                                        static_cast<uint32_t>(buf.size()));
    if (n == 0u) return;
    buf.resize(n);
    g_st.save_card.swap(buf);
}

bool ReadSaveBlock(uint32_t block, std::string& out_name, uint32_t& out_frames,
                   uint32_t& out_gold, uint8_t* out_chapter = nullptr) {
    if (block >= 15u) return false;
    const uint32_t off = 0x2000u + block * 0x2000u;
    if (g_st.save_card.size() < off + 0x80u) return false;
    const uint8_t* d = g_st.save_card.data() + off;
    if (d[0] != 'S' || d[1] != 'C' || d[3] == 0u) return false;
    out_name = DecodeSaveName(d + 0x28u, 10u);
    uint32_t frames = 0, gold = 0;
    std::memcpy(&frames, d + 0x37u, 4);
    std::memcpy(&gold, d + 0x3Bu, 4);
    out_frames = (frames < 60u * 60u * 60u * 1000u) ? frames : 0u;   // < 1000 hours
    out_gold = (gold < 100000000u) ? gold : 0u;
    if (out_chapter) *out_chapter = d[0x40u];
    return true;
}

bool SaveBlockBlank(uint32_t block) {
    if (block >= 15u) return false;
    const uint32_t off = 0x2000u + block * 0x2000u;
    if (g_st.save_card.size() < off + 0x40u) return false;
    for (uint32_t i = 0; i < 0x40u; ++i) {
        if (g_st.save_card[off + i] != 0u) return false;
    }
    return true;
}

// The card directory (0x80 + block*0x80) holds the save's filename; Chrono Cross
// uses BASLUSP01041… (disc 1) and BASLUSP01080… (disc 2). The block-details panel
// numbers only these as "Block# N", so the adapter does the same.
std::string CardDirectoryName(uint32_t block) {
    if (block >= 15u) return std::string();
    const size_t off = 0x80u + static_cast<size_t>(block) * 0x80u + 0x0Au;
    if (g_st.save_card.size() < off + 20u) return std::string();
    std::string s;
    for (int i = 0; i < 20; ++i) {
        char c = static_cast<char>(g_st.save_card[off + i]);
        if (c == '\0') break;
        if (c >= 32 && c < 127) s += c;
    }
    return s;
}

bool IsChronoCrossSaveBlock(uint32_t block) {
    std::string n = CardDirectoryName(block);
    if (n.size() < 12u || n.compare(0, 6, "BASLUS") != 0) return false;
    return n.compare(7, 5, "01041") == 0 || n.compare(7, 5, "01080") == 0;
}

// ---- save panel chapter list ---------------------------------------------------
// The save/load overlay carries the game's own chapter table: entries of
// [id byte] "Location -\rSubtitle" 00 00 in ascending id order, starting with
// "An Ancient Fort -". The overlay moves between states (0x80171xxx on the disc 1
// card screen, 0x80185xxx on disc 2), so the bank is located by its first string
// rather than by a pinned address.
uint32_t ChapterBank() {
    if (g_st.chapter_bank_searched) return g_st.chapter_bank;
    g_st.chapter_bank_searched = true;
    g_st.chapter_bank = 0;
    static const char kFirst[] = "An Ancient Fort -";
    for (uint32_t a = 0x80100000u; a < 0x80200000u; ++a) {
        if (R8(a) != static_cast<uint8_t>(kFirst[0])) continue;
        uint32_t i = 1;
        while (kFirst[i] != '\0' && R8(a + i) == static_cast<uint8_t>(kFirst[i])) ++i;
        if (kFirst[i] != '\0') continue;
        g_st.chapter_bank = a - 1u;   // the entry's id byte precedes its text
        break;
    }
    return g_st.chapter_bank;
}

// Returns the entry whose id is the greatest at or below want. The byte at save
// block +0x40 carries the chapter id plus a low flag bit (0xBC is read by the
// panel as 0xB8, "The Arbiter of Time"), so an exact match is not required.
bool ReadChapterTitle(uint32_t want, std::string& out_title, std::string& out_subtitle) {
    uint32_t p = ChapterBank();
    if (p == 0u) return false;
    bool have = false;
    for (uint32_t n = 0; n < 64u; ++n) {
        if (!IsRamAddr(p, 1)) break;
        uint8_t id = R8(p);
        std::string text;
        uint32_t q = p + 1u;
        bool ok = false;
        for (uint32_t k = 0; k < 192u; ++k) {
            uint8_t b = R8(q);
            if (b == 0u) { ok = (R8(q + 1u) == 0u); ++q; break; }
            if (b == '\r') { text += '\n'; ++q; continue; }
            if (b < 0x20u || b > 0x7Eu) { ok = false; break; }
            text += static_cast<char>(b);
            ++q;
        }
        if (!ok || text.empty()) break;
        if (id > want) break;
        size_t cr = text.find('\n');
        std::string title = (cr == std::string::npos) ? text : text.substr(0, cr);
        std::string sub = (cr == std::string::npos) ? std::string() : text.substr(cr + 1u);
        while (!title.empty() && title.back() == ' ') title.pop_back();
        if (title.size() >= 2u && title.compare(title.size() - 2u, 2, " -") == 0)
            title.resize(title.size() - 2u);
        out_title = title;
        out_subtitle = sub;
        have = true;
        p = q + 1u;   // the string ends in two NULs; the next id follows
    }
    return have;
}

std::string FormatPlaytimeFrames(uint32_t frames) {
    uint32_t total = frames / 60u;
    uint32_t h = total / 3600u;
    uint32_t m = (total % 3600u) / 60u;
    uint32_t s = total % 60u;
    char buf[64];
    if (h > 0u) std::snprintf(buf, sizeof(buf), "%u %s %u %s", h, h == 1u ? "hour" : "hours",
                              m, m == 1u ? "minute" : "minutes");
    else if (m > 0u) std::snprintf(buf, sizeof(buf), "%u %s %u %s", m, m == 1u ? "minute" : "minutes",
                                   s, s == 1u ? "second" : "seconds");
    else std::snprintf(buf, sizeof(buf), "%u %s", s, s == 1u ? "second" : "seconds");
    return buf;
}

std::string DescribeCardBlockLine(uint32_t blk, bool load_mode) {
    const char* mode_lbl = load_mode ? "Load" : "Save";
    char buf[320];
    LoadSaveCard();
    if (!g_st.save_card.empty() && blk < 15u) {
        if (IsChronoCrossSaveBlock(blk)) {
            uint32_t idx = 0, total = 0;
            for (uint32_t i = 0; i < 15u; ++i) {
                if (!IsChronoCrossSaveBlock(i)) continue;
                ++total;
                if (i == blk) idx = total;
            }
            std::snprintf(buf, sizeof(buf),
                          "Memory card blocks, %s, Chrono Cross block %u of %u",
                          mode_lbl, static_cast<unsigned>(idx), static_cast<unsigned>(total));
            std::string msg = buf;
            std::string name;
            uint32_t frames = 0, gold = 0;
            uint8_t chapter = 0;
            if (ReadSaveBlock(blk, name, frames, gold, &chapter)) {
                if (chapter != 0u) {
                    std::string title, subtitle;
                    if (ReadChapterTitle(chapter, title, subtitle) && !title.empty())
                        msg += ", " + title;
                }
                if (!name.empty()) msg += ", " + name;
                if (frames > 0u) msg += ", " + FormatPlaytimeFrames(frames);
                if (gold > 0u) {
                    std::snprintf(buf, sizeof(buf), ", %u gold", static_cast<unsigned>(gold));
                    msg += buf;
                }
            }
            return msg;
        }
        std::snprintf(buf, sizeof(buf), "Memory card blocks, %s, card slot %u, %s",
                      mode_lbl, static_cast<unsigned>(blk + 1u),
                      SaveBlockBlank(blk) ? "empty" : "another game's title");
        return buf;
    }
    if (blk < 15u) {
        std::snprintf(buf, sizeof(buf), "Memory card blocks, %s, block %u of 15",
                      mode_lbl, static_cast<unsigned>(blk + 1u));
        return buf;
    }
    std::snprintf(buf, sizeof(buf), "Memory card blocks, %s, no block", mode_lbl);
    return buf;
}

std::string DescribeCampState(bool include_desc = false) {
    if (g_map.camp_top_cursor == 0) return "Camp menu";
    uint32_t top = R32(g_map.camp_top_cursor);
    uint32_t sub = g_map.camp_sub_screen ? R32(g_map.camp_sub_screen) : 0;
    uint32_t st = g_map.camp_status_state ? R32(g_map.camp_status_state) : 0;
    uint32_t et = g_map.camp_elem_tab ? R32(g_map.camp_elem_tab) : 0;
    uint32_t sv = g_map.camp_save_cursor ? R32(g_map.camp_save_cursor) : 0;
    uint32_t ic = g_map.camp_items_cursor ? R32(g_map.camp_items_cursor) : 0;
    uint32_t cc = g_map.camp_char_cursor ? R32(g_map.camp_char_cursor) : 0;
    uint32_t pcnt = g_map.camp_party_count ? R32(g_map.camp_party_count) : 0;
    uint32_t eact = g_map.camp_elem_action ? R32(g_map.camp_elem_action) : 0;
    uint32_t esub = g_map.camp_entered_sub ? R32(g_map.camp_entered_sub) : 0;
    uint32_t aslot = g_map.camp_active_slot ? R32(g_map.camp_active_slot) : 0;
    uint32_t lscroll = g_map.camp_list_scroll ? R32(g_map.camp_list_scroll) : 0;
    uint32_t l2cur = g_map.camp_list2_cursor ? R32(g_map.camp_list2_cursor) : 0;
    uint32_t lcnt = g_map.camp_list_count ? R32(g_map.camp_list_count) : 0;
    uint32_t ecol = g_map.camp_elem_grid_col ? R32(g_map.camp_elem_grid_col) : 0;
    char buf[320];

    auto active_cid = [&](uint32_t slot_hint) -> uint32_t {
        if (g_map.party_slots == 0 || slot_hint >= 3u) return 0xFFu;
        return R32(g_map.party_slots + slot_hint * 4u);
    };

    if (sub == 0x0Du || sub == 0x0Fu) {
        const char* mode = (sub == 0x0Fu || et == 1u) ? "Allocate grid" : "Use";
        uint32_t cid = active_cid(g_map.camp_active_slot ? aslot : 0u);
        if (sub == 0x0Fu && st == 1u && cid < 45u) {
            int16_t pick_eid = 0;
            if (g_map.camp_elem_pick_ids != 0 && l2cur < 12u) {
                pick_eid = RS16(g_map.camp_elem_pick_ids + l2cur * 2u);
            } else if (g_map.camp_elem_pick_ptr != 0) {
                uint32_t pbuf = R32(g_map.camp_elem_pick_ptr);
                uint32_t pidx = lscroll + ic;
                if (IsRamAddr(pbuf + pidx * 2u, 2u)) pick_eid = RS16(pbuf + pidx * 2u);
            }
            if (pick_eid > 0) {
                std::string ename = DecodeElementName(static_cast<uint16_t>(pick_eid));
                std::snprintf(buf, sizeof(buf), "Elements, %s, %s, %s",
                              mode, DecodeCharName(cid).c_str(), ename.c_str());
                std::string msg = buf;
                if (include_desc) {
                    std::string desc = DecodeElementDesc(static_cast<uint16_t>(pick_eid));
                    if (!desc.empty()) msg += ". " + desc;
                }
                return msg;
            }
            std::snprintf(buf, sizeof(buf), "Elements, %s, %s, pick item %u",
                          mode, DecodeCharName(cid).c_str(), static_cast<unsigned>(l2cur + 1u));
            return buf;
        }
        uint16_t eid = 0;
        if (cid < 45u && ecol < 8u && ReadCharGridElement(cid, ecol, lscroll + ic, eid)) {
            std::string ename = eid ? DecodeElementName(eid) : "Empty";
            std::snprintf(buf, sizeof(buf), "Elements, %s, %s, Level %u slot %u, %s",
                          mode, DecodeCharName(cid).c_str(), static_cast<unsigned>(ecol + 1u),
                          static_cast<unsigned>(lscroll + ic + 1u), ename.c_str());
            std::string msg = buf;
            if (include_desc && eid != 0) {
                std::string desc = DecodeElementDesc(eid);
                if (!desc.empty()) msg += ". " + desc;
            }
            return msg;
        }
        std::snprintf(buf, sizeof(buf), "Elements, %s", mode);
        return buf;
    }

    if (sub == 0x11u) {
        uint32_t cid = active_cid(g_map.camp_active_slot ? aslot : 0u);
        uint32_t eq_slot = ic < 5u ? ic : 0u;
        if (st == 1u) {
            uint32_t list_buf = g_map.camp_list_buf_ptr ? R32(g_map.camp_list_buf_ptr) : 0u;
            uint32_t idx = lscroll + l2cur;
            if (cid < 45u && g_map.char_records != 0 && IsRamAddr(list_buf + idx * 2u, 2)) {
                uint16_t entry = R16(list_buf + idx * 2u);
                bool is_remove = (entry & 0x4000u) != 0u;
                uint16_t cand_id = (!is_remove && g_map.owned_equip_ids != 0)
                                       ? R16(g_map.owned_equip_ids + (entry & 0x3FFFu) * 2u)
                                       : 0u;
                std::string label = is_remove ? "Remove" : DecodeEquipName(cand_id);
                uint32_t rec = g_map.char_records + cid * kCharRecordStride;
                uint16_t wpn = R16(rec + 0x20u);
                uint16_t arm = R16(rec + 0x22u);
                uint16_t acc[3] = {R16(rec + 0x24u), R16(rec + 0x26u), R16(rec + 0x28u)};
                EquipStats base_st, cand_st;
                std::string delta_str;
                if (ComputeEquipStats(cid, wpn, arm, acc, base_st)) {
                    uint16_t cwpn = eq_slot == 0u ? cand_id : wpn;
                    uint16_t carm = eq_slot == 1u ? cand_id : arm;
                    uint16_t cacc[3] = {acc[0], acc[1], acc[2]};
                    if (eq_slot >= 2u && eq_slot < 5u) cacc[eq_slot - 2u] = cand_id;
                    if (ComputeEquipStats(cid, cwpn, carm, cacc, cand_st)) {
                        delta_str = FormatEquipStatDelta(base_st, cand_st);
                    }
                }
                std::string msg = std::string("Equip, ") + kEquipSlotNames[eq_slot] + ", " + label;
                if (!delta_str.empty()) msg += ", " + delta_str;
                if (lcnt > 0u && idx < lcnt) {
                    std::snprintf(buf, sizeof(buf), ", %u of %u",
                                  static_cast<unsigned>(idx + 1u), static_cast<unsigned>(lcnt));
                    msg += buf;
                }
                return msg;
            }
            return std::string("Equip, ") + kEquipSlotNames[eq_slot] + ", list";
        }
        if (cid < 45u && g_map.char_records != 0) {
            uint32_t rec = g_map.char_records + cid * kCharRecordStride;
            uint16_t eq_id = IsRamAddr(rec + 0x2Au, 2) ? R16(rec + 0x20u + eq_slot * 2u) : 0u;
            std::snprintf(buf, sizeof(buf), "Equip screen, %s, %s, %s",
                          DecodeCharName(cid).c_str(), kEquipSlotNames[eq_slot],
                          DecodeEquipName(eq_id).c_str());
            return buf;
        }
        return "Equip screen";
    }

    if (sub == 0x15u) {
        uint32_t list_buf = g_map.camp_list_buf_ptr ? R32(g_map.camp_list_buf_ptr) : 0u;
        uint32_t key_ptr = g_map.camp_key_item_ptr ? R32(g_map.camp_key_item_ptr) : 0u;
        uint32_t count = g_map.camp_list_count ? R32(g_map.camp_list_count) : 0u;
        uint32_t idx = lscroll + ic;
        if (key_ptr != 0u && count > 0u && count <= 64u && IsRamAddr(key_ptr + idx * 2u, 2u)) {
            uint16_t kid = R16(key_ptr + idx * 2u);
            std::snprintf(buf, sizeof(buf), "Key items, %s, %u of %u",
                          kid == 0u ? "empty slot" : DecodeKeyItemName(kid).c_str(),
                          static_cast<unsigned>(idx + 1u), static_cast<unsigned>(count));
            return buf;
        }
        if (list_buf == 0u) {
            std::snprintf(buf, sizeof(buf), "Items screen, Key Items empty, slot %u",
                          static_cast<unsigned>(idx + 1u));
            return buf;
        }
        if (list_buf != 0u && IsRamAddr(list_buf + idx * 2u, 2)) {
            uint16_t entry = R16(list_buf + idx * 2u);
            if (entry != 0u) {
                std::snprintf(buf, sizeof(buf), "Items screen, %s, slot %u",
                              DecodeKeyItemName(entry & 0x3FFFu).c_str(),
                              static_cast<unsigned>(idx + 1u));
                return buf;
            }
            std::snprintf(buf, sizeof(buf), "Items screen, empty slot %u",
                          static_cast<unsigned>(idx + 1u));
            return buf;
        }
        return "Items screen";
    }

    if (top == 4u && sub == 0u && st == 0u && g_map.config_active != 0 &&
        R32(g_map.config_active) == 8u) {
        uint32_t row = ic < 8u ? ic : 0u;
        if (g_map.config_bits == 0) {
            std::snprintf(buf, sizeof(buf), "Configuration, %s, %u of 8",
                          kConfigRows[row], static_cast<unsigned>(row + 1u));
            return buf;
        }
        uint32_t bits = R32(g_map.config_bits) & 0xFFFFu;
        uint32_t mask = kConfigMasks[row];
        if (g_map.config_row_masks != 0) {
            uint32_t live = R32(g_map.config_row_masks + row * 4u);
            if (live != 0u) mask = live;
        }
        const char* val = (bits & mask) ? kConfigValues[row][1] : kConfigValues[row][0];
        std::snprintf(buf, sizeof(buf), "Configuration, %s, %s, %u of 8",
                      kConfigRows[row], val, static_cast<unsigned>(row + 1u));
        return buf;
    }

    if (top == 5) {
        if (st == 0x10u || st == 0x20u) {
            uint32_t blk = g_map.memcard_block ? R32(g_map.memcard_block) : 0u;
            return DescribeCardBlockLine(blk, st == 0x20u);
        }
        if (st == 1u) {
            if (g_map.camp_memcard_slot != 0) {
                uint32_t mcs = R32(g_map.camp_memcard_slot);
                if (mcs < 2u) {
                    std::snprintf(buf, sizeof(buf), "Memory card slot select, slot %u, %u of 2",
                                  static_cast<unsigned>(mcs + 1u), static_cast<unsigned>(mcs + 1u));
                    return buf;
                }
            }
            return "Memory card slot select";
        }
        if (st == 0x50u) return "Memory card status";
        std::snprintf(buf, sizeof(buf), "Save or Load, %s", sv == 0 ? "Save, 1 of 2" : "Load, 2 of 2");
        return buf;
    }

    if ((esub == 1u || top == 1u) && st == 2u) {
        std::snprintf(buf, sizeof(buf), "Elements, %s",
                      eact == 0 ? "Use, 1 of 2" : "Allocate, 2 of 2");
        return buf;
    }

    if (st == 1u) {
        uint32_t eff_sub = (esub > 0u && esub < 3u) ? esub : (top < 3u ? top : 0u);
        if (pcnt >= 1u && pcnt <= 3u && cc < pcnt) {
            uint32_t cid = active_cid(cc);
            if (cid < 45u && g_map.char_records != 0) {
                uint32_t rec = g_map.char_records + cid * kCharRecordStride;
                uint16_t hp = R16(rec + 0x16u);
                uint16_t mhp = R16(rec + 0xB8u);
                std::snprintf(buf, sizeof(buf), "%s, character select, %s, %u of %u HP, %u of %u",
                              kCampTopItems[eff_sub], DecodeCharName(cid).c_str(), hp, mhp,
                              static_cast<unsigned>(cc + 1u), static_cast<unsigned>(pcnt));
                return buf;
            }
        }
        if (eff_sub == 0u) return "Status, character select";
        std::snprintf(buf, sizeof(buf), "%s, character select", kCampTopItems[eff_sub]);
        return buf;
    }

    if (top == 0 && st == 0x10u) {
        uint32_t slot_hint = g_map.camp_active_slot ? aslot : cc;
        uint32_t cid = active_cid(slot_hint < 3u ? slot_hint : 0u);
        if (cid < 45u && g_map.char_records != 0) {
            uint32_t rec = g_map.char_records + cid * kCharRecordStride;
            if (IsRamAddr(rec + 0xBAu, 2)) {
                uint16_t hp = R16(rec + 0x16u);
                uint16_t mhp = R16(rec + 0xB8u);
                std::string wpn = DecodeEquipName(R16(rec + 0x20u));
                std::string arm = DecodeEquipName(R16(rec + 0x22u));
                uint16_t a1 = R16(rec + 0x24u), a2 = R16(rec + 0x26u), a3 = R16(rec + 0x28u);
                std::string acc_s;
                for (uint16_t a : {a1, a2, a3}) {
                    if (a == 0u) continue;
                    if (!acc_s.empty()) acc_s += ", ";
                    acc_s += DecodeEquipName(a);
                }
                if (acc_s.empty()) acc_s = "None";
                std::snprintf(buf, sizeof(buf),
                              "Status, character details: %s, %u of %u HP, STR %u, RES %u, ACC %u, AGI %u, MAG %u, M.RES %u, Weapon %s, Armor %s, Accessories %s",
                              DecodeCharName(cid).c_str(), hp, mhp,
                              R8(rec + 0x18u), R8(rec + 0x19u), R8(rec + 0x1Au),
                              R8(rec + 0x1Bu), R8(rec + 0x1Cu), R8(rec + 0x1Du),
                              wpn.c_str(), arm.c_str(), acc_s.c_str());
                return buf;
            }
        }
        return "Status, character details";
    }

    if (top < 6) {
        std::snprintf(buf, sizeof(buf), "%s, %u of 6", kCampTopItems[top], static_cast<unsigned>(top + 1));
        return buf;
    }
    return "Camp menu";
}

// Blacksmith forge row: the needed counts live in a u8[256][32] table
// behind 0x801E02B4, indexed by equip id then material id. Stock comes from
// the owned equip id/qty arrays, and the fee is computed the way the shop
// code at 0x801D9404 does: sum the counts, take the highest nonzero material
// id below 7 as the tier, unit fee is that tier's s16 base at item attr +8
// doubled (200 when tier 0), fee is unit fee times the summed counts.
std::string DescribeSmithForge(uint16_t eid) {
    if (g_map.shop_smith_recipe_ptr == 0 || g_map.owned_equip_ids == 0 || g_map.owned_equip_qty == 0) return {};
    if (eid >= 256u) return {};
    uint32_t rp = R32(g_map.shop_smith_recipe_ptr);
    uint32_t row = rp + static_cast<uint32_t>(eid) * 32u;
    if (rp == 0 || !IsRamAddr(row, 32u)) return {};
    std::string out;
    uint32_t total_need = 0;
    uint32_t tier_mat = 0;
    for (uint32_t m = 1; m < 32u; ++m) {
        uint8_t need = R8(row + m);
        if (need == 0) continue;
        total_need += need;
        if (m < 7u && m > tier_mat) tier_mat = m;
        uint32_t stock = 0;
        for (uint32_t i = 0; i < 384u; ++i) {
            uint32_t slot = g_map.owned_equip_ids + i * 2u;
            if (!IsRamAddr(slot, 2u)) break;
            if (R16(slot) == m) {
                if (IsRamAddr(g_map.owned_equip_qty + i, 1u)) stock = R8(g_map.owned_equip_qty + i);
                break;
            }
        }
        std::string mname = DecodeEquipName(static_cast<uint16_t>(m));
        if (mname.compare(0, 9, "Material ") == 0) mname.erase(0, 9);
        char part[96];
        std::snprintf(part, sizeof(part), "%s %u needed, %u in stock",
                      mname.c_str(),
                      static_cast<unsigned>(need), static_cast<unsigned>(stock));
        if (!out.empty()) out += ", ";
        out += part;
    }
    if (total_need == 0) return out;
    uint32_t unit_fee = 0;
    if (tier_mat == 0) {
        unit_fee = 200;
    } else if (g_map.shop_smith_attr_ptr != 0) {
        uint32_t ap = R32(g_map.shop_smith_attr_ptr);
        uint32_t a = ap + tier_mat * 12u + 8u;
        if (ap != 0 && IsRamAddr(a, 2u)) {
            int16_t base = RS16(a);
            if (base > 0) unit_fee = static_cast<uint32_t>(base) * 2u;
        }
    }
    if (unit_fee > 0) {
        char part[48];
        std::snprintf(part, sizeof(part), ", Fee %u gold", static_cast<unsigned>(unit_fee * total_need));
        out += part;
    }
    return out;
}

std::string DescribeShopState(bool include_desc = false) {
    char buf[320];
    bool is_elem = (g_map.shop_elem_active != 0 && R32(g_map.shop_elem_active) == 1u);
    bool is_smith = (!is_elem && g_map.shop_smith_active != 0 && R32(g_map.shop_smith_active) == 1u);

    if (is_elem) {
        uint32_t top = g_map.shop_elem_top ? R32(g_map.shop_elem_top) : 0u;
        uint32_t depth = g_map.shop_elem_depth ? R32(g_map.shop_elem_depth) : 0u;
        if (depth == 0u) {
            const char* lbl = top < 2u ? kShopElemTopItems[top] : "Option";
            std::snprintf(buf, sizeof(buf), "Element shop, %s, %u of 2",
                          lbl, static_cast<unsigned>(top < 2u ? top + 1u : 1u));
            return buf;
        }
        const char* mode_lbl = (depth == 2u) ? "Sell" : "Buy";
        uint32_t row = g_map.shop_cursor ? R32(g_map.shop_cursor) : 0u;
        uint32_t scr = g_map.shop_elem_scroll ? R32(g_map.shop_elem_scroll) : 0u;
        uint32_t idx = scr + row;
        uint32_t lptr = g_map.shop_elem_list_ptr ? R32(g_map.shop_elem_list_ptr) : 0u;
        if (IsRamAddr(lptr + idx * 2u, 2u)) {
            int16_t eid = RS16(lptr + idx * 2u);
            if (eid > 0) {
                std::string ename = DecodeElementName(static_cast<uint16_t>(eid));
                int32_t price = -1;
                uint32_t tbl = g_map.shop_elem_table_ptr ? R32(g_map.shop_elem_table_ptr) : 0u;
                if (IsRamAddr(tbl + static_cast<uint32_t>(eid) * 16u + 10u, 2u)) {
                    int16_t bp = RS16(tbl + static_cast<uint32_t>(eid) * 16u + 8u);
                    if (bp >= 0) price = (depth == 2u) ? (bp / 4) : bp;
                }
                std::string msg = std::string("Element shop, ") + mode_lbl + ", " + ename;
                if (price >= 0) {
                    std::snprintf(buf, sizeof(buf), ", %d gold", price);
                    msg += buf;
                }
                uint32_t conf = g_map.shop_elem_confirm ? R32(g_map.shop_elem_confirm) : 0u;
                if (conf == 1u || conf == 2u) {
                    uint32_t qty = g_map.shop_elem_qty ? R32(g_map.shop_elem_qty) : 0u;
                    if (conf == 2u && g_map.shop_elem_stock != 0 &&
                        R32(g_map.shop_elem_stock) == 0u) {
                        return std::string("Element shop, Sell quantity, ") + ename +
                               ", no stockpiled copies";
                    }
                    std::string qmsg = std::string("Element shop, ") +
                                       (conf == 1u ? "Buy" : "Sell") + " quantity, " + ename;
                    std::snprintf(buf, sizeof(buf), ", quantity %u", qty);
                    qmsg += buf;
                    if (price > 0 && qty > 0u) {
                        std::snprintf(buf, sizeof(buf), ", %d gold each, total %d gold",
                                      price, price * static_cast<int>(qty));
                        qmsg += buf;
                    }
                    return qmsg;
                }
                if (g_map.shop_elem_alloc_cnt != 0) {
                    uint32_t alloc = R32(g_map.shop_elem_alloc_cnt);
                    std::snprintf(buf, sizeof(buf), ", %u allocated", static_cast<unsigned>(alloc));
                    msg += buf;
                }
                if (g_map.shop_elem_stock != 0) {
                    uint32_t stock = R32(g_map.shop_elem_stock);
                    std::snprintf(buf, sizeof(buf), ", %u stockpiled", static_cast<unsigned>(stock));
                    msg += buf;
                }
                if (include_desc) {
                    std::string desc = DecodeElementDesc(static_cast<uint16_t>(eid));
                    if (!desc.empty()) msg += ". " + desc;
                }
                return msg;
            }
        }
        std::snprintf(buf, sizeof(buf), "Element shop, %s, slot %u",
                      mode_lbl, static_cast<unsigned>(idx + 1u));
        return buf;
    }

    if (is_smith) {
        uint32_t top = g_map.shop_smith_top ? R32(g_map.shop_smith_top) : 0u;
        uint32_t depth = g_map.shop_smith_depth ? R32(g_map.shop_smith_depth) : 0u;
        uint32_t cat = g_map.shop_smith_cat ? R32(g_map.shop_smith_cat) : 0u;
        const char* top_lbl = top < 3u ? kShopSmithTopItems[top] : "Option";
        const char* cat_lbl = cat < 3u ? kShopSmithCatItems[cat] : "Category";
        if (depth == 0u) {
            std::snprintf(buf, sizeof(buf), "Blacksmith, %s, %u of 3",
                          top_lbl, static_cast<unsigned>(top < 3u ? top + 1u : 1u));
            return buf;
        }
        if (depth < 16u) {
            std::snprintf(buf, sizeof(buf), "Blacksmith, %s, %s, %u of 3",
                          top_lbl, cat_lbl, static_cast<unsigned>(cat < 3u ? cat + 1u : 1u));
            return buf;
        }
        uint32_t row = g_map.shop_smith_cursor ? R32(g_map.shop_smith_cursor) : 0u;
        uint32_t scr = g_map.shop_smith_scroll ? R32(g_map.shop_smith_scroll) : 0u;
        uint32_t idx = scr + row;
        uint32_t lptr = g_map.shop_smith_list_ptr ? R32(g_map.shop_smith_list_ptr) : 0u;
        if (lptr == 0u) {
            std::snprintf(buf, sizeof(buf), "Blacksmith, %s, list unavailable", cat_lbl);
            return buf;
        }
        if (IsRamAddr(lptr + idx * 2u, 2u)) {
            int16_t eid = RS16(lptr + idx * 2u);
            if (eid > 0) {
                std::string name = DecodeEquipName(static_cast<uint16_t>(eid));
                if (top == 0u) {
                    std::string forge = DescribeSmithForge(static_cast<uint16_t>(eid));
                    if (!forge.empty()) {
                        return std::string("Blacksmith, ") + cat_lbl + ", " + name + ", " + forge;
                    }
                }
                std::snprintf(buf, sizeof(buf), "Blacksmith, %s, %s", cat_lbl, name.c_str());
                return buf;
            }
            std::snprintf(buf, sizeof(buf), "Blacksmith, %s, list empty", cat_lbl);
            return buf;
        }
        std::snprintf(buf, sizeof(buf), "Blacksmith, %s, slot %u",
                      cat_lbl, static_cast<unsigned>(idx + 1u));
        return buf;
    }

    return "Shop";
}

std::string DescribeNameEntryState() {
    if (g_map.name_mode == 0) return "Name Entry";
    uint32_t nm = R32(g_map.name_mode);
    std::string cur_name = ReadNameEntryBuffer();
    if (cur_name.empty()) cur_name = "blank";
    char buf[128];
    if (nm == 1u && g_map.name_side_cursor != 0) {
        uint32_t sc = R32(g_map.name_side_cursor);
        const char* item = sc < 3 ? kNameSideItems[sc] : "Option";
        std::snprintf(buf, sizeof(buf), "%s, %u of 3, name %s",
                      item, static_cast<unsigned>(sc < 3 ? sc + 1 : 1), cur_name.c_str());
        return buf;
    }
    if (g_map.name_grid_col != 0 && g_map.name_grid_row != 0) {
        uint32_t col = R32(g_map.name_grid_col);
        uint32_t row = R32(g_map.name_grid_row);
        char ch = (row < 7 && col < 10) ? kNameGrid[row][col] : 0;
        std::string cell = ch ? std::string(1, ch) : std::string("blank");
        std::snprintf(buf, sizeof(buf), "%s, row %u column %u, name %s",
                      cell.c_str(), static_cast<unsigned>(row + 1), static_cast<unsigned>(col + 1),
                      cur_name.c_str());
        std::string msg = buf;
        if (row == 6u) msg += ", Down again for Confirm";
        return msg;
    }
    return std::string("Name Entry, ") + cur_name;
}

std::string DescribeBattleMenu(bool include_desc = false, bool show_charge = false) {
    if (g_map.battle_phase == 0) return "Battle";
    uint8_t phase = R8(g_map.battle_phase);
    uint8_t mode = g_map.battle_cmd_mode ? R8(g_map.battle_cmd_mode) : 0;
    uint8_t cur = g_map.battle_cursor ? R8(g_map.battle_cursor) : 0;
    uint8_t act = g_map.battle_active_slot ? R8(g_map.battle_active_slot) : 0;
    uint8_t tgt = g_map.battle_target_slot ? R8(g_map.battle_target_slot) : 0;

    std::array<BattleEntitySnap, 6> ents;
    ReadBattleEntities(ents);
    std::string actor = (act < 3 && ents[act].valid) ? ents[act].label : "Party member";
    int chg_raw = -1, maxg_raw = 0;
    bool has_chg = ReadBattleCharge(act, chg_raw, maxg_raw);
    char buf[256];

    if (phase == 1) {
        const char* item = cur < 4 ? kBattleCmdItems[cur] : "Command";
        std::snprintf(buf, sizeof(buf), "%s, %s, %u of 4",
                      actor.c_str(), item, static_cast<unsigned>(cur < 4 ? cur + 1 : 1));
        std::string msg = buf;
        std::string turn = NextEnemyTurnClause(ents);
        if (!turn.empty()) msg += ", " + turn;
        return msg;
    }
    if (phase == 2 && mode == 0) {
        std::string target = (tgt < 6 && ents[tgt].valid) ? ents[tgt].label : "Target";
        if (tgt < 6 && ents[tgt].valid) {
            std::snprintf(buf, sizeof(buf), "Target %s, %u of %u",
                          target.c_str(), ents[tgt].hp, ents[tgt].max_hp);
        } else {
            std::snprintf(buf, sizeof(buf), "Target %s", target.c_str());
        }
        return buf;
    }
    if (phase == 2 && mode == 1) {
        uint8_t col = g_map.battle_elem_lv_col ? R8(g_map.battle_elem_lv_col) : 0;
        if (col >= 8u || cur < 5u) {
            std::string msg = actor + " Element menu";
            if (has_chg) {
                std::snprintf(buf, sizeof(buf), ", Charge %d of %d", chg_raw + 1, maxg_raw + 1);
                msg += buf;
            }
            return msg;
        }
        uint16_t eid = 0;
        bool is_used = false;
        std::string ename = CurrentBattleElementAtCursor(act, col, cur, &eid, &is_used);
        uint32_t row_disp = cur - 5u + 1u;
        std::snprintf(buf, sizeof(buf), "%s Level %u row %u, %s",
                      actor.c_str(), static_cast<unsigned>(col + 1),
                      static_cast<unsigned>(row_disp),
                      ename.empty() ? "Element" : ename.c_str());
        std::string msg = buf;
        if (eid != 0) {
            if (is_used) {
                msg += ", used";
            } else if (has_chg && static_cast<int>(col) > chg_raw) {
                std::snprintf(buf, sizeof(buf), ", needs level %u", static_cast<unsigned>(col + 1));
                msg += buf;
            }
        }
        if (show_charge && has_chg) {
            std::snprintf(buf, sizeof(buf), ", Charge %d of %d", chg_raw + 1, maxg_raw + 1);
            msg += buf;
        }
        if (include_desc && eid != 0) {
            std::string desc = DecodeElementDesc(eid);
            if (!desc.empty()) msg += ". " + desc;
        }
        return msg;
    }
    if (phase == 3 && mode == 0) {
        if (cur == 0 && g_map.battle_hit_lv1) {
            std::snprintf(buf, sizeof(buf), "Level 1, %u%%", R8(g_map.battle_hit_lv1));
        } else if (cur == 1 && g_map.battle_hit_lv2) {
            std::snprintf(buf, sizeof(buf), "Level 2, %u%%", R8(g_map.battle_hit_lv2));
        } else if (cur == 2 && g_map.battle_hit_lv3) {
            std::snprintf(buf, sizeof(buf), "Level 3, %u%%", R8(g_map.battle_hit_lv3));
        } else {
            std::snprintf(buf, sizeof(buf), "Element, 4 of 4");
        }
        return buf;
    }
    if (phase == 3 && mode == 1) {
        std::string target = (tgt < 6 && ents[tgt].valid) ? ents[tgt].label : "Target";
        std::snprintf(buf, sizeof(buf), "Cast on %s", target.c_str());
        return buf;
    }
    std::string rings = FormatFieldRings();
    return rings.empty() ? "Battle in progress" : rings;
}

void HandleNameEntryFrame() {
    if (g_map.name_mode == 0) return;
    uint32_t nm = R32(g_map.name_mode);
    std::string cur_name = ReadNameEntryBuffer();
    if (g_st.last_name_mode == 0xFFFFFFFFu) {
        g_st.last_name_mode = nm;
        g_st.last_name_side = g_map.name_side_cursor ? R32(g_map.name_side_cursor) : 0;
        g_st.last_grid_col = g_map.name_grid_col ? R32(g_map.name_grid_col) : 0;
        g_st.last_grid_row = g_map.name_grid_row ? R32(g_map.name_grid_row) : 0;
        g_st.last_name_text = cur_name;
        Say(DescribeNameEntryState().c_str(), "menu", Priority::Normal);
        return;
    }
    if (!cur_name.empty() && cur_name != g_st.last_name_text) {
        std::string msg = "Name " + cur_name;
        g_st.last_name_text = cur_name;
        Say(msg.c_str(), "menu", Priority::Normal);
    }
    if (nm != g_st.last_name_mode) {
        g_st.last_name_mode = nm;
        g_st.last_name_side = g_map.name_side_cursor ? R32(g_map.name_side_cursor) : 0;
        g_st.last_grid_col = g_map.name_grid_col ? R32(g_map.name_grid_col) : 0;
        g_st.last_grid_row = g_map.name_grid_row ? R32(g_map.name_grid_row) : 0;
        Say(DescribeNameEntryState().c_str(), "menu", Priority::Normal);
        return;
    }
    if (nm == 1u && g_map.name_side_cursor != 0) {
        uint32_t sc = R32(g_map.name_side_cursor);
        if (sc != g_st.last_name_side && sc < 3) {
            g_st.last_name_side = sc;
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%s, %u of 3",
                          kNameSideItems[sc], static_cast<unsigned>(sc + 1));
            Say(buf, "menu", Priority::Normal);
        }
    } else if (nm == 0u && g_map.name_grid_col != 0 && g_map.name_grid_row != 0) {
        uint32_t col = R32(g_map.name_grid_col);
        uint32_t row = R32(g_map.name_grid_row);
        if (col != g_st.last_grid_col || row != g_st.last_grid_row) {
            g_st.last_grid_col = col;
            g_st.last_grid_row = row;
            if (row < 7 && col < 10) {
                char ch = kNameGrid[row][col];
                std::string msg = ch != 0 ? std::string(1, ch) : std::string("blank");
                if (row == 6u) msg += ", Down again for Confirm";
                Say(msg.c_str(), "menu", Priority::Normal);
            }
        }
    }
}

void HandleCampFrame() {
    uint32_t top = g_map.camp_top_cursor ? R32(g_map.camp_top_cursor) : 0;
    uint32_t sub = g_map.camp_sub_screen ? R32(g_map.camp_sub_screen) : 0;
    uint32_t st = g_map.camp_status_state ? R32(g_map.camp_status_state) : 0;
    uint32_t et = g_map.camp_elem_tab ? R32(g_map.camp_elem_tab) : 0;
    uint32_t sv = g_map.camp_save_cursor ? R32(g_map.camp_save_cursor) : 0;
    uint32_t ic = g_map.camp_items_cursor ? R32(g_map.camp_items_cursor) : 0;
    uint32_t cc = g_map.camp_char_cursor ? R32(g_map.camp_char_cursor) : 0;
    uint32_t pcnt = g_map.camp_party_count ? R32(g_map.camp_party_count) : 0;
    uint32_t eact = g_map.camp_elem_action ? R32(g_map.camp_elem_action) : 0;
    uint32_t esub = g_map.camp_entered_sub ? R32(g_map.camp_entered_sub) : 0;
    uint32_t aslot = g_map.camp_active_slot ? R32(g_map.camp_active_slot) : 0;
    uint32_t lscroll = g_map.camp_list_scroll ? R32(g_map.camp_list_scroll) : 0;
    uint32_t l2cur = g_map.camp_list2_cursor ? R32(g_map.camp_list2_cursor) : 0;
    uint32_t ecol = g_map.camp_elem_grid_col ? R32(g_map.camp_elem_grid_col) : 0;
    uint32_t lbuf = g_map.camp_list_buf_ptr ? R32(g_map.camp_list_buf_ptr) : 0;

    bool in_grid = (sub == 0x0Du || sub == 0x0Fu);
    bool in_list = (sub == 0x15u || sub == 0x11u || in_grid);
    bool in_config = (top == 4u && sub == 0u && st == 0u && g_map.config_active != 0 &&
                       R32(g_map.config_active) == 8u);
    uint32_t cfg = (in_config && g_map.config_bits != 0) ? (R32(g_map.config_bits) & 0xFFFFu) : 0u;
    uint32_t blk = ((top == 5u && (st == 0x10u || st == 0x20u)) && g_map.memcard_block != 0)
                       ? R32(g_map.memcard_block)
                       : 0u;
    uint32_t eff_sv = (top == 5u) ? sv : 0u;
    uint32_t eff_ic = (in_list || in_config) ? ic : 0u;
    uint32_t eff_cc = (st == 1u && sub == 0u && top != 5u && pcnt > 0u) ? cc : 0u;
    uint32_t eff_eact = ((esub == 1u || top == 1u) && st == 2u && sub == 0u) ? eact : 0u;
    uint32_t eff_esub = (st == 1u || st == 2u) ? esub : 0u;
    uint32_t eff_aslot = (in_grid || sub == 0x11u || st == 0x10u) ? aslot : 0u;
    uint32_t eff_lscroll = (in_grid || (sub == 0x11u && st == 1u) || sub == 0x15u) ? lscroll : 0u;
    uint32_t eff_l2cur = ((sub == 0x11u || sub == 0x0Fu) && st == 1u) ? l2cur : 0u;
    uint32_t eff_ecol = in_grid ? ecol : 0u;
    uint32_t eff_lbuf = (sub == 0x15u || (sub == 0x11u && st == 1u)) ? lbuf : 0u;
    uint32_t mcs = (g_map.camp_memcard_slot != 0) ? R32(g_map.camp_memcard_slot) : 0u;
    uint32_t eff_mc = (top == 5u && st == 1u) ? mcs : 0u;

    if (top == g_st.raw_camp_top && sub == g_st.raw_camp_sub &&
        st == g_st.raw_camp_status && et == g_st.raw_camp_elem_tab &&
        eff_sv == g_st.raw_camp_save_cur && eff_ic == g_st.raw_camp_items_cur &&
        eff_cc == g_st.raw_camp_char_cur && eff_eact == g_st.raw_camp_elem_act &&
        eff_esub == g_st.raw_camp_entered && eff_aslot == g_st.raw_camp_active_slot &&
        eff_lscroll == g_st.raw_camp_list_scroll && eff_l2cur == g_st.raw_camp_list2_cur &&
        eff_ecol == g_st.raw_camp_elem_col && eff_lbuf == g_st.raw_camp_list_buf &&
        eff_mc == g_st.raw_camp_mc_slot && cfg == g_st.raw_camp_config &&
        blk == g_st.raw_camp_block) {
        ++g_st.camp_streak;
    } else {
        g_st.raw_camp_top = top;
        g_st.raw_camp_sub = sub;
        g_st.raw_camp_status = st;
        g_st.raw_camp_elem_tab = et;
        g_st.raw_camp_save_cur = eff_sv;
        g_st.raw_camp_items_cur = eff_ic;
        g_st.raw_camp_char_cur = eff_cc;
        g_st.raw_camp_elem_act = eff_eact;
        g_st.raw_camp_entered = eff_esub;
        g_st.raw_camp_active_slot = eff_aslot;
        g_st.raw_camp_list_scroll = eff_lscroll;
        g_st.raw_camp_list2_cur = eff_l2cur;
        g_st.raw_camp_elem_col = eff_ecol;
        g_st.raw_camp_list_buf = eff_lbuf;
        g_st.raw_camp_mc_slot = eff_mc;
        g_st.raw_camp_config = cfg;
        g_st.raw_camp_block = blk;
        g_st.camp_streak = 1;
    }
    uint32_t required_streak = kCampDebounceFrames;
    if (sub == 0u && st == 0u && top == g_st.last_camp_top &&
        g_st.last_camp_sub != 0u && top != 5u) {
        required_streak = kCampSubExitDebounceFrames;
    }
    if (g_st.camp_streak < required_streak) {
        return;
    }

    uint32_t prev_top = g_st.last_camp_top;
    uint32_t prev_sub = g_st.last_camp_sub;
    bool changed = (top != g_st.last_camp_top || sub != g_st.last_camp_sub ||
                    st != g_st.last_camp_status || et != g_st.last_camp_elem_tab ||
                    eff_sv != g_st.last_camp_save_cur || eff_ic != g_st.last_camp_items_cur ||
                    eff_cc != g_st.last_camp_char_cur || eff_eact != g_st.last_camp_elem_act ||
                    eff_esub != g_st.last_camp_entered || eff_aslot != g_st.last_camp_active_slot ||
                    eff_lscroll != g_st.last_camp_list_scroll || eff_l2cur != g_st.last_camp_list2_cur ||
                    eff_ecol != g_st.last_camp_elem_col || eff_lbuf != g_st.last_camp_list_buf ||
                    eff_mc != g_st.last_camp_mc_slot || cfg != g_st.last_camp_config ||
                    blk != g_st.last_camp_block);

    g_st.last_camp_top = top;
    g_st.last_camp_sub = sub;
    g_st.last_camp_status = st;
    g_st.last_camp_elem_tab = et;
    g_st.last_camp_save_cur = eff_sv;
    g_st.last_camp_items_cur = eff_ic;
    g_st.last_camp_char_cur = eff_cc;
    g_st.last_camp_elem_act = eff_eact;
    g_st.last_camp_entered = eff_esub;
    g_st.last_camp_active_slot = eff_aslot;
    g_st.last_camp_list_scroll = eff_lscroll;
    g_st.last_camp_list2_cur = eff_l2cur;
    g_st.last_camp_elem_col = eff_ecol;
    g_st.last_camp_list_buf = eff_lbuf;
    g_st.last_camp_mc_slot = eff_mc;
    g_st.last_camp_config = cfg;
    g_st.last_camp_block = blk;

    if (changed) {
        Say(DescribeCampState().c_str(), "menu", Priority::Normal);
    }
}

void HandleTitleMenuFrame() {
    uint32_t cur = g_map.title_cursor ? R32(g_map.title_cursor) : 0u;
    if (cur > 1u) cur = 0u;
    if (cur == g_st.last_title_menu_cursor) return;
    g_st.last_title_menu_cursor = cur;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Title menu, %s, %u of 2", cur == 0u ? "New Game" : "Continue",
                  static_cast<unsigned>(cur + 1u));
    Say(buf, "menu", Priority::Normal);
}

void HandleTitleCardFrame(bool blocks) {
    uint32_t slot = g_map.camp_memcard_slot ? R32(g_map.camp_memcard_slot) : 0u;
    uint32_t blk = g_map.memcard_block ? R32(g_map.memcard_block) : 0u;
    uint32_t raw = blocks ? blk : slot;
    uint32_t& raw_ref = blocks ? g_st.raw_title_block : g_st.raw_title_slot;
    uint32_t& last_ref = blocks ? g_st.last_title_block : g_st.last_title_slot;
    if (raw == raw_ref) {
        ++g_st.title_card_streak;
    } else {
        raw_ref = raw;
        g_st.title_card_streak = 1;
    }
    if (g_st.title_card_streak < kCampDebounceFrames) return;
    if (raw == last_ref) return;
    last_ref = raw;
    if (blocks) {
        Say(DescribeCardBlockLine(raw, true).c_str(), "menu", Priority::Normal);
    } else {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "Memory card slot select, slot %u, %u of 2",
                      static_cast<unsigned>(raw < 2u ? raw + 1u : 1u),
                      static_cast<unsigned>(raw < 2u ? raw + 1u : 1u));
        Say(buf, "menu", Priority::Normal);
    }
}

void HandleShopFrame() {
    uint32_t kind = 0;
    if (g_map.shop_elem_active && R32(g_map.shop_elem_active) == 1u) kind = 1u;
    else if (g_map.shop_smith_active && R32(g_map.shop_smith_active) == 1u) kind = 2u;
    if (kind == 0u) return;

    uint32_t top = (kind == 1u)
                       ? (g_map.shop_elem_top ? R32(g_map.shop_elem_top) : 0u)
                       : (g_map.shop_smith_top ? R32(g_map.shop_smith_top) : 0u);
    uint32_t depth = (kind == 1u)
                         ? (g_map.shop_elem_depth ? R32(g_map.shop_elem_depth) : 0u)
                         : (g_map.shop_smith_depth ? R32(g_map.shop_smith_depth) : 0u);
    uint32_t cat = (kind == 2u && g_map.shop_smith_cat) ? R32(g_map.shop_smith_cat) : 0u;
    uint32_t row = (kind == 1u)
                       ? ((depth > 0u && g_map.shop_cursor) ? R32(g_map.shop_cursor) : 0u)
                       : ((depth >= 16u && g_map.shop_smith_cursor) ? R32(g_map.shop_smith_cursor) : 0u);
    uint32_t scr = (kind == 1u)
                       ? ((depth > 0u && g_map.shop_elem_scroll) ? R32(g_map.shop_elem_scroll) : 0u)
                       : ((depth >= 16u && g_map.shop_smith_scroll) ? R32(g_map.shop_smith_scroll) : 0u);
    uint32_t lptr = (kind == 1u)
                        ? ((depth > 0u && g_map.shop_elem_list_ptr) ? R32(g_map.shop_elem_list_ptr) : 0u)
                        : ((depth >= 16u && g_map.shop_smith_list_ptr) ? R32(g_map.shop_smith_list_ptr) : 0u);
    uint32_t qty = (kind == 1u && g_map.shop_elem_qty) ? R32(g_map.shop_elem_qty) : 0u;
    uint32_t conf = (kind == 1u && g_map.shop_elem_confirm) ? R32(g_map.shop_elem_confirm) : 0u;

    if (kind == 1u && depth > 0u && (conf == 1u || conf == 2u)) {
        uint32_t idx = scr + row;
        if (IsRamAddr(lptr + idx * 2u, 2u)) {
            int16_t eid = RS16(lptr + idx * 2u);
            if (eid > 0) {
                auto& pp = g_st.pending_purchase;
                pp.valid = true;
                pp.buy = (conf == 1u);
                pp.qty = qty;
                pp.name = DecodeElementName(static_cast<uint16_t>(eid));
                pp.unit = -1;
                uint32_t tbl = g_map.shop_elem_table_ptr ? R32(g_map.shop_elem_table_ptr) : 0u;
                if (IsRamAddr(tbl + static_cast<uint32_t>(eid) * 16u + 10u, 2u)) {
                    int16_t bp = RS16(tbl + static_cast<uint32_t>(eid) * 16u + 8u);
                    if (bp >= 0) pp.unit = (conf == 2u) ? (bp / 4) : bp;
                }
            }
        }
    }

    if (kind == g_st.raw_shop_kind && top == g_st.raw_shop_top && depth == g_st.raw_shop_depth &&
        cat == g_st.raw_shop_cat && row == g_st.raw_shop_row && scr == g_st.raw_shop_scr &&
        lptr == g_st.raw_shop_list && qty == g_st.raw_shop_qty && conf == g_st.raw_shop_confirm) {
        ++g_st.shop_streak;
    } else {
        g_st.raw_shop_kind = kind;
        g_st.raw_shop_top = top;
        g_st.raw_shop_depth = depth;
        g_st.raw_shop_cat = cat;
        g_st.raw_shop_row = row;
        g_st.raw_shop_scr = scr;
        g_st.raw_shop_list = lptr;
        g_st.raw_shop_qty = qty;
        g_st.raw_shop_confirm = conf;
        g_st.shop_streak = 1;
    }
    if (g_st.shop_streak < kCampDebounceFrames) return;

    bool changed = (kind != g_st.last_shop_kind || top != g_st.last_shop_top ||
                    depth != g_st.last_shop_depth || cat != g_st.last_shop_cat ||
                    row != g_st.last_shop_row || scr != g_st.last_shop_scr ||
                    lptr != g_st.last_shop_list || qty != g_st.last_shop_qty ||
                    conf != g_st.last_shop_confirm);
    g_st.last_shop_kind = kind;
    g_st.last_shop_top = top;
    g_st.last_shop_depth = depth;
    g_st.last_shop_cat = cat;
    g_st.last_shop_row = row;
    g_st.last_shop_scr = scr;
    g_st.last_shop_list = lptr;
    g_st.last_shop_qty = qty;
    g_st.last_shop_confirm = conf;

    bool purchase_spoke = false;
    uint32_t gold = g_map.gold ? R32(g_map.gold) : 0u;
    uint32_t prev_gold = g_st.last_shop_gold;
    bool gold_moved = g_st.shop_gold_init && gold != prev_gold;
    g_st.last_shop_gold = gold;
    g_st.shop_gold_init = true;
    if (gold_moved && g_st.pending_purchase.valid) {
        auto& pp = g_st.pending_purchase;
        char buf[192];
        if (pp.buy && gold < prev_gold) {
            std::snprintf(buf, sizeof(buf), "Bought %s, %u, %d gold, %u gold left",
                          pp.name.c_str(), pp.qty, pp.unit, gold);
            Say(buf, "menu", Priority::Normal);
            purchase_spoke = true;
        } else if (!pp.buy && gold > prev_gold) {
            std::snprintf(buf, sizeof(buf), "Sold %s, %u, %u gold, %u gold total",
                          pp.name.c_str(), pp.qty, gold - prev_gold, gold);
            Say(buf, "menu", Priority::Normal);
            purchase_spoke = true;
        }
        pp.valid = false;
    }
    if (conf == 0u && !gold_moved) g_st.pending_purchase.valid = false;

    if (changed && !purchase_spoke) {
        Say(DescribeShopState().c_str(), "menu", Priority::Normal);
    }
}

void UpdateFieldDialogueAndChoices() {
    uint32_t cur = 0, cnt = 0;
    std::string choice_lbl;
    if (ReadDialogueChoice(cur, cnt, choice_lbl)) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "%s, %u of %u",
                      choice_lbl.c_str(), static_cast<unsigned>(cur + 1u),
                      static_cast<unsigned>(cnt));
        g_st.active_dlg_full = buf;
        if (!g_st.dlg_choice_active || cur != g_st.last_dlg_choice_cur ||
            cnt != g_st.last_dlg_choice_cnt || buf != g_st.last_dlg_choice_text) {
            g_st.dlg_choice_active = true;
            g_st.last_dlg_choice_cur = cur;
            g_st.last_dlg_choice_cnt = cnt;
            g_st.last_dlg_choice_text = buf;
            Say(buf, "menu", Priority::Normal);
        }
        return;
    }

    g_st.dlg_choice_active = false;
    g_st.last_dlg_choice_cur = 0xFFFFFFFFu;
    g_st.last_dlg_choice_cnt = 0;
    g_st.last_dlg_choice_text.clear();

    std::string speaker, text;
    uint32_t p0 = 0, end = 0;
    if (ReadActiveDialogue(speaker, text, p0, end)) {
        g_st.active_dlg_full = speaker.empty() ? text : (speaker + ": " + text);
        bool is_scroll_tail = (end == g_st.last_dlg_end && text.size() <= 3);
        if ((p0 != g_st.last_dlg_p0 || text != g_st.last_dlg_spoken) && !is_scroll_tail) {
            g_st.last_dlg_p0 = p0;
            g_st.last_dlg_end = end;
            g_st.last_dlg_spoken = text;
            Say(g_st.active_dlg_full.c_str(), "dialogue", Priority::Normal);
        }
    } else {
        g_st.active_dlg_full.clear();
        g_st.last_dlg_p0 = 0;
    }
}

void UpdateFieldInteractionCue();

void HandleFieldFrame() {
    if (g_map.room_id != 0) {
        uint16_t room = R16(g_map.room_id);
        uint16_t area = g_map.area_id ? R16(g_map.area_id) : 0;
        if (room != 0 && (room != g_st.last_room || area != g_st.last_area)) {
            g_st.last_room = room;
            g_st.last_area = area;
            const char* rname = KnownRoomName(room);
            char buf[224];
            if (rname && area != 0) {
                std::snprintf(buf, sizeof(buf), "%s, area %u",
                              rname, static_cast<unsigned>(area));
            } else if (rname) {
                std::snprintf(buf, sizeof(buf), "%s", rname);
            } else if (area != 0) {
                std::snprintf(buf, sizeof(buf), "Room %u, area %u",
                              static_cast<unsigned>(room), static_cast<unsigned>(area));
            } else {
                std::snprintf(buf, sizeof(buf), "Room %u", static_cast<unsigned>(room));
            }
            Say(buf, "room", Priority::Low);
        }
    } else if (g_map.area_id != 0) {
        uint16_t area = R16(g_map.area_id);
        if (area != 0 && area != g_st.last_area) {
            g_st.last_area = area;
            char buf[48];
            std::snprintf(buf, sizeof(buf), "Area %u", static_cast<unsigned>(area));
            Say(buf, "room", Priority::Low);
        }
    }

    // Field interaction cue: the game begins to talk at about 120 units when the
    // player faces the target (measured: 116 units talks, 126 does not), so cue the
    // nearest active actor inside that radius and in front, once per approach.
    uint32_t open_w = 0;
    if (!IsDialogueWindowOpen(open_w)) {
        UpdateFieldInteractionCue();
    } else {
        g_st.field_cue_actor = -1;
        g_st.field_still_frames = 0;
    }

    UpdateFieldDialogueAndChoices();
}

void RememberDestination(const std::string& name, int16_t x, int16_t z, uint16_t world) {
    if (name.empty()) return;
    for (auto& d : g_st.wm_destinations) {
        if (d.name == name && d.world == world) {
            d.x = x;
            d.z = z;
            return;
        }
    }
    if (g_st.wm_destinations.size() >= 24u) g_st.wm_destinations.erase(g_st.wm_destinations.begin());
    g_st.wm_destinations.push_back({name, x, z, world});
}

// World-map compass: heading 0 is East, 0x400 South, so north is -Z and east +X.
const char* Compass8(double dx, double dz) {
    static const char* kNames[8] = {"east", "northeast", "north", "northwest",
                                    "west", "southwest", "south", "southeast"};
    double deg = std::atan2(-dz, dx) * 180.0 / 3.14159265358979323846;
    while (deg < 0.0) deg += 360.0;
    int idx = static_cast<int>((deg + 22.5) / 45.0) % 8;
    return kNames[idx];
}

void HandleWorldMapFrame() {
    std::string banner;
    if (ReadWorldMapBanner(banner)) {
        g_st.wm_banner_clear_streak = 0;
        if (banner != g_st.last_wm_banner) {
            g_st.last_wm_banner = banner;
            Say(banner.c_str(), "location", Priority::Normal);
        }
        // Remember where this banner appeared. The player is standing in the
        // trigger radius, close enough for Guide to point back to it.
        if (g_map.actor_array_ptr != 0) {
            uint32_t ab = R32(g_map.actor_array_ptr);
            if (IsRamAddr(ab + kFieldActorStride * 2u, 2u)) {
                uint32_t p = ab + kFieldActorStride;
                RememberDestination(banner, RS16(p + 0x3Eu), RS16(p + 0x46u),
                                    R16(g_map.world_map_mode));
            }
        }
    } else if (!g_st.last_wm_banner.empty()) {
        ++g_st.wm_banner_clear_streak;
        if (g_st.wm_banner_clear_streak >= kDebounceFrames) {
            g_st.last_wm_banner.clear();
        }
    }
    UpdateFieldDialogueAndChoices();
}

// Remember the player's final selection so the damage line can name who acted and with what.
// Phase 2 mode 0 = target choice, phase 3 mode 0 = attack level, phase 2 mode 1 = element
// grid, phase 3 mode 1 = element target.
void UpdatePendingAction(uint8_t phase, uint8_t mode, uint8_t cur, uint8_t act, uint8_t tgt,
                         uint8_t col) {
    auto& p = g_st.pending_action;
    bool new_entry = (phase != p.last_phase || mode != p.last_mode);
    p.last_phase = phase;
    p.last_mode = mode;
    auto reselect = [&](uint8_t kind, uint8_t level, uint16_t elem, const std::string& name,
                        uint8_t target) {
        bool differs = !p.valid || p.actor != act || p.target != target || p.kind != kind ||
                       p.level != level || (elem != 0u && p.elem != elem);
        p.valid = true;
        p.actor = act;
        p.target = target;
        p.kind = kind;
        p.level = level;
        if (differs) {
            if (elem != 0u) {
                p.elem = elem;
                p.elem_name = name;
            }
            // A cursor move inside the open menu must not re-arm an action that is already
            // resolving; only entering the menu again starts a new one.
            if (new_entry) p.announced = false;
        }
    };
    if (phase == 2u && mode == 0u) {
        reselect(0u, 0u, 0u, std::string(), tgt);
    } else if (phase == 3u && mode == 0u) {
        if (cur < 3u) {
            reselect(0u, static_cast<uint8_t>(cur + 1u), 0u, std::string(), tgt);
        } else {
            reselect(1u, 0u, 0u, std::string(), tgt);  // "Element" entry; id kept from the grid
        }
    } else if (phase == 2u && mode == 1u) {
        uint16_t eid = 0;
        bool used = false;
        std::string name = CurrentBattleElementAtCursor(act, col, cur, &eid, &used);
        if (eid != 0u) reselect(1u, 0u, eid, name, p.target);
    } else if (phase == 3u && mode == 1u) {
        reselect(1u, 0u, 0u, std::string(), tgt);
    }
}

// Name the attacker only when exactly one enemy is standing; otherwise say "An enemy".
std::string SoleLivingFoe(const std::array<BattleEntitySnap, 6>& ents) {
    std::string only;
    int count = 0;
    for (int i = 3; i < 6; ++i) {
        if (!ents[i].valid || ents[i].hp == 0u) continue;
        ++count;
        only = ents[i].label;
    }
    return count == 1 ? only : std::string();
}

void HandleBattleFrame() {
    // Track HP deltas & CueSnapshot hit pulses across entities 0..5.
    std::array<BattleEntitySnap, 6> ents;
    ReadBattleEntities(ents);

    uint8_t phase = g_map.battle_phase ? R8(g_map.battle_phase) : 0;
    uint8_t mode = g_map.battle_cmd_mode ? R8(g_map.battle_cmd_mode) : 0;
    uint8_t cur = g_map.battle_cursor ? R8(g_map.battle_cursor) : 0;
    uint8_t act = g_map.battle_active_slot ? R8(g_map.battle_active_slot) : 0;
    uint8_t tgt = g_map.battle_target_slot ? R8(g_map.battle_target_slot) : 0;
    uint8_t col = g_map.battle_elem_lv_col ? R8(g_map.battle_elem_lv_col) : 0;

    UpdatePendingAction(phase, mode, cur, act, tgt, col);
    auto& pend = g_st.pending_action;
    if (g_st.combat_quiet_frames > 0) --g_st.combat_quiet_frames;

    // Latch the enemy whose action points just reached zero, or reset from
    // zero at the start of its next countdown. Both edges name the actor for
    // the animation that follows, which is how an ally hit gets its attacker
    // even when several foes are standing.
    for (int i = 3; i < 6; ++i) {
        if (!ents[i].valid || ents[i].is_ally) {
            g_st.last_enemy_ap[i] = -1;
            continue;
        }
        int prev = g_st.last_enemy_ap[i];
        int now = ents[i].ap;
        if (prev >= 0 && ((prev > 0 && now <= 0) || (prev <= 0 && now > 0))) {
            g_st.acting_enemy = i;
            g_st.acting_enemy_frames = 420;
        }
        g_st.last_enemy_ap[i] = now;
    }
    if (g_st.acting_enemy_frames > 0) --g_st.acting_enemy_frames;
    else g_st.acting_enemy = -1;

    for (int i = 0; i < 6; ++i) {
        if (!ents[i].valid || !g_st.last_entities[i].valid) continue;
        if (ents[i].max_hp != g_st.last_entities[i].max_hp ||
            ents[i].label != g_st.last_entities[i].label) {
            continue;
        }
        if (ents[i].hp < g_st.last_entities[i].hp) {
            uint16_t dmg = static_cast<uint16_t>(g_st.last_entities[i].hp - ents[i].hp);
            std::string line;
            if (pend.valid && !pend.announced && pend.target == i && pend.actor < 3u &&
                (pend.kind == 0u || (pend.kind == 1u && !pend.elem_name.empty()))) {
                std::string actor = ents[pend.actor].valid ? ents[pend.actor].label : "Party member";
                char head[192];
                if (pend.kind == 0u) {
                    std::snprintf(head, sizeof(head), "%s attacks %s",
                                  actor.c_str(), ents[i].label.c_str());
                } else {
                    std::snprintf(head, sizeof(head), "%s casts %s on %s",
                                  actor.c_str(), pend.elem_name.c_str(), ents[i].label.c_str());
                }
                line = head;
                pend.announced = true;
            } else if (ents[i].is_ally) {
                std::string foe = SoleLivingFoe(ents);
                if (foe.empty() && g_st.acting_enemy >= 3 && ents[g_st.acting_enemy].valid &&
                    ents[g_st.acting_enemy].hp > 0) {
                    foe = ents[g_st.acting_enemy].label;
                }
                char head[128];
                if (!foe.empty()) {
                    std::snprintf(head, sizeof(head), "%s attacks %s", foe.c_str(),
                                  ents[i].label.c_str());
                } else {
                    std::snprintf(head, sizeof(head), "An enemy attacks %s",
                                  ents[i].label.c_str());
                }
                line = head;
            }
            char tail[96];
            if (!line.empty()) {
                if (ents[i].hp == 0) {
                    line += ", defeated";
                } else {
                    std::snprintf(tail, sizeof(tail), ", %u damage, %u left", dmg, ents[i].hp);
                    line += tail;
                }
            } else {
                char buf[96];
                if (ents[i].hp == 0) {
                    std::snprintf(buf, sizeof(buf), "%s defeated", ents[i].label.c_str());
                } else {
                    std::snprintf(buf, sizeof(buf), "%s took %u, %u left",
                                  ents[i].label.c_str(), dmg, ents[i].hp);
                }
                line = buf;
            }
            Say(line.c_str(), "combat", Priority::Normal);
            g_st.combat_quiet_frames = kCombatQuietFrames;
            if (ents[i].is_ally) {
                g_st.own_beep_frames = kHitCueHoldFrames;
                g_st.own_beep_hz = PitchForHp(ents[i].hp, ents[i].max_hp);
            } else {
                g_st.foe_beep_frames = kHitCueHoldFrames;
                g_st.foe_beep_hz = PitchForHp(ents[i].hp, ents[i].max_hp);
            }
        } else if (ents[i].hp > g_st.last_entities[i].hp && ents[i].is_ally) {
            uint16_t gain = static_cast<uint16_t>(ents[i].hp - g_st.last_entities[i].hp);
            char buf[192];
            if (pend.valid && !pend.announced && pend.target == i && pend.kind == 1u &&
                !pend.elem_name.empty()) {
                std::snprintf(buf, sizeof(buf), "%s restores %u to %s, %u of %u",
                              pend.elem_name.c_str(), gain, ents[i].label.c_str(),
                              ents[i].hp, ents[i].max_hp);
                pend.announced = true;
            } else {
                std::snprintf(buf, sizeof(buf), "%s recovers %u, %u of %u",
                              ents[i].label.c_str(), gain, ents[i].hp, ents[i].max_hp);
            }
            Say(buf, "combat", Priority::Normal);
            g_st.combat_quiet_frames = kCombatQuietFrames;
        }
    }

    // Announce a status the moment it lands. The buff and ailment elements
    // each set one measured bit; Darkness has no confirmed sample yet and
    // stays silent.
    for (int i = 0; i < 6; ++i) {
        if (!ents[i].valid || !g_st.last_entities[i].valid) continue;
        uint64_t added = ents[i].status & ~g_st.last_entities[i].status;
        if (added == 0) continue;
        std::string names = StatusNameList(added);
        if (names.empty()) continue;
        char line[224];
        std::snprintf(line, sizeof(line), "%s: %s", ents[i].label.c_str(), names.c_str());
        Say(line, "combat", Priority::Normal);
    }
    g_st.last_entities = ents;

    // Track Field Effect 3-ring shifts.
    if (g_map.battle_field_rings != 0) {
        std::array<uint16_t, 3> rings = {
            R16(g_map.battle_field_rings + 0u),
            R16(g_map.battle_field_rings + 2u),
            R16(g_map.battle_field_rings + 4u),
        };
        if (rings[0] < 6 && rings[1] < 6 && rings[2] < 6) {
            if (!g_st.rings_init) {
                g_st.last_rings = rings;
                g_st.rings_init = true;
            } else if (rings != g_st.last_rings) {
                g_st.last_rings = rings;
                Say(FormatFieldRings().c_str(), "field_effect", Priority::Normal);
            }
        }
    }

    // Track battle menus and cursors.
    if (phase == 2 && mode == 1 && (col >= 8u || cur < 5u)) {
        return;
    }

    bool entering_elem = (g_st.last_b_phase != 2 || g_st.last_b_cmd_mode != 1) && (phase == 2 && mode == 1);
    bool menu_changed = false;
    if (phase == 1 && (g_st.last_b_phase != 1 || act != g_st.last_b_act || cur != g_st.last_b_cur)) {
        menu_changed = true;
    } else if (phase == 2 && mode == 0 && (g_st.last_b_phase != 2 || g_st.last_b_cmd_mode != 0 || tgt != g_st.last_b_tgt)) {
        menu_changed = true;
    } else if (phase == 2 && mode == 1 && (g_st.last_b_phase != 2 || g_st.last_b_cmd_mode != 1 || col != g_st.last_b_elem_col || cur != g_st.last_b_cur)) {
        menu_changed = true;
    } else if (phase == 3 && mode == 0 && (g_st.last_b_phase != 3 || g_st.last_b_cmd_mode != 0 || cur != g_st.last_b_cur)) {
        menu_changed = true;
    } else if (phase == 3 && mode == 1 && (g_st.last_b_phase != 3 || g_st.last_b_cmd_mode != 1 || tgt != g_st.last_b_tgt)) {
        menu_changed = true;
    }

    g_st.last_b_phase = phase;
    g_st.last_b_cmd_mode = mode;
    g_st.last_b_cur = cur;
    g_st.last_b_act = act;
    g_st.last_b_tgt = tgt;
    g_st.last_b_elem_col = col;

    if (menu_changed && g_st.combat_quiet_frames == 0) {
        Say(DescribeBattleMenu(false, entering_elem).c_str(), "menu", Priority::Normal);
    }
}

void SnapshotPreBattle() {
    g_st.pre_battle_valid = true;
    g_st.pre_battle_gold = g_map.gold ? R32(g_map.gold) : 0u;
    g_st.pre_battle_cids = {0xFFu, 0xFFu, 0xFFu};
    g_st.pre_battle_max_hp = {0, 0, 0};
    g_st.pre_battle_stats = {};
    g_st.pre_battle_star = g_map.star_level ? R16(g_map.star_level) : 0u;
    if (g_map.party_slots == 0 || g_map.char_records == 0) return;
    for (int i = 0; i < 3; ++i) {
        uint32_t cid = R32(g_map.party_slots + static_cast<uint32_t>(i) * 4u);
        if (cid >= 45u) continue;
        uint32_t rec = g_map.char_records + cid * kCharRecordStride;
        if (!IsRamAddr(rec + 0xBAu, 2)) continue;
        g_st.pre_battle_cids[i] = static_cast<uint8_t>(cid);
        g_st.pre_battle_max_hp[i] = R16(rec + 0xB8u);
        for (int k = 0; k < 6; ++k) {
            g_st.pre_battle_stats[i][k] = R8(rec + 0x18u + static_cast<uint32_t>(k));
        }
    }
}

void EmitPostBattleSummary() {
    if (!g_st.pre_battle_valid) return;
    g_st.pre_battle_valid = false;
    static const char* const kStatNames[6] = {"STR", "RES", "ACC", "AGI", "MAG", "M.RES"};
    std::string parts;
    char buf[128];
    if (g_map.gold != 0) {
        uint32_t cur_gold = R32(g_map.gold);
        if (cur_gold > g_st.pre_battle_gold) {
            std::snprintf(buf, sizeof(buf), "gained %u gold, total %u",
                          cur_gold - g_st.pre_battle_gold, cur_gold);
            parts = buf;
        }
    }
    if (g_map.star_level != 0 && g_st.pre_battle_star != 0u) {
        uint16_t cur_star = R16(g_map.star_level);
        if (cur_star > g_st.pre_battle_star) {
            std::snprintf(buf, sizeof(buf), "Star level %u", cur_star);
            if (!parts.empty()) parts += "; ";
            parts += buf;
        }
    }
    if (g_map.char_records != 0) {
        for (int i = 0; i < 3; ++i) {
            uint8_t cid = g_st.pre_battle_cids[i];
            if (cid >= 45u) continue;
            uint32_t rec = g_map.char_records + static_cast<uint32_t>(cid) * kCharRecordStride;
            if (!IsRamAddr(rec + 0xBAu, 2)) continue;
            std::string gains;
            uint16_t cur_mhp = R16(rec + 0xB8u);
            if (cur_mhp > g_st.pre_battle_max_hp[i]) {
                std::snprintf(buf, sizeof(buf), "max HP +%u",
                              static_cast<unsigned>(cur_mhp - g_st.pre_battle_max_hp[i]));
                gains = buf;
            }
            for (int k = 0; k < 6; ++k) {
                uint8_t cur_stat = R8(rec + 0x18u + static_cast<uint32_t>(k));
                uint8_t old_stat = g_st.pre_battle_stats[i][k];
                if (cur_stat > old_stat) {
                    std::snprintf(buf, sizeof(buf), "%s +%u", kStatNames[k],
                                  static_cast<unsigned>(cur_stat - old_stat));
                    if (!gains.empty()) gains += ", ";
                    gains += buf;
                }
            }
            if (!gains.empty()) {
                if (!parts.empty()) parts += "; ";
                parts += DecodeCharName(cid) + " " + gains;
            }
        }
    }
    if (!parts.empty()) {
        g_st.last_victory_summary = "Victory summary: " + parts;
        Say(g_st.last_victory_summary.c_str(), "combat", Priority::Normal);
    }
}

void ResetPerScreenCaches(CcScreen next) {
    g_st.pending_action.valid = false;
    g_st.pending_action.announced = false;
    g_st.save_card_loaded = false;
    g_st.last_title_menu_cursor = 0xFFFFFFFFu;
    if (next != CcScreen::Battle) {
        g_st.last_enemy_ap = {-1, -1, -1, -1, -1, -1};
        g_st.acting_enemy = -1;
        g_st.acting_enemy_frames = 0;
    }
    if (next != CcScreen::CardSlot && next != CcScreen::CardBlocks) {
        g_st.chapter_bank = 0;
        g_st.chapter_bank_searched = false;
        g_st.raw_title_slot = 0xFFFFFFFFu;
        g_st.last_title_slot = 0xFFFFFFFFu;
        g_st.raw_title_block = 0xFFFFFFFFu;
        g_st.last_title_block = 0xFFFFFFFFu;
        g_st.title_card_streak = 0;
    }
    if (next != CcScreen::NameEntry) {
        g_st.last_name_mode = 0xFFFFFFFFu;
        g_st.last_name_text.clear();
    }
    if (next != CcScreen::CampMenu) {
        g_st.raw_camp_top = 0xFFFFFFFFu;
        g_st.raw_camp_sub = 0xFFFFFFFFu;
        g_st.raw_camp_status = 0xFFFFFFFFu;
        g_st.raw_camp_elem_tab = 0xFFFFFFFFu;
        g_st.raw_camp_save_cur = 0xFFFFFFFFu;
        g_st.raw_camp_items_cur = 0xFFFFFFFFu;
        g_st.raw_camp_char_cur = 0xFFFFFFFFu;
        g_st.raw_camp_elem_act = 0xFFFFFFFFu;
        g_st.raw_camp_entered = 0xFFFFFFFFu;
        g_st.raw_camp_active_slot = 0xFFFFFFFFu;
        g_st.raw_camp_list_scroll = 0xFFFFFFFFu;
        g_st.raw_camp_list2_cur = 0xFFFFFFFFu;
        g_st.raw_camp_elem_col = 0xFFFFFFFFu;
        g_st.raw_camp_list_buf = 0xFFFFFFFFu;
        g_st.camp_streak = 0;
        g_st.last_camp_top = 0xFFFFFFFFu;
        g_st.last_camp_sub = 0xFFFFFFFFu;
        g_st.last_camp_status = 0xFFFFFFFFu;
        g_st.last_camp_elem_tab = 0xFFFFFFFFu;
        g_st.last_camp_save_cur = 0xFFFFFFFFu;
        g_st.last_camp_items_cur = 0xFFFFFFFFu;
        g_st.last_camp_char_cur = 0xFFFFFFFFu;
        g_st.last_camp_elem_act = 0xFFFFFFFFu;
        g_st.last_camp_entered = 0xFFFFFFFFu;
        g_st.last_camp_active_slot = 0xFFFFFFFFu;
        g_st.last_camp_list_scroll = 0xFFFFFFFFu;
        g_st.last_camp_list2_cur = 0xFFFFFFFFu;
        g_st.last_camp_elem_col = 0xFFFFFFFFu;
        g_st.last_camp_list_buf = 0xFFFFFFFFu;
        g_st.raw_camp_mc_slot = 0xFFFFFFFFu;
        g_st.last_camp_mc_slot = 0xFFFFFFFFu;
    }
    if (next != CcScreen::Shop) {
        g_st.raw_shop_kind = 0xFFFFFFFFu;
        g_st.raw_shop_top = 0xFFFFFFFFu;
        g_st.raw_shop_depth = 0xFFFFFFFFu;
        g_st.raw_shop_cat = 0xFFFFFFFFu;
        g_st.raw_shop_row = 0xFFFFFFFFu;
        g_st.raw_shop_scr = 0xFFFFFFFFu;
        g_st.raw_shop_list = 0xFFFFFFFFu;
        g_st.shop_streak = 0;
        g_st.last_shop_kind = 0xFFFFFFFFu;
        g_st.last_shop_top = 0xFFFFFFFFu;
        g_st.last_shop_depth = 0xFFFFFFFFu;
        g_st.last_shop_cat = 0xFFFFFFFFu;
        g_st.last_shop_row = 0xFFFFFFFFu;
        g_st.last_shop_scr = 0xFFFFFFFFu;
        g_st.last_shop_list = 0xFFFFFFFFu;
        g_st.last_shop_qty = 0xFFFFFFFFu;
        g_st.last_shop_confirm = 0xFFFFFFFFu;
        g_st.shop_gold_init = false;
        g_st.pending_purchase.valid = false;
    }
    if (next != CcScreen::Field && next != CcScreen::WorldMap) {
        g_st.dlg_choice_active = false;
        g_st.last_dlg_choice_cur = 0xFFFFFFFFu;
        g_st.last_dlg_choice_cnt = 0;
        g_st.last_dlg_choice_text.clear();
    }
    if (next != CcScreen::WorldMap) {
        g_st.last_wm_banner.clear();
        g_st.wm_banner_clear_streak = 0;
    }
    if (next != CcScreen::Battle) {
        g_st.last_b_phase = 0xFFu;
        g_st.rings_init = false;
        g_st.last_entities = {};
    }
}

bool Attach(const Host* host) {
    if (!host) return false;
    g_host = host;
    g_st = AdapterState{};
    g_st.attached = true;
    AdapterSpeechReset();
    LogLine("UNREAD cc: vib_cursor, area_id, battle_elem_lv remain 0 (unmapped)");
    LogLine("cc: attached SLUS01041 (Disc 1/2)");
    return true;
}

void OnFrame() {
    if (!g_st.attached || !g_host) return;
    ++g_st.frames;
    if (g_st.foe_beep_frames > 0) --g_st.foe_beep_frames;
    if (g_st.own_beep_frames > 0) --g_st.own_beep_frames;

    CcScreen raw = DetectRawScreen();
    if (raw == g_st.raw_screen) {
        ++g_st.raw_streak;
    } else {
        g_st.raw_screen = raw;
        g_st.raw_streak = 1;
    }

    if (raw != CcScreen::Unknown && raw != g_st.screen && g_st.raw_streak >= kDebounceFrames) {
        CcScreen prev = g_st.screen;
        if (raw == CcScreen::Battle && prev != CcScreen::Battle && prev != CcScreen::Victory) {
            SnapshotPreBattle();
        }
        g_st.screen = raw;
        ResetPerScreenCaches(raw);
        if (raw == CcScreen::Battle) {
            // The room word survives into battle, so name the fight's area:
            // "Battle at Fort Dragonia" rather than a bare "Battle".
            uint16_t battle_room = g_map.room_id ? R16(g_map.room_id) : 0u;
            std::string area = battle_room ? RoomAreaName(battle_room) : std::string();
            if (!area.empty()) {
                char line[128];
                std::snprintf(line, sizeof(line), "Battle at %s", area.c_str());
                Say(line, "screen", Priority::Normal);
            } else {
                Say(ScreenName(raw), "screen", Priority::Normal);
            }
        } else {
            Say(ScreenName(raw), "screen", Priority::Normal);
        }
        if (raw == CcScreen::Field && (prev == CcScreen::Battle || prev == CcScreen::Victory)) {
            EmitPostBattleSummary();
        }
    }

    switch (g_st.screen) {
        case CcScreen::NameEntry:
            HandleNameEntryFrame();
            break;
        case CcScreen::Shop:
            if (raw == CcScreen::Shop) HandleShopFrame();
            break;
        case CcScreen::TitleMenu:
            if (raw == CcScreen::TitleMenu) HandleTitleMenuFrame();
            break;
        case CcScreen::CampMenu:
            if (raw == CcScreen::CampMenu) HandleCampFrame();
            break;
        case CcScreen::CardSlot:
            if (raw == CcScreen::CardSlot) HandleTitleCardFrame(false);
            break;
        case CcScreen::CardBlocks:
            if (raw == CcScreen::CardBlocks) HandleTitleCardFrame(true);
            break;
        case CcScreen::WorldMap:
            HandleWorldMapFrame();
            break;
        case CcScreen::Field:
            HandleFieldFrame();
            break;
        case CcScreen::Battle:
            HandleBattleFrame();
            break;
        default:
            break;
    }
}

void CollectNearbyTargets(int16_t px, int16_t pz, std::vector<NearbyTarget>& out) {
    out.clear();
    if (g_map.actor_array_ptr == 0 || g_map.actor_count == 0) return;
    uint8_t cnt = R8(g_map.actor_count);
    uint32_t ab = R32(g_map.actor_array_ptr);
    if (cnt < 2u || !IsRamAddr(ab, kFieldActorStride * 2u)) return;
    int limit = std::min<int>(cnt, 64);
    for (int i = 0; i < limit; ++i) {
        uint32_t ap = ab + static_cast<uint32_t>(i) * kFieldActorStride;
        if (!IsRamAddr(ap + 0x48u, 2)) break;
        uint32_t f38 = R32(ap + 0x38u);
        if ((f38 & 0x00200000u) == 0u || (f38 & 0x00400000u) != 0u) continue;
        int32_t dx = static_cast<int32_t>(RS16(ap + 0x3Eu)) - static_cast<int32_t>(px);
        int32_t dz = static_cast<int32_t>(RS16(ap + 0x46u)) - static_cast<int32_t>(pz);
        int64_t dsq = static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dz) * dz;
        if (dsq > 64000000LL) continue;
        bool is_enemy = (f38 & 0x00000100u) != 0u;
        int16_t cid = RS16(ap + 0xFEu);
        std::string name;
        if (!is_enemy && cid >= 1 && cid < 44) name = DecodeCharName(static_cast<uint32_t>(cid));
        out.push_back({i, static_cast<uint32_t>(dsq), dx, dz, is_enemy, name});
    }
    std::sort(out.begin(), out.end(), [](const NearbyTarget& a, const NearbyTarget& b) {
        if (a.dist_sq != b.dist_sq) return a.dist_sq < b.dist_sq;
        return a.actor_idx < b.actor_idx;
    });
}

// Speak once when a still, forward-facing player comes within talking distance of an
// active actor. The 120-unit radius is measured (a villager answered Cross at 116 units
// and did not at 126); the 0.3 dot product keeps the target in a forward cone.
void UpdateFieldInteractionCue() {
    if (g_map.actor_array_ptr == 0 || g_map.actor_count == 0) return;
    uint32_t ab = R32(g_map.actor_array_ptr);
    uint32_t ap = ab + kFieldActorStride;  // actor 1 is Serge
    if (!IsRamAddr(ap + 0xFAu, 2u)) return;
    int16_t px = RS16(ap + 0x3Eu);
    int16_t pz = RS16(ap + 0x46u);
    if (!g_st.field_pos_init) {
        g_st.field_pos_init = true;
        g_st.field_last_px = px;
        g_st.field_last_pz = pz;
    }
    if (px == g_st.field_last_px && pz == g_st.field_last_pz) {
        ++g_st.field_still_frames;
    } else {
        g_st.field_last_px = px;
        g_st.field_last_pz = pz;
        g_st.field_still_frames = 0;
        g_st.field_cue_actor = -1;
    }
    if (g_st.field_still_frames < 10u) return;

    uint16_t ang = R16(ap + 0xFAu);
    double fx = std::cos(static_cast<double>(ang) * 6.283185307179586 / 4096.0);
    double fz = std::sin(static_cast<double>(ang) * 6.283185307179586 / 4096.0);
    std::vector<NearbyTarget> targets;
    CollectNearbyTargets(px, pz, targets);
    for (const auto& t : targets) {
        if (t.dist_sq > 120u * 120u) continue;
        double len = std::sqrt(static_cast<double>(t.dist_sq));
        if (len < 1.0) continue;
        double dot = (static_cast<double>(t.dx) * fx + static_cast<double>(t.dz) * fz) / len;
        if (dot < 0.3) continue;
        if (t.actor_idx != g_st.field_cue_actor) {
            g_st.field_cue_actor = t.actor_idx;
            // Edge-triggered, once per approach: clear the "same as last line" guard so a
            // second approach still speaks even if nothing else was said in between.
            // AdapterSpeechReset clears only that guard.
            AdapterSpeechReset();
            Say("Press Cross here", "field", Priority::Normal);
        }
        return;
    }
    g_st.field_cue_actor = -1;
}

std::string DescribeDirectionSteps(int32_t dx, int32_t dz, uint32_t dist_sq) {
    if (dist_sq < 2500u) return "here";
    if (g_map.camera_matrix != 0 && IsRamAddr(g_map.camera_matrix, 18u)) {
        double rx = static_cast<double>(RS16(g_map.camera_matrix + 0u));
        double rz = static_cast<double>(RS16(g_map.camera_matrix + 4u));
        double ux = static_cast<double>(RS16(g_map.camera_matrix + 12u));
        double uz = static_cast<double>(RS16(g_map.camera_matrix + 16u));
        double len_u = std::hypot(ux, uz);
        if (len_u < 256.0) {
            ux = -static_cast<double>(RS16(g_map.camera_matrix + 6u));
            uz = -static_cast<double>(RS16(g_map.camera_matrix + 10u));
            len_u = std::hypot(ux, uz);
        }
        double len_r = std::hypot(rx, rz);
        if (len_r >= 256.0 && len_u >= 256.0) {
            double right_u = (static_cast<double>(dx) * rx + static_cast<double>(dz) * rz) / len_r;
            double up_u = (static_cast<double>(dx) * ux + static_cast<double>(dz) * uz) / len_u;
            int r_steps = static_cast<int>(std::llround(std::fabs(right_u) / 100.0));
            int u_steps = static_cast<int>(std::llround(std::fabs(up_u) / 100.0));
            if (r_steps == 0 && u_steps == 0) {
                if (std::fabs(right_u) >= std::fabs(up_u)) r_steps = 1;
                else u_steps = 1;
            }
            std::string h_part, v_part;
            char buf[32];
            if (r_steps > 0) {
                std::snprintf(buf, sizeof(buf), "%d %s %s", r_steps,
                              r_steps == 1 ? "step" : "steps", right_u >= 0.0 ? "right" : "left");
                h_part = buf;
            }
            if (u_steps > 0) {
                std::snprintf(buf, sizeof(buf), "%d %s %s", u_steps,
                              u_steps == 1 ? "step" : "steps", up_u >= 0.0 ? "up" : "down");
                v_part = buf;
            }
            if (!h_part.empty() && !v_part.empty()) return h_part + " and " + v_part;
            return !h_part.empty() ? h_part : v_part;
        }
    }
    int steps = std::max(1, static_cast<int>(std::llround(std::sqrt(static_cast<double>(dist_sq)) / 100.0)));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d %s away", steps, steps == 1 ? "step" : "steps");
    return buf;
}

void CmdWhereAmI() {
    std::string msg = ScreenName(g_st.screen);
    if (g_st.screen == CcScreen::Field) {
        uint16_t room = g_map.room_id ? R16(g_map.room_id) : 0;
        uint16_t area = g_map.area_id ? R16(g_map.area_id) : 0;
        int16_t px = 0, py = 0, pz = 0;
        if (g_map.actor_array_ptr != 0) {
            uint32_t ab = R32(g_map.actor_array_ptr);
            if (IsRamAddr(ab + kFieldActorStride * 2u, 2)) {
                uint32_t p = ab + kFieldActorStride;
                px = RS16(p + 0x3Eu);
                py = RS16(p + 0x42u);
                pz = RS16(p + 0x46u);
            }
        }
        bool has_room = (g_map.room_id != 0 && room != 0u);
        const char* rname = has_room ? KnownRoomName(room) : nullptr;
        char buf[192];
        if (has_room && g_map.area_id != 0) {
            if (rname) {
                std::snprintf(buf, sizeof(buf), "Field, %s, area %u, position %d, %d, %d",
                              rname, area, px, py, pz);
            } else {
                std::snprintf(buf, sizeof(buf), "Field, room %u area %u, position %d, %d, %d",
                              room, area, px, py, pz);
            }
        } else if (has_room) {
            if (rname) {
                std::snprintf(buf, sizeof(buf), "Field, %s, position %d, %d, %d",
                              rname, px, py, pz);
            } else {
                std::snprintf(buf, sizeof(buf), "Field, room %u, position %d, %d, %d",
                              room, px, py, pz);
            }
        } else if (g_map.area_id != 0) {
            std::snprintf(buf, sizeof(buf), "Field, area %u, position %d, %d, %d",
                          area, px, py, pz);
        } else {
            std::snprintf(buf, sizeof(buf), "Field, position %d, %d, %d", px, py, pz);
        }
        msg = buf;
        if (!g_st.active_dlg_full.empty()) {
            msg += ". " + g_st.active_dlg_full;
        }
    } else if (g_st.screen == CcScreen::WorldMap) {
        int16_t px = 0, pz = 0;
        uint16_t fa = 0;
        if (g_map.actor_array_ptr != 0) {
            uint32_t ab = R32(g_map.actor_array_ptr);
            if (IsRamAddr(ab + kFieldActorStride * 2u, 2)) {
                uint32_t p = ab + kFieldActorStride;
                px = RS16(p + 0x3Eu);
                pz = RS16(p + 0x46u);
                fa = R16(p + 0xFAu);
            }
        }
        std::string banner;
        bool has_banner = ReadWorldMapBanner(banner) || !g_st.last_wm_banner.empty();
        if (banner.empty()) banner = g_st.last_wm_banner;
        char buf[192];
        if (has_banner && !banner.empty()) {
            std::snprintf(buf, sizeof(buf), "World map, near %s, facing %s, position %d, %d",
                          banner.c_str(), HeadingName(fa), px, pz);
        } else {
            std::snprintf(buf, sizeof(buf), "World map, facing %s, position %d, %d",
                          HeadingName(fa), px, pz);
        }
        msg = buf;
        int known = 0;
        uint16_t wm_world = g_map.world_map_mode ? R16(g_map.world_map_mode) : 0u;
        for (const auto& d : g_st.wm_destinations) {
            if (d.world == wm_world) ++known;
        }
        if (known > 0) {
            std::snprintf(buf, sizeof(buf), "%s, %d destination%s known",
                          msg.c_str(), known, known == 1 ? "" : "s");
            msg = buf;
        }
    } else if (g_st.screen == CcScreen::Shop) {
        msg = DescribeShopState(true);
    } else if (g_st.screen == CcScreen::NameEntry) {
        msg = DescribeNameEntryState();
    } else if (g_st.screen == CcScreen::CampMenu) {
        msg = DescribeCampState(true);
    } else if (g_st.screen == CcScreen::Battle) {
        msg = DescribeBattleMenu(true, true);
        std::string rings = FormatFieldRings();
        if (!rings.empty() && msg.find("Field ") == std::string::npos) {
            msg += ", " + rings;
        }
    } else if (g_st.screen == CcScreen::Victory && !g_st.last_victory_summary.empty()) {
        msg = g_st.last_victory_summary;
    }
    Say(msg.c_str(), "query", Priority::High);
}

void CmdStatus() {
    if (g_st.screen == CcScreen::Battle) {
        std::array<BattleEntitySnap, 6> ents;
        ReadBattleEntities(ents);
        std::string out;
        for (int i = 0; i < 3; ++i) {
            if (!ents[i].valid) continue;
            uint32_t base = g_map.battle_entities + static_cast<uint32_t>(i) * kBattleEntityStride;
            int16_t sta = RS16(base + 0x19Eu);
            int chg_raw = -1, maxg_raw = 0;
            char buf[224];
            if (ReadBattleCharge(static_cast<uint8_t>(i), chg_raw, maxg_raw)) {
                std::snprintf(buf, sizeof(buf), "%s %u of %u, Sta %s, Charge %d of %d",
                              ents[i].label.c_str(), ents[i].hp, ents[i].max_hp,
                              FormatStaminaTenths(sta).c_str(), chg_raw + 1, maxg_raw + 1);
            } else {
                std::snprintf(buf, sizeof(buf), "%s %u of %u, Sta %s",
                              ents[i].label.c_str(), ents[i].hp, ents[i].max_hp,
                              FormatStaminaTenths(sta).c_str());
            }
            std::string line = buf;
            std::string sts = StatusNameList(ents[i].status);
            if (!sts.empty()) line += ", " + sts;
            if (!out.empty()) out += "; ";
            out += line;
        }
        std::string rings = FormatFieldRings();
        if (!rings.empty()) out += "; " + rings;
        int turn_slot = -1, turn_ap = 0;
        if (NextEnemyTurn(ents, turn_slot, turn_ap)) {
            char turn[128];
            if (turn_ap > 0) {
                std::snprintf(turn, sizeof(turn), "; next enemy %s in %d",
                              ents[turn_slot].label.c_str(), turn_ap);
            } else {
                std::snprintf(turn, sizeof(turn), "; next enemy %s acting now",
                              ents[turn_slot].label.c_str());
            }
            out += turn;
        }
        Say(out.empty() ? "No party status" : out.c_str(), "query", Priority::High);
        return;
    }

    if (g_map.party_slots == 0 || g_map.char_records == 0) {
        Say("Party status unmapped", "query", Priority::High);
        return;
    }
    std::string out;
    for (int i = 0; i < 3; ++i) {
        uint32_t cid = R32(g_map.party_slots + static_cast<uint32_t>(i) * 4u);
        if (cid >= 45) continue;
        uint32_t rec = g_map.char_records + cid * kCharRecordStride;
        if (!IsRamAddr(rec + 0xC0u, 2)) continue;
        uint16_t hp = R16(rec + 0x16u);
        uint16_t mhp = R16(rec + 0xB8u);
        char buf[96];
        std::snprintf(buf, sizeof(buf), "%s %u of %u",
                      DecodeCharName(cid).c_str(), hp, mhp);
        if (!out.empty()) out += ", ";
        out += buf;
    }
    if (!out.empty()) {
        char extra[64];
        if (g_map.gold != 0) {
            std::snprintf(extra, sizeof(extra), ", %u gold", R32(g_map.gold));
            out += extra;
        }
        if (g_map.star_level != 0) {
            uint16_t star = R16(g_map.star_level);
            uint16_t smax = g_map.star_max ? R16(g_map.star_max) : 0u;
            if (smax > 0u) {
                std::snprintf(extra, sizeof(extra), ", Star %u of %u", star, smax);
            } else {
                std::snprintf(extra, sizeof(extra), ", Star %u", star);
            }
            out += extra;
        }
    }
    Say(out.empty() ? "No active party" : out.c_str(), "query", Priority::High);
}

void CmdCycleAlly(int delta) {
    if (g_st.screen == CcScreen::Battle) {
        std::array<BattleEntitySnap, 6> ents;
        ReadBattleEntities(ents);
        int valid_slots[3];
        int count = 0;
        for (int i = 0; i < 3; ++i) {
            if (ents[i].valid) valid_slots[count++] = i;
        }
        if (count == 0) {
            Say("No party members", "query", Priority::High);
            return;
        }
        g_st.ally_cursor = (g_st.ally_cursor + delta + count * 4) % count;
        int idx = valid_slots[g_st.ally_cursor];
        uint32_t base = g_map.battle_entities + static_cast<uint32_t>(idx) * kBattleEntityStride;
        int16_t sta = RS16(base + 0x19Eu);
        int chg_raw = -1, maxg_raw = 0;
        char buf[160];
        if (ReadBattleCharge(static_cast<uint8_t>(idx), chg_raw, maxg_raw)) {
            std::snprintf(buf, sizeof(buf), "%s, %u of %u HP, Sta %s, Charge %d of %d",
                          ents[idx].label.c_str(), ents[idx].hp, ents[idx].max_hp,
                          FormatStaminaTenths(sta).c_str(), chg_raw + 1, maxg_raw + 1);
        } else {
            std::snprintf(buf, sizeof(buf), "%s, %u of %u HP, Sta %s",
                          ents[idx].label.c_str(), ents[idx].hp, ents[idx].max_hp,
                          FormatStaminaTenths(sta).c_str());
        }
        Say(buf, "query", Priority::High);
        return;
    }

    if (g_map.party_slots == 0 || g_map.char_records == 0) {
        Say("Party roster unmapped", "query", Priority::High);
        return;
    }
    uint32_t cids[3];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        uint32_t cid = R32(g_map.party_slots + static_cast<uint32_t>(i) * 4u);
        if (cid < 45) cids[count++] = cid;
    }
    if (count == 0) {
        Say("No active party", "query", Priority::High);
        return;
    }
    g_st.ally_cursor = (g_st.ally_cursor + delta + count * 4) % count;
    uint32_t cid = cids[g_st.ally_cursor];
    uint32_t rec = g_map.char_records + cid * kCharRecordStride;
    uint16_t hp = R16(rec + 0x16u);
    uint16_t mhp = R16(rec + 0xB8u);
    uint8_t str_val = R8(rec + 0x18u);
    uint8_t res_val = R8(rec + 0x19u);
    uint8_t mag_val = R8(rec + 0x1Cu);
    std::string wpn = DecodeEquipName(R16(rec + 0x20u));
    std::string arm = DecodeEquipName(R16(rec + 0x22u));
    char buf[192];
    std::snprintf(buf, sizeof(buf),
                  "%s, %u of %u HP, STR %u, RES %u, MAG %u, Weapon %s, Armor %s",
                  DecodeCharName(cid).c_str(), hp, mhp, str_val, res_val, mag_val,
                  wpn.c_str(), arm.c_str());
    Say(buf, "query", Priority::High);
}

void CmdCycleEnemy(int delta, bool list_all) {
    if (g_st.screen != CcScreen::Battle) {
        Say("Not in battle", "query", Priority::High);
        return;
    }
    std::array<BattleEntitySnap, 6> ents;
    ReadBattleEntities(ents);
    int alive[6];
    int count = 0;
    for (int i = 3; i < 6; ++i) {
        if (ents[i].valid && ents[i].hp > 0) alive[count++] = i;
    }
    if (count == 0) {
        Say("No active enemies", "query", Priority::High);
        return;
    }
    if (list_all) {
        std::string out;
        for (int k = 0; k < count; ++k) {
            int i = alive[k];
            char buf[96];
            std::snprintf(buf, sizeof(buf), "%s %u of %u, in %d",
                          ents[i].label.c_str(), ents[i].hp, ents[i].max_hp,
                          ents[i].ap > 0 ? ents[i].ap : 0);
            if (!out.empty()) out += ", ";
            out += buf;
        }
        Say(out.c_str(), "query", Priority::High);
        return;
    }
    g_st.enemy_cursor = (g_st.enemy_cursor + delta + count * 4) % count;
    int idx = alive[g_st.enemy_cursor];
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%s, %u of %u HP, in %d, %d of %d",
                  ents[idx].label.c_str(), ents[idx].hp, ents[idx].max_hp,
                  ents[idx].ap > 0 ? ents[idx].ap : 0,
                  g_st.enemy_cursor + 1, count);
    Say(buf, "query", Priority::High);
}

void CmdNearby() {
    if (g_st.screen != CcScreen::Field && g_st.screen != CcScreen::WorldMap) {
        if (g_st.screen == CcScreen::Battle) {
            Say(DescribeBattleMenu(true, true).c_str(), "guide", Priority::High);
        } else if (g_st.screen == CcScreen::CampMenu) {
            Say(DescribeCampState(true).c_str(), "guide", Priority::High);
        } else if (g_st.screen == CcScreen::Shop) {
            Say(DescribeShopState(true).c_str(), "guide", Priority::High);
        } else {
            Say(ScreenName(g_st.screen), "guide", Priority::High);
        }
        return;
    }
    if (g_st.screen == CcScreen::WorldMap) {
        std::string banner;
        bool has_banner = ReadWorldMapBanner(banner) || !g_st.last_wm_banner.empty();
        if (banner.empty()) banner = g_st.last_wm_banner;
        if (has_banner && !banner.empty()) {
            char bbuf[160];
            std::snprintf(bbuf, sizeof(bbuf), "Near %s", banner.c_str());
            Say(bbuf, "guide", Priority::High);
            return;
        }
        if (!g_st.wm_destinations.empty()) {
            int16_t px = 0, pz = 0;
            if (g_map.actor_array_ptr != 0) {
                uint32_t ab = R32(g_map.actor_array_ptr);
                if (IsRamAddr(ab + kFieldActorStride * 2u, 2u)) {
                    px = RS16(ab + kFieldActorStride + 0x3Eu);
                    pz = RS16(ab + kFieldActorStride + 0x46u);
                }
            }
            struct WmHit {
                const WmDestination* d;
                int64_t dsq;
            };
            std::vector<WmHit> hits;
            uint16_t cur_world = g_map.world_map_mode ? R16(g_map.world_map_mode) : 0u;
            for (const auto& d : g_st.wm_destinations) {
                if (d.world != cur_world) continue;
                int32_t dx = static_cast<int32_t>(d.x) - px;
                int32_t dz = static_cast<int32_t>(d.z) - pz;
                int64_t dsq = static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dz) * dz;
                hits.push_back({&d, dsq});
            }
            std::sort(hits.begin(), hits.end(),
                      [](const WmHit& a, const WmHit& b) { return a.dsq < b.dsq; });
            if (!hits.empty()) {
                int count = static_cast<int>(hits.size());
                if (count != g_st.wm_last_count || g_st.wm_cursor < 0 ||
                    (g_st.frames - g_st.wm_last_frame) > 300u) {
                    g_st.wm_cursor = 0;
                } else {
                    g_st.wm_cursor = (g_st.wm_cursor + 1) % count;
                }
                g_st.wm_last_count = count;
                g_st.wm_last_frame = g_st.frames;
                const WmHit& h = hits[g_st.wm_cursor];
                int32_t dx = static_cast<int32_t>(h.d->x) - px;
                int32_t dz = static_cast<int32_t>(h.d->z) - pz;
                int distance = static_cast<int>(std::sqrt(static_cast<double>(h.dsq)));
                char buf[160];
                std::snprintf(buf, sizeof(buf), "Destination %d of %d, %s, %d units %s",
                              g_st.wm_cursor + 1, count, h.d->name.c_str(), distance,
                              Compass8(dx, dz));
                Say(buf, "guide", Priority::High);
                return;
            } else {
                Say("World map, no destinations recorded in this world", "guide", Priority::High);
                return;
            }
        } else {
            Say("World map, no destinations recorded yet", "guide", Priority::High);
            return;
        }
    }
    if (g_map.actor_array_ptr == 0 || g_map.actor_count == 0) {
        Say("Nearby scanner unmapped", "guide", Priority::High);
        return;
    }
    uint32_t ab = R32(g_map.actor_array_ptr);
    if (!IsRamAddr(ab + kFieldActorStride * 2u, 2)) {
        Say("No nearby actors", "guide", Priority::High);
        return;
    }
    uint32_t p = ab + kFieldActorStride;
    int16_t px = RS16(p + 0x3Eu);
    int16_t pz = RS16(p + 0x46u);
    std::vector<NearbyTarget> targets;
    CollectNearbyTargets(px, pz, targets);
    if (targets.empty()) {
        g_st.nearby_cursor = -1;
        g_st.nearby_last_count = 0;
        Say("No nearby interactables", "guide", Priority::High);
        return;
    }
    int count = static_cast<int>(targets.size());
    if (count != g_st.nearby_last_count || g_st.nearby_cursor < 0 ||
        (g_st.frames - g_st.nearby_last_frame) > 300u) {
        g_st.nearby_cursor = 0;
    } else {
        g_st.nearby_cursor = (g_st.nearby_cursor + 1) % count;
    }
    g_st.nearby_last_count = count;
    g_st.nearby_last_frame = g_st.frames;

    const NearbyTarget& t = targets[g_st.nearby_cursor];
    std::string dir = DescribeDirectionSteps(t.dx, t.dz, t.dist_sq);
    const char* label = !t.name.empty() ? t.name.c_str() : (t.is_enemy ? "enemy" : "object");
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%d of %d, %s, %s",
                  g_st.nearby_cursor + 1, count, label, dir.c_str());
    Say(buf, "guide", Priority::High);
}

void CmdObjective() {
    std::string out = ScreenName(g_st.screen);
    char buf[160];
    if (g_st.screen == CcScreen::Field || g_st.screen == CcScreen::WorldMap) {
        uint16_t room = g_map.room_id ? R16(g_map.room_id) : 0u;
        const char* rname = g_map.room_id ? KnownRoomName(room) : nullptr;
        out = (g_st.screen == CcScreen::WorldMap) ? "Sailing the world map" : "Explore Field";
        if (g_st.screen == CcScreen::WorldMap) {
            int known = 0;
            uint16_t cur_world = g_map.world_map_mode ? R16(g_map.world_map_mode) : 0u;
            for (const auto& d : g_st.wm_destinations) {
                if (d.world == cur_world) ++known;
            }
            if (known > 0) {
                std::snprintf(buf, sizeof(buf), ", %d destination%s known",
                              known, known == 1 ? "" : "s");
                out += buf;
            }
        }
        if (room != 0u && g_st.screen != CcScreen::WorldMap) {
            if (rname) std::snprintf(buf, sizeof(buf), ", %s", rname);
            else std::snprintf(buf, sizeof(buf), ", room %u", room);
            out += buf;
        }
        if (g_map.gold != 0) {
            std::snprintf(buf, sizeof(buf), ", %u gold", R32(g_map.gold));
            out += buf;
        }
        if (g_map.star_level != 0) {
            uint16_t smax = g_map.star_max ? R16(g_map.star_max) : 0u;
            if (smax > 0u) std::snprintf(buf, sizeof(buf), ", Star %u of %u", R16(g_map.star_level), smax);
            else std::snprintf(buf, sizeof(buf), ", Star %u", R16(g_map.star_level));
            out += buf;
        }
        if (!g_st.last_victory_summary.empty()) {
            out += ". " + g_st.last_victory_summary;
        }
    } else if (g_st.screen == CcScreen::Shop) {
        out = DescribeShopState(true);
        if (g_map.gold != 0) {
            std::snprintf(buf, sizeof(buf), ", %u gold", R32(g_map.gold));
            out += buf;
        }
    } else if (g_st.screen == CcScreen::Victory) {
        out = !g_st.last_victory_summary.empty() ? g_st.last_victory_summary : "Victory results";
    } else if (g_st.screen == CcScreen::Battle) {
        out = DescribeBattleMenu(false, true);
        std::string rings = FormatFieldRings();
        if (!rings.empty() && out.find("Field ") == std::string::npos) out += ", " + rings;
    } else if (g_st.screen == CcScreen::CampMenu) {
        out = DescribeCampState(true);
        if (g_map.gold != 0) {
            std::snprintf(buf, sizeof(buf), ", %u gold", R32(g_map.gold));
            out += buf;
        }
    }
    Say(out.c_str(), "query", Priority::High);
}

void CmdMenuState() {
    switch (g_st.screen) {
        case CcScreen::NameEntry:
            Say(DescribeNameEntryState().c_str(), "query", Priority::High);
            break;
        case CcScreen::Shop:
            Say(DescribeShopState(true).c_str(), "query", Priority::High);
            break;
        case CcScreen::CampMenu:
            Say(DescribeCampState(true).c_str(), "query", Priority::High);
            break;
        case CcScreen::Battle:
            Say(DescribeBattleMenu(true, true).c_str(), "query", Priority::High);
            break;
        case CcScreen::WorldMap: {
            std::string banner;
            if (!g_st.active_dlg_full.empty()) {
                Say(g_st.active_dlg_full.c_str(), "query", Priority::High);
            } else if (ReadWorldMapBanner(banner) || !g_st.last_wm_banner.empty()) {
                if (banner.empty()) banner = g_st.last_wm_banner;
                Say(banner.c_str(), "query", Priority::High);
            } else if (!g_st.wm_destinations.empty()) {
                int16_t px = 0, pz = 0;
                if (g_map.actor_array_ptr != 0) {
                    uint32_t ab = R32(g_map.actor_array_ptr);
                    if (IsRamAddr(ab + kFieldActorStride * 2u, 2u)) {
                        px = RS16(ab + kFieldActorStride + 0x3Eu);
                        pz = RS16(ab + kFieldActorStride + 0x46u);
                    }
                }
                const WmDestination* best = nullptr;
                int64_t best_d = 0;
                int known = 0;
                uint16_t cur_world = g_map.world_map_mode ? R16(g_map.world_map_mode) : 0u;
                for (const auto& d : g_st.wm_destinations) {
                    if (d.world != cur_world) continue;
                    ++known;
                    int32_t dx = static_cast<int32_t>(d.x) - px;
                    int32_t dz = static_cast<int32_t>(d.z) - pz;
                    int64_t dsq = static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dz) * dz;
                    if (best == nullptr || dsq < best_d) {
                        best_d = dsq;
                        best = &d;
                    }
                }
                if (best != nullptr) {
                    int32_t dx = static_cast<int32_t>(best->x) - px;
                    int32_t dz = static_cast<int32_t>(best->z) - pz;
                    int distance = static_cast<int>(std::sqrt(static_cast<double>(best_d)));
                    char buf[160];
                    std::snprintf(buf, sizeof(buf), "World map, %d destination%s known, nearest %s, %d units %s",
                                  known, known == 1 ? "" : "s",
                                  best->name.c_str(), distance, Compass8(dx, dz));
                    Say(buf, "query", Priority::High);
                }
            } else {
                Say("World map, no destinations recorded yet", "query", Priority::High);
            }
            break;
        }
        case CcScreen::Field:
            if (!g_st.active_dlg_full.empty()) {
                Say(g_st.active_dlg_full.c_str(), "query", Priority::High);
            } else {
                Say("Field, no menu open", "query", Priority::High);
            }
            break;
        default:
            Say(ScreenName(g_st.screen), "query", Priority::High);
            break;
    }
}

void CmdDumpState() {
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "cc dump: screen=%s raw=%s mode=%u ov=0x%08X sub=0x%X fsid=0x%X phase=%u bcmd=%u bcur=%u room=%u gold=%u",
                  ScreenName(g_st.screen), ScreenName(g_st.raw_screen),
                  g_map.mode_byte ? R8(g_map.mode_byte) : 0,
                  g_map.overlay_base ? R32(g_map.overlay_base) : 0,
                  g_map.sub_mode ? R32(g_map.sub_mode) : 0,
                  g_map.field_screen_id ? R32(g_map.field_screen_id) : 0,
                  g_map.battle_phase ? R8(g_map.battle_phase) : 0,
                  g_map.battle_cmd_mode ? R8(g_map.battle_cmd_mode) : 0,
                  g_map.battle_cursor ? R8(g_map.battle_cursor) : 0,
                  g_map.room_id ? R16(g_map.room_id) : 0,
                  g_map.gold ? R32(g_map.gold) : 0);
    LogLine(buf);
    Say("State dumped", "query", Priority::High);
}

void OnCommand(Command cmd) {
    if (!g_st.attached || !g_host) return;
    switch (cmd) {
        case Command::WhereAmI:
            CmdWhereAmI();
            break;
        case Command::Objective:
            CmdObjective();
            break;
        case Command::Guide:
            CmdNearby();
            break;
        case Command::Status:
            CmdStatus();
            break;
        case Command::NextAlly:
            CmdCycleAlly(1);
            break;
        case Command::PrevAlly:
            CmdCycleAlly(-1);
            break;
        case Command::NextEnemy:
            CmdCycleEnemy(1, false);
            break;
        case Command::PrevEnemy:
            CmdCycleEnemy(-1, false);
            break;
        case Command::Enemies:
            CmdCycleEnemy(0, true);
            break;
        case Command::MenuState:
            CmdMenuState();
            break;
        case Command::DumpState:
            CmdDumpState();
            break;
        default:
            break;
    }
}

bool Ready() {
    return g_st.attached && g_host != nullptr;
}

void Detach() {
    g_st = AdapterState{};
    g_host = nullptr;
}

bool OnCueSnapshot(CueSnapshot* out) {
    if (!out || !g_st.attached) return false;
    *out = CueSnapshot{};
    out->battle = (g_st.screen == CcScreen::Battle);
    if (out->battle && g_map.battle_phase != 0 && g_map.battle_cmd_mode != 0) {
        out->locked = (R8(g_map.battle_phase) == 2 && R8(g_map.battle_cmd_mode) == 0);
    }
    if (g_st.foe_beep_frames > 0) {
        out->foe_beep = true;
        out->foe_beep_hz = g_st.foe_beep_hz;
        out->foe_beep_pan = 0.8f;
    }
    if (g_st.own_beep_frames > 0) {
        out->own_beep = true;
        out->own_beep_hz = g_st.own_beep_hz;
        out->own_beep_pan = -0.8f;
    }
    return true;
}

}  // namespace

void CcSetMap(const CcMap& m) {
    g_map = m;
}

const CcMap& CcCurrentMap() {
    return g_map;
}

const Adapter kChronoCross = {
    "cc",
    "Chrono Cross",
    "SLUS01041",
    Attach,
    OnFrame,
    OnCommand,
    Ready,
    Detach,
    OnCueSnapshot,
    "Disc 1 & 2 (SLUS-01041 / SLUS-01080): room-independent screen detection, Name Entry, Field dialogue & choices (dialect & icons), room announcements & nearby actor scanner, El Nido World Map banners & facing, Element Shop & Blacksmith UIs, Deep Camp (Allocation pick-list, Memory Card slot selection, Status, Elements, Equip stat deltas), and Battle HUD/Charge/Used-element/Field-Effect/hit cues + Victory summary.",
    "Title New Game/Continue & Vibration cursors live in CPU register s4 and stay unmapped; secondary area_id & battle_elem_lv remain 0. World Map and non-battle town/village rooms use dynamic heap watermark detection.",
};

}  // namespace oga
