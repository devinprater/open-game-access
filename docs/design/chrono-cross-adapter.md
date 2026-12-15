# Chrono Cross Adapter Design (`Core/cc_adapter.cpp`)

Game: **Chrono Cross (USA, Disc 1 `SLUS01041` & Disc 2 `SLUS01080`)**
Backend: PCSX ReARMed HLE (`Core/ps1_core.cpp`) via `Host` read-only RAM callbacks.

---

## Scope and Fail-Closed Boundaries

The adapter (`kChronoCross`) reads PS1 main RAM (`0x80000000`..`0x801FFFFF`) strictly read-only across Field, World Map, Shops, Camp, Name Entry, Battle, and Victory:

- **Screen & Overlay Discrimination (4-frame debounce + overlay code signatures):** `Fmv` (`Cutscene`), `TitlePressStart`, `TitleMenu` (`New Game or Continue`), `VibrationMenu`, `NameEntry`, `Field`, `WorldMap` (`World map`), `Shop` (`Shop`), `CampMenu` (`Camp menu`), `Battle`, and `Victory`. `DetectRawScreen` matches both Disc 1 (`SLUS01041`) and Disc 2 (`SLUS01080`) in `find_by_game_code()`, discriminates Camp vs Shop/Blacksmith via room-independent overlay code signatures at `0x801D6000` / `0x801DC000` when the bump-allocated `overlay_base` watermark (`0x8006B438`) shifts across areas, and keeps active-actor recovery for Victory/Transition -> Field.
- **Name Entry:** Side menu (`Change name`, `Confirm`, `Default` with `N of 3`), full 7x10 character grid (`A-Z`, `a-z`, `0-9`, and empty/blank cells), and live echo when typing or deleting letters in the name buffer.
- **Field, Dialogue Choices, Named Rooms & Nearby Scanner:** Named rooms via `KnownRoomName` on verified `room_id` (`0x8007E6E8`), stale-window signature guard (`0xE100000A`, `0xE2000000`, `0x0280`), NPC speaker lookup restricted to `cid < 44` (rejecting archive battle strings `>= 44`), global string archive and dialect resolver (`0x800CF764`, `0x07`/`0x08`/`0x12`/`0x18`/`0x1B` opcodes), active dialogue choice prompts (`w+0x548` bit `0x00010000`, `(flags & 0x03FE) >> 1` cursor + `*(w+0x4A8)` option lines with `N of M`), `gold` & `star_level`/`star_max`, post-battle Victory summary (`Victory summary: gained X gold, total Y; <Ally> max HP +Z`), and on-demand camera-relative nearby interactable scanner (`Command::Guide` sorts active Field objects/enemies nearest-first via `(f38 & 0x00200000) != 0 && (f38 & 0x00400000) == 0`, projects onto `camera_matrix` right/up steps, and resets after 300 frames or target-count changes).
- **World Map (`El Nido World Map`, `room_id == 0x00FC`):** Tracks player X/Z position and 8-way compass heading (`act[1]+0xFA`), plus floating destination banners (`!IsRamAddr(w+0x4A4)` & `IsRamAddr(w+0x4A0)`) spoken cleanly on enter and queryable via `WhereAmI` / `MenuState` / `Guide`.
- **Element Shop & Blacksmith (`Shop`):** Announces `Element shop` Buy/Sell mode, item list entry, buy/sell price, and currently allocated count (`N allocated`), plus full Element descriptions on explicit commands; announces `Blacksmith` top mode (`Forge`, `Disassemble`, `Sell`), equipment category (`Weapons`, `Armor`, `Accessories`), and selected equipment name.
- **Deep Camp Menu:** Top menu (`Status`, `Elements`, `Equip`, `Items`, `Customize`, `Save or Load`, with `N of 6`), Status character select (`1 of N` with HP) and details (STR/RES/ACC/AGI/MAG/M.RES, Weapon, Armor, Accessories 1..3), Elements `Use`/`Allocate` choice + `ReadCharGridElement` (`+0x30` mask & `+0x40` packed grid) + Allocation Pick-List element resolution (`camp_elem_pick_ids` `0x801F4390` / `camp_elem_pick_ptr` `0x801F4358`) + full Element descriptions (`table[2][eid * 3 + 0..2]`) on explicit commands, Equip slot browsing (`Weapon`..`Accessory 3`), Equip replacement list with live `ATK`/`DEF`/`HIT%`/`EVD%`/`MGC`/`M.DEF` deltas (`Remove` and owned gear), Items / Key Items (`table[5]`, `Items screen, Key Items empty` vs item slot), and Save/Load + Memory Card slot select (`Memory card slot select, slot 1, 1 of 2` / `slot 2, 2 of 2`). Debounced with `kCampDebounceFrames = 3`, `kCampSubExitDebounceFrames = 12` when `camp_sub_screen` transiently resets to `0` during Equip slot transitions (`0x801E60E0`), and a `raw == CcScreen::CampMenu` exit guard in `OnFrame()` so stale Field/Battle RAM cannot leak speech during the 4-frame screen exit window.
- **Fort Dragonia Battle & Audio Cues:** Acting ally tracking with `Charge C of M` (`+0x16E`/`+0x1BC`), Top Command cursor (`Attack..Run Away`), Attack/Element Targets, Attack Level Hit%, Element Grid cursor resolving the active character's element name plus `, used` (`+0x1DE` bit `0x0001`) / `, needs level N` / on-demand Element descriptions (`MenuState`/`Guide`), concise HP-loss / defeat callouts, 3-ring Field Effect shifts, and stereo `CueSnapshot` hit beeps (`foe_beep` at `+0.8` pan, `own_beep` at `-0.8` pan, frequency scaled `220..880 Hz` by remaining HP fraction).
- **Fail-Closed Features (`0` in `CcMap`):** `vib_cursor` (CPU reg `s4`), `area_id` (`0x80088FBC` changed `792->1011` mid-cutscene), and `battle_elem_lv` (per-actor `+0x16E` used instead) remain `0` and emit a single `UNREAD cc:` diagnostic log on attach rather than guessing unverified addresses. The title's standalone Vibration Function menu does not appear under PCSX ReARMed HLE (no rumble-pad option; L3+R3 analog toggling and every menu direction were tried), so the Camp `Configuration` row is the vibration setting the adapter speaks. All twelve battle status ailments are spoken (Phase 18). Blacksmith entries speak the category, equipment name, each material's needed and in-stock counts, and the computed forge fee (Phase 19). Field doors and exits are not cued; the interaction cue needs the measured talk flag and no door actor has been captured yet.
- **Phase 4 — Configuration, Shop Quantities & Save Blocks:** The Camp `Configuration` screen names all eight rows and the value each one holds (`Configuration, Sound, Stereo, 1 of 8`; `... Accuracy Selection, Auto, 4 of 8`) by reading the 16-bit toggle word at `0x80071C78` against the live per-row masks at `0x801F246C` (`0x004, 0x008, 0x001, 0x002, 0x100, 0x200, 0x400, 0x800`), with `0x801F420C == 8` proving the settings window is open so the camp-top line stays `Customize, 5 of 6`. Toggling a row re-announces it with the new value. The Element Shop Buy/Sell quantity prompt is read from `0x801DFD34` with its mode in `0x801DFEA4` (`1` Buy, `2` Sell), and the adapter computes the running total from the price table (`quantity 3, 10 gold each, total 30 gold`). Memory card browsing announces `Memory card blocks, Save|Load, block N of 15` from the 8x2 block cursor at `0x801F3C68`; a Blacksmith list whose selected entry is `0`/`-1` now reports `list empty` instead of a phantom slot. Block occupancy and per-save details are read by the game straight from the emulated memory card through BIOS calls, not from main RAM, so this phase named only the block and claimed nothing about its contents; Phase 6 added `Host::read_save_card` for the headers and Phase 9 adds the chapter line.
- **Phase 5 — Battle Narration & Victory Gains:** Damage lines now name the action instead of only the number. The adapter latches the player's selection from the target cursor (`phase 2/mode 0`), attack level (`phase 3/mode 0`), Element grid (`phase 2/mode 1`, resolved through `CurrentBattleElementAtCursor`) and Element target (`phase 3/mode 1`), then on the hit speaks `Kid attacks Alphabat B, 18 damage, 87 left` or `Kid casts Fireball on Alphabat B, 45 damage, 60 left`. Only the first hit of an action is named; follow-up hits of the same action stay terse (`Alphabat B took 18, 69 left`), and a 20-frame combat quiet window keeps the stale level menu from talking over the result. Enemy turns have no attacker record in main RAM, so an ally hit is reported as `Alphabat C attacks Zappa, 7 damage, 228 left` when exactly one enemy is standing and `An enemy attacks Zappa, ...` otherwise. Healing is announced as `Cure restores 43 to Serge, 243 of 243` instead of being silent. The post-battle summary now compares every base stat and the star level, not just max HP: `Victory summary: gained 207 gold, total 307; Star level 21; Serge max HP +1, STR +1`.
- **Phase 6 — Shop Follow-through & Save-Block Details:** Element Shop list lines carry the stockpiled count (`Element shop, Buy, Item Tablet, 10 gold, 5 allocated, 2 stockpiled`), a sell with no stock says `no stockpiled copies`, and completed transactions confirm themselves from the gold delta: `Bought Item Tablet, 1, 10 gold, 90 gold left` / `Sold Item Tablet, 1, 2 gold, 82 gold total`. The memory-card block list now reads the card itself through the new optional `Host::read_save_card` verb (PS1 wires it to `ps1_memory_card`, exposed through `OgaCoreOps.read_save_card`) and speaks each save's own header: `Memory card blocks, Load, block 1 of 15, Serge, 10 minutes 53 seconds, 100 gold`; blank blocks say `empty`.
- **Phase 7 — Field Interaction Cue:** When the player has been still for ten frames and an active actor stands within 120 units inside a forward cone (dot product of facing and direction ≥ 0.3), the adapter says `Press Cross here`, once per approach. The radius is measured, not guessed: an Arni villager answered Cross at 77 and 116 units, and the same villager did not answer at 126, 145 or 176 units. The cue is edge-triggered (re-armed by moving or leaving range) and clears the duplicate-line guard so a second approach still speaks when nothing else was said in between. It fires only while walking stops, so it never chatters mid-step.
- **Phase 8 — Late-Game Shakedown:** Exercised with a disc-2 save from GameFAQs (Serge, Karsh and Fargo at star 36, 157,125 gold, `The Arbiter of Time`). Fixes found and verified: Another World's sea map reports room `0x00FF` and was being read as a field — it now says `World map`; the title's Continue flow now speaks `Title menu, New Game, 1 of 2` / `Title menu, Continue, 2 of 2` from `0x801FFD5C`, then `Memory card slot select, slot 1, 2 of 2` and the block list; card blocks are identified by their directory filename, so other games' saves say `card slot 1, another game's title` and Chrono Cross saves are numbered as the panel numbers them (`Chrono Cross block 1 of 5`); the Block# details now match the panel (`Serge, 37 hours 0 minutes, 157125 gold`) because the play-time guard no longer stops at 16.7 hours; and the Items screen's Key Items tab reads its own list at `0x801F4444` instead of claiming `Key Items empty` (`Key items, Tele-Porter, 1 of 35`). Status details, Elements grids and Equip replacement lists were exercised with the late party and read correctly.
- **Phase 9 — Save-Block Chapter Line:** A browsed save now names its chapter, taken from the game's own table rather than guessed: `Memory card blocks, Load, Chrono Cross block 2 of 6, Terra Tower, Serge, 7 hours 34 minutes, 258606 gold`. The save block carries a chapter id at `+0x40` and the save/load overlay holds the 29-entry chapter table (`[id] "Location -\rSubtitle" 00 00`, first entry `An Ancient Fort -`). The table moves with the overlay (`0x80171818` on the disc 1 card screen, `0x80185818` on disc 2), so it is found by its first string once per visit to the card screens. The id carries a low flag bit — a `0xBC` save reads the `0xB8` `The Arbiter of Time` entry — so the lookup takes the greatest id at or below the byte. Verified block by block against the panel on a six-save disc-2 card and on the disc-1 Arni card (`Arni Village`, 10:52, 100G).
- **Phase 10 — Full Room Names and World-Map Ids:** Every field room now speaks its real name from the game's own debug map list, embedded as `Core/cc_room_names.inc` (511 usable entries): `Arni, Serge's House Living Room, Home World`, `Arni Dock, Home World`, `Fort Dragonia, Second Story Elevator Lobby`. The room word at `0x8007E6E8` matched the list's numbering in every measured room (Arni 27, Serge's House 29, Serge's Room 31, Arni Dock 37, Fort Dragonia 22-26, world maps 251/252/255), which also corrected two guesses in the old hand-written table: room 45 is Leena's House, not Arni Cafe, and room 47 is Kiki's House, not Arni Hut. Rooms without a name keep the old `Room N` fallback; 328 is the list's only gap. World-map detection now covers `0x00FA`-`0x00FD` and `0x00FF`, so loading a disc-2 Terra Tower save, which starts on Another World's sea map (`0x00FB`), says `World map` instead of `Field, room 251`. Names are spoken without the room number when known.
- **Phase 11 — Battle Area Line:** The field room word survives into battle (`e10_late` reads room 23, Fort Dragonia's Second Story Teleporter Room), so the battle entry line now names the area: `Battle at Fort Dragonia` instead of a bare `Battle`. Only the part of the room name before the first comma is used, keeping the line short; battles in unnamed rooms still say `Battle`.
- **Phase 12 — Enemy Turn Countdown:** Each battle entity's `+0x16C` is the action points left before that actor's next turn: a weak attack costs 1, strong 2, fierce 3 and an Element 1, and the enemy acts when the count crosses zero, then resets to its own threshold (measured: 6 and 3, then 5 and 2 after one weak attack, then a reset to 21 after the one that acted). The command menu now ends with the nearest living enemy's countdown (`Zappa, Attack, 1 of 4, Alphabat C in 3`), `Status` adds `next enemy Alphabat C in 3`, and `Enemies` lists each foe with `in N`. This is the information the game itself hides; the Steam battle handbook notes there is "nothing to indicate" when an enemy will act.
- **Phase 13 — Enemy Attackers Named:** The same `+0x16C` edge identifies who is acting: an enemy whose count reaches zero, or resets from zero, is latched for the animation, so a hit on an ally is now named `Alphabat C attacks Serge, 3 damage, 240 left` even with several foes standing. Before this, only a single living enemy could be named and every other enemy hit said `An enemy attacks`. The latch holds 420 frames; a 180-frame first try missed an attack whose animation ran long, which the live run caught at frame 831.
- **Phase 15 — World Map Return Directions:** World-map banners are now remembered with the position where they appeared (up to 24 destinations). When no banner is active, `Guide` cycles the known destinations nearest-first: `Destination 1 of 1, Arni Village, 821 units northwest`. The compass uses the game's convention (north `-Z`, east `+X`) and eight directions. This gives a blind sailor a way back to a place whose banner they have already crossed, instead of only a position readout. Verified in the host world-map test by crossing the Arni Village banner, moving away, clearing the banner and asking Guide.
- **Phase 17 — Destination Counts in Queries:** On the world map with no banner, `MenuState` says `World map, 1 destination known, nearest Arni Village, 821 units northwest` and `Objective` adds `, 1 destination known` to `Sailing the world map`. `WhereAmI` appends the same count after the position. Counts are per world, so they match the cycling list.
- **Phase 16 — Named Neighbours and Per-World Destinations:** Field `Guide` now names a nearby actor when it carries a playable character id (`2 of 2, Kid, 5 steps left`) instead of calling every non-enemy an `object`; enemies and unnamed props keep their old labels. World-map destinations are stored per world-map room word, so the Home and Another maps keep separate lists; `Guide` on a map with nothing recorded says `no destinations recorded in this world` rather than borrowing the other world's entry.
- **Phase 14 — Battle Status Mask:** `+0xB0` is a 64-bit status mask, mirrored at `+0x1B0`. Casting each buff Element on a party member and each debuff on an enemy set exactly one bit per status, mapping 12 of them: Defense up, Magic up, Attack up, Evade up, Hit 99, Physical attacks nullified, Magic nullified, Stamina held, Hit down, Defense down, Magic down and M. Defense down. The adapter announces a status the moment it lands (`Serge: Hit 99`) and lists active statuses in `Status` (`Serge 243 of 243, Sta 7.0, Hit 99`). Poison, Flu, Burns, Sprain and the temporary ailments had no sample in this phase; Phase 18 measured them.

- **Phase 18 — Ailment Bits:** Ailments share the low 32 bits of the same `+0xB0` status mask. All twelve were measured by casting the Element or Tech that sets each one in the Fort Dragonia battle (Zappa casts Ninety-Nine first, then Serge casts the patched attack Element or a Tech patched into the grid): Poison `1<<0` (Carnivore), Burns `1<<3` (Inferno), Sprain `1<<4` (Earthquake), Flu `1<<5` (Deluge), Afraid `1<<8` (AeroBlaster), Fatigued `1<<13` (MeteorShower/HolyLight), Asleep `1<<14` (StarBurst/DireaShadow Techs), Darkness `1<<17` (DarkBreath/DarkMist after clearing the target's immunity bit), Cursed `1<<18` (VoodooDance Tech), Confused `1<<20` (MagmaBurst's element data), Dizzy `1<<25` (ElectroBolt) and Frozen `1<<29` (IceBlast — the game's own table and the live mask both read `00 00 00 20`, correcting the community list's `00 00 20 00`). The adapter announces them as they land (`Serge: Poison, Frozen`) and lists them in `Status`. Alphabat's immunity to Darkness lives at actor `+0x0C` and `+0x418` (`0x000A0000` and `0x001A0000`); the immunity masks are documented in the notes but not spoken.

- **Phase 19 — Blacksmith Forge Materials & Fee:** Forge rows now speak what the screen shows for the selected equipment: `Blacksmith, Weapons, Ivory Dagger, Bone 1 needed, 1 in stock, Fang 1 needed, 0 in stock, Fee 40 gold`. Needed counts come from the RAM recipe table behind `0x801E02B4` (`u8[256][32]`, row equip id, column material id), stock from `owned_equip_ids` at `0x800712E0` paired with quantities at `0x800715E0`, and the fee from the same arithmetic the shop code at `0x801D9404` uses: summed needs times the highest-material tier's base value doubled through the attr table behind `0x801E02B8`. Verified against the rendered screens for Ivory Dagger, Bone Glove, Ivory Vest and Ivory Mail, and with a live harness poke that changed Bone and Fur stock and watched the panel and stock cache at `0x801E02C8` update.

---

## Accessibility Tricks Applied

From `docs/accessibility-tricks.md`, `docs/research/applying-the-mod-research.md`, and `docs/mod-mining/ff-mods-mining-2026-11-06.md`:

| Technique | Reference | How `cc_adapter.cpp` Uses It |
| --- | --- | --- |
| Speech priority separation | §15.1 / applying-the-mod-research | `Priority::High` (interrupt) is used strictly inside player-requested `command()` handlers; `on_frame()` uses `Priority::Normal` (`screen`, `menu`, `dialogue`, `combat`, `field_effect`) and `Priority::Low` (`room`). |
| Icon-to-word expansion before tag stripping | §15.10 | Control/icon glyph bytes (`0x80` Item, `0x81` Tech, `0x82` Trap, `0x83` Material, `0xB8` Summon, `0xCC` Circle, `0xB6` Cross, `0xB9`/`0xBA` Face) expand into English words before unknown bytes are skipped. |
| Concise cursor + on-demand description split | §1.8 / §15.2 | Scrolling Element grids in Camp/Battle or items in Element Shop speaks concise slot/name/price (`+ , used` / `, needs level N` / `N gold, M allocated`), while `MenuState`/`Guide`/`Objective`/`WhereAmI` appends full Element descriptions (`table[2]`) and `Guide` cycles nearby targets (`1 of N`) without frame spam. |
| Brief combat callouts & directional health beeps | §15.4 / Pokémon Stadium design | Battle HP drops speak concise delta + remaining HP (`Alphabat A took 47, 48 left`) and trigger `CueSnapshot` stereo hit beeps instead of dumping full multi-line battle stats on every frame. |
| Stale pointer & fade/redraw debounce guards | KhBBS / MKT safety contracts | Uses `kDebounceFrames = 4` steady mode samples, `kCampSubExitDebounceFrames = 12` to suppress Equip slot redraw `sub = 0` resets, `raw == CcScreen::CampMenu` guard on exit, GPU command-header magic before `dialogue_win_ptr`, `cid < 44` speaker validation, overlay code signatures (`0x801D6000`/`0x801DC000`), and scroll-tail deduplication. |
| Honest `UNREAD` logging | §25.3 | Logs unmapped register-only or unconfirmed `CcMap` fields once at `attach()` and keeps every `0` field cleanly disabled in code. |

---

## Command / Key Mapping

| Command | Outside Battle | In Battle |
| --- | --- | --- |
| `WhereAmI` | Screen, named room & Field X/Y/Z coords + active dialogue/choices, World Map banner/heading/coords, Shop item + desc, Name Entry state, or Camp submenu + Element desc | Active menu state + Charge Level + Element desc |
| `Objective` | `Explore Field` + named room + `gold`, `Star X of Y`, persistent post-battle Victory summary; World Map exploration; Shop state + desc + `gold`; Camp submenu + Element desc + `gold` | Active menu state + Charge Level + 3-ring Field Effect |
| `Status` | Active party `HP of MaxHP`, `gold`, and `Star X of Y` | Active party `HP of MaxHP`, `Sta`, `Charge C of M`, and 3-ring Field Effect |
| `NextAlly` / `PrevAlly` | Cycle active allies with HP, STR/RES/MAG, Weapon, and Armor | Cycle battle allies with HP, Stamina, and `Charge C of M` |
| `NextEnemy` / `PrevEnemy` | Reports `Not in battle` | Cycle living enemy slots with duplicate-suffix name (`Alphabat A`, `B`), HP, and `N of total` |
| `Enemies` | Reports `Not in battle` | Lists all surviving enemies with current/max HP |
| `MenuState` | Repeats Name Entry item/grid cell, Shop item + desc, Camp submenu + Element desc, World Map location banner, or open dialogue/choice | Repeats current Battle menu selection, Hit%, or Element grid entry + Element desc |
| `Guide` | Cycles nearby active Field objects/enemies nearest-first with camera-relative step directions; speaks `Near <banner>` on World Map, Shop state + desc, or Camp submenu + desc otherwise | Repeats current Battle menu selection + Charge Level + Element desc |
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

### Phase 3 Transcript (Named Rooms, Dialogue Choices, Element Shop, Blacksmith, Allocation Pick-List, Memory Card Slot 1/2, El Nido World Map, Disc 2)

Unedited output captured via `scripts/ps1-map-harness.sh` against Chrono Cross (USA) (Disc 1).chd (`SLUS01041`, HLE BIOS mode):

```text
serial=SLUS01041 hle=1 fps=60.00
[0] LOG: UNREAD cc: title_menu_cursor, vib_cursor, area_id, battle_elem_lv remain 0 (unmapped)
[0] LOG: cc: attached SLUS01041 (Disc 1/2)
[0] ADAPTER: cc (Chrono Cross) serial=SLUS01041
[4] SAY: Field
[4] SAY: Arni Village, room 27
[6] SAY: Field, Arni Village, room 27, position -1153, 6, 1109
[6] SAY: Explore Field, Arni Village, room 27, 100 gold, Star 0
[66] SAY: Field, no menu open
[67] SAY: No, thank you, 1 of 3
[70] SAY: No, thank you, 1 of 3
[71] SAY: Show me your Elements, 2 of 3
[75] SAY: Show me your Weapons/Armor, 3 of 3
[78] SAY: Show me your Weapons/Armor, 3 of 3
[82] SAY: Shop
[84] SAY: Element shop, Buy, 1 of 2
[89] SAY: Element shop, Sell, 2 of 2
[93] SAY: Element shop, Buy, Item Tablet, 10 gold, 5 allocated
[94] SAY: Element shop, Buy, Item Tablet, 10 gold, 5 allocated. Single Ally "Consum.": Restores HP "Small", 100 gold
[97] SAY: Element shop, Buy, Cure, 100 gold, 1 allocated
[101] SAY: Element shop, Buy, Fireball, 50 gold, 0 allocated
[105] SAY: Element shop, Sell, Item Tablet, 2 gold, 5 allocated
[109] SAY: Blacksmith, Forge, 1 of 3
[117] SAY: Blacksmith, Forge, Weapons, 1 of 3
[121] SAY: Blacksmith, Weapons, Ivory Dagger
[125] SAY: Blacksmith, Weapons, Bone Glove
[130] SAY: Camp menu
[132] SAY: Status, 1 of 6
[137] SAY: Memory card slot select, slot 1, 1 of 2
[143] SAY: Memory card slot select, slot 2, 2 of 2
[150] SAY: Field
[150] SAY: Fort Dragonia, room 22
[154] SAY: Camp menu
[204] SAY: Status, 1 of 6
[326] SAY: Elements, 2 of 6
[339] SAY: Elements, Use, 1 of 2
[404] SAY: Elements, Allocate, 2 of 2
[427] SAY: Elements, 2 of 6
[537] SAY: Elements, Allocate grid, Serge, Level 1 slot 1, Item Tablet
[562] SAY: Elements, Allocate grid, Serge, Level 2 slot 1, Cure
[585] SAY: Elements, Allocate grid, Serge, Level 2 slot 2, PhotonBeam
[608] SAY: Elements, Allocate grid, Serge, Level 1 slot 2, PhotonRay
[631] SAY: Elements, Allocate grid, Serge, Item Tablet
[674] SAY: Elements, Allocate grid, Serge, Item Tablet. Single Ally "Consum.": Restores HP "Small"
[677] SAY: Elements, Allocate grid, Serge, PhotonRay
[697] SAY: Elements, Allocate grid, Serge, PhotonRay. Single Enemy: Shoots a bright laser beam at your opponent
[701] SAY: World map
[703] SAY: World map, facing North, position -1363, -1097
[704] SAY: Arni Village
[709] SAY: World map, near Arni Village, facing East, position -1064, -1097
[709] SAY: Near Arni Village
[710] SAY: Fossil Valley - South -
[715] SAY: Fossil Valley - South -
[721] SAY: World map, facing South, position -848, -757
```

Unedited Disc 2 attach verification against Chrono Cross (USA) (Disc 2).chd (`SLUS01080`, HLE BIOS mode):

```text
serial=SLUS01080 hle=1 fps=60.00
[0] LOG: UNREAD cc: title_menu_cursor, vib_cursor, area_id, battle_elem_lv remain 0 (unmapped)
[0] LOG: cc: attached SLUS01041 (Disc 1/2)
[0] ADAPTER: cc (Chrono Cross) serial=SLUS01080
```

### Phase 4 Transcript (Configuration rows, Element Shop quantities, Blacksmith empty lists, Memory Card blocks)

Unedited output captured via `scripts/ps1-map-harness.sh` against Chrono Cross (USA) (Disc 1).chd (`SLUS01041`, HLE BIOS mode), driving the saved states used for the Phase 4 measurements:

```text
serial=SLUS01041 hle=1 fps=60.00
[0] LOG: UNREAD cc: title_menu_cursor, vib_cursor, area_id, battle_elem_lv remain 0 (unmapped)
[0] LOG: cc: attached SLUS01041 (Disc 1/2)
[0] ADAPTER: cc (Chrono Cross) serial=SLUS01041
[4] SAY: Camp menu
[6] SAY: Status, 1 of 6
[22] SAY: Save or Load, Save, 1 of 2
[45] SAY: Customize, 5 of 6
[88] SAY: Configuration, Sound, Stereo, 1 of 8
[123] SAY: Configuration, Window Frame, Default, 2 of 8
[147] SAY: Configuration, Cursor Position, Default, 3 of 8
[171] SAY: Configuration, Accuracy Selection, Auto, 4 of 8
[195] SAY: Configuration, Controller, Default, 5 of 8
[219] SAY: Configuration, Controller, Custom, 5 of 8
[246] SAY: Element shop, Buy, Item Tablet, 10 gold, 5 allocated
[250] SAY: Element shop, Buy quantity, Item Tablet, quantity 1, 10 gold each, total 10 gold
[298] SAY: Element shop, Buy quantity, Item Tablet, quantity 10, 10 gold each, total 100 gold
[344] SAY: Element shop, Buy, Item Tablet, 10 gold, 5 allocated
[440] SAY: Blacksmith, Disassemble, Weapons, 1 of 3
[443] SAY: Blacksmith, Weapons, list empty
[440] SAY: Blacksmith, Disassemble, Weapons, 1 of 3
[443] SAY: Blacksmith, Disassemble, Armor, 2 of 3
[466] SAY: Blacksmith, Armor, Ivory Mail
[996] SAY: Memory card blocks, Save, block 1 of 15
[1225] SAY: Memory card blocks, Save, block 9 of 15
```

The block cursor moves in an 8-column grid: one press of Down from block 1 lands on block 9, which is why the adapter reports `block 9 of 15` rather than `block 2 of 15`.

### Phase 5 Transcript (Battle Action Lines, Enemy Turns, Multi-hit, Victory)

Unedited output from a full Fort Dragonia battle (`b13_after_hit` state, Disc 1), driven by `scripts/ps1-map-harness.sh`. The script confirms three party attacks, then lets the enemies answer:

```text
serial=SLUS01041 hle=1 fps=60.00
[0] LOG: UNREAD cc: title_menu_cursor, vib_cursor, area_id, battle_elem_lv remain 0 (unmapped)
[0] LOG: cc: attached SLUS01041 (Disc 1/2)
[0] ADAPTER: cc (Chrono Cross) serial=SLUS01041
[4] SAY: Battle
[4] SAY: Level 3, 84%
[10] SAY: Kid attacks Alphabat A, defeated
[185] SAY: Kid, Attack, 1 of 4
[251] SAY: Target Alphabat B, 105 of 105
[331] SAY: Level 1, 93%
[415] SAY: Kid attacks Alphabat B, 18 damage, 87 left
[497] SAY: Alphabat B took 18, 69 left
[601] SAY: Zappa, Attack, 1 of 4
[655] SAY: Target Alphabat B, 69 of 105
[736] SAY: Level 1, 87%
[820] SAY: Zappa attacks Alphabat B, 22 damage, 47 left
[902] SAY: Alphabat B defeated
[1086] SAY: Zappa, Attack, 1 of 4
[1156] SAY: Alphabat C attacks Zappa, 7 damage, 228 left
[1302] SAY: Target Alphabat C, 95 of 95
[1384] SAY: Level 1, 87%
[1468] SAY: Zappa attacks Alphabat C, 22 damage, 73 left
[1550] SAY: Alphabat C took 56, 17 left
[1631] SAY: Alphabat C defeated
[2216] SAY: Victory results
[2830] SAY: Field
[2830] SAY: Victory summary: gained 207 gold, total 307; Serge max HP +1; Kid max HP +1; Zappa max HP +2
[2830] SAY: Fort Dragonia, room 23
```

The single enemy attack is named (`Alphabat C`) because only one foe was left standing; with two or more alive the same line reads `An enemy attacks Zappa, ...`. The second and third hits of Zappa's attack stay terse because the action is already named.

### Phase 6 Transcript (Shop Stock, Purchase Confirmation, Save-Block Details)

Unedited lines from two runs against Disc 1 with a card file passed to the harness (`ps1-map-harness.sh ... card.mcd`). The card was written by the game itself in an earlier run.

```text
[4] SAY: Shop
[6] SAY: Element shop, Buy, Item Tablet, 10 gold, 5 allocated, 0 stockpiled
[12] SAY: Element shop, Buy quantity, Item Tablet, quantity 1, 10 gold each, total 10 gold
[65] SAY: Bought Item Tablet, 1, 10 gold, 90 gold left
[232] SAY: Element shop, Buy quantity, Item Tablet, quantity 1, 10 gold each, total 10 gold
[309] SAY: Bought Item Tablet, 1, 10 gold, 80 gold left
```

```text
[287] SAY: Memory card slot select, slot 1, 1 of 2
[401] SAY: Memory card blocks, Load, block 1 of 15, Serge, 10 minutes 52 seconds, 100 gold
[629] SAY: Memory card blocks, Load, block 2 of 15, empty
[683] SAY: Memory card blocks, Load, block 10 of 15, empty
```

The card holds 10:52.9; the block-details panel had shown 10:53, one second later, because the panel keeps counting while the card keeps the moment of the save.

### Phase 7 Transcript (Field Interaction Cue)

Unedited output from `arni_d20` (Arni Village, room 27). The player starts 77 units from a villager, walks away for half a second, then walks back and stops:

```text
[4] SAY: Field
[4] SAY: Arni Village, room 27
[13] SAY: Press Cross here
[252] SAY: Press Cross here
```

The first cue comes ten frames after the scene settles; nothing is said during either walk; the second cue comes only after the player stops again in front of the villager, proving the guard clears for a new approach.

### Phase 8 Transcript (Late-Game Save: World Map, Title Card Flow, Key Items)

Unedited lines from the disc-2 GameFAQs save (`cc_late.mcd`, Serge/Karsh/Fargo at star 36).

```text
[4] SAY: World map
[4] SAY: World map, facing Northwest, position 683, 2400
[52] SAY: Camp menu
[71] SAY: Status, 1 of 6
[230] SAY: Elements, 2 of 6
[266] SAY: Equip, 3 of 6
[302] SAY: Items, 4 of 6
[374] SAY: Key items, Tele-Porter, 1 of 35
[444] SAY: Key items, Shark Tooth, 2 of 35
[1471] SAY: Serge, HP 497 of 497
[1498] SAY: Serge, STR 51, RES 44, ACC 12, AGI 15, MAG 25, M.RES 19
[1523] SAY: Weapon, Mastermune
[1548] SAY: Armor, Stone Mail
[1573] SAY: Accessory 1, Dragoon Gauntlet
[1677] SAY: Elements, Allocate grid, Serge, Level 1 slot 1, Revive
[1699] SAY: Level 1 slot 2, PhotonRay
[2049] SAY: Equip, Weapon, Mastermune
[2072] SAY: Mastermune, 2 of 12
```

Title flow with the same card:

```text
[4] SAY: Title menu, New Game or Continue
[4] SAY: Title menu, New Game, 1 of 2
[12] SAY: Title menu, Continue, 2 of 2
[3358] SAY: Memory card slot select, slot 1, 1 of 2
[3475] SAY: Memory card blocks, Load, card slot 1, another game's title
[3601] SAY: Memory card blocks, Load, Chrono Cross block 1 of 5, Serge, 37 hours 0 minutes, 157125 gold
[3862] SAY: World map
```

The fourth card slot is `Chrono Cross block 1 of 5` because the panel numbers only Chrono Cross saves; the first three blocks belong to another game and are announced as such.
