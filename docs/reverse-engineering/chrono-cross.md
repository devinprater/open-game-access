# Chrono Cross (PS1, SLUS-01041 / SLUS-01080) — Memory Map and Engine Notes

Target images: **Chrono Cross (USA, Disc 1 — serial `SLUS01041`, and Disc 2 — serial `SLUS01080`)** running under PCSX ReARMed HLE (`tools/ps1-map-harness`).
All addresses below are PS1 main RAM (`0x80000000`..`0x801FFFFF`, 2 MiB) measured strictly read-only across live states (FMV, Title, New Game/Continue, Vibration Function, Name Entry, Fort Dragonia, Arni Village, Dialogue Choices, Camp Menu, Element Shop, Blacksmith, El Nido World Map, Battle, and Victory/Power Up) plus MIPS disassembly where noted.

Per contributor policy, any address that could not be confirmed across two independent live checks stays `0` in `Core/cc_adapter.h` so the adapter fails closed rather than guessing.

---

## Global Screen and Overlay Discriminators

| Field | Address | Size | Verified Values / Evidence |
| --- | --- | --- | --- |
| `mode_byte` | `0x8006B479` | `u8` | `0` = FMV / Title / Vibration / Field / World Map (or Shop return), `1` = Battle / Victory, `2` = Name Entry / Camp Menu / Shop |
| `overlay_base` | `0x8006B438` | `u32` | Written by the arena bump allocator (`0x8003D8F4`, `0x8003DA54`/`0x8003DAFC`/`0x8003DCE4`), so the watermark floats with room heap usage (`0x80172DE8` Arni Field/Shop/WM, `0x8017766C` Fort Dragonia Camp, `0x8017F81C` Arni Camp, `0x8016EB2C` World Map Camp); `0` = Title / Name Entry / static Field states |
| `menu_overlay_sig0/1` | `0x801D6000` / `0x801DC000` | `2 x u32` | Room-independent `fsid == 0x0025` overlay code signatures when `ov != 0`: Camp = `0x000511C3` / `0x96220000`; Shop/Blacksmith = `0x9442E9EA` / `0x24020002` |
| `sub_mode` | `0x8006CEC0` | `u32` | `0x11` = FMV, `0x01` = Title Press Start / Field / World Map / Battle, `0x26` = Name Entry / Camp Menu / Shop, `0x27` = Title Menu / Vibration / Save-Load |
| `field_screen_id` | `0x800878F8` | `u32` | `0x0943` = Title Press Start, `0x0025` = Menus/Name Entry/Camp/Shop, `0x00ED` = Field/World Map/Save-Load/Victory, `0x09DF` = Load/Transition, `0x0C77`/`0x0FD9`/`0x10E3` = Battle |
| `title_sub_screen` | `0x801F4110` | `u32` | On Title (`ov == 0, sub_mode == 0x27, mode == 2` or `0`): `0` = New Game/Continue, `1` = Vibration Function |

- **Unmapped Title/Vibration Cursors:** MIPS disassembly of the title menu loop (`0x801D4754`..`0x801D4B50`) and the draw routine (`0x801D420C`) shows the New Game/Continue cursor and Vibration On/Off cursor live in CPU register `s4` (passing via stack `sp` frames / GPU ordering-table Y coords in `0x801BF0xx`), not a static main-RAM global. Both `title_menu_cursor` and `vib_cursor` remain `0`.

---

## Name Entry

Verified across `menus/name_m0..m2`, `menus/grid_00..type`, and `menus2/g_r2c5..g_r6c9` (screenshot contact sheets plus differential dumps):

| Field | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| `name_mode` | `0x801D621C` | `u32` | `1` = Side menu (`Change name`, `Confirm`, `Default`), `0` = 7x10 letter grid |
| `name_side_cursor` | `0x801D61AC` | `u32` | `0` = Change name, `1` = Confirm, `2` = Default |
| `name_grid_col` | `0x801D6220` | `u32` | Column `0..9` |
| `name_grid_row` | `0x801D6224` | `u32` | Row `0..6`: `A-J`, `K-T`, `U-Z` (+4 blanks), `a-j`, `k-t`, `u-z` (+4 blanks), `0-9` |
| `name_caret` | `0x801D622C` | `u32` | Caret index in name buffer (`0` initial/after delete, `1` after typing `K`) |
| `name_buf` | `0x801D6400` | bytes | CC-encoded name (`44 50 5D 52 50 20` = `"Serge "`, modified on Circle/Cross) |

---

## Field Dialogue, String Archive, Choice Prompts, and Dialect Resolution

Disassembled from the dialogue VM jump table (`0x800A3648`, 60 opcode handlers), choice handler (`0x800C7734`..`0x800C77B0`, `0x800D1598`..`0x800D16CC`), and global string/dialect resolver (`0x800CF764`), verified against live Fort Dragonia Zappa/Kid dialogue (`i09`, `i11`, `i13`, `f04`, `w01`..`w06`), Arni Village choices (`ch0`..`ch2`), NPC speakers (`arni_d20`..`d24`), and closed-window states (`i06`, `b01`, `b12`, `p00`):

| Field | Address / Offset | Size | Verified Behavior |
| --- | --- | --- | --- |
| `dialogue_win_ptr` | `0x800E4190` | `u32` | Points to window struct when open; **not cleared on close** |
| Window open guard | `w+0x04`, `w+0x08`, `w+0x496` | `u32/u16` | Must equal `0xE100000A`, `0xE2000000`, `0x0280` to reject stale heap pointers |
| Window text ptrs | `w+0x49C`, `w+0x4A0`, `w+0x4A4`, `w+0x4A8` | `u32` | `cur`, `end`, `p0` (page/segment start, `!IsRamAddr` on World Map floating banners), `end2` (choice prompt text block start) |
| Speaker actor | `w+0x4BA` (`s16`) | actor idx | Indexes `[0x800E257C] + idx * 0x278 + 0xFE` (`s16 char_id`); valid character IDs are strictly `< 44` (`live_names_base` & `table[1]` have 44 playable entries, whereas IDs `>= 44` index status/combat strings like `"Poisoned"` and indicate an unnamed NPC) |
| Window flags & `dialogue_choice_cursor` | `w+0x548` (`u32`), `w+0x546/547` (`u8`) | `u32` / `u8` | Bits `0x0C00`: dialect/subroutine push depth (`w+0x4A4` holds parent pointer). Bit `0x00100000`: choice prompt active (`0x00010000` flag active); `(flags & 0x03FE) >> 1` = raw choice cursor row bounded by `[u8(w+0x546) .. u8(w+0x547)]` (`N of M`); option lines live at `*(w+0x4A8)` after leading `0x00`/`0x01`/`0x75` indents |
| `string_archive_ptr` | `0x8007E6B4` | `u32` | Points to archive (`0x8005783C`, 55 subtables): `0` Equip, `1` Chars (`0..43`), `3` Buttons, `4` Elements, `5` Key Items, `6` Monsters/NPCs, `7..43` Dialect |
| `live_names_base` | `0x800719B0` | `0x10` stride | Live player-entered character names (`cid < 44`) |
| `dialect_table` | `0x800E1D8C` | `u8[char_id]` | Dialect profile (`idx = u8(0x800E1D8C + cid) + 1`, except `tid == 38` uses `cid + 1`; non-playable NPC actors can hold `cid >= 44` such as `72`/`75`) |

### Character Map and Control Opcodes (`0x800A3648` / `0x800D1A24..0x800D2E00`)

- **Glyph encoding:** `0x32..0x4B` -> `'A'..'Z'` (`b + 0x0F`), `0x4C..0x65` -> `'a'..'z'` (`b + 0x15`), `0x28..0x31` -> `'0'..'9'` (`b + 8`), `0x1F`/`0x20` -> `' '`, `0x23` `'-'`, `0x26` `'.'`, `0x27` `'/'`, `0x67` `'!'`, `0x6A` `'%'`, `0x6B` `'&'`, `0x6D` `':'`, `0x6E` `'?'`, `0x73` `'''`, `0x21`/`0x22`/`0x7E`/`0x7F` `'"'`, `0xDB` `','`.
- **Icons expanded to words before stripping:** `0x80` Consumable Item, `0x81` Tech/Skill, `0x82` Trap Element, `0x83` Crafting Material, `0xB8` Summon Star, `0xCC` Circle (`0x800641A4 = 0x76543201`), `0xB6` Cross, `0xB9`/`0xBA` Face button.
- **Opcodes handled:** `0x00` end, `0x01`/`0x02`/`0x03` newline/page/wait, `0x07 lo hi` archive `table[0]` lookup, `0x08 cid` live/char name, `0x12 tok` dialect phrase (`table[tok + 6]`), `0x18 slot` party-slot name, `0x1B btn` `table[3]` button, `0x1C 00` capitalize next character, and 1-byte argument skips (`0x04,0x05,0x06,0x0A,0x0B,0x0E,0x10,0x15,0x16,0x17,0x19,0x1C,0x1E`). Element descriptions read `table[2][elem_id * 3 + 0..2]`.

---

## Field, Party Roster, Progression, and Deep Camp

Verified across `p2_camp`, `p2_camp2`, `p2_camp3`, `p2_camp4`, `p3_re/` (`r1B_village`, `arni_camp`, `mc_slot0..1`, `world_map`, `wm_camp_real`), plus MIPS disassembly of room loaders (`0x8001AC3C`, `0x800A5C80`, `0x800B590C`, `0x800BDCFC`), Camp Element allocation pick-list (`0x801DFCDC`, `0x801E23D8`, `0x801DFD00`), Memory Card UI (`0x801EB2A8`, `0x801EC584..0x801EC694`), grid pack helper (`0x800DD798`), and Equip stat calculator (`0x801E5B88`..`0x801E5FB8`):

| Field | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| `party_slots` | `0x8007E6C0` | `3 x u32` | Active party character IDs (`[0, 1, 14]` = Serge, Kid, Zappa; `0xFF` = empty) |
| `char_records` | `0x8006EBC8` | `0xCC` stride | 45 entries: `+0x16` HP (`u16`), `+0x18..+0x1D` (`u8`) base STR/RES/ACC/AGI/MAG/M.RES, `+0x20` Weapon, `+0x22` Armor, `+0x24/+0x26/+0x28` Accessories 1..3, `+0x30` (`u16[8]`) row-enable bitmask (bits `0..10`), `+0x40..` packed `u16` Element grid (max 48 slots ordered by set bits in `+0x30`, `0x4000` empty), `+0xB8` Max HP (`u16`) |
| `actor_count` | `0x800E2578` | `u8` | Number of active entries in the Field actor table |
| `actor_array_ptr` | `0x800E257C` | ptr | Field/World Map actors (`stride 0x278`, actor 1 = Serge): `+0x38` flags (`(f38 & 0x00200000) != 0 && (f38 & 0x00400000) == 0` isolates active NPCs/enemies/objects while excluding party/props; bit `0x00000100` marks enemies), `+0x3E` X, `+0x42` Y, `+0x46` Z (`s16`), `+0xFA` facing angle (`u16`: `0` East, `0x400` South, `0x800` West, `0xC00` North), `+0xFE` char ID (`s16`) |
| `camera_matrix` | `0x800E253C` | `9 x s16` | PS1 GTE 3x3 view matrix (`4096 = 1.0`): row 0 `(m[0], m[2])` = screen Right, row 2 `(m[6], m[8])` (negated row 1 fallback when degenerate) = screen Up |
| `gold` | `0x800719A8` | `u32` | Party Gold (`100` pre-battle -> `307` on Victory return to Field) |
| `star_level` | `0x80071C76` | `u16` | Current Star Level (`20` Fort Dragonia, `0` Arni early game) |
| `star_max` | `0x80071C74` | `u16` | Max Star Level (`20` Fort Dragonia, `0` Arni early game) |
| `owned_equip_ids` | `0x800712E0` | `384 x u16` | Owned Equipment/Material ID array indexed by Equip list buffers (`entry & 0x3FFF`) |
| `room_id` / `world_map_mode` | `0x8007E6E8` | `u16` | Stable room ID verified across 12 rooms + 60-frame idle (`0x0016..0x001A` Fort Dragonia, `0x001B` Arni Village, `0x001D` Serge's House, `0x001F` Serge's Bedroom, `0x0025` Arni Pier, `0x002D` Arni Cafe, `0x002F` Arni Hut, `0x00FC` El Nido World Map) |
| `area_id` | `0` (disqualified) | — | Candidate `0x80088FBC` changed mid-cutscene (`792->1011`) during live capture; kept `0` (fail closed) |
| `camp_party_count` | `0x801F3188` | `u32` | Active Camp party size (`1..3`) |
| `camp_top_cursor` | `0x801F31DC` | `u32` | `0` Status, `1` Elements, `2` Equip, `3` Items, `4` Customize, `5` Save/Load |
| `camp_elem_tab` | `0x801F31E4` | `u32` | `0` Use, `1` Allocate |
| `camp_save_cursor` | `0x801F31E8` | `u32` | `0` Save, `1` Load |
| `camp_memcard_slot` | `0x801F3CB0` | `u32` | `0` Slot 1, `1` Slot 2 when `camp_top_cursor == 5` and `camp_status_state == 1` (`0x50` card status msg) |
| `camp_elem_grid_col` | `0x801F3318` | `u32` | Elements grid column cursor (`0..7` = Lv `1..8`) |
| `camp_char_cursor` | `0x801F4100` | `u32` | Character-select cursor (`0..camp_party_count - 1`) |
| `camp_elem_action` | `0x801F4104` | `u32` | Elements `Use` (`0`) / `Allocate` (`1`) choice |
| `camp_entered_sub` | `0x801F4108` | `u32` | Entered Camp submenu (`0` Status, `1` Elements, `2` Equip, `3` Items) |
| `camp_status_state` | `0x801F4110` | `u32` | `1` Char select / Equip replacement / Element pick / MemCard slot select, `2` Elements Use/Allocate, `0x10` Status details, `0x50` MemCard status prompt |
| `camp_active_slot` | `0x801F4114` | `u32` | Active party slot (`0..2`) inside Camp submenus |
| `camp_sub_screen` | `0x801F4120` | `u32` | Subscreen transition/idle frame counter (reset to `0` by `0x801E60E0` during Equip slot transitions, settling at `0x0D` Elem Use, `0x0F` Elem Alloc, `0x11` Equip, `0x15` Items) |
| `camp_list_scroll` | `0x801F4128` | `u32` | Panel-0 scroll offset in Elements grid, Equip, and Items |
| `camp_items_cursor` | `0x801F4130` | `u32` | Panel-0 cursor row (Equip slot `0..4`, Element grid row, Items row) |
| `camp_list2_cursor` | `0x801F4134` | `u32` | Panel-1 replacement/pick cursor |
| `camp_list_count` | `0x801F4148` | `u32` | Filtered list entry count in Equip/Elements/Items |
| `camp_equip_stat_ptr` | `0x801F4280` | ptr | Points to Equip stat table (`0x80181FC4`, stride `0x1C`): `+4/+5/+6` (`u8`) ATK/DEF/HIT-or-EVD stats, `+8` (`u16`) accessory flags (`0x20` offensive ATK/MGC/ACC, `0x40` defensive DEF/M.DEF/EVD) |
| `camp_elem_pick_ids` | `0x801F4390` | `12 x s16` | Allocation Pick-List element IDs indexed by `camp_list2_cursor` (`0..11`) |
| `camp_elem_pick_ptr` | `0x801F4358` | ptr | Allocation Pick-List full `s16[]` element ID array indexed by `camp_list_scroll + camp_items_cursor` |
| `camp_list_buf_ptr` | `0x801F440C` | ptr | Points to `u16` filtered Equip/Key Item list buffer (`0x80187184`; `entry & 0x4000` = `Remove`, otherwise `entry & 0x3FFF` indexes `owned_equip_ids` in Equip or `table[5]` in Items) |

- **Equip Stat Delta Formulas (`0x801E5B88`..`0x801E5FB8`, verified on `p2_camp3/eqs0`):**
  - `ATK = rec[+0x18] + wpn[+4] + sum(acc[+4] if fl & 0x20)`
  - `DEF = rec[+0x19] + arm[+4] + sum(acc[+4] if fl & 0x40)`
  - `MGC = rec[+0x1C] + wpn[+5] + sum(acc[+5] if fl & 0x20)`
  - `M.DEF = rec[+0x1D] + arm[+5] + sum(acc[+5] if fl & 0x40)`
  - `HIT% = (rec[+0x1A] + sum(acc[+6]/3 if fl & 0x20)) * 2 / 3 + wpn[+6] / 3`
  - `EVD% = rec[+0x1B] + arm[+6] + sum(acc[+6] if fl & 0x40)`
- **Remaining Unmapped Fields (`0` in `CcMap`):** `title_menu_cursor`, `vib_cursor` (CPU reg `s4`), `area_id`, and `battle_elem_lv` (per-actor `+0x16E` used instead) remain `0`.

---

## Element Shop, Blacksmith, and World Map

Verified across `p3_re/` Element Shop (`es_top0..1`, `es_buy0..2`, `es_sell0`), Blacksmith (`ws_menu0`, `ws_list0`, `ws_wep0..1`), and El Nido World Map (`world_map`, `wm_camp_real`, `wm_far_ne`, `wm_clear`), plus MIPS disassembly of Shop handlers (`0x801D3A78..0x801D3BDC`, `0x801D4D2C..0x801D4F5C`, `0x801D93BC..0x801D9400`):

| Subsystem | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| Element Shop active / top / depth | `0x801DFD0C`, `0x801DFD08`, `0x801DFD1C` | `3 x u32` | `active == 1` when Element Shop open (`mode 0/2`, `fsid == 0x0025`, shop sig); `top` `0` Buy, `1` Sell; `depth` `0` top, `1`/`2` list |
| `shop_cursor` (Element Shop) | `0x801DFD28`, `0x801DFEAC` | `2 x u32` | List row cursor (`shop_cursor`) and scroll offset (`shop_elem_scroll`); item index `= scroll + cursor` (up to `0x801DFFCC` alloc count when Sell) |
| Element Shop list & prices | `0x801DFFB8`, `0x801DFFC0`, `0x80071760/8E0` | ptr / tables | `list_ptr` -> `s16[]` element IDs; `table_ptr + eid * 16 + 8` (`s16` buy price, `/ 4` sell price); owned element IDs (`0x80071760`, `192 x u16`) and allocated counts (`0x800718E0`, `192 x u8`) |
| Blacksmith active / top / depth / cat | `0x801DFDA0`, `0x801DFD9C`, `0x801DFDC8`, `0x801DFDCC` | `4 x u32` | `active == 1` when Blacksmith open; `top` `0` Forge, `1` Disassemble, `2` Sell; `depth` `0` top, `1`/`2` category, `16` item list; `cat` `0` Weapons, `1` Armor, `2` Accessories |
| Blacksmith cursor / scroll / list | `0x801DFDD8`, `0x801E0350`, `0x801E045C` | `2 x u32` + ptr | List row cursor (`shop_smith_cursor`), scroll offset (`shop_smith_scroll`), and `list_ptr -> s16[]` equip IDs resolved via `table[0]` |
| Blacksmith forge recipe | `0x801E02B4` | ptr | `u8[256][32]` needed counts behind the pointer (`0x801A2B8C` in the captures): row `equip_id * 32`, column `mat_id` 0..31; a nonzero byte is one Needed / Stock row |
| Blacksmith item attr | `0x801E02B8` | ptr | `256 x 12` byte records (`0x801A4B94`): `+8` s16 tier base value (Bone 10, Copper 25, Iron 70, Mythril 200, Denadorite 665, Rainbow Shell 1200), `+0x0A` low nibble category, `+0x0B` disassemble/sell flags |
| Owned equip quantities | `0x800715E0` | `384 x u8` | Parallel to `owned_equip_ids`: the count in slot N matches the item id in slot N; the blacksmith stock cache `0x801E02C8` (u32[32]) is refreshed from it on category entry and after forging |
| World Map banner & facing | `room_id == 0x00FC`, `dialogue_win_ptr`, `act[1]+0xFA` | `u16` / ptr | When `room_id == 0x00FC` (`mode == 0`, `sub == 0x01`), `act[1]` holds X/Z (`+0x3E`/`+0x46`) and heading (`+0xFA`); floating location banners reuse `dialogue_win_ptr` with `!IsRamAddr(w+0x4A4)` and `IsRamAddr(w+0x4A0)` scanning back to `0x05 0xFF` header |

---

## Fort Dragonia Battle Engine

Verified across `battle1`..`battle7` captures plus MIPS disassembly of stamina/HP deduction (`0x800D1658..0x800D1704`), loop stride (`0x800B8150: addiu s0, s0, 1080`), and Charge/Used-element slot checks (`0x800C9514`, `0x800D6158`, `0x800CD168`):

| Field | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| `battle_phase` | `0x800DB023` | `u8` | `1` Command menu, `2` Target or Element Grid, `3` Attack Level or Element Target, `5` Animation, `12` Victory/Power Up |
| `battle_cmd_mode` | `0x800DB028` | `u8` | `0` Attack flow, `1` Element flow |
| `battle_cursor` | `0x800DB026` | `u8` | Phase 1: `0..3` (`Attack`, `Element`, `Defend`, `Run Away`); Phase 3 Attack: `0..3` (`Lv1..3`, `Element`); Phase 2 Element Grid: `5 + row` |
| `battle_active_slot` | `0x800DB021` | `u8` | Acting party slot (`0..2`) |
| `battle_target_slot` | `0x800DB01A` | `u8` | Targeted entity slot (`0..5`) |
| `battle_hit_lv1/2/3` | `0x800DB066/68/65` | `u8` | Displayed Level 1/2/3 Hit% (e.g. `93% / 79% / 69%`, `98% / 91% / 84%`, `87% / 76% / 63%`) |
| `battle_elem_lv_col` | `0x800DAF86` | `u8` | Element Grid column `0..7` (Level `col + 1`) |
| `battle_entities` | `0x800DB078` | `0x438` stride | Slots `0..2` allies (`+0x14 == 1`, `+0x2D` char ID), `3..5` foes (`+0x14 == 0`, `+0xA0` monster ID -> `table[6]`): `+0x16` Max HP (`u16`), `+0xB8` Cur HP (`u16`), `+0xD6 + col*0x14 + row*2` Element grid (`u16`), `+0x16E` (`s16` Charge Level - 1), `+0x19E` Stamina x10 (`s16`, e.g. `-20 = Out -2.0`), `+0x1BC` (`s16` Max Grid Level - 1), `+0x1DE + col*0x14 + row*2` (`elem_addr + 0x108`) bit `0x0001` = Used/Expended slot |
| `battle_field_rings` | `0x80164F40` | `3 x u16` | Outer, Middle, Inner ring color IDs: `0` Green (`[4,3,0]`), `2` Black (`[2,3,4]`), `3` Red (`[3,4,3]`), `4` Yellow, `5` Blue (`[3,4,5]`), `1` White (by 6-color elimination) |

- **Unmapped Global Element Level (`battle_elem_lv = 0`):** Kept `0` because Charge Level and Max Grid Level read directly per-actor from `battle_entities + 0x16E` and `+0x1BC` (`ReadBattleCharge`).

---

## Configuration, Shop Quantities, and the Save Block Grid (Phase 4)

Verified across `cust_top`/`cust_0..5`/`c_r0a..r7b` (all eight rows, one right-press per row), `es_qty0/1`, `es_conf`, `es_sell_qty`, and live Save/Load runs with a card written in-session (`p0..p7`, `ld_blk0..2`), plus MIPS disassembly of the Configuration handler (`0x801E9D40`, `0x801E7E78`) and Shop quantity handler (`0x801D53DC`):

| Field | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| `config_bits` | `0x80071C78` | `u16` | Configuration toggle bitfield. A set bit selects the right-hand value. Default `0x0002` = Accuracy `Auto`; with the screen open the Vibration bit is also initialised (`0x0402`). |
| `config_row_masks` | `0x801F246C` | `8 x u32` | Per-row toggle masks, read live from the loaded overlay: row 0 Sound `0x004`, 1 Window Frame `0x008`, 2 Cursor Position `0x001`, 3 Accuracy Selection `0x002`, 4 Controller `0x100`, 5 Circle button `0x200`, 6 Vibration Function `0x400`, 7 Left Stick Sensitivity `0x800`. `FUN_801e7e78(row)` XORs `config_bits` with this mask. |
| `config_active` | `0x801F420C` | `u32` | `8` only while the Configuration window is open (all six row captures); `0` at the camp top menu and in Status/Equip/Shop/Memory Card screens. Used to keep `Customize, 5 of 6` from being read as an open settings row. |
| `camp_items_cursor` (Configuration row) | `0x801F4130` | `u32` | Row cursor `0..7` inside Configuration (same word as the Items row). |
| `shop_elem_qty` | `0x801DFD34` | `u32` | Quantity in the Element Shop Buy/Sell prompt (`1`, then `10` after held Up); clamped `1..count` by `0x801D53DC`. |
| `shop_elem_confirm` | `0x801DFEA4` | `u32` | `0` list/off, `1` Buy quantity, `2` Sell quantity. |
| `shop_elem_total` | `0x801DFFC8` | `u32` | Post-confirmation gold moved (`10` after buying one 10G Tablet); the on-screen `Price` is recomputed each frame from the price table, so the adapter multiplies unit price by quantity itself. |
| `memcard_block` | `0x801F3C68` | `u32` | Save/Load block cursor `0..15`, laid out as an 8-column × 2-row grid: Down from block 1 moves to `8` (block 9), Right steps `+1`. Value `15` is the unused sixteenth cell. |
| Save/Load card-list state | `0x801F4110` | `u32` | `0x10` = Save block grid, `0x20` = Load block grid, `0x11` = save-in-progress/confirm, `0x50` = card status. |

- **Why block contents stay unspoken:** the save icon, leader name, star level, playtime, gold, and chapter line on the block-details panel are read by the game from the emulated memory card through BIOS calls. No copy of those fields exists in main RAM (an occupied-vs-empty diff of `ld_blk0/1/2` found no stable main-RAM word), so the adapter names the block and mode only, and fails closed rather than guessing occupancy.
- **Blacksmith filtered lists:** an entry of `0xFFFF` (or `0`) means the category has no stockpiled candidates (for example Weapons with all three equipped); the list pointer `0x801E045C` is valid but the buffer is empty, which previously produced a phantom `slot 1`.
- **Blacksmith forge fee and materials:** the Needed / Stock panel loops material ids 0..31 over the recipe row for the selected equip id; the fee is computed at `0x801D9404`: sum every nonzero need into `total_need`, take the highest nonzero material id below 7 as `tier_mat`, unit fee is `200` when `tier_mat == 0` else the tier's s16 base at item attr `+8` times 10 / 5 (so base times 2), and the final fee is unit fee times `total_need`. Reading the recipe and attr pointers from `ws_wep0.ram` gives Ivory Dagger 39 as Bone 1, Fang 1, fee 40; Bone Glove 117 as Bone 1, Leather 1, fee 40; Ivory Vest 156 as Bone 1, Fur 1, fee 40; and Ivory Mail 150 as Bone 1, Humour 1, Scale 1, fee 60, matching the rendered screens. A live harness run that poked Bone quantity 1 and Fur quantity 2 into `0x800712E0`/`0x800715E0` and opened Armor showed Bone 1 / 1 and Fur 1 / 2 for Ivory Vest, and the stock cache at `0x801E02C8` read 1 and 2.

---

## Battle Narration (Phase 5)

Measured with 2-frame captures across a party attack (`b13_after_hit` → `d000..d047`) and an enemy attack (`t13` → `z000..z030`, Zappa 235 → 228), plus the full-battle run used in the design transcript.

| Selection read | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| `battle_active_slot` (actor) | `0x800DB021` | `u8` | Party slot `0..2` whose menu is open. |
| `battle_target_slot` | `0x800DB01A` | `u8` | Phase 2/mode 0 picks the attack target; phase 3/mode 1 picks the Element target (`0..5`). |
| `battle_cursor` (level / grid row) | `0x800DB026` | `u8` | Phase 3/mode 0: `0..2` = Lv1..Lv3, `3` = Element entry. Phase 2/mode 1: `5 + row`. |
| Element id under cursor | `battle_entities + 0xD6 + col*0x14 + row*2` | `u16` | Resolved with `CurrentBattleElementAtCursor`; `0x4000` = empty slot. |
| `battle_elem_lv_col` | `0x800DAF86` | `u8` | Element grid column `0..7`. |

- **Multi-hit latch:** the level menu keeps moving after the confirm (`cur 2 -> 1`, hit% `98/91/84 -> 99/99/97`) while the attack animation plays. A hit therefore names the action only on the first damage of an action; the latch clears when the battle re-enters the target/level menu (phase or mode changes), not on a cursor move inside the same menu.
- **Enemy turns leave no attacker in main RAM:** across the enemy attack, every ally entity changes only `+0xB8` (HP) and `+0x16C` (`6 -> 3`, a shared pose word); no entity or global word carried the attacker slot. The battle header words `0x800DB034`/`0x800DB03C`/`0x800DB040` change at execution (`0x01000000 -> 0`, `6 -> 3`, `0x16 -> 0x10`) but hold timers/flags, not slot ids. The adapter names the attacker only when exactly one enemy is alive and otherwise says `An enemy`. A status tick is indistinguishable from an enemy hit in these fields and is reported the same way.
- **Victory gains:** base stats live at `char_records + 0x18..0x1D` (STR, RES, ACC, AGI, MAG, M.RES), max HP at `+0xB8`, and the star counter at `0x80071C76`; comparing the pre-battle snapshot to the post-battle Field is how `Star level 21; Serge max HP +1, STR +1` is produced.

---

## Shop Stock and Purchase Confirmation (Phase 6)

Verified with two live Tablet buys (`sb0..sb4`, gold 100 → 90 → 80) and the stockpiled counter shown on the same screens.

| Field | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| `shop_elem_stock` | `0x801DFFC8` | `u32` | Stockpiled count for the hovered Element: `0` before buying, `1` after one Tablet, `2` after the second. |
| `shop_elem_qty` | `0x801DFD34` | `u32` | Quantity in the Buy/Sell prompt. |
| `shop_elem_confirm` | `0x801DFEA4` | `u32` | `1` Buy quantity, `2` Sell quantity, `0` back on the list. |
| `gold` | `0x800719A8` | `u32` | Purchase confirmation is the gold delta across the frame the prompt closes: −10 for a Tablet buy, +price/4 for a sell. |

- The item, quantity and unit price are latched on the last frame with `shop_elem_confirm == 1|2`, then matched against the gold movement three frames later (the shop debounce), which is what produces `Bought Item Tablet, 1, 10 gold, 90 gold left`.
- A sell prompt with `shop_elem_stock == 0` shows a notice instead of a number; the adapter says `no stockpiled copies`.

---

## Memory Card Bytes (Phase 6)

The save medium reaches adapters through a new optional Host verb, `Host::read_save_card(ctx, buf, cap)`, implemented by PCSX ReARMed as `ps1_memory_card` and exposed through `OgaCoreOps.read_save_card`; `pokecore` forwards it. The harness takes an optional fifth argument naming a `card.mcd`, so a card written in one run can be read in the next.

| Offset in a block | Size | Meaning |
| --- | --- | --- |
| block data | — | `0x2000 + block * 0x2000` (blocks `0..14`) |
| `+0x00` | 2 | `"SC"` marks the first block of a save; byte `+0x03` is the block count. |
| `+0x04` | 28 | Shift-JIS title (Chrono Cross). |
| `+0x28` | 10 | Leader name, CC-encoded (the same glyph table as dialogue), NUL/space padded. |
| `+0x37` | `u32` | Play time in frames at 60 fps (`39173` = 10:52.9). |
| `+0x3B` | `u32` | Gold (`100`). |

- Verified against a card the game wrote itself (block 1: `Serge`, 10:52.9, 100G) and against the parsed copy the block-details panel keeps in RAM at `0x801F4510`, which carries the same fields (its playtime advances live while the card holds the moment of the save).
- Star level and the location/chapter line were not found at fixed offsets with confidence; the adapter therefore speaks name, play time and gold, and says `empty` only for an all-zero block, rather than guessing the rest.

---

## Late-Game Shakedown (Phase 8)

Measured with a disc-2 GameFAQs save (`air_luigi`, five Chrono Cross blocks, party Serge/Karsh/Fargo at star 36, 157,125 gold), loaded from `cc_late.mcd` through the title's Continue flow.

| Item | Address | Verified Behavior |
| --- | --- | --- |
| Another World map room | `0x8007E6E8` | `0x00FF` on the sea map of Another World (`0x00FC` is Home's). The old `0x00FC`-only test read the map as a field and announced `Field, room 255`. |
| Title menu cursor | `0x801FFD5C` | `0` = New Game, `1` = Continue; Down wraps `0 -> 1 -> 0`, Up returns to `1`. This is the RAM mirror the title menu handler needed; `vib_cursor` remains register-only. |
| Card slot vs vibration | `0x801F4110` + `0x801F4108` | `0x801F4110 == 1` is shared by the vibration prompt and the card-slot chooser. The card path has `0x801F4108 == 1`; the vibration prompt has it at `0`. |
| Title block list | `0x801F4110` | `0x20` on the Load block grid reached from Continue; the grid cursor is the same `0x801F3C68`. Field-screen id changes to `0x00ED` while the details panel is open, so detection must not depend on it. |
| Card directory filename | `0x80 + block*0x80 + 0x0A` | `BASLUSP01041…` for disc 1 and `BASLUSP01080…` for disc 2. Blocks holding other games carry other names, and the block-details panel numbers only Chrono Cross saves (`Block# 1` for the fourth card slot). |
| Block details play time | block `+0x37` | `u32` frames; the late save holds `7,992,238` frames = `37:00:03`, confirming the field spans hours (the earlier guard stopped at 16.7 hours). |
| Key Items list | `0x801F4444` (pointer), count `0x801F4148`, cursor `0x801F4130`, scroll `0x801F4128` | The Items screen's Key Items tab does not use the filtered Equip buffer at `0x801F440C`; the list is a `u16` array of table[5] ids (35 entries on this save), decoded with `DecodeKeyItemName`. |

- The list pointer at `0x801F4444` held `0x8016D020` with ids `1,2,3,4,5,6,8,11,18,20,22,23,25,26,27,…`, which decode to Tele-Porter, Shark Tooth, Astral Amulet, Green Tinkler, Beeba Flute, Einlanzer, Ice Breath, Big Egg, Aroma Pouch, Manor Key, Parlor Key, Prison Key, White Relic, Black Relic, Red Relic, matching the panel exactly.
- The world map has no destination menu: Cross on open water does nothing, and travel is by sailing into a location. Only the position/heading/banner reads apply.

---

## Field Interaction Cue (Phase 7)

The first attempt, around the `dlg_marge` conversation in Serge's House, found no cached interaction target and no dialogue on Cross from five positions and four facings; that conversation was scripted, so it proved nothing about range.

The second attempt used a real villager in Arni Village (`arni_d20`, room 27, actor 5/13 with `cid -1`), with the adapter's own scanner measuring directions:

| Player distance from the villager | Facing dot product | Cross result |
| --- | --- | --- |
| 77 | 0.99 | dialogue opened (`! Check out this sawfish!!!`) |
| 116 | 0.98 | dialogue opened |
| 126 | 1.00 | no dialogue |
| 145 | 1.00 | no dialogue |
| 176 | 1.00 | no dialogue |

- The player walked away facing right, then back facing left, so every test ended facing the villager; the only variable was distance. The boundary is between 116 and 126 units, so the adapter uses a 120-unit radius.
- Facing is part of the rule: every successful test had the target inside a forward cone (dot 0.98-0.99), and the cue therefore requires dot ≥ 0.3.
- Implementation: actor 1 is the player (`+0x3E`/`+0x46` position, `+0xFA` facing), the existing scanner supplies active actors, and the cue waits for ten still frames before speaking, once per approach. Leaving range or moving re-arms it.
- Platform note: `AdapterNoteSpoken("")` returns true without clearing the duplicate-line guard; `AdapterSpeechReset()` is the call that clears it. The cue uses the latter so a second approach speaks even when it is the last thing said.

---

## Save Panel Chapter Table (Phase 9)

The block-details panel's bottom two lines ("Terra Tower -" / "Caught in an echo of time...") are a **chapter entry**, not a room name. The save block carries a chapter id at `+0x40`; the save/load overlay holds the table that turns it into text.

| Field | Address / offset | Verified behavior |
| --- | --- | --- |
| Save chapter id | block `+0x40` (`u8`) | `0x08` Arni Village, `0xB8` The Arbiter of Time, `0xC3` Terra Tower, `0xCA` Chrono Cross, `0xD1` For all the Dreamers. A second late save reads `0xBC` and the panel still shows the `0xB8` entry, so the byte carries a low flag bit and the lookup is the greatest id at or below it. |
| Chapter table | `0x80171818` (disc 1 card screen), `0x80185818` (disc 2 card screen) | Entries `[id] "Location -\rSubtitle" 00 00`, in ascending id order, 29 entries, first `"An Ancient Fort -"`. The overlay moves between states, so the adapter finds the bank by that first string rather than a pinned address. |
| Chapter offset array | `0x801857A4` immediately before the strings in the disc-2 state | 29 `u32` offsets into the string bank, ending at `0x635`; the first string sits at bank `+0x74`. |
| Save block details | block `+0x28` name, `+0x37` frames, `+0x3B` gold, `+0x40` chapter | Phase 8 fields unchanged; `+0x40` is new. |

Measured entries (the adapter speaks the text before `" -"`):

| Id | Location line | Subtitle |
| --- | --- | --- |
| `0x00` | An Ancient Fort | Chasing phantoms in one's dreams... |
| `0x08` | Arni Village | Where the tides start to turn... |
| `0x10` | Opassa Beach | A calling from beyond time... |
| `0x18` | Arni Village | Nothing has changed but everything! |
| `0x1A` | Cape Howl | A reminder of one's former self... |
| `0x1C` | Heading North | In search of some answers... |
| `0x1E` | The Port Town of Termina | The pride of the Acacia Dragoons... |
| `0x24` | Viper Manor | Where lies the key to the past... |
| `0x34` | Guldove | Where ripples become waves... |
| `0x40` | Hermit's Hideaway | Meeting with the 'other' swordsman... |
| `0x48` | From Pirate Ship to Ghost Ship | A mariner's worst nightmare... |
| `0x50` | On to Water Dragon Isle | In search of the dragon blue... |
| `0x5C` | Fort Dragonia | Ancient dragons' dream in ruins... |
| `0x64` | Temporal Vortex | Where lost souls wander... |
| `0x6C` | Back from the Darkness | And on with a new journey... |
| `0x70` | The Lost Portal | Isolation of people from the world... |
| `0x74` | Termina | Knight or day...? |
| `0x7C` | Marbule | The village of the demi-humans... |
| `0x80` | The Masamune | The blood-stained sword of evil... |
| `0x8C` | The Dead Sea | A place forsaken by the gods... |
| `0x90` | A Portal Reopened | And the planet began to shake... |
| `0x9C` | Back to Viper Manor | A captive audience awaits... |
| `0xA4` | Surprise Attack!!! | Pursuers with heavy-hearts... |
| `0xAC` | To the Sea of Eden | Through the hidden holes in time... |
| `0xB8` | The Arbiter of Time | On whom the three Fates smile... |
| `0xC3` | Terra Tower | Caught in an echo of time... |
| `0xCA` | Chrono Cross | The point where destinies meet... |
| `0xD1` | For all the Dreamers | Our planet's dream is not over yet... |

- Verified against the panel on a six-save disc-2 card: block 1 `0xBC` → The Arbiter of Time, block 2 `0xC3` → Terra Tower, blocks 3-4 `0xCA` → Chrono Cross, blocks 5-6 `0xD1` → For all the Dreamers; and on the disc-1 Arni card `0x08` → Arni Village at 10:52, 100G.
- The strings are plain ASCII in RAM, but only while the save/load overlay is resident; nothing in the ordinary field state carries them.

---

## Room Names and World-Map Ids (Phase 10)

The room word at `0x8007E6E8` matches the numbering of the game's own debug map list (Chrono Compendium, *Chrono Cross File Structure*, "Debug Mode Map Digits"). The adapter embeds that list as `Core/cc_room_names.inc`: 544 numbered entries, 511 after dropping the debug-only rows (`Crash`, `Black screen`, `Title screen`, `Game Over screen`, `UNKNOWN`), with ` - ` read as `, ` and `(Home)`/`(Another)` read as `Home World`/`Another World`.

| Measured in play | Room word | Debug-list entry |
| --- | --- | --- |
| Arni (Home) | `27` | Arni (Home World) |
| Serge's House | `29` | Arni - Serge's House Living Room (Home) |
| Serge's Room | `31` | Arni - Serge's Room (Home) |
| Arni Dock | `37` | Arni Dock (Home) |
| Fort Dragonia, five rooms | `22`-`26` | Fort Dragonia - Second Story Elevator Lobby .. Dragon Tear Chamber Station |
| Home world map | `252` | El Nido Main Island (Home) |
| Another world map (sea) | `251` | El Nido (Another) |
| Another sea map, late story | `255` | Sea of Eden (Defense Activated) |

- The page's heading says "Subtract 8 for Equivalent Room #", but the room word matches the listed number in every measured case (Arni 27, Fort Dragonia 22-26, world maps 251/252/255). The subtraction applies to the digit typed into the debug menu, not to the room word.
- World-map ids are `250`-`253` and `255`: `250`/`251` are El Nido (Home/Another) and `252`/`253` are El Nido Main Island (Home/Another), with `255` the Sea of Eden map. Before this phase the adapter knew only `252` and `255`, so loading a disc-2 Terra Tower save, which starts on Another World's sea map (`251`), was read as a field and spoken as "Room 251".
- `328` is the one gap in the debug list, so an unnamed room still falls back to "Room N" instead of borrowing a neighbour.
- Names are spoken without the room number when known: "Arni, Serge's House Living Room, Home World", "Arni Dock, Home World", "Fort Dragonia, Second Story Elevator Lobby". Unnamed rooms keep "Room N".
- The old hand-written table's guessed names are superseded: room `45` is the game's "Arni - Leena's House (Home)" (it had been called Arni Cafe), and room `47` is "Arni - Kiki's House (Home)" (it had been called Arni Hut).
- The field room word survives into battle: the Fort Dragonia battle save `e10_late` reads room `23` (`Fort Dragonia - Second Story Teleporter Room`) while `screen=Battle`, so the battle entry line names the area from the first comma segment: `Battle at Fort Dragonia`.
- Disc 2 uses the same numbering. Loading the `Chrono Cross` block of a community card (a save made at an ending) resolved to entry `505`, and the adapter spoke `Scene, New Beginnings ending (Pearly Gates)`, matching the list's `505 - SCENE - New Beginnings ending (Pearly Gates)`.

---

## Battle Turn Order (Phase 12)

The battle entity's `+0x16C` (`s16`) is the action points remaining before that actor's next turn. Measured on the Fort Dragonia battle (`e10_late`):

| State | Party value | Alphabat B | Alphabat C |
| --- | --- | --- | --- |
| Loaded state | 8 | 6 | 3 |
| After one weak attack | 7 | 5 | 2 |
| After C crossed zero | 2 | 3 | acted, reset to 21 |

- A weak attack costs 1 action point, strong 2, fierce 3 and any Element 1 (Battle System Handbook). Every actor's counter drops by the cost; each enemy has its own threshold and resets to it after acting.
- The party's value is shared and stays equal across allies; enemy values differ, which is why they act at different times.
- The adapter speaks the nearest living enemy: `Zappa, Attack, 1 of 4, Alphabat C in 3`, `next enemy Alphabat C in 3` in `Status`, and `in N` per foe in `Enemies`.
- The same edge names an enemy attacker: latching the enemy whose count reaches zero (or resets from zero) for 420 frames turned `An enemy attacks Serge` into `Alphabat C attacks Serge` in a two-enemy battle. A 180-frame latch missed the hit at frame 831 because that animation ran longer; the live run caught it, and 420 covers it.

---

## Battle Status Mask (Phase 14)

`+0xB0` is an 8-byte (64-bit) status mask, and the same bits are mirrored at `+0x1B0`. Each status sets exactly one bit, measured by patching the active character's battle grid to one Element at a time and casting it on a target:

| Bit | Element cast | Effect read by the adapter |
| --- | --- | --- |
| 32 | HiRes | Defense up |
| 34 | Genius | Magic up |
| 38 | Strengthen | Attack up |
| 39 | BatEye | Hit down |
| 40 | LoRes | Defense down |
| 41 | Nimble | Evade up |
| 42 | Imbecile | Magic down |
| 43 | WeakMinded | M. Defense down |
| 44 | Ninety-Nine | Hit 99 |
| 47 | PhysNegate | Physical attacks nullified |
| 48 | MagNegate | Magic nullified |
| 49 | Vigora | Stamina held |

- Every cast set one bit and nothing else in the mask; the mirror at `+0x1B0` carried the identical bit.
- The adapter announces a newly set bit (`Serge: Hit 99`) and lists active statuses in the battle `Status` line.

### Ailment bits (Phase 18)

Ailments occupy the low 32 bits of the same `+0xB0` mask (byte 0 is bits 0-7). They are not rolled on the first cast after a state load, so the probing flow was: Zappa casts Ninety-Nine on Serge, then Serge (whose Element charge is poked to 5) casts one patched attack Element. Measured against the Fort Dragonia battle (`e10_buff`):

| Bit | Byte/bit | Ailment | Element cast on target | Sample |
| --- | --- | --- | --- | --- |
| 0 | byte0 `0x01` | Poison | Carnivore (15), all enemies | `Alphabat C` `0x00000001` |
| 3 | byte0 `0x08` | Burns | Inferno (9), all enemies | `Alphabat C` `0x00000008` |
| 4 | byte0 `0x10` | Sprain | Earthquake (21), all enemies | `Alphabat C` `0x00000010` |
| 5 | byte0 `0x20` | Flu | Deluge (3), all enemies | `Alphabat C` `0x00000020` |
| 8 | byte1 `0x01` | Afraid | AeroBlaster (17), single | `Alphabat B` `0x00000180` (with death bit) |
| 13 | byte1 `0x20` | Fatigued | MeteorShower (29), HolyLight (27) | `Alphabat C` `0x00002000` |
| 14 | byte1 `0x40` | Asleep | StarBurst (236) tech, DireaShadow (272) tech | `0x00004000`; DireaShadow gave `0x00006000` |
| 17 | byte2 `0x02` | Darkness | DarkBreath (494) or DarkMist (505), after clearing bit 17 of the target's immunity | `Alphabat B` `0x00020000` |
| 18 | byte2 `0x04` | Cursed | VoodooDance (239) tech | `Alphabat B` `0x00040000` (13 HP left) |
| 20 | byte2 `0x10` | Confused | MagmaBurst (11) element data | value `0x00100000` |
| 25 | byte3 `0x02` | Dizzy | ElectroBolt (23), single | `Alphabat B` `0x02000080` (with death bit) |
| 29 | byte3 `0x20` | Frozen | IceBlast (5), single | `Alphabat B` `0x20000000` (4 HP left) |

- The element battle-data table in RAM starts at physical `0x157574` (id 0, stride `0x2c`) and holds every element plus every Tech: ids 1-36 attack Elements, 37-48 summons, 49-84 buffs/debuffs, 85-96 cures, 97-107 items, 108-128 consumables, 136+ character and enemy Techs (names in archive table 4). Each record's status field at `+0x18..0x1B` is in the same byte order as the actor mask, and `+0x0A` is the status chance percent. Deluge `20 00 00 00`, Inferno `08 00 00 00`, Carnivore `01 00 00 00`, Earthquake `10 00 00 00`, AeroBlaster `00 01 00 00`, MeteorShower/HolyLight `00 20 00 00`, ElectroBolt `00 00 00 02`, IceBlast `00 00 00 20`, MagmaBurst `00 00 10 00`, StarBurst/MaxDefense `00 40 00 00`, DireaShadow `00 60 00 00`, VoodooDance `00 00 04 00`, HellSoul/HellBound/BlackHole `80 00 00 00` (death). Every bit measured above matches that table, which is why MagmaBurst's Confused bit is listed from the table alone.
- The community list on Chrono Compendium gives Frozen as `00 00 20 00`; the game's own IceBlast record and the measured actor mask both read `00 00 00 20` (bit 29), so the measured value wins.
- `0x80` (byte0 bit7) is the defeated/death bit (dead enemies read it).
- Techs can be cast from the player's Element grid the same way as Elements: patch a Tech id (for example 236 `StarBurst`, 239 `VoodooDance`, 272 `DireaShadow`, 149 `MaxDefense`) into the highlighted grid slot and the menu and cast routine accept it. Patching the record's chance byte (`0x157574 + id*0x2c + 0x0A`) to 100 in a state copy makes the status roll land, which is how Asleep and Cursed were sampled; the name and effect also agree with the game's own text (StarBurst "can cause Asleep", DireaShadow "Fatigued and Asleep", MaxDefense "bosses're Asleep", VoodooDance "curses your foe").
- DarkBreath and DarkMist never landed Darkness on the Alphabats because the enemy is immune to it. Each actor carries a base status immunity mask at `+0x0C` and a computed low mask at `+0x418`: Alphabats A, B and C read `0x000A0000` at `+0x0C` and `0x001A0000` at `+0x418` (bit 17 included), while the party reads `0x00000000` at `+0x418`. The battle status copy at `0x800C6BA4` reads `+0x18` and `+0x1C` of the element record, masks the high word with `0xE007FFFF`, and calls `0x800C692C`, which rolls the `+0x0A` chance against the target immunity at battle context `0x800DDC58` (`+0x30`). On a pass, `0x800C6670` ORs the bit into the actor's `+0xB0` and starts the timer. Clearing bit 17 in Alphabat B's immunity in a state copy (`0x800DC164` `0x000A0000` to `0x00080000`, `0x800DC570` `0x001A0000` to `0x00180000`) made DarkBreath and DarkMist set `0x00020000` on B's `+0xB0`, with the timer slot 9 at `+0x3E0` set to 38, while untouched Alphabat C stayed at zero. The hit-accuracy effect checks `+0x1B0` against `0x00020000` at `0x800C4BD0` and halves the accuracy at `0x800DDC8C` (verified in `~/cc-dark-re/dark494.ram` and `dark505.ram`).

---

## Opening Screens and Harness Pokes

- The title menu has two cursor positions, New Game (`0`) and Continue (`1`), read at `0x801FFD5C`. Up/Down wrap between them; there is no third title item. The `Vibration Function` screen the adapter detects as `VibrationMenu` is reached elsewhere and still has no mapped cursor.
- Name Entry: the letter grid's last row is the digits (row 7). Moving down again from that row reaches the Change name / Confirm / Default menu. The reader now appends `Down again for Confirm` when the grid cursor is on row 7, so the way out of the letters is spoken instead of only shown.
- The PCSX harness gained `poke ADDR VALUE [WIDTH]` (width 1, 2 or 4, default 2). It writes main RAM or scratchpad through the same address rules as `ps1_read`, so cheats and test pokes can be applied while the adapter is running: `poke 8006B456 0101 2` sets the debug flag.
- The debug map-select (R1 with `0x8006B456` set) opens under RetroArch + Beetle PSX HW but did not open in the PCSX harness on the same saves; the flag reads back as set, so the difference is in the harness's R1 path or core handler, not the poke.

---

## Still Unmeasured

- **Vibration Function menu.** Not reachable under PCSX ReARMed HLE. Up/Down only wrap New Game and Continue, and holding L3+R3 (the core's analog toggle, now exposed by the harness) did not add the option. The Camp Configuration row reads the same setting and is spoken.
- **Status ailments.** All twelve ailment bits are measured and spoken (Phase 18); Darkness needed the target's immunity bit 17 cleared before DarkBreath or DarkMist could land it. Battle status immunity masks at actor `+0x0C` and `+0x418` are now documented but not spoken.
