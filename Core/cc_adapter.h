// Chrono Cross (PS1, SLUS-01041 Disc 1 / SLUS-01080 Disc 2) adapter memory map and public exports.
#pragma once

#include <cstdint>

namespace oga {

struct Adapter;

enum class CcScreen : uint8_t {
    Unknown = 0,
    Fmv,
    TitlePressStart,
    TitleMenu,
    VibrationMenu,
    NameEntry,
    Field,
    WorldMap,
    Shop,
    CampMenu,
    Battle,
    Victory,
    CardSlot,
    CardBlocks,
};

// PS1 main-RAM (0x80000000..0x801FFFFF) addresses for Chrono Cross (SLUS01041 / SLUS01080).
// A zero address disables the feature using that field (fail-closed behavior).
struct CcMap {
    // Global overlay / mode discriminators.
    uint32_t mode_byte;         // 1-byte: 0=FMV/Title/Field, 1=Battle/Victory, 2=Name/Camp
    uint32_t overlay_base;      // u32: 0x8017766C=Camp, 0x8016C0AC=Battle/Victory, 0=other
    uint32_t sub_mode;          // u32: 0x11=FMV, 0x01=TitleStart/Field/Battle, 0x26=Name/Camp, 0x27=Title/Vib/SaveLoad
    uint32_t field_screen_id;   // u32: 0x0943=TitleStart, 0x0025=Menus, 0x00ED=Field/SaveLoad/Victory, 0x09DF=Trans
    uint32_t title_sub_screen;  // u32: 0=NewGame/Continue, 1=Vibration/Card (only valid on Title)
    uint32_t title_cursor;      // u32: title cursor 0=New Game, 1=Continue (0x801FFD5C)
    uint32_t title_menu_cursor; // Unmapped (lives in CPU register s4) -> 0
    uint32_t vib_cursor;        // Unmapped (lives in CPU register s4) -> 0

    // Name Entry screen.
    uint32_t name_mode;         // u32: 1=side menu (Change name/Confirm/Default), 0=letter grid
    uint32_t name_side_cursor;  // u32: 0..2 side menu cursor
    uint32_t name_grid_col;     // u32: 0..9 letter grid column
    uint32_t name_grid_row;     // u32: 0..6 letter grid row
    uint32_t name_caret;        // u32: caret index in edited name
    uint32_t name_buf;          // CC-encoded name buffer (10 bytes, space-padded 0x20)

    // Field dialogue & text/dialect archive.
    uint32_t dialogue_win_ptr;  // Pointer to active dialogue window struct (stale when closed)
    uint32_t string_archive_ptr;// Pointer to global string archive base
    uint32_t live_names_base;   // 44 live character names, stride 0x10
    uint32_t dialect_table;     // Char dialect profile IDs (u8 array indexed by char_id)

    // Field & party state.
    uint32_t party_slots;       // 3 x u32 character IDs (0xFF = empty)
    uint32_t char_records;      // 45 character stat/equip/grid records, stride 0xCC
    uint32_t actor_array_ptr;   // Pointer to field actor array (stride 0x278, actor 1 = Serge)
    uint32_t room_id;           // u16: static scene/room ID (0x8007E6E8; 0x00FC = El Nido World Map)
    uint32_t area_id;           // Unconfirmed secondary area ID -> 0
    uint32_t gold;              // u32: party Gold (0x800719A8)
    uint32_t star_level;        // u16: current Star Level (0x80071C76)

    // Camp Menu state.
    uint32_t camp_top_cursor;   // u32: 0=Status, 1=Elements, 2=Equip, 3=Items, 4=Customize, 5=Save/Load
    uint32_t camp_sub_screen;   // u32: 0=top/Status/Customize/SaveLoad, 0x0D=ElemUse, 0x0F=ElemAlloc, 0x11=Equip, 0x15=Items
    uint32_t camp_status_state; // u32: 1=CharSelect/SubList, 2=ElemAction, 0x10=StatusDetail
    uint32_t camp_elem_tab;     // u32: 0=Use, 1=Allocate (Elements active tab/state)
    uint32_t camp_save_cursor;  // u32: 0=Save, 1=Load (Save/Load ring)
    uint32_t camp_items_cursor; // u32: Panel-0 row cursor (Equip slot / Grid row / Items row)

    // Battle state.
    uint32_t battle_phase;      // u8: 1=Cmd, 2=Target/ElemGrid, 3=AtkLv/ElemTgt, 5=Anim, 12=Victory
    uint32_t battle_cmd_mode;   // u8: 0=Attack path, 1=Element path
    uint32_t battle_cursor;     // u8: cmd 0..3 / atkLv 0..3 / elemRow (5+row)
    uint32_t battle_active_slot;// u8: active ally slot (0..2)
    uint32_t battle_target_slot;// u8: highlighted target entity slot (0..5)
    uint32_t battle_hit_lv1;    // u8: Lv1 Weak hit %
    uint32_t battle_hit_lv2;    // u8: Lv2 Medium hit %
    uint32_t battle_hit_lv3;    // u8: Lv3 Fierce hit %
    uint32_t battle_elem_lv_col;// u8: Element grid column (0..7 => Lv 1..8)
    uint32_t battle_entities;   // 6+ entity records, stride 0x438 (+0x14 ally, +0x16 maxHP, +0xB8 curHP, +0x16E chg-1, +0x1BC maxGrid-1, +0x19E sta*10, +0x1DE gridFlags)
    uint32_t battle_field_rings;// 3 x u16 outer, mid, inner element color IDs
    uint32_t battle_elem_lv;    // Unused global slot -> 0 (Charge Level reads battle_entities +0x16E)

    // Phase 2 verified Field, Progression & Deep Camp additions.
    uint32_t star_max;          // u16: max Star Level cap (0x80071C74)
    uint32_t actor_count;       // u8: field actor table entry count (0x800E2578)
    uint32_t camera_matrix;     // 9 x s16 PS1 GTE 3x3 view matrix, 4096=1.0 (0x800E253C)
    uint32_t camp_party_count;  // u32: active party count in Camp 1..3 (0x801F3188)
    uint32_t camp_char_cursor;  // u32: Camp char-select cursor 0..count-1 (0x801F4100)
    uint32_t camp_elem_action;  // u32: Camp Elements Use=0 / Allocate=1 choice (0x801F4104)
    uint32_t camp_entered_sub;  // u32: entered Camp submenu 0=Status,1=Elems,2=Equip,3=Items (0x801F4108)
    uint32_t camp_active_slot;  // u32: active party slot inside submenu 0..2 (0x801F4114)
    uint32_t camp_list_scroll;  // u32: Camp panel-0 list scroll offset (0x801F4128)
    uint32_t camp_list2_cursor; // u32: Camp panel-1 replacement/pick cursor (0x801F4134)
    uint32_t camp_list_count;   // u32: Camp filtered list item count (0x801F4148)
    uint32_t camp_equip_stat_ptr;// u32 ptr -> equip stat table stride 0x1C (0x801F4280)
    uint32_t camp_list_buf_ptr; // u32 ptr -> filtered Equip/KeyItem u16 buffer (0x801F440C)
    uint32_t camp_key_item_ptr; // u32 ptr -> owned Key Item id list (0x801F4444)
    uint32_t camp_elem_grid_col;// u32: Elements grid column cursor 0..7 (0x801F3318)
    uint32_t owned_equip_ids;   // 384 x u16 owned Equipment/Material ID array (0x800712E0)
    uint32_t camp_memcard_slot; // u32: Memory Card slot cursor 0=Slot 1, 1=Slot 2 (0x801F3CB0)
    uint32_t dialogue_choice_cursor; // u32 offset within *dialogue_win_ptr (0x0548; 0 disables)
    uint32_t shop_cursor;       // u32: Element Shop visible row cursor 0..10 (0x801DFD28; 0 disables)
    uint32_t world_map_mode;    // u32: room_id addr checked vs 0x00FC for WorldMap (0x8007E6E8; 0 disables)

    // Phase 3 verified overlays, Shop/Blacksmith, & Allocation Pick-List additions.
    uint32_t camp_elem_pick_ids; // s16[12] Element Allocation pick-list IDs (0x801F4390)
    uint32_t camp_elem_pick_ptr; // u32 ptr -> s16[] fallback pick-list (0x801F4358)
    uint32_t menu_overlay_sig0;  // u32 code word @0x801D6000 (0x000511C3=Camp, 0x9442E9EA=Shop)
    uint32_t menu_overlay_sig1;  // u32 code word @0x801DC000 (0x96220000=Camp, 0x24020002=Shop)
    uint32_t shop_elem_active;   // u32: 1 when Element Shop UI is active (0x801DFD0C)
    uint32_t shop_elem_top;      // u32: Element Shop top cursor 0=Buy, 1=Sell (0x801DFD08)
    uint32_t shop_elem_depth;    // u32: Element Shop depth 0=Top, 1=Buy list, 2=Sell list (0x801DFD1C)
    uint32_t shop_elem_scroll;   // u32: Element Shop scroll offset (0x801DFEAC)
    uint32_t shop_elem_list_ptr; // u32 ptr -> s16[] Element IDs, -1=end (0x801DFFB8)
    uint32_t shop_elem_table_ptr;// u32 ptr -> Element table stride 0x10, s16 price at +8 (0x801DFFC0)
    uint32_t shop_elem_alloc_cnt;// u32: No. allocated count for hovered element (0x801DFFCC)
    uint32_t shop_smith_active;  // u32: 1 when Blacksmith UI is active (0x801DFDA0)
    uint32_t shop_smith_top;     // u32: Blacksmith top 0=Forge, 1=Disassemble, 2=Sell (0x801DFD9C)
    uint32_t shop_smith_depth;   // u32: Blacksmith depth 0=Top, 1/2=Category, 16=List (0x801DFDC8)
    uint32_t shop_smith_cat;     // u32: Blacksmith category 0=Weapons, 1=Armor, 2=Acc (0x801DFDCC)
    uint32_t shop_smith_cursor;  // u32: Blacksmith item list row cursor (0x801DFDD8)
    uint32_t shop_smith_scroll;  // u32: Blacksmith item list scroll offset (0x801E0350)
    uint32_t shop_smith_list_ptr;// u32 ptr -> s16[] Equip IDs, -1=end (0x801E045C)

    // Phase 4 verified Configuration, Shop quantity, & Memory Card block additions.
    uint32_t config_bits;       // u16: Configuration toggle bitfield (0x80071C78)
    uint32_t config_row_masks;  // u32[8]: per-row toggle masks, read live (0x801F246C)
    uint32_t config_active;     // u32: 8 while the Configuration screen is open (0x801F420C)
    uint32_t shop_elem_qty;     // u32: quantity shown in the Buy/Sell prompt (0x801DFD34)
    uint32_t shop_elem_confirm; // u32: 0=off, 1=Buy quantity, 2=Sell quantity (0x801DFEA4)
    uint32_t shop_elem_stock;   // u32: stockpiled count for the hovered Element (0x801DFFC8)
    uint32_t memcard_block;     // u32: card block cursor, 0..15 in an 8x2 grid (0x801F3C68)
    uint32_t owned_equip_qty;   // 384 x u8 owned quantities parallel to owned_equip_ids (0x800715E0)
    uint32_t shop_smith_recipe_ptr; // u32 ptr -> u8[256][32] forge needed counts (0x801E02B4)
    uint32_t shop_smith_attr_ptr;   // u32 ptr -> item attr table stride 12, s16 base at +8 (0x801E02B8)
};

// Override or inspect the active Chrono Cross map (used by host tests).
void CcSetMap(const CcMap& m);
const CcMap& CcCurrentMap();

extern const Adapter kChronoCross;

}  // namespace oga
