# DBZ Another Road — what is left before a blind player can finish the game

This is the working gap map for the Another Road adapter (`Core/dbzar_adapter.cpp`,
`ULUS10234`). It exists to be checked and amended, not trusted: read the current code and the
live docs it links.

## Status at v0.6.9 (2026-12-24)

- 1. Cutscenes / story dialogue: DONE; live-verified on one chapter-1 scene and its re-entry.
- 2. Menus: MOSTLY DONE; menus, character/partner select, Stage Select, Team Edit, Customize,
  Booster Album, Booster Shop, Profile Card children, pause menus and the result panel are
  live-verified. Open: Chapter Select node names/flags, Booster pick screen, toggle and volume
  values, "+Zenie" row, unverified menuIds.
- 3. Field mode HUD: MOSTLY DONE; city names, field health, countdown, Clear/Mission text and
  the Senzu counters are live-verified (nonzero Senzu and a falling health band are host-tested
  only). R3 beacon target selection DONE 2026-12-24 (dbzar-r3-beacon-select.md).
  Open: enemy-to-city attribution, Dragon Balls and other mission objects, mission
  completion state.
- 4. Battle (1v1): DONE; live-verified in a story battle and an Arcade battle. Open: intros,
  guard-breaks, counters, ring-out bounds, in-fight distance.
- 5. App integration and release: DONE; the full command set is on iOS and Android and v0.6.9
  shipped from this tag. OPEN: on-device speech and cue check (no phone has run it).

## What already works (measured)

- Field-mode reader: 5 cities (id, x/z, health, max health, radius), 37 entity slots with
  team and position, `AR_MODE` (`0x089B51D4`), `AR_CHAPTER` (`0x089B51D5`), the
  `FIELD_LIVE` pointer gate, the city health-band latch (80 / 50 / 30 %, the game's own
  bands from `FUN_0001a90c`), and the target ring (enemies, then cities, then allies).
- Field radar: `CueSnapshotFill` with bearing from a measured heading, distance, target kind;
  the host synth and audio proof are written up in `dbzar-field-cue.md`.
- Host suite `scripts/dbzar-adapter-test.sh` passes (423 checks).
- Live reverse-engineering scripts in `scripts/psp-ar-*.mjs` cover: the main-menu / submenu
  screen anchor and `menuId`, character-select cursor (`PLAYER\0\0COM\0` + 0x10), the story
  text containers (`#MSG` parse, `psp-ar-story-reader.mjs`), chapter select as a graph, and
  the PPSSPP debugger API map (`dbzar-vm-hook.md`).

## What a blind player still cannot do

### 1. Cutscenes / story dialogue — DONE (2026-12-24, live line tracking)
The adapter reads the active story scene's `#MSG` container (`0x08AB7C0C`, validated) and the
game's own line counter (`0x08B4B6AC` -> heap word; live values 0,1,21,22,23 matching the
dialogue boxes, 27 after the last line, reset to 0 on re-entry). It announces "Story scene."
once per scene and speaks each new line automatically as the player advances the cutscene;
re-read repeats the current line, WhereAmI/Status give "Story scene, line N of M." plus the
line, Next/Previous preview adjacent lines, empty/control lines are skipped, and past-end or
field/battle screens are refused/gated. If the counter is unreadable or out of range it falls
back to the reader's own line position. Speaker names are not mapped (plain lines). Live proof
on two cutscene RAM dumps (line 21 and 22): `scripts/dbzar-story-proof.cpp`; host suite 423
checks. Scope: observed on chapter 1 scene 001_04 including a scene re-entry; a second scene
was not reachable in this save (chapter 2 locked), covered by the range guard + fallback.

### 2. Menus — MOSTLY DONE (2026-12-22; second pass: partner select, Team Edit, Stage Select)
The C++ adapter now reads the engine menu state struct `S` (located per boot by its unique
(table row, menuId) pair) and character select; see `dbzar-menus-adapter.md`. Verified live:
main menu, Arcade, Z Trial, Network Battle (zero-item), Profile Card, Options and its
submenus (Assign Buttons, Sound, Save/Load, Screen Display, Connection Style), and
character select. Still open:
- Chapter select — a graph of chapter/mission nodes (map, not a list); entering one sets
  `AR_CHAPTER`. Needs spoken node names, which nodes are available/cleared, and the selected
  node.
- Team Edit / Customize / Booster Album are DONE (fifth pass, see dbzar-menus-adapter.md):
  Team Edit reads its 2 rows (character / OK) and the character's 9 booster slots from the
  saved table plus the lock mask; Customize reads its 3x3 cursor slot and the booster in it;
  Booster Album reads category, cursor and the booster effect from the live definition
  table. Still open there: Power Up/Ultimate effect wording (speaks category + points).
  The Booster Shop list is live-verified in the seventh pass (tabs, ids, prices, money,
  the 999 Unlock slot row at 5000 zenie, album stays category 3 while open).
- Results / ranking / rewards screens: the post-battle flow was captured in the ninth pass
  (YOU WIN!! -> RESULT with RANK letter, TIME/TECH/Health stars and zenie total -> "3 new
  items are now available in the shop!" -> Stage Select with the cleared node's rank badge).
  The RESULT record is mapped in the tenth pass (see dbzar-menus-adapter.md): 0x08AB48C0,
  state +0x04 == 0x22, Total +0x08, rank 1..5 (D..S) +0x0C, stars Health/TIME/TECH at
  +0x24/+0x25/+0x26, total before +0x28 and the battle's award +0x2C (Total = +0x28 + +0x2C;
  the panel is live only once Total is committed — during the YOU WIN!! splash it is not yet).
  Still open: the "+Zenie" row read +0 (its field was not located), and the Booster pick
  screen has not been seen (it did not appear in a story battle).
- Pause menus are DONE (third pass, see dbzar-menus-adapter.md): battle/training pause
  is read from its static state struct 0x08B44D20 (row page descriptor + cursor +
  5 value indexes; 5 battle rows and 13 training rows, verified live), and Another
  Road’s field pause from its own static struct 0x08A8A6C4 (3 rows, state 4 gate).
  Labels are sprite blocks (no RAM strings), so verified on-screen labels are mapped with
  a row N of M fallback; the field confirm prompt is positional too.
  Stage Select, partner select and Team Edit are now DONE (see dbzar-menus-adapter.md);
  what remains on Chapter Select is node names and the availability/cleared flags.
- Toggle-row VALUES (Options Voice Select, Screen Display, Connection Style) cannot be read
  yet; the reader speaks the row only.
- Profile Card's children: Shop (menuId 9) reads tabs, items, prices and money; Battle
  Data (11) now reads Game Info play time/power/success ratio/current title, Another Road,
  Network Battle and Challenge; Battle Log (12) and Friend List (13) read the 20-row list
  cursor and record names; on a RAM-planted record both lists read a saved card/record
  live (presence word in the first four u32, power +0x1C8, Battle Log wins/losses;
  Friend List shows power only). The Profile Card editor (menuId 10) reads its icon-tab
  menu (tab + option labels), Change Sheet list and Background Color picker; Arrange
  Stamp (stage 2), Erase Stamp (stage 3), Edit Stamp (stage 4), Edit Comments (stage 7,
  PSP on-screen keyboard) and Arrange Title (stage 8, "Select Title") are live-verified
  (list block 0x08AB7670, placed table off module+0x500, edit mode 0x08AB75B0, comment widget
  0x08ABCBBC). Only stages 1..8 exist: the menu's per-row stage ids (0x08AB7214 + tab*0xC0 +
  opt*0x24) hold 2..8 or -1, Delete Title (tab 2 row 3) and Save/Load/Initialize (tab 3) keep
  stage 1 and open Yes/No confirm dialogs. Still open: the title-list fields (this save owns
  no titles) and the confirm-dialog state word. The Booster Shop (album category 3) is
  live-verified in the seventh pass; the album's four category names are screen-read.
  Post-battle RESULT is read (tenth pass); "+Zenie" row unmapped.
- Unverified menuIds (7, 8, 17, 19, 21..23 from the descriptor table) speak as "Menu N" with
  the game's item descriptions until a live pass names them.

### 3. Field mode — the rest of the HUD (MOSTLY DONE 2026-12-23)
See `docs/research/dbzar-field-remainder.md` for the evidence grades and every negative's search.

Done and live-verified:
- City names: `city +0x04` is the name id into the loaded MSG_AR_CITY container; the HUD's
  South Village / City A / City B matched 1 / 0 / 2 live. Falls back to "City N".
- Player-side field health: entity +0x5C/+0x60 (ints, written by FUN_0001964c). Spoken on
  request and announced at 80/50/30 with the city latch shape (live values 2500/2500, 3000/3000;
  the falling-band event itself was host-tested, not live-observed).
- Mission countdown: AR state 0x08A8A6E0 +0x00 tick and limit = **(int**)(AR+0x6F4), the same
  `limit*60 - tick` the HUD timer uses (matched the printed timer at 36 s, 11 s and Time Up).
  Spoken on request and at 30 / 10 / 5 s and time up.
- Clear Condition and Mission text from the loaded MSG_AR_CLEAR / MSG_AR_MISSION containers,
  selected the game's way: field slot 0x08A85160 -> 38-byte slot->mission-id table
  0x089B1ACF -> mission id (CLEAR[id], MISSION[id+1]_[step], step at 0x08A85164). Live at
  slot 1 -> id 0 (CLEAR_00 / MISSION_01_00); nonzero ids host-tested.
- Senzu Bean counters: both sides read from the HUD plate (0x08A8ADE0, word 0 = entity slot)
  and entity +0x68 (loaded from stage record +0x1D8, decremented on defeat, moved by the
  "Give <name> a Senzu Bean?" transfer). Live chapter-1 field: both 0, HUD `Left / 0`.
- Sides fixed: the game splits by entity SLOT range (0..2 player, 3..0x24 enemy), not by
  `team >= 2`; live Dabura is slot 3, team 1, and the old code counted him as a player.

Still open / scoped negatives:
- (Senzu Beans remaining — LOCATED 2026-12-24: entity +0x68 via the HUD plate; see above. The
  earlier NOT FOUND note was superseded.) A live field with a nonzero count was not reached
  (chapter 1 only); the nonzero case is decompile + stage data.
- WHICH enemy is attacking WHICH city — not stored; entity +0x80 bit 0 is only a transient
  in-range bit cleared every tick.
- Clear/Mission index mapping beyond mission id 0 — closed 2026-12-24 by the field-slot
  selector (see above); nonzero ids host-tested only.
- Dragon Balls / other mission objects for the mission types that use them. (The R3
  beacon selection that will carry them shipped 2026-12-24 over enemies/cities/allies --
  see dbzar-r3-beacon-select.md; the balls' live positions are still unlocated, with the
  leads recorded there.)
- Mission completion state (the 0x089B3BD3/0x089B3C23 38-byte map tables are a lead).

### 4. Battle (1v1 Shin Budokai fight) — DONE (ninth pass)
Read from the "FIX" HUD records at `0x08B24600 + i*0x178` (entry 0 = YOUR fighter, 1 = the
opponent): name id (`+0x00`, roster index), max HP (`+0x04`), live HP (`+0x08`, negative on a
KO), display HP (`+0x0C`), ki max (`+0x10`), ki in thousandths (`+0x18`, drawn counter = /1000).
Timer `0x08B24A70` in 60ths of a second counting down (`-1` = no time limit); HUD suppressed
flag `0x08B24A68` bit 0; battle mode `0x08B24A7C` (8 = Another Road, 1 = Arcade, 6 = demo);
HUD module state `0x08B24A6C` (**2 = a battle is live — the gate**, 0 after a battle and on
Stage Select, where the records otherwise keep stale values). Verified live in BOTH a story
battle and an Arcade battle. Spoken: WhereAmI/Status = full summary (both fighters, health
percent, ki stocks, timer), NextEnemy = opponent, PrevEnemy = your fighter; frame watch
announces the matchup, below-half/critical for each side, and knockouts. Details and evidence:
dbzar-menus-adapter.md "Ninth pass".
Battle clock: "Time up." is spoken once when the countdown crosses zero (2026-12-24).
Scoped negatives from the Budokai 3 Access pass: Ready/Fight intro calls, guard-break and
counter events, ring-out bounds and in-fight distance are NOT detected; the mapped battle
state holds no positions or such flags (see `dbzar-budokai3-inspired.md`).
Still open: the "+Zenie" row field (the adapter speaks the battle award, Total = before + award).
The battle pause rows are already read (third pass). Result record: 0x08AB48C0, state +0x04
== 0x22, Total +0x08, rank 1..5 +0x0C, stars Health/TIME/TECH +0x24/+0x25/+0x26, before +0x28,
award +0x2C (tenth pass, dbzar-menus-adapter.md); "+Zenie" row unmapped, Booster pick not seen.

### 5. App integration, docs, release — DONE (2026-12-24, v0.6.9); on-device check OPEN
iOS `AdapterCommand.supported("dbzar")` and the generated Android `AdapterLibraryData` now
expose every query the adapter answers: Where Am I, Next/Previous item, Previous/Next value,
Status, Next/Previous enemy, Next waiting ally and Copy state to log. The pad echoes already
reached these commands; the buttons are the keyboard/switch equivalent. Both platforms list
`dbzar` under the battle-cues setting, and the PSP session already polls the field cue
snapshot (`poke_cue_snapshot_field`, including heading-live and elevation). `GameSettings.kt`,
`PspGameSession.kt` and the launcher labels needed no further change — the command constants
and titles were already present; only the supported sets and the adapter library text were
stale. The README row and the adapter's own coverage/notes were rewritten to drop the
"Not mapped yet" claim for menus and battle.
RELEASED as v0.6.9 (2026-12-24): the tag built the Android APK and the iOS device IPA in CI
and attached both to the GitHub release. The remaining gap is on-device speech/cue testing
(no phone has run this reader yet) and the Android TalkBack pass.

## Ground rules that keep biting on this title

- `EBOOT.dec` is relocatable: read LIVE instructions (`scripts/dbzar-live-addresses.mjs`),
  never static immediates.
- `AR_MODE` alone is not a liveness gate: `FIELD_LIVE` (the pointer) is the second gate.
- Verify every screen settled (two identical screenshots) before diffing.
- Vision models misread this game's logo/screens; trust only transcribed text, and magnify
  crops before believing a negative.
- PPSSPP debugger allows one client per connection; restart or reuse a connection.
- The host suite uses synthetic RAM and stub hosts; a passing host test is not a live proof.
  Grade claims: loads / reads real state / speaks — separately.
- Two PPSSPP instances can both listen on debugger port 12345 (PPSSPPLive uses 12346);
  the screenshot window picker can then capture the wrong game. Kill PPSSPPLive or match
  the window title without an `(instance: N)` suffix before trusting a live screenshot.
