# Chrono Cross (PS1, SLUS-01041) — Memory Map and Engine Notes

Target image: **Chrono Cross (USA, Disc 1 — serial `SLUS01041`)** running under PCSX ReARMed HLE (`tools/ps1-map-harness`).
All addresses below are PS1 main RAM (`0x80000000`..`0x801FFFFF`, 2 MiB) measured strictly read-only across multiple live states (FMV, Title, New Game/Continue, Vibration Function, Name Entry, Fort Dragonia Intro Dialogue, Field Roam, Camp Menu, Fort Dragonia Intro Battle, and Victory/Power Up) plus MIPS disassembly where noted.

Per contributor policy, any address that could not be confirmed across two independent live checks stays `0` in `Core/cc_adapter.h` so the adapter fails closed rather than guessing.

---

## Global Screen and Overlay Discriminators

| Field | Address | Size | Verified Values / Evidence |
| --- | --- | --- | --- |
| `mode_byte` | `0x8006B479` | `u8` | `0` = FMV / Title / Vibration / Field, `1` = Battle / Victory, `2` = Name Entry / Camp Menu |
| `overlay_base` | `0x8006B438` | `u32` | `0x8017766C` = Camp Menu (constant across all Camp subscreens & Save/Load), `0x8016C0AC` = Battle / Victory, `0` = Title / Name Entry / Field |
| `sub_mode` | `0x8006CEC0` | `u32` | `0x11` = FMV, `0x01` = Title Press Start / Field / Battle, `0x26` = Name Entry / Camp Menu, `0x27` = Title Menu / Vibration / Save-Load |
| `field_screen_id` | `0x800878F8` | `u32` | `0x0943` = Title Press Start, `0x0025` = Menus/Name Entry/Camp, `0x00ED` = Field/Save-Load/Victory, `0x09DF` = Load/Transition, `0x0C77`/`0x0FD9`/`0x10E3` = Battle |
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

## Field Dialogue, String Archive, and Dialect Resolution

Disassembled from the dialogue VM jump table (`0x800A3648`, 60 opcode handlers) and global string/dialect resolver (`0x800CF764`), verified against live Fort Dragonia Zappa/Kid dialogue (`i09`, `i11`, `i13`, `f04`, `w01`..`w06`) and closed-window states (`i06`, `b01`, `b12`, `p00`):

| Field | Address / Offset | Size | Verified Behavior |
| --- | --- | --- | --- |
| `dialogue_win_ptr` | `0x800E4190` | `u32` | Points to window struct when open; **not cleared on close** |
| Window open guard | `w+0x04`, `w+0x08`, `w+0x496` | `u32/u16` | Must equal `0xE100000A`, `0xE2000000`, `0x0280` to reject stale heap pointers |
| Window text ptrs | `w+0x49C`, `w+0x4A0`, `w+0x4A4`, `w+0x4A8` | `u32` | `cur`, `end`, `p0` (page/segment start), `end2` |
| Speaker actor | `w+0x4BA` (`s16`) | actor idx | Indexes `[0x800E257C] + idx * 0x278 + 0xFE` (`s16 char_id`, e.g. `actor 3 -> 14 = Zappa`, `-1 -> 0`) |
| Window flags | `w+0x548` | `u32` | Bits `0x0C00`: dialect/subroutine push depth (`w+0x4A4` holds parent pointer); bit `0x00100000`: choice prompt |
| `string_archive_ptr` | `0x8007E6B4` | `u32` | Points to archive (`0x8005783C`, 55 subtables): `0` Equip, `1` Chars, `3` Buttons, `4` Elements, `5` Key Items, `6` Monsters/NPCs, `7..43` Dialect |
| `live_names_base` | `0x800719B0` | `0x10` stride | Live player-entered character names (`cid < 44`) |
| `dialect_table` | `0x800E1D8C` | `u8[char_id]` | Dialect profile (`idx = u8(0x800E1D8C + cid) + 1`, except `tid == 38` uses `cid + 1`) |

### Character Map and Control Opcodes (`0x800A3648` / `0x800D1A24..0x800D2E00`)

- **Glyph encoding:** `0x32..0x4B` -> `'A'..'Z'` (`b + 0x0F`), `0x4C..0x65` -> `'a'..'z'` (`b + 0x15`), `0x28..0x31` -> `'0'..'9'` (`b + 8`), `0x1F`/`0x20` -> `' '`, `0x23` `'-'`, `0x26` `'.'`, `0x27` `'/'`, `0x67` `'!'`, `0x6A` `'%'`, `0x6B` `'&'`, `0x6D` `':'`, `0x6E` `'?'`, `0x73` `'\''`, `0x21`/`0x22`/`0x7E`/`0x7F` `'"'`, `0xDB` `','`.
- **Icons expanded to words before stripping:** `0x80` Consumable Item, `0x81` Tech/Skill, `0x82` Trap Element, `0x83` Crafting Material, `0xB8` Summon Star, `0xCC` Circle (`0x800641A4 = 0x76543201`), `0xB6` Cross, `0xB9`/`0xBA` Face button.
- **Opcodes handled:** `0x00` end, `0x01`/`0x02`/`0x03` newline/page/wait, `0x07 lo hi` archive `table[0]` lookup, `0x08 cid` live/char name, `0x12 tok` dialect phrase (`table[tok + 6]`), `0x18 slot` party-slot name, `0x1B btn` `table[3]` button, `0x1C 00` capitalize next character, and 1-byte argument skips (`0x04,0x05,0x06,0x0A,0x0B,0x0E,0x10,0x15,0x16,0x17,0x19,0x1C,0x1E`). Element descriptions read `table[2][elem_id * 3 + 0..2]`.

---

## Field, Party Roster, Progression, and Deep Camp

Verified across `p2_camp`, `p2_camp2`, `p2_camp3` (`eqc0..eqs4`, `eqlist0..2`, `it0..it_right`, `mc0..2`), `p2_camp4` (`cs0..cs2`, `cs1_det`, `al_00..al_pick1`, `r43_0..1`), `w13`, `step_05`, `step_10`, and `sweep4`, plus MIPS disassembly of the grid pack helper (`0x800DD798`) and Equip stat calculator (`0x801E5B88`..`0x801E5FB8`):

| Field | Address | Size | Verified Behavior |
| --- | --- | --- | --- |
| `party_slots` | `0x8007E6C0` | `3 x u32` | Active party character IDs (`[0, 1, 14]` = Serge, Kid, Zappa; `0xFF` = empty) |
| `char_records` | `0x8006EBC8` | `0xCC` stride | 45 entries: `+0x16` HP (`u16`), `+0x18..+0x1D` (`u8`) base STR/RES/ACC/AGI/MAG/M.RES, `+0x20` Weapon, `+0x22` Armor, `+0x24/+0x26/+0x28` Accessories 1..3, `+0x30` (`u16[8]`) row-enable bitmask (bits `0..10`), `+0x40..` packed `u16` Element grid (max 48 slots ordered by set bits in `+0x30`, `0x4000` empty), `+0xB8` Max HP (`u16`) |
| `actor_count` | `0x800E2578` | `u8` | Number of active entries in the Field actor table |
| `actor_array_ptr` | `0x800E257C` | ptr | Field actors (`stride 0x278`, actor 1 = Serge): `+0x38` flags (`(f38 & 0x00200000) != 0 && (f38 & 0x00400000) == 0` isolates active NPCs/enemies/objects while excluding party/props; bit `0x00000100` marks enemies), `+0x3E` X, `+0x42` Y, `+0x46` Z (`s16`), `+0xFE` char ID (`s16`) |
| `camera_matrix` | `0x800E253C` | `9 x s16` | PS1 GTE 3x3 view matrix (`4096 = 1.0`): row 0 `(m[0], m[2])` = screen Right, row 2 `(m[6], m[8])` (negated row 1 fallback when degenerate) = screen Up |
| `gold` | `0x800719A8` | `u32` | Party Gold (`100` pre-battle -> `307` on Victory return to Field) |
| `star_level` | `0x80071C76` | `u16` | Current Star Level (`20`) |
| `star_max` | `0x80071C74` | `u16` | Max Star Level (`20`) |
| `owned_equip_ids` | `0x800712E0` | `384 x u16` | Owned Equipment/Material ID array indexed by Equip list buffers (`entry & 0x3FFF`) |
| `room_id` | `0` (disqualified) | — | Candidate `0x80088900` oscillated `50/53/55/57` during idle Fort Dragonia dialogue; candidate `0x8006E8CC` ticked upward with elapsed time (`35->36`, `42->43`, `41->42`); kept `0` (fail closed) |
| `area_id` | `0` (disqualified) | — | Candidate `0x80088FBC` changed mid-cutscene (`792->1011`) during live capture; kept `0` (fail closed) |
| `camp_party_count` | `0x801F3188` | `u32` | Active Camp party size (`1..3`) |
| `camp_top_cursor` | `0x801F31DC` | `u32` | `0` Status, `1` Elements, `2` Equip, `3` Items, `4` Customize, `5` Save/Load |
| `camp_elem_tab` | `0x801F31E4` | `u32` | `0` Use, `1` Allocate |
| `camp_save_cursor` | `0x801F31E8` | `u32` | `0` Save, `1` Load |
| `camp_elem_grid_col` | `0x801F3318` | `u32` | Elements grid column cursor (`0..7` = Lv `1..8`) |
| `camp_char_cursor` | `0x801F4100` | `u32` | Character-select cursor (`0..camp_party_count - 1`) |
| `camp_elem_action` | `0x801F4104` | `u32` | Elements `Use` (`0`) / `Allocate` (`1`) choice |
| `camp_entered_sub` | `0x801F4108` | `u32` | Entered Camp submenu (`0` Status, `1` Elements, `2` Equip, `3` Items) |
| `camp_status_state` | `0x801F4110` | `u32` | `1` Char select / Equip replacement / Element pick, `2` Elements Use/Allocate, `0x10` Status details |
| `camp_active_slot` | `0x801F4114` | `u32` | Active party slot (`0..2`) inside Camp submenus |
| `camp_sub_screen` | `0x801F4120` | `u32` | Subscreen transition/idle frame counter (reset to `0` by `0x801E60E0` during Equip slot transitions, settling at `0x0D` Elem Use, `0x0F` Elem Alloc, `0x11` Equip, `0x15` Items) |
| `camp_list_scroll` | `0x801F4128` | `u32` | Panel-0 scroll offset in Elements grid, Equip, and Items |
| `camp_items_cursor` | `0x801F4130` | `u32` | Panel-0 cursor row (Equip slot `0..4`, Element grid row, Items row) |
| `camp_list2_cursor` | `0x801F4134` | `u32` | Panel-1 replacement/pick cursor |
| `camp_list_count` | `0x801F4148` | `u32` | Filtered list entry count in Equip/Elements/Items |
| `camp_equip_stat_ptr` | `0x801F4280` | ptr | Points to Equip stat table (`0x80181FC4`, stride `0x1C`): `+4/+5/+6` (`u8`) ATK/DEF/HIT-or-EVD stats, `+8` (`u16`) accessory flags (`0x20` offensive ATK/MGC/ACC, `0x40` defensive DEF/M.DEF/EVD) |
| `camp_list_buf_ptr` | `0x801F440C` | ptr | Points to `u16` filtered Equip/Key Item list buffer (`0x80187184`; `entry & 0x4000` = `Remove`, otherwise `entry & 0x3FFF` indexes `owned_equip_ids` in Equip or `table[5]` in Items) |

- **Equip Stat Delta Formulas (`0x801E5B88`..`0x801E5FB8`, verified on `p2_camp3/eqs0`):**
  - `ATK = rec[+0x18] + wpn[+4] + sum(acc[+4] if fl & 0x20)`
  - `DEF = rec[+0x19] + arm[+4] + sum(acc[+4] if fl & 0x40)`
  - `MGC = rec[+0x1C] + wpn[+5] + sum(acc[+5] if fl & 0x20)`
  - `M.DEF = rec[+0x1D] + arm[+5] + sum(acc[+5] if fl & 0x40)`
  - `HIT% = (rec[+0x1A] + sum(acc[+6]/3 if fl & 0x20)) * 2 / 3 + wpn[+6] / 3`
  - `EVD% = rec[+0x1B] + arm[+6] + sum(acc[+6] if fl & 0x40)`
- **Unmapped Progression / Later-Area Fields (`0` in `CcMap`):** `title_menu_cursor`, `vib_cursor` (CPU reg `s4`), `room_id`, `area_id`, `camp_memcard_slot`, `dialogue_choice_cursor`, `shop_cursor`, and `world_map_mode` remain `0` pending later-area progression captures (Fort Dragonia push reached `room 43` bridge without hitting Shops or World Map).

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
