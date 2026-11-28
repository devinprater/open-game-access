# Chrono Cross Adapter Design (`Core/cc_adapter.cpp`)

Game: **Chrono Cross (USA, Disc 1 — serial `SLUS01041`)**
Backend: PCSX ReARMed HLE (`Core/ps1_core.cpp`) via `Host` read-only RAM callbacks.

---

## Scope and Fail-Closed Boundaries

The adapter (`kChronoCross`) reads PS1 main RAM (`0x80000000`..`0x801FFFFF`) strictly read-only across Field, Camp, Name Entry, Battle, and Victory:

- **Screen & Overlay Discrimination (4-frame debounce + active-actor Field recovery):** `Fmv` (`Cutscene`), `TitlePressStart`, `TitleMenu` (`New Game or Continue`), `VibrationMenu`, `NameEntry`, `Field`, `CampMenu`, `Battle`, and `Victory` (with an active-actor check in `DetectRawScreen` for Victory -> Field return when overlay/mode lag).
- **Name Entry:** Side menu (`Change name`, `Confirm`, `Default` with `N of 3`), full 7x10 character grid (`A-Z`, `a-z`, `0-9`, and empty/blank cells), and live echo when typing or deleting letters in the name buffer.
- **Field, Dialogue & Nearby Scanner:** Stale-window signature guard (`0xE100000A`, `0xE2000000`, `0x0280`), speaker lookup via actor `char_id`, global string archive and dialect resolver (`0x800CF764`, `0x07`/`0x08`/`0x12`/`0x18`/`0x1B` opcodes), `gold` & `star_level`/`star_max`, post-battle Victory summary (`Victory summary: gained X gold, total Y; <Ally> max HP +Z`), and on-demand camera-relative nearby interactable scanner (`Command::Guide` sorts active Field objects/enemies nearest-first via `(f38 & 0x00200000) != 0 && (f38 & 0x00400000) == 0`, projects onto `camera_matrix` right/up steps, and resets after 300 frames or target-count changes).
- **Deep Camp Menu:** Top menu (`Status`, `Elements`, `Equip`, `Items`, `Customize`, `Save or Load`, with `N of 6`), Status character select (`1 of N` with HP) and details (STR/RES/ACC/AGI/MAG/M.RES, Weapon, Armor, Accessories 1..3), Elements `Use`/`Allocate` choice + `ReadCharGridElement` (`+0x30` mask & `+0x40` packed grid) + full Element descriptions (`table[2][eid * 3 + 0..2]`) on explicit commands, Equip slot browsing (`Weapon`..`Accessory 3`), Equip replacement list with live `ATK`/`DEF`/`HIT%`/`EVD%`/`MGC`/`M.DEF` deltas (`Remove` and owned gear), Items / Key Items (`table[5]`, `Items screen, Key Items empty` vs item slot), and Save/Load + Memory Card slot prompt. Debounced with `kCampDebounceFrames = 3`, `kCampSubExitDebounceFrames = 12` when `camp_sub_screen` transiently resets to `0` during Equip slot transitions (`0x801E60E0`), and a `raw == CcScreen::CampMenu` exit guard in `OnFrame()` so stale Field/Battle RAM cannot leak speech during the 4-frame screen exit window.
- **Fort Dragonia Battle & Audio Cues:** Acting ally tracking with `Charge C of M` (`+0x16E`/`+0x1BC`), Top Command cursor (`Attack..Run Away`), Attack/Element Targets, Attack Level Hit%, Element Grid cursor resolving the active character's element name plus `, used` (`+0x1DE` bit `0x0001`) / `, needs level N` / on-demand Element descriptions (`MenuState`/`Guide`), concise HP-loss / defeat callouts, 3-ring Field Effect shifts, and stereo `CueSnapshot` hit beeps (`foe_beep` at `+0.8` pan, `own_beep` at `-0.8` pan, frequency scaled `220..880 Hz` by remaining HP fraction).
- **Fail-Closed Features (`0` in `CcMap`):** `title_menu_cursor` and `vib_cursor` (CPU reg `s4`), `room_id` (`0x80088900` cycled during idle dialogue and `0x8006E8CC` ticked upward with elapsed frames/time), `area_id` (`0x80088FBC` changed `792->1011` mid-cutscene), `battle_elem_lv` (per-actor `+0x16E` used instead), `camp_memcard_slot`, `dialogue_choice_cursor`, `shop_cursor`, and `world_map_mode` remain `0` and emit a single `UNREAD cc:` diagnostic log on attach rather than guessing unverified addresses.

---

## Accessibility Tricks Applied

From `docs/accessibility-tricks.md`, `docs/research/applying-the-mod-research.md`, and `docs/mod-mining/ff-mods-mining-2026-11-06.md`:

| Technique | Reference | How `cc_adapter.cpp` Uses It |
| --- | --- | --- |
| Speech priority separation | §15.1 / applying-the-mod-research | `Priority::High` (interrupt) is used strictly inside player-requested `command()` handlers; `on_frame()` uses `Priority::Normal` (`screen`, `menu`, `dialogue`, `combat`, `field_effect`) and `Priority::Low` (`room`). |
| Icon-to-word expansion before tag stripping | §15.10 | Control/icon glyph bytes (`0x80` Item, `0x81` Tech, `0x82` Trap, `0x83` Material, `0xB8` Summon, `0xCC` Circle, `0xB6` Cross, `0xB9`/`0xBA` Face) expand into English words before unknown bytes are skipped. |
| Concise cursor + on-demand description split | §1.8 / §15.2 | Scrolling Element grids in Camp/Battle speaks slot/name (`+ , used` / `, needs level N`), while `MenuState`/`Guide`/`Objective`/`WhereAmI` appends full Element descriptions (`table[2]`) and `Guide` cycles nearby targets (`1 of N`) without frame spam. |
| Brief combat callouts & directional health beeps | §15.4 / Pokémon Stadium design | Battle HP drops speak concise delta + remaining HP (`Alphabat A took 47, 48 left`) and trigger `CueSnapshot` stereo hit beeps instead of dumping full multi-line battle stats on every frame. |
| Stale pointer & fade/redraw debounce guards | KhBBS / MKT safety contracts | Uses `kDebounceFrames = 4` steady mode samples, `kCampSubExitDebounceFrames = 12` to suppress Equip slot redraw `sub = 0` resets, `raw == CcScreen::CampMenu` guard on exit, GPU command-header magic before `dialogue_win_ptr`, and scroll-tail deduplication. |
| Honest `UNREAD` logging | §25.3 | Logs unmapped register-only or unconfirmed `CcMap` fields once at `attach()` and keeps every `0` field cleanly disabled in code. |

---

## Command / Key Mapping

| Command | Outside Battle | In Battle |
| --- | --- | --- |
| `WhereAmI` | Screen, Field X/Y/Z coords + active dialogue, Name Entry state, or Camp submenu + Element desc | Active menu state + Charge Level + Element desc |
| `Objective` | `Explore Field`, `gold`, `Star X of Y`, persistent post-battle Victory summary; Camp submenu + Element desc + `gold` | Active menu state + Charge Level + 3-ring Field Effect |
| `Status` | Active party `HP of MaxHP`, `gold`, and `Star X of Y` | Active party `HP of MaxHP`, `Sta`, `Charge C of M`, and 3-ring Field Effect |
| `NextAlly` / `PrevAlly` | Cycle active allies with HP, STR/RES/MAG, Weapon, and Armor | Cycle battle allies with HP, Stamina, and `Charge C of M` |
| `NextEnemy` / `PrevEnemy` | Reports `Not in battle` | Cycle living enemy slots with duplicate-suffix name (`Alphabat A`, `B`), HP, and `N of total` |
| `Enemies` | Reports `Not in battle` | Lists all surviving enemies with current/max HP |
| `MenuState` | Repeats Name Entry item/grid cell, Camp submenu + Element desc, or open dialogue | Repeats current Battle menu selection, Hit%, or Element grid entry + Element desc |
| `Guide` | Cycles nearby active Field objects/enemies nearest-first with camera-relative step directions; Camp submenu + desc otherwise | Repeats current Battle menu selection + Charge Level + Element desc |
| `DumpState` | Logs raw mode/overlay/battle/room state words and speaks confirmation | Same |

---

## Live Headless Run Transcript (`SLUS01041`)

### Phase 1 Transcript (FMV, Title/Vibration, Name Entry, Field Dialogue, Basic Camp/Battle)

```text
serial=SLUS01041 hle=1 fps=60.00
[0] LOG: UNREAD cc: title_menu_cursor, vib_cursor, room_id, battle_elem_lv, gold, star_level remain 0 (unmapped)
[0] LOG: cc: attached SLUS01041
[0] ADAPTER: cc (Chrono Cross) serial=SLUS01041
[4] SAY: Cutscene
[8] SAY: Cutscene
[12] SAY: Title, press Start
[16] SAY: Title, press Start
[20] SAY: Title menu, New Game or Continue
[24] SAY: Title menu, New Game or Continue
[28] SAY: Vibration Function menu
[98] SAY: Vibration Function menu
[232] SAY: Name Entry
[232] SAY: Change name, 1 of 3, name Serge
[263] SAY: Confirm, 2 of 3
[293] SAY: Default, 3 of 3
[323] SAY: Confirm, 2 of 3
[347] SAY: Change name, 1 of 3
[371] SAY: A, row 1 column 1, name Serge
[411] SAY: B
[441] SAY: L
[471] SAY: Name erge
[501] SAY: Name Lerge
[530] SAY: L, row 2 column 2, name Lerge
[530] SAY: L, row 2 column 2, name Lerge
[534] SAY: Field
[534] SAY: Area 78
[534] SAY: Kid: Just you wait, Lynx! Today's gonna be the day of reckonin'!!! Say yer prayers! ...Not that it'll do ya any good!!!
[538] SAY: Serge 243 of 243, Kid 214 of 214, Zappa 235 of 235
[538] SAY: Kid, 214 of 214 HP, STR 20, RES 15, MAG 14, Weapon Mythril Dagger, Armor Mythril Mail
[538] SAY: Zappa, 235 of 235 HP, STR 24, RES 19, MAG 8, Weapon Silver Axe, Armor Mythril Mail
[538] SAY: Not in battle
[686] SAY: Field, area 78, position 0, -120, 1934. Kid: Just you wait, Lynx! Today's gonna be the day of reckonin'!!! Say yer prayers! ...Not that it'll do ya any good!!!
[686] SAY: Kid: Just you wait, Lynx! Today's gonna be the day of reckonin'!!! Say yer prayers! ...Not that it'll do ya any good!!!
[687] SAY: Area 414
[694] SAY: Field, area 414, position -439, 0, 261
[702] SAY: Camp menu
[754] SAY: Status, 1 of 6
[882] SAY: Elements, 2 of 6
[912] SAY: Status, 1 of 6
[984] SAY: Elements, 2 of 6
[1135] SAY: Elements, Allocate grid
[1282] SAY: Elements, Use
[1443] SAY: Items screen
[1464] SAY: Items screen
[1612] SAY: Save or Load, Save, 1 of 2
[1663] SAY: Save or Load, Load, 2 of 2
[1683] SAY: Memory card slot select
[1755] SAY: Status, 1 of 6
[1756] SAY: Battle
[1756] SAY: Serge, Attack, 1 of 4
[1760] SAY: Serge, Attack, 1 of 4, Field Black, Red, Yellow
[1760] SAY: Serge 243 of 243, Sta 7.0; Kid 214 of 214, Sta 7.0; Zappa 235 of 235, Sta 7.0; Field Black, Red, Yellow
[1760] SAY: Alphabat A 95 of 95, Alphabat B 105 of 105, Alphabat C 95 of 95
[1760] SAY: Alphabat B, 105 of 105 HP, 2 of 3
[1763] SAY: Serge, Element, 2 of 4
[1793] SAY: Serge, Attack, 1 of 4
[1820] SAY: Target Alphabat A, 95 of 95
[1860] CUE: ok battle=1 locked=1 dist=0.0 foe_beep=0 foe_hz=0.0 foe_pan=0.00 own_beep=0 own_hz=0.0 own_pan=0.00
[1864] SAY: Target Alphabat B, 105 of 105
[1894] SAY: Target Alphabat A, 95 of 95
[1921] SAY: Level 1, 92%
[1975] SAY: Level 1, 92%
[2114] CUE: ok battle=1 locked=0 dist=0.0 foe_beep=0 foe_hz=0.0 foe_pan=0.00 own_beep=0 own_hz=0.0 own_pan=0.00
[2115] SAY: Alphabat A took 47, 48 left
[2115] SAY: Level 3, 84%
[2116] CUE: ok battle=1 locked=0 dist=0.0 foe_beep=1 foe_hz=553.5 foe_pan=0.80 own_beep=0 own_hz=0.0 own_pan=0.00
[2127] SAY: Element, 4 of 4
[2153] SAY: Level 1, 98%
[2165] SAY: Kid Level 2 row 1, Cure
[2208] SAY: Kid Level 1 row 1, Item Tablet
[2256] SAY: Cast on Serge
[2638] SAY: Field Red, Yellow, Red
[2665] SAY: Serge 243 of 243, Sta 7.0; Kid 214 of 214, Sta Out -2.0; Zappa 235 of 235, Sta 7.0; Field Red, Yellow, Red
[2665] SAY: Serge, 243 of 243 HP, Sta 7.0
[2665] CUE: ok battle=1 locked=0 dist=0.0 foe_beep=0 foe_hz=0.0 foe_pan=0.00 own_beep=0 own_hz=0.0 own_pan=0.00
[2665] LOG: cc dump: screen=Battle raw=Battle mode=1 ov=0x8016C0AC sub=0x1 fsid=0xFD9 phase=0 bcmd=0 bcur=5 room=0
[2665] SAY: State dumped
```

### Phase 2 Transcript (Field Nearby Scanner, Deep Camp, Charge Level, Battle Cues, Victory Summary)

Unedited output captured via `scripts/ps1-map-harness.sh` against Chrono Cross (USA) (Disc 1).chd (`SLUS01041`, HLE BIOS mode):

```text
serial=SLUS01041 hle=1 fps=60.00
[0] LOG: UNREAD cc: title_menu_cursor, vib_cursor, room_id, area_id, camp_memcard_slot, dialogue_choice_cursor, shop_cursor, world_map_mode remain 0 (unmapped)
[0] LOG: cc: attached SLUS01041
[0] ADAPTER: cc (Chrono Cross) serial=SLUS01041
[4] SAY: Field
[6] SAY: Field, position 357, -413, 490
[6] SAY: Serge 244 of 244, Kid 215 of 215, Zappa 237 of 237, 307 gold, Star 20 of 20
[6] SAY: Explore Field, 307 gold, Star 20 of 20
[6] SAY: 1 of 3, object, here
[6] SAY: 2 of 3, enemy, 11 steps right and 8 steps down
[6] SAY: 3 of 3, enemy, 21 steps left and 13 steps down
[12] SAY: Field, position -439, 0, 261
[12] SAY: Serge 243 of 243, Kid 214 of 214, Zappa 235 of 235, 100 gold, Star 20 of 20
[20] SAY: Camp menu
[71] SAY: Status, 1 of 6
[181] SAY: Status, character select, Serge, 243 of 243 HP, 1 of 3
[247] SAY: Status, character select, Kid, 214 of 214 HP, 2 of 3
[281] SAY: Status, character select, Zappa, 235 of 235 HP, 3 of 3
[315] SAY: Status, character select, Kid, 214 of 214 HP, 2 of 3
[349] SAY: Status, character select, Serge, 243 of 243 HP, 1 of 3
[383] SAY: Status, character details: Serge, 243 of 243 HP, STR 26, RES 21, ACC 87, AGI 11, MAG 16, M.RES 13, Weapon Silver Swallow, Armor Mythril Mail, Accessories None
[446] SAY: Status, character details: Serge, 243 of 243 HP, STR 26, RES 21, ACC 87, AGI 11, MAG 16, M.RES 13, Weapon Silver Swallow, Armor Mythril Mail, Accessories None
[556] SAY: Status, 1 of 6
[592] SAY: Elements, 2 of 6
[605] SAY: Elements, Use, 1 of 2
[670] SAY: Elements, Allocate, 2 of 2
[693] SAY: Elements, 2 of 6
[803] SAY: Elements, Allocate grid, Serge, Level 1 slot 1, Item Tablet
[828] SAY: Elements, Allocate grid, Serge, Level 2 slot 1, Cure
[851] SAY: Elements, Allocate grid, Serge, Level 2 slot 2, PhotonBeam
[868] SAY: Elements, Allocate grid, Serge, Level 2 slot 2, PhotonBeam. Single Enemy: Bombards enemy with an extra-powerful laser
[872] SAY: Field
[882] SAY: Camp menu
[933] SAY: Status, 1 of 6
[1054] SAY: Elements, 2 of 6
[1077] SAY: Equip, 3 of 6
[1089] SAY: Equip, character select, Serge, 243 of 243 HP, 1 of 3
[1155] SAY: Equip, 3 of 6
[1205] SAY: Equip screen, Serge, Weapon, Silver Swallow
[1240] SAY: Equip screen, Serge, Armor, Mythril Mail
[1263] SAY: Equip screen, Serge, Accessory 1, None
[1286] SAY: Equip screen, Serge, Armor, Mythril Mail
[1309] SAY: Equip screen, Serge, Weapon, Silver Swallow
[1319] SAY: Equip, Weapon, Remove, ATK -16, HIT -31%, 1 of 1
[1385] SAY: Equip, Weapon, Remove, ATK -16, HIT -31%
[1399] SAY: Equip, Weapon, Remove, ATK -16, HIT -31%
[1403] SAY: Field
[1413] SAY: Camp menu
[1464] SAY: Status, 1 of 6
[1585] SAY: Elements, 2 of 6
[1608] SAY: Equip, 3 of 6
[1631] SAY: Items, 4 of 6
[1692] SAY: Items screen, Key Items empty
[1706] SAY: Items screen, Key Items empty
[1714] SAY: Item slot 2
[1752] SAY: Items screen, Key Items empty
[1756] SAY: Battle
[1756] SAY: Serge, Attack, 1 of 4
[1758] SAY: Serge 243 of 243, Sta 7.0, Charge 0 of 5; Kid 214 of 214, Sta 7.0, Charge 0 of 5; Zappa 235 of 235, Sta 7.0, Charge 0 of 5; Field Black, Red, Yellow
[1758] SAY: Serge, Attack, 1 of 4, Field Black, Red, Yellow
[1760] SAY: Target Alphabat A, 95 of 95
[1805] SAY: Level 1, 92%
[1857] SAY: Level 1, 92%
[1858] SAY: Alphabat A took 47, 48 left
[1858] SAY: Level 3, 84%
[1859] CUE: ok battle=1 locked=0 dist=0.0 foe_beep=1 foe_hz=553.5 foe_pan=0.80 own_beep=0 own_hz=0.0 own_pan=0.00
[1991] SAY: Field Red, Yellow, Red
[2072] SAY: Kid took 9, 205 left
[2073] CUE: ok battle=1 locked=0 dist=0.0 foe_beep=0 foe_hz=0.0 foe_pan=0.00 own_beep=1 own_hz=852.2 own_pan=-0.80
[2074] SAY: Alphabat A defeated
[2074] SAY: Level 1, 87%
[2079] SAY: Serge 243 of 243, Sta 7.0, Charge 0 of 5; Kid 205 of 214, Sta 1.6, Charge 1 of 5; Zappa 235 of 235, Sta 4.0, Charge 3 of 5; Field Red, Yellow, Red
[2085] SAY: Alphabat B took 24, 81 left
[2086] SAY: Level 2, 82%
[2132] SAY: Alphabat B took 61, 20 left
[2132] SAY: Level 1, 97%
[2242] SAY: Zappa, Attack, 1 of 4
[2341] SAY: Serge took 7, 236 left
[2427] SAY: Target Alphabat B, 20 of 105
[2429] SAY: Level 1, 97%
[2519] SAY: Alphabat B defeated
[2714] SAY: Serge, Attack, 1 of 4
[2723] SAY: Target Alphabat C, 95 of 95
[2740] SAY: Level 1, 92%
[2917] SAY: Alphabat C took 31, 64 left
[2918] SAY: Level 2, 84%
[2958] SAY: Alphabat C defeated
[2958] SAY: Level 3, 87%
[3123] SAY: Serge, Attack, 1 of 4
[3530] SAY: Victory results
[4694] SAY: Field
[4694] SAY: Victory summary: gained 207 gold, total 307; Serge max HP +1; Kid max HP +1; Zappa max HP +2
[4778] SAY: Field, position 357, -413, 490
[4778] SAY: Explore Field, 307 gold, Star 20 of 20. Victory summary: gained 207 gold, total 307; Serge max HP +1; Kid max HP +1; Zappa max HP +2
[4778] SAY: Serge 244 of 244, Kid 215 of 215, Zappa 237 of 237, 307 gold, Star 20 of 20
```
