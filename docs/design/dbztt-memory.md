# DBZ: Tenkaichi Tag Team (PSP, ULUS10537) — memory map for the adapter

Companion to `docs/reverse-engineering/dbz-tenkaichi-tag-team.md` (the chronological
research log: the full record, with retractions; its older status blocks are stale).
This file is the MAP THE ADAPTER USES: every constant in `Core/dbztt_adapter.cpp`,
how it was observed, and which grade of evidence stands behind it.

Updated by the battle-reader card (2026-12-24), the menu card, the fighter-identity card,
the Dragon Walker field card and the story/tutorial/mission card (2026-12-24). The battle
map below was measured
against a live PPSSPP 1.20.4 session driving Free Battle, Training and Dragon Walker
from the existing save, with RAM dumps through the debugger and screenshots of the
same instants. The identity map was measured the same way in a second session (two
Free Battle entries, Training, the WIN result screen and a LOBBY dump).

## Evidence grades

- **live-this-session** — read out of the running game over PPSSPP's debugger
  (`ws://127.0.0.1:12345/debugger`) against `ULUS10537` in the battle-reader session.
- **live-foundation** — read live in the foundation session (title/inactive only).
- **live-earlier** — confirmed live in the earlier research sessions and recorded in
  the research log; not re-observed in this session.
- **synthetic** — exercised only by the host test (`Core/dbztt_adapter_test.cpp`).

## What the running game is (live-this-session)

- `game.status`: `{"id":"ULUS10537","version":"1.00","title":"Dragon Ball Z: Tenkaichi Tag Team"}`.
- The ELF is pre-linked: `RAM = ELF vaddr`, no base offset.
- Main RAM is 0x08800000..0x0A000000 (24 MiB). The host test maps the same 24 MiB.

## Build fingerprints (live-foundation; re-read live-this-session) — what `attach()` checks

| address | content |
|---|---|
| `0x08A73AD0` | ASCII `40_stage_select_cursor_%02d` (byte for byte incl. NUL) |
| `0x08C85C82` | UTF-16LE `Goku` + NUL (roster text table opening) |

## ⛔ CORRECTION: the four-fighter array is HEAP-ALLOCATED and MOVES

The foundation map listed `0x0973CEE0` as the fighter base. **That address is NOT
the live battle array.** Measured in this session with three separate battle entries:

| battle entry | live array base (slot 0) |
|---|---|
| Training (first) | `0x0973E660` |
| Training (re-entry) | `0x0973D260` |
| Free Battle | `0x0973CF20` |

`0x0973CEE0` still holds a float-1.0 sentinel at character select and all-zero at
boot; it is kept ONLY as the legacy Menu/Inactive marker and never classifies a
battle. A battle reader must locate the array by its measured layout (the adapter
scans main RAM for the pattern each time a battle context appears). Scope of the
scan: `0x08800000..0x09800000` (16 of the 24 MiB; every observed array sat at
0x0973xxxx / 0x0974xxxx, and the host test maps that window). The scan's measured
shape yields exactly ONE chain in each of 27 captured dumps.

### Fighter slot layout — `base + N * 0x1A90`, N = 0..3

| offset | width | field | grade |
|---|---|---|---|
| `+0x08` | u32 | pointer into main RAM (asset/model; structural back-link) | live-this-session |
| `+0x14` | u32 | HP current | live-this-session |
| `+0x18` | u32 | HP max — 30000 in every measured battle | live-this-session |
| `+0x20` | u32 | ki (gauge) current, 0..100000 | live-this-session |
| `+0x24` | u32 | ki max — 100000 in every battle measured | live-this-session |
| `+0x70` | u32 | player number (1, 2, 3 measured; slot 3 holds float 1.0) | live-this-session |
| `+0xB0` | floats | world position for slots 0-2; **slot 3's +0xB0 is not a float triple** (0xFFFFFFFF / small ints) — so the scanner does not require it | live-this-session |
| `+0x610` | u32 | 8 while the 1P pause menu is open, 0 in live battle | live-this-session (paused dump vs active dump) |

### Manager block at `base - 0x1A90`

One stride before slot 0 is a manager-sized block whose HP/ki fields read 0. Its lock
target sits at `+0x80` and a duplicate at `+0x84` (equal pair, 0-based slot index):

| target index | live observation |
|---|---|
| 2 | HUD lock-on reticle on Zarbon (slot 2), default at battle start |
| 3 | after pressing R (rtrigger), reticle and nameplate switched to the other enemy (slot 3); pressing again returned to 2 |

The target pair was `2,2` at battle start in Training and Free Battle and `3,3`
after the switch. The adapter requires `+0x80 == +0x84` and value < 0x100 to accept
a chain, and treats 0..3 as a valid lock index.

## Battle context — static pointer `0x08A7B854` -> ctx

The context address moves per session (`0x09CC8440`, `0x09CC8400`, `0x09CD4C00` were
observed); always read through `0x08A7B854`. In the story overworld the pointer was
0 (no battle context).

| offset | width | field | grade |
|---|---|---|---|
| `+0x80` | u32 | battle state: **4 = fight running**, **7 = result screen**, 2/5 = fade / time-up transition | live-this-session (4 in Training & Free Battle active dumps; 7 on both LOSE and WIN result dumps; 2 during the fade after battle end) |
| `+0x194` | u32 | seconds remaining; **65535 = no time limit** (Training), counts down in Free Battle | live-this-session (screenshots 42/25/11 matched dump values 42/25/11; 0 on result; 65535 in Training) |

The adapter's battle predicate is: context present, `ctx+0x80 == 4`, a located
four-fighter array with >= 2 plausible slots, and a valid target pair for sides.
That is the positive witness the stale HUD lacks: a result screen or menu keeps the
old HP values in the array but its context state is 7 (or 0 outside a battle).

Pause: `ctx+0x80` stays 4, slot 0 `+0x610` becomes 8. The 1P pause menu shows
`Continue Battle / View Skill Data / CPU / Reset standing location / Re-select
Character / Return to Main Menu`; its cursor is not resolved (menu card).

## Result screen — static pointer `0x08A7B850` -> UI root, record at +0x8E0

Read through `0x08A7B850` (0x09747480 in-session; same root during battle and
result). Verified against the printed LOSE and WIN screens in the SAME session:

| offset | field | WIN screen (94%, 3250, 5, 12925, 129/3208) | LOSE screen (85%, 5450, 2, 11871, 118/3326) | LOSE screen #2 (39%, 9050, 7, 11209, 112/3079) |
|---|---|---|---|---|
| `+0x168` / `+0x1A4` | outcome code | `0x12` | `0x11` | `0x11` |
| `+0x0C` | health percent | 94 | 85 | 39 |
| `+0x84` | Max Hits | 5 | 2 | 7 |
| `+0xFC` | Max Damage | 3250 | 5450 | 9050 |
| `+0x1EC` | Total Score | 12925 | 11871 | 11209 |
| `+0x174` | Acquired Points | 129 | 118 | 112 |
| `+0x1B0` | Total Points | 3208 | 3326 | 3079 |

`0x11` = LOSE, `0x12` = WIN measured from both result screens; the adapter refuses
any other outcome code instead of guessing a winner.

⚠️ **Stats block correction.** The old map said `0x08B49044` = Max Damage and
`0x08B49054` = Max Hit. On this session's result screen the block read 7740 / 0
while the game printed Max Damage 5450 / Max Hits 2 (and 15370 / 0 vs 9050 / 7 on
the other LOSE). It is NOT the printed Max Damage/Max Hit — possibly a cumulative
counter. The adapter speaks the result stats from the result record (matched
exactly on both WIN and LOSE) and logs the old block only. The earlier "confirmed
twice" note could not be reproduced; treat the block's meaning as unresolved.

## Team membership (live-verified in Free Battle and Training)

- Setup screens (both modes): `1P` + `2P CPU` = Team A, `3P CPU` + `4P CPU` = Team B.
- In-battle slots are in player order: slot 0 = 1P, slot 1 = 2P, slot 2 = 3P,
  slot 3 = 4P (slot `+0x70` = 1, 2, 3).
- Live damage check: pressing square/triangle as 1P dropped slot 2's HP (the HUD
  target was Zarbon, slot 2). The lock target is always an enemy.
- The adapter therefore derives sides from the lock target: enemy pair = target / 2,
  player pair = the other pair. With target 2 (default) the player is pair 0/1, the
  enemy pair 2/3 — matching the setup screen and the earlier Free Battle WIN test.
- **Story battle team membership: NOT verified live this session — scoped
  negative.** Reached: Dragon Walker chapter select (Age 761, "Unknown Warrior from
  Another Planet"), story prologue, and the overworld field with the pause menu
  showing Mission `Find Gohan!!`. A story FIELD reads no battle context (ctx pointer
  0) and the old field position triple was plausible (adapter said Field; dump
  `ram-1798157002496.bin`: X 1575, Y -7, Z 1141; the field position line now reads
  the world-manager player entity instead). A story BATTLE was not reached:
  the overworld requires flying to the mission encounter, and the session stopped at
  the field. The earlier research log's story-battle read (slots 2/3 active, 0/1
  empty) is consistent with the player being pair 2/3 in story, which the
  target-derived rule handles if it holds; it is NOT confirmed. The adapter never
  hardcodes pair 0/1 as the player.

## Combat cues — measured rules and evidence

- **Match start**: transition into the battle predicate announces both teams and the
  timer (`live` on the captured battle dumps).
- **Lock-on change**: manager target index change -> `Locked on Fighter N.`
  (`live`: rtrigger 2->3 produced "Locked on Fighter 4." in the live-dump sequence).
- **Timer**: `ctx+0x194`; 65535 ignored; crossing 30 s / 10 s / 0 speaks milestones
  and `Time up.` (`live`: 42 s dump -> 25 s dump produced "30 seconds left.";
  65535 in Training produced no timer line).
- **Damage bands**: below half < 50%, critical < 20%, knocked out = 0; 5-point
  re-arm hysteresis (`synthetic` for critical/KO; `live` for below half: Fighter 4
  went 78% -> 39% between two live dumps and the adapter said "Fighter 4 below
  half.").
- **Partner down**: the player pair's second slot reaching 0 (synthetic; no live
  partner KO occurred in the captured battles).
- **Ki bands** for the active fighter: full >= 99%, low < 20%, empty = 0
  (synthetic; live ki values were observed varying across 0..100000).
- **Result**: context state 7 + record -> WIN/LOSE and the printed stats (`live` on
  both result dumps).

## Menus — measured map (menu card, live-verified)

Research record with the screenshots and scoped negatives:
`docs/research/dbztt-menus.md`. Every cursor below was found by stepping the D-pad,
photographing the highlighted row, and matching the RAM value to that row.

- **Active UI layer** — static `0x08B63CD8` -> layer object (moves). `layer+0x40` is
  the screen's vtable (build-constant), `layer+0x14` is the screen's main context.
- **Main Menu** — vtable `0x08A84748`; ctx = `R32(layer+0x14)` (moves: `0x08FE7140`
  and `0x08FE7100` seen on two entries of the same run). Cursor row = `ctx+0x70`
  (0..3 within the 4 visible rows); scroll window = `ctx+0x74` (5 slots, `win[0]` =
  top visible item index); item = `win[row]` — read the pair, the row is not the item
  index; the window wraps modulo 7 (`(win[0] + row) % 7`). 7 items: Dragon Walker,
  Battle Selection, Free Battle, Multiplayer, Customize, Training, Option.
- **Battle Selection** — vtable `0x08AA7298`; cursor `layer+0x6C` (0..2). 3 rows:
  Battle 100, Survival, Score Ranking.
- **Training mode menu** — Training/Free Battle flow layer; static ctx
  `0x08E33C00` (vtable `+0` = `0x08A90748`, back-link `+0x64 == layer+0x14`, cursor
  `+0x54`, 2 rows: Battle Guide, Free Training), live only when the flow state
  `R32(layer+0x14)+0xD0` reads `+0x4C == 0xFFFFFFFF` (0 on every other screen).
- **Confirm dialog (Yes/No)** — static `0x08B63D14` -> P (0 in menus); dialog ctx at
  `P+0x40` with vtable `0x08A763E8`; cursor `P+0x7C` (0 = Yes, 1 = No); the prompt
  text is a message id, so the adapter speaks the options, not the question.
- **Free Battle flow** — vtable `0x08A83C50`; ctx = `R32(layer+0x70)`; mode `+0x78`:
  0 team setup (panel `+0x8C`), 1 roster grid (selection `+0x90`), 5 LOBBY summary
  (cursor `+0xA0`, 5 rows: 1P..4P, OK?), 7 MAP SELECT stage carousel (cursor static
  `0x08E33E4C`, 11 slots), 8/10/11/9 MAP SELECT settings rows (Time Limit / Senzu
  Team A / Senzu Team B / Music — row names only, values not read). No player-name
  node in this flow.
- **MAP SELECT stages** — 0 Wasteland, 1 Rocky Area, 2 Island, 3 City Ruins,
  4 Planet Namek (Land), 5 Planet Namek (Village), 6 Planet Namek Destroyed, 7..9
  locked on the measured save, 10 Random. Stage names are read off the ribbon (not in
  RAM); the cursor skips 7..9 (6 -> 10 measured).
- **1P pause menu** — ui root `R32(0x08A7B850)`; cursor = `R32(ui+0x7C0)` (0..5).
  6 rows: Continue Battle, View Skill Data, CPU, Reset standing location, Re-select
  Character, Return to Main Menu.
- **Post-battle menu** — state 7; `mc=R32(ui+0x810)`; cursor = `R32(mc+0x6C)` (0..3).
  4 rows: Rematch, Change Character, Rearrange Team, Return to Main Menu.
- **Character Select, Customize flow** — vtable `0x08A8E1E8`; `cs=R32(0x08E33C9C)`
  (moves; `0x095A0500` this session). Mode word `cs+0x78`: 1 = roster grid (cursor
  `cs+0x90`, 0..47), 4 = Custom panel (cursor `cs+0x9C`, 0..3: Distribute D-Points,
  Customize 1..3), other = Customize submenu (`cu=R32(0x08E33CC0)`, active
  `R32(cu+0x90)==4`, cursor `cu+0x8C`, 2 rows: Customize Character, Item Shop).
  Player name = text node at `R32(cs+0x68)`: id word at +0, UTF-16 text at +4.
  `FUN_08a02a3c`'s `ctx+0x68` is `cs+0x90` (`ctx = cs+0x28`) — resolved live.
- **Character Select, Training / Free Battle flow** — vtable `0x08A8FEB8`;
  `st=R32(R32(layer+0x14)+0xD0)`; `gc=R32(st+0x14)`. Mode word `gc+0x78`: 0 = team
  setup (focused panel `gc+0x8C`, 0..3: 1P, 2P CPU, 3P CPU, 4P CPU), 1 = roster grid
  (cursor `gc+0x90`, same 48 cells / 47 names), 2 = Select Form, 3 = Select Color
  (not mapped — refuse). Player name node `R32(gc+0x68)`.
- **Roster names** — 47 display slots read off the screen (the RAM table is packed and
  pointer-free): the full table is in the adapter (`kRosterName`) and
  `docs/research/dbztt-menus.md`. 18 slots had no name plate ("?" portrait) on the
  measured save and speak "Locked."; no lock flag was found in RAM.

## Fighter identity — measured map (identity card, live-verified)

Research record with the discovery path and evidence: `docs/research/dbztt-identity.md`.
Every constant below is static data in the pre-linked ELF (fixed address across boots);
the message table itself is reached through a pointer and moves.

The chain from a fighter slot to the name the game prints:

1. **Battle-character definitions** — static `0x08B61178` is an 8-entry pointer table.
   In a battle each entry is a definition struct: `+0x04` = `0x101` (live marker;
   menu/pool objects in the same slots lack it), `+0x08` = character id, `+0x0C` =
   0-based fighter slot (0..3). The engine looks one up with
   `(&DAT_08b61178)[entity+0x2c]` (`FUN_089e6604`).
2. **Character id → variant** — static 161-byte table `0x08A69720`; index = character
   id (3 = Goku, 34 = Vegeta, 103 = Android #19, 104 = Dr. Gero, 79 = Saibamen measured),
   value = 0..68 variant index, 255 = no character.
3. **Variant → message id** — static 69-entry u32 table `0x08A72100`; measured
   examples: 0 → 1109 (Goku), 18 → 1120 (Vegeta), 37 → 1132 (Saibamen),
   56 → 1146 (Android #19), 57 → 1147 (Dr. Gero).
4. **Message id → text** — the engine's resolver `FUN_0883ee74`: static
   `0x08A78EF8` is the 16-entry message-table pointer array (slot 0 populated in this
   build), `0x08A78F38` is the language index (1 = English here). The table header has
   min id at `+2` (u16), max id at `+4` (u16), per-language base index at `+8 + lang*4`
   (u16), and an offset table at `+0x48`; the string at `table + offset` is UTF-16LE
   NUL-terminated (names live at ids 1050..1095 and 1109..1154).

Live-verified instances (frozen debugger dumps run through the real adapter):

| dump / mode | defs (char id, slot) | spoken |
|---|---|---|
| Free Battle #1 (2v2: Vegeta, Dr. Gero, Android #19) | 34→18→1120 / 104→57→1147 / 103→56→1146 | Vegeta, Dr. Gero, Android #19 |
| Free Battle #2 (2v2: Goku, Dr. Gero, Android #19) | 3→0→1109 / 104→57→1147 / 103→56→1146 | Goku, Dr. Gero, Android #19 |
| Training (2v2: Vegeta, Dr. Gero, Dodoria, Saibamen) | 34→18→1120 / 104→57→1147 / 84→42→1135 / 79→37→1132 | Vegeta, Dr. Gero, Dodoria, Saibamen |
| WIN result screen (same battle as #2) | defs still live at state 7 | Result. You win. Your team: Goku and Dr. Gero. Enemy team: Android #19. … |
| Free Battle LOBBY summary (menu) | pool objects, no `0x101` marker | no names (menu rows only) |

Cross-checks: the LOBBY summary screen printed the same names for Free Battle #2
(`1P Vegeta`, `2P Dr. Gero`, `4P Android #19`), the battle HUD name plates printed
`Android #19` (Free Battle #2) and `Saibamen` (Training, after R locked onto slot 3),
and the Training LOBBY left 3P/4P as `?` (random) while the defs named Dodoria and
Saibamen for those slots. In the result screen the fighter array and its manager lock
target are still readable (measured in `res1`: HP 15410/30000 etc., target 2,2), so
the adapter re-derives the sides there the same way as in battle and names both teams.

Refusals: the adapter reads the lineup only in battle/paused/result phases, requires
the `0x101` marker and the `0x101`-def/table bounds (char id < 161, variant < 69),
resolves the name strictly (id range, printable UTF-16), and refuses a slot claimed by
two defs. Any failure speaks `Fighter N`, never a guessed name. Menus leave stale
pool objects in the same table (measured in the LOBBY dump), which is why the marker
and the phase gate both exist.

Scoped negatives for identity:
- **Story battle**: not reached live this session (same limitation as the battle card:
  the overworld requires flying to an encounter). The mechanism is the battle module's
  own, and it worked in Free Battle and Training, but a story battle was not observed.
  The adapter keeps working slot numbers when nothing resolves.
- **LOBBY summary per-slot fighter names** remain unread (row labels only); the roster
  grid still speaks the names measured off its name plates (`kRosterName`).
- The variant table lists each character's forms under the same name message id; the
  HUD name plate shows the character name only, and the adapter speaks that name.

## What is NOT in the adapter (honest refusals)

- **Story battle**: mechanism verified in Free Battle and Training, not observed in a
  story battle (see above).
- **LOBBY summary per-slot fighter names**: rows are named, the fighter names shown on
  those rows are not read (the adapter names fighters in battle, on the result screen
  and on the Character Select roster).
- **Story battle team membership**: target-derived rule measured in Free Battle and
  Training; not observed in a story battle (see above).
- **Menus not mapped**: Select Form and Select Color sub-panels, the Multiplayer
  menu (entering it raises the game's WLAN-off dialog; Ad Hoc needs a peer and a
  WLAN switch this emulator session does not have), the VALUES of the MAP SELECT
  settings rows (Time Limit 60, Senzu 1/1, music title), Dragon Walker chapter
  select, the Customize stat gauges (attack / defense / technic / DP), and the
  LOBBY summary's per-slot values (fighter name, CPU level, team letter) refuse
  with `This menu is not tracked yet.` or are silent.
  Menus read live: Main Menu (7 rows), 1P pause (6), post-battle menu (4), Battle
  Selection (3), Training mode menu (2), Yes/No confirm dialog, Customize submenu
  (2), Character Select (roster grid, Custom panel, team setup panel row), Free
  Battle lobby (4 panels), Free Battle LOBBY summary row (5 rows), MAP SELECT stage
  carousel (11 slots). The post-battle
  menu and the result screen share context state 7; the adapter announces the result
  line and then the post-battle menu row when `ui+0x810` holds a valid cursor.
- **Story dialogue / current-line cursor**: READ LIVE (story card; see the story
  section below). The resident script region is not spoken from; the live line is
  read from the cutscene dialogue/narration objects and resolved from `MSG_TABLES[1]`.
- **Tutorial / help pages**: READ LIVE (story card; see below). The field
  "About ..." popup is read; tutorial pages shown inside battle screens were not
  reached.
- **Cue snapshot**: none yet (no host-side audio cue data). The Dragon Walker field
  provides the player position and measured heading, the HUD numbers (health, ki,
  senzu, union stock) and the objective distance/bearing from RAM (field-gaps card);
  no positional audio cue is wired yet (the old chevron-bearing beacon stays
  host-side/screenshot-based, though the objective RAM position makes a host cue
  possible).
- **Stats block meaning**: unresolved (see correction above).

## Adapter constants — `Core/dbztt_adapter.cpp`

| constant | value |
|---|---|
| `FIGHTER_STRIDE` | `0x1A90` |
| `OFF_HP_CUR` / `OFF_HP_MAX` | `+0x14` / `+0x18` |
| `OFF_KI_CUR` / `OFF_KI_MAX` | `+0x20` / `+0x24` |
| `OFF_ASSET_PTR` | `+0x08` |
| `OFF_TARGET` / `OFF_TARGET_DUP` | `+0x80` / `+0x84` (manager at base - stride) |
| `OFF_PAUSE_FLAG` | `+0x610` (8 = paused) |
| `CTX_PTR` | `0x08A7B854` (static -> context) |
| `CTX_STATE` / `CTX_TIMER` | `+0x80` / `+0x194` |
| `UI_PTR` | `0x08A7B850` (static -> UI root) |
| `RESULT_OFF` | `+0x8E0` from UI root |
| `R_OUTCOME` / `R_OUTCOME_DUP` | `+0x168` / `+0x1A4` (`0x11` LOSE, `0x12` WIN) |
| `R_HEALTH` / `R_MAX_HIT` / `R_MAX_DMG` / `R_TOTAL_SCORE` / `R_ACQUIRED` / `R_TOTAL_PTS` | `+0x0C` / `+0x84` / `+0xFC` / `+0x1EC` / `+0x174` / `+0x1B0` |
| `BATTLE_STATS` | `0x08B49000` (logged only) |
| `FIELD_POS` / `FIELD_POS_ALT` | `0x08B6A08C` / `0x08B69E0C` (legacy diagnostic triples, logged only — NOT the player position) |
| `FIELD_LAYER_PTR` / `FIELD_VTABLE` | `0x08B63CD8` (static -> layer) / `0x08AEC540` (`layer+0x40`) |
| `FIELD_HEADING_MIN_MOVE` / `FIELD_HEADING_STALE_MS` | `15.0` units / `1500` ms |
| `FP_UI_NAME` / `FP_ROSTER` | `0x08A73AD0` / `0x08C85C82` |
| `MENU_SENTINEL` | `0x3F800000` (legacy fixed array only) |
| `LAYER_PTR` | `0x08B63CD8` (static -> active UI layer) |
| `VT_MAINMENU` / `VT_CHARSEL` / `VT_LOBBYFLOW` | `0x08A84748` / `0x08A8E1E8` / `0x08A8FEB8` (`layer+0x40`) |
| `M_CTX` / `M_ROW` / `M_WIN` / `M_MODE` | `+0x14` / `+0x70` / `+0x74` / `+0x78` |
| `M_NAMEPTR` / `M_PANEL` / `M_SEL` / `M_CUSTCUR` | `+0x68` / `+0x8C` / `+0x90` / `+0x9C` |
| `M_STATE` / `M_STATE_GRID` | `+0xD0` / `+0x14` |
| `CS_CTX_PTR` / `CU_CTX_PTR` / `CU_ACTIVE` / `CU_CUR` | `0x08E33C9C` / `0x08E33CC0` / `+0x90` / `+0x8C` |
| `PAUSE_CUR` / `MENU_CTX_UI` / `POST_CUR` | `0x7C0` (ui root) / `0x810` (ui root) / `+0x6C` |
| `DEF_TABLE` / `DEF_MARKER` / `DEF_MARKER_VAL` | `0x08B61178` / `+0x04` / `0x101` |
| `DEF_CHARID` / `DEF_SLOT` | `+0x08` / `+0x0C` |
| `CHID_VARIANT` / `CHID_TABLE_LEN` | `0x08A69720` / `161` (255 = no character) |
| `VAR_MSG` / `VAR_COUNT` | `0x08A72100` / `69` |
| `MSG_TABLES` / `MSG_LANG` / `MSG_HDR` | `0x08A78EF8` / `0x08A78F38` / `0x48` |

## Live verification reached (battle-reader card, 2026-12-24)

Session setup: PPSSPP 1.20.4 with `--debugger=12345`, launched in the user's
interactive session when the agent shell is in session 0. Screenshots were taken
with `scripts/psp-tt-shot.mjs` (window capture through a session-1 watcher) and RAM
with `scripts/psp-probe.mjs dump`. Dumps were fed to the real adapter with
`scripts/dbztt-live-proof.cpp` and `scripts/dbztt-live-seq.cpp`.

Live sequence, verified against screenshots at each step:

1. Boot -> autosave notice -> Bandai/FUNimation logos -> title attract ->
   `START` raises `New Game / Load Game / Install Data`; loaded the existing
   `ULUS10537DAT0` save -> Main Menu -> Training -> Free Training -> live 2v2 battle
   (Goku + partner vs Zarbon and Goku-form enemy; HUD timer `∞`).
2. Read the array base at `0x0973E660`; square/triangle damaged slot 2 (Zarbon);
   R changed the manager target 2->3 and the HUD nameplate Zarbon -> Goku.
3. Exited to Main Menu -> Free Battle -> 2v2 (Goku + partner Dr. Gero vs Zarbon and
   enemy Goku) with `Time Limit 60`; base moved to `0x0973CF20`. Timer read 42, 25,
   11 on screenshots and 42/25/11 in dumps.
4. Result screens observed live twice: LOSE (`Health 39%`, `Max Hits 7`, `Max
   Damage 9050`, `Total Score 11209`, `Acquired 112`, `Total 3079`) and, after a
   research-only forced win (zeroing enemy slots 2/3 HP), WIN (`Health 94%`, `Max
   Hits 5`, `Max Damage 3250`, `Total Score 12925`, `Acquired 129`, `Total 3208`).
   Post-battle menu reached: `Rematch / Change Character / Rearrange Team / Return
   to Main Menu`.
5. Training pause menu reached with `START`: `1P PAUSE` list (six rows). Paused dump
   had `+0x610 = 8`; active dump `0`. Training dump in the same session gave base
   `0x0973D260` and the pause was announced from the paused dump.
6. Dragon Walker from the same save: Age 761 chapter select -> story prologue ->
   overworld field (no battle context). Field pause shows `Mission: Find Gohan!!`;
   the field position triple was plausible and the adapter answered `Field` with
   the position from the live dump.

Adapter output on the live dumps (`dbztt-live-proof` / `-seq`):

```
battle (Free Battle dump, timer 32):
  Battle. Your team: Fighter 1 and Fighter 2. Enemy team: Fighter 3 and Fighter 4. 32 seconds left.
  Battle. Your team: Fighter 1, 96 percent, active. Fighter 2, 92 percent, partner.
          Enemy team: Fighter 3, 96 percent. Fighter 4, 72 percent. Locked on Fighter 3. 32 seconds left.
  Status: Fighter 1, active: 29060 of 30000 health, 40040 of 100000 ki. ...
lose result: Result. You lose. Health 85 percent. Max damage 5450. Max hits 2. Total score 11871. Points 118, total 3326.
win result:  Result. You win. Health 94 percent. Max damage 3250. Max hits 5. Total score 12925. Points 129, total 3208.
paused:      Battle paused. Continue Battle, View Skill Data, CPU, Reset standing location, Re-select Character,
             Return to Main Menu. Menu rows are not tracked yet.
field:       Field. Position X 1575, Y minus 7, Z 1141.
sequence t42 -> t25: 30 seconds left. / Fighter 4 below half.
sequence target 2 -> 3: Locked on Fighter 4.
sequence train -> paused: Battle paused. ...
```

**Grades**: attach, battle predicate, both teams and roles, timer, lock-on change,
below-half band, pause menu line, WIN/LOSE result with printed stats, and field
position are live-verified against captured RAM + screenshots. The fighter-identity
card adds: names for every occupied slot in Free Battle (two battles), Training and
the WIN result screen, verified against captured RAM dumps run through the real
adapter and against the LOBBY/HUD name plates; the LOBBY summary's per-slot names and
a story battle remain scoped negatives. Critical/KO bands,
partner-down, ki bands and the pause-resume line remain synthetic-only. Menu cursors
and the stats block's meaning remain open (scoped negatives above).

## Dragon Walker field — measured map (field card, live-verified)

Research record with measurements and scoped negatives: `docs/research/dbztt-field.md`.

- **Field predicate** = the active UI layer is the field screen AND the validated player
  entity position is plausible. `layer = R32(0x08B63CD8)`; `R32(layer+0x40) == 0x08AEC540`
  (field screen vtable, build-constant; live on field, pause and map; Main Menu is
  `0x08A84748`). Player entity: `wm = R32(0x08AEF73C)`; `pe = R32(wm+0x78)`;
  `R32(pe+0x08) == 0x08AEA6C0`; position floats at `pe+0x14/+0x18/+0x1C` checked by
  `WorldTriple`: finite, |x|,|z| <= 20000, |y| <= 1000, both horizontal axes >= 1, and not
  the Q7 camera-basis constant (-512, -32, -128). Every link fails closed.
- **Position** — the world-manager player entity (the map's own coordinate source; live:
  930,0,950 at start; after 2.2 s stick right 1231.5,0,950). The adapter speaks this as the
  field position ("Dragon Walker. Position X 930, Y 0, Z 950."). The old `0x08B6A08C` /
  `0x08B69E0C` triples are logged only as diagnostics: they are intermittent while flying
  (live `live_c2`/`live_c3`: garbage while the entity moved), read garbage on pause/map
  (live `d5_pause`/`d6_map`), and at rest sit near 1560,-6,1155 — they are NOT the player
  position. On pause/map the entity stays valid, so the adapter reports the true player
  position there (not a false refusal); the honest "Dragon Walker. Position unreadable."
  refusal fires only when the entity chain fails (transition / missing pointer / bad
  vtable / out-of-bounds position).
- **Heading** — measured from recent player entity positions; the game stores no facing.
  Map axes x east, z south; north = -z. Commits at 15 units of displacement from an anchor;
  stale after 1.5 s; a direction change is announced only when >= 60 degrees off the last
  spoken direction and >= 1.5 s since it; stopping speaks "Stopped." The spoken heading and
  the cue snapshot's relative bearing use the same entity tracker.
- **Field HUD values** — READ LIVE (field-gaps card, 2026-12-25; see the new section
  at the end of this file). The field HUD outer layer is `R32(0x08AEF748)` (vtable
  0x08AED3E8), manager at +0x104 (vtable 0x08AED7F8); HP current/max = 1P child
  `+0x70/+0x74` (child at `R32(R32(mgr+0xA8))`, vtable 0x08AED5D0, back-link +0x84,
  slot +0xEC = 0); gauges at `+0xB0` senzu (2 of 9), `+0xB4` ki (200 of 200), `+0xB8`
  union stock (0 of 500000), each current at `+0x08` and max at `+0x0C`; active-slot
  bytes at `R32(mgr+0xAC)`. The green badge 2 is `DW_SENZU_1P`, the blue orb 2 is the
  `DW_SENZU` digit (sprite `02_2`), the yellow 0 is `BTL_UNION_1P`/`DW_UNIONSTOCK`.
  The old "not located" note above is superseded.
- **Mission title / objective list** — READ from the shared UI manager's packed list:
  `mgr = R32(0x08A7F708)`; `pack = R32(mgr + 0x4230)`; four bytes, each 0 = empty or
  message id `0x41 + byte` (count fixed at 4 by accessor `0x08A82534`; getter `0x08A824C8`).
  The story script adds/removes entries through `0x08A8253C` / `0x08A825F4` (decompiled
  callers `FUN_08849e4c` add / `FUN_08849cb8` remove): the add fills the FIRST EMPTY
  byte (`0x08A825f4`) and the remove COMPACTS later bytes down (`0x08A8253c`), so a live
  list is packed from byte 0 and a non-zero byte after an empty one is mid-update/stale
  (the adapter refuses that as "Mission text not readable."). The field pause banner
  renders the same list (`0x08AD92D4` loop). Live: pack `0x00000001` -> id 66 "Find
  Gohan!!" throughout the field, tutorial popup and field pause; cleared to 0 during the
  story cutscenes. Chapter 1's script adds and removes 66/67/68/69 one at a time (never
  two live at once), so the " then " join is host-tested only; later chapters are not
  selectable on the measured save. The adapter announces "Mission: <title>" when the
  list appears/changes on the field, and WhereAmI/Status include "Mission: ..."
  (refusing "Mission text not readable." for an id that does not resolve or a gapped
  list).
- **Story lines / cutscene reader** — READ LIVE. Constants are build-constant; the object
  addresses are heap and re-derived every call from a static pointer.
  - Layer: `layer = R32(0x08B63CD8)`; `R32(layer+0x40) == 0x08AEC540` (same field screen
    layer as above).
  - Dialogue box: `node = R32(layer+0x90)`; `R32(node+0x40) == 0x08AED040`. Speaker name
    id at `node+0x90`, line id at `node+0x94` (0 = no dialogue box). ⛔ `node+0x18` is
    NOT the active flag: it read `0x00010000` on the first session's Raditz line and `0`
    on a re-entry session's identical line. The line id itself is the liveness signal
    (cleared to 0 when the box closes or narration shows).
  - Narration box: `link = R32(node+0x0C)`; `narr = R32(link)`; `R32(narr+0x40) ==
    0x08AEE2F8` and `R32(narr+0x44) == 0x08AEF150`. Active segment count `narr+0x98`;
    the class ctor sets `+0x94 = 8` (capacity) and the renderer `FUN_08ae5e00` loops
    `k = 0..count-1` reading `+0x74 + k*4`, so the page holds up to 8 ids at
    `+0x74..+0x90` (the adapter reads up to 8, refusing a larger count). Only the
    first `count` are active; the trailing slots keep stale ids, so read the count,
    not the slots. Live: prologue page count 3 -> 10907/10908/10909; chapter page
    count 1 -> 10916 then 10917; Raditz dialogue name 1131 ("Raditz") line 10913.
    Narration pages carry NO speaker id: the class has no name field and the renderer
    reads only the ids (dialogue node `+0x90` is the name id; `FUN_08acdb94` draws it,
    narration `FUN_08ae5e00` does not). Negative recorded in docs/research/dbztt-story.md.
  - Text: the story table is `MSG_TABLES[1]` (ids 10000..11208; header checked exactly
    like `MsgTableValid`: byte0 100, u16 min/max, language base, offsets from +0x48,
    offsets must be >= header size). Decoder: UTF-16LE, newlines/whitespace fold to one
    space, control units and U+2026/U+00AE drop to space, other non-ASCII encoded UTF-8
    (curly apostrophe U+2019 survives), a line with no letter/digit is skipped. Speaker
    names resolve through any loaded table, strict ASCII.
  - Line position "line N of M": the chapter's story ids sit in runs of VM
    push-message records in the loaded script (measured live run 10907..11062, 156
    ids; the whole chapter is normally resident twice, e.g. 0x08FFA03C and
    0x08F9ECFC). The adapter scans main RAM for aligned u32 words in the story
    table's range that are preceded by the push-message record header
    `00 0C 01 00` (op 0, flags 0x0C, argc 1), splits them into ascending-consecutive
    runs (non-record words between are ignored), requires M >= 2 (a single validated
    push is not a sequence), and requires EVERY run containing the current id to agree
    on (N, M) — two copies of the same chapter agree, conflicting blocks or more than
    16 runs refuse the number. The cache stores the hit/first/last record anchors and
    re-validates them on every use, so a reloaded chapter or moved copy rescans. With
    no run, or disagreement, it says "Story scene." without a number.
  - Speech: "Story scene." on entry, then each line as it changes (speaker prefix
    "Speaker: line" when the node's name id resolves). WhereAmI/Status: "Story scene,
    line N of M." then the line. NextUnactedAlly re-reads the line. MenuNext/MenuPrev
    preview the adjacent script line without touching the game; past the block edges they
    say "End of story scene." / "Start of story scene.". An active box whose id/text
    cannot be read says "Story text not readable."
- **Tutorial / help popup ("About Mission" pages)** — READ LIVE. Static `0x08AEF84C`
  holds the page object (moves per session: 0x09A71280, 0x09A712C0); `R32(obj+0x40) ==
  0x08A762A8`; title message id at `obj+0x38C` (13 = "About Mission"), body message id at
  `obj+0x388` (23 = "When a number of missions are accomplished, stage is cleared.";
  24 = "Press the START button at any time to confirm the current Mission."); inactive
  page holds `0xFFFFFFFF` or 0. Decompiled renderer `FUN_08a39240` reads those two fields
  and resolves them through the UI table. The adapter announces "Tutorial: <title>.
  <body>" once per page change over the field map, suppresses field chatter while the
  popup is up, and repeats/refuses on WhereAmI/Status/NextUnactedAlly ("Tutorial text not
  readable.").
- **Page-list popup ("About Trial Adventure" and other `About ...` pages)** — READ LIVE.
  A second popup class, vtable `0x08A75AD8`, is reached through `DIALOG_PTR = 0x08B63D14`
  (and held at `layer+0x10` on the Dragon Walker chapter select layer 0x08AEE090; on the
  boot autosave notice the same class is the active layer). EBOOT ctor `FUN_08a2ebfc`,
  page-list fill `FUN_08a2f7cc`, inline body copy `FUN_08a2f264`, draw `FUN_08a2fc3c`:
  page index `obj+0x89C`, page count `obj+0x8AC` (1..8), 8 page records at `obj+0x8B0`
  stride `0x1C`; record `+0x00` = title message id (resolved into the title line by the
  draw), `+0x04` = body message id (resolved and copied to the inline UTF-16 buffer at
  `+0x9C`); terminator `-1`/`-1`. Live (dump `tutmenu_full.bin`, screenshot
  `ch_details.png`): count 3, page 0, title 142 "About Trial Adventure", bodies
  143/144/145. The adapter resolves title/body through the UI table and speaks
  `Tutorial: <title>. <body> Page N of M.`; it only claims the class at `DIALOG_PTR` with
  1..8 valid pages, so the boot notice and non-page uses are untouched.
- **Objective position / bearing** — READ LIVE (field-gaps card, 2026-12-25; see the
  new section at the end). Marker at `R32(0x08A7F708)+0xA8E0` (4 floats; active byte
  `+0xA8F0` = 1), player entity at `R32(R32(0x08AEF73C)+0x78)` (vtable 0x08AEA6C0,
  position `+0x14/+0x18/+0x1C`). Live: marker (1610,0,1175), player (930,0,950) =
  716 units east-southeast; after a 2.2 s stick-right leg the player entity reached
  x 1231.5 and the answer became 440 units east-southeast. The old fixed-triple
  negative is superseded for the objective, and the field position line now reads the
  same player entity (the 0x08B6A08C triple is logged only).
- **Objective chevron bearing** — the old PCA estimator read a live right-pointing frame as
  -168.8 deg. `scripts/psp-tt-bearing.py` (template rotation, 61x61 up template) validated
  9/9 on known rotations and reads live frames +0.0 (up) and +90.0 (right); used by
  `psp-tt-beacon.py` with a 3-sample circular median. Not wired into the adapter (it reads
  no pixels).

## Read-only

The adapter only reads RAM and never writes it. The forced-WIN probe used the
debugger to zero enemy HP solely to observe the game's WIN result screen; that was a
research probe, not adapter behaviour.

## Menu reader additions (t_bfeb2eb2; live-verified; docs/research/dbztt-menus.md)

| constant | address / offset | meaning |
|---|---|---|
| `CS_CTX_REL` / `CU_CTX_REL` | `layer+0x29C` / `layer+0x2C0` | character-select ctx / Customize submenu ctx — ALWAYS layer-relative: the old statics `0x08E33C9C`/`0x08E33CC0` only matched a layer at `0x08E33A00` and read 0 when the layer moved to `0x08E33C00` |
| `DP_PANEL_REL` / `STAT_PANEL_REL` | `layer+0x2C8` / `layer+0x2D0` | Customize D-points/ability panel (live `0x0959C000`), stat-gauge panel (live `0x0959C4C0`) |
| `FORM_CUR` / `COLOR_CUR` | `+0x94` / `+0x98` on the Free Battle `fc` and lobby-flow `gc` contexts | Select Form cursor (0..5, FORM_MAX 6) / Select Color cursor (0..3, COLOR_MAX 4) |
| `DP_POOL` / `DP_NOW` / `DP_LIMIT` | `+0x2C4` u32 / `+0x2C8` u16 / `+0x2CA` u8 on the D panel | apportioned D-points (4555) / Character D-Points now (0) / Ability Limit cap (2) |
| `STAT_MGR_PTR` / `ABILITY_TBL` | `0x08A7F708` / `0x08A764A0` | D-point limit index source / ushort[6] limit table (10000,10000,10000,10000,15000,20000) |
| gauge widget (`sp+0x70` dpoint, `+0x74` attack, `+0x78` defense, `+0x7C` technic) | `[0]` current segment ptr, `[1]` pair table, `[2]` node, `[3]` pair count | pair table maps raw stat value -> gauge segment pointer; reading the key whose value equals `[0]` gives the drawn stat number (FUN_08a3c458 / FUN_08a3c320) |
| `VT_FREEBTL` mode 2 / 3 | `fc+0x78` | Select Form / Select Color in Free Battle flow (live `r9`, `f_c0`) |
| `VT_LOBBYFLOW` mode 2 / 3 | `gc+0x78` | Select Form / Select Color in Training/lobby flow (dumps `t9`, `t14`) |
| `VT_CHARSEL` mode `0xFFFFFFFF` | `cs+0x9C` 0..3 | Distribute D-Points (0) / Customize 1..3 stat screens (1..3) |
| Color name table | message ids 496..499 | `Color 1`..`Color 4` (game's own labels) |

Live grades: Free Battle form cursors 0/1/2 (`fm0..fm2`), color cursor 2 (`f_col`),
Training form/color cursors (`t9`, `t14`), Customize 3 stats and Distribute D-Points
(`cust3`, `dist1`) all speak the values seen on screenshots `fm1s`, `fm2s`, `f_c0`,
`c_d2`, `d_l`, `b6`. Form NAMES and LOBBY per-slot values remain scoped negatives
(see docs/research/dbztt-menus.md); MAP SELECT settings values, Multiplayer and
menu tutorial overlays remain scoped negatives from the prior card. Host suite 373
checks, 0 failed; live proof over the dumps above.


## Battle completeness — positions, intro calls, distance, events (2026-12-25; docs/reverse-engineering/dbz-tenkaichi-tag-team.md)

- **Fighter positions `+0xB0`** (slot `base + N*0x1A90 + 0xB0`, 3 floats) — LIVE-VERIFIED
  in Free Battle: slot 0 `-221.5,-2.2,58.3` -> `-157.2,-66.5,189.5` -> `-85.9,-102.5,335.0`
  -> `-2.5,-3.9,567.8` over 2 s; after the stick was driven slot 0 read `-3.3,-2.6,500.6`
  and slot 2 `-4.0,0,502.0` -> `6.6,0,504.4` -> `16.3,0,513.8`. Absent slots read `0,0,0`
  or NaN. The adapter rejects non-finite, out-of-arena (|x|,|z| > 20000, |y| > 2000) and
  all-zero triples (`FighterPos`).
- **In-fight distance** = 3D distance between the player's active fighter (`playerPair*2`)
  and the lock target, from `+0xB0`. Status: `... Locked on <name>. Distance N.`;
  unreadable position: `Distance unreadable.` (WhereAmI omits the distance instead).
  Live sample during the intro: slot 0 `(-58.4,0,54.3)`, target slot 2 `(44.4,0,-68.3)`
  = 160 units.
- **Pre-fight intro: ctx state 3** — LIVE: entering Training -> Free Training, ctx
  `0x09CC83C0` read state 3 for ~1.3 s (first run ~1.7 s) and then state 4. At state 3
  the fighter array was already readable (base `0x0973CF20`, HP 30000/30000/40000/30000,
  target 2,2, slot 3 position NaN). Adapter speaks `Ready.` in state 3, then `Fight!`
  and the battle summary when state 4 starts. Entering directly at state 4 (save loaded
  mid-fight) has no intro call; pause/resume never replays it.
- **Story-battle team membership — scoped negative, fail-closed guard added.** The rule
  (enemy pair = target / 2) stays; the earlier story-battle read (slots 2/3 live, 0/1 at
  0 HP) is guarded: if the derived player pair has no live HP and no readable position
  while the other pair is alive, `sidesKnown` is cleared -> `Teams not identified.`
  Attempt to observe a story battle live: resumed the Dragon Walker temp session on the
  field (mission `Find Gohan!!`), flew ~5 wraps along the chevron bearing-0 line, flew
  closed loops (16 legs), dismissed the "About Buildings" tutorial (title 15, bodies
  30..32), pressed every face/system button at the start position; the battle context
  stayed 0, no encounter triggered. Story battle still NOT observed live.
- **Guard-break / counter / ring-out — scoped negatives (not announced).** Battle UI
  asset set read live (`0x08A72218..0x08A731E4`): HP/ki/senzu/hits/radar/defeat/resttime
  only; `B30_BTL_ALERT_A_%02d`/`30_BTL_ALERT_B_%02d` are radar quadrant markers
  (`FUN_089da0ac` -> `FUN_089d9be4` angle, 45/135/225/315 groups); `btl_hits_moji`/
  `btl_hits01/02` are the combo hit counter (`FUN_089ea778`, vtable-called). Message
  tables: "Counter" (599) and "Guard" (692) are move-list labels; 454..482 are mission
  objective strings; 24059/24088 D-Item text. Battle state machine states 1..12
  (`FUN_08857744`/`FUN_08858294`/`FUN_0885af2c`) expose no guard-break/counter/ring-out
  flag read by the adapter. Combat action code was not exhaustively decompiled, so a
  per-action voice trigger or action-id field could still exist.
- **Constants**: `STATE_INTRO = 3`, `OFF_POS = 0xB0` (existing), `FighterPos`,
  `FighterDistance`, `ActiveToTargetDistance`.
- Host suite after this card: 398 checks, 0 failed (`scripts/dbztt-adapter-test.sh`).


## Story-battle encounter trigger and team sides — LIVE (2026-12-25; see docs/reverse-engineering/dbz-tenkaichi-tag-team.md)

### How a Dragon Walker mission starts its story battle (live, mission 66 -> 67 -> 68)

- The mission title in the pause banner comes from the packed list `R32(0x08A7F708)+0x4230`
  (each byte = msg id - 0x41): mission 66 `Find Gohan!!`, 67 `Head for Kame House!`,
  68 `Defeat Krillin!`. The script natives `FUN_08849e4c` (add) / `FUN_08849cb8` (remove)
  are called from the EBOOT event-script VM (records are `[u8 op][u8 flags][u16 argc][u32 args]`;
  the loaded chapter script is at 0x08FFA03C and 0x08F9ECFC).
- Every mission marks its spot twice: on the "See a Map" overlay as a pure-blue ring
  (RGB 0,0,254) and in the 3D field as a glowing yellow ring (RGB ~248,200-248,40-80).
  The map arrow (cyan RGB 40,236,255) is the player. Map/arrow calibration: stick right
  -> arrow +x px, stick up -> arrow -y px, ~93 px/s at full stick, toroidal wrap period
  ~1480 px on both axes.
- Trigger sequence confirmed live:
  1. mission 66: reaching the objective ring at the northeast city completed the mission
     (pack 0x01 -> 0x02; the map ring moved to Kame House at map px ~783,317).
  2. mission 67: arriving alone did NOT advance it. Flying into the yellow glow at Kame
     House (around the giant turtle) shows a bottom-right X prompt; pressing CROSS opens
     the talk event (story lines 10969..10992 then 10009/10010, closed by CROSS). The
     mission then cleared (pack 2 -> 0) and mission 68 appeared (pack 3).
  3. mission 68: the map ring moved east (~963,461). Reaching that objective started the
     story battle: `ctx = R32(0x08A7B854) = 0x09C6A2C0`, state `+0x80` 3 -> 4, layer
     vtable `0x08A710F8`. State 3 held an "About Battle" tutorial overlay; CROSS through
     its pages moved 3 -> 4 and the live fight began (Goku vs CPU Krillin).
- The `0x08B6A08C` triple is NOT a usable field position: it read 0/garbage while flying
  and ~1561,-6,1155 at rest. Navigate by the map overlay arrow, not that triple.
- The battle is started by the field objective/talk prompt; no separate random-encounter
  spawn table was observed on this path.

### Story battle layout (live RAM, state 4, two captured dumps)

- Base `0x08FAFF20` (heap; lower than the Free Battle `0x0973xxxx` bases — scan the
  whole 24 MiB). Manager `base-0x1A90 = 0x08FAE490`, lock target `+0x80/+0x84 = 2,2`.
- Slots (sparse: slots 1/3 empty at 0/0 HP):
  - slot 0: pno `+0x70` = 1, HP 27590/30000 -> 7650/30000 (Goku, player), ki 40000/100000
  - slot 1: pno = 2, HP 0/0 (empty partner; its `+0xB0` holds a position)
  - slot 2: pno = 3, HP 20000/20000 (Krillin, CPU enemy), ki 56950..100000/100000
  - slot 3: empty (garbage)
- Sides: target 2 -> enemy pair = target/2 = 1 -> slots 2/3; player pair 0 -> slots 0/1.
  Confirmed by the live fight (Goku in slot 0 took CPU damage; HUD target "CPU Krillin").
  `+0x70` player numbers agree: 1/2 = player side, 3 = CPU. `+0x04` and `+0x2C` are 0 on
  every slot (no team field).
- `+0xB0` positions read all-zero for the live slots in this story battle (only the empty
  slot 1 had a value), so distance is honestly "Distance unreadable.".
- Adapter fix: `LocateBase`/`ChainOk` now accept sparse arrays (>= 1 populated slot per
  pair, manager target valid and, when 0..3, populated) — the old "two adjacent plausible
  slots" rule missed the story 1v1 array and the reader said "Not in a battle". Real
  live proof on two story dumps: "Battle. Your team: Goku. Enemy team: Krillin. No time
  limit." and "Battle. Goku, active: 7650 of 30000 health, ... Krillin, enemy: 20000 of
  20000 health ... Locked on Krillin. Distance unreadable. No time limit."
  Host suite after this card: 405 checks, 0 failed (`scripts/dbztt-adapter-test.sh`).

## Field HUD and objective direction (field-gaps card, live-verified 2026-12-25)

Research record with the decompile path and the live measurements:
`docs/research/dbztt-field.md`. Runtime modules in the Ghidra TTMOD project: `modules.bin`
(0x08AA0000..0x08B60000, field HUD/overlay code) and `mod1.bin` (0x08A81000..0x08A9FFFF,
map/party/manager code). Everything below is heap-resident behind static pointers and
re-read every tick with a validation gate; no heap address is pinned.

- **Field HUD chain** (live 2026-12-25: outer 0x0979D040, manager 0x0979D144, 1P child
  0x097B8FC0):
  - `R32(0x08AEF748)` -> outer layer; `+0x40` vtable `0x08AED3E8` (constructor
    `FUN_08ad0894`); `+0x60` HUD layer vtable `0x08AECDC0`; manager at `+0x104`.
  - Manager: `+0x40` vtable `0x08AED7F8` (constructor `FUN_08ad4cac`); `+0xA8` pointer
    to two child panel pointers; `+0xAC` pointer to two active bytes (live 1,0);
    `+0xB0` senzu gauge, `+0xB4` ki gauge, `+0xB8` union stock gauge.
  - Child panel: `+0x40` vtable `0x08AED5D0` (constructor `FUN_08ad3118`); `+0x84`
    back-link to the manager; `+0xEC` slot (0 = 1P); `+0x70` HP current, `+0x74` HP max.
  - Gauge object (0x1C bytes): `+0x08` current/displayed (`FUN_08ad30e4`), `+0x0C`
    clamp maximum (`FUN_08ad30f4`), `+0x00` target, `+0x10` secondary display, `+0x18`
    animating flag. Manager update `FUN_08ad6098` animates all three via
    `FUN_08ad300c`.
  - Values come from the party-member entity through `FUN_08ad5d98` -> entity vtable
    `+0xAC` -> stats at `entity+0x90` (HP `+0x94/+0x98`, ki floats `+0x9C/+0xA0`).
    Senzu from `func_0x08a95c5c(vm,0x197)`; union stock from `func_0x08a82980()`.
  - Live field values: HP 30000 of 30000, ki 200 of 200, senzu 2 of 9, union stock 0
    of 500000, active slots 1,0. After pause/map and after flight they stayed valid.
  - Visible badge mapping (LUI named-node trees + runtime positions): green circle 2
    = `DW_SENZU_1P` (68,41, fill 2.0); blue orb 2 = `DW_SENZU` digit element (79,51,
    layout doc `02_2`, value from the same senzu gauge); yellow 0 = `BTL_UNION_1P`
    (12,46) with the `DW_UNIONSTOCK` bar (5,44); ki gauge = `DW_KIRYOKU` (342,0); HP
    bar layers `DW_HP`/`DW_HP_A/B/C`. `DW_TEAM` is a layout node with no numeric feed
    found in the HUD module (scoped negative).
- **Objective marker**: `R32(0x08A7F708)+0xA8E0` four floats (x,y,z,w); byte `+0xA8F0`
  is 1 while active. `FUN_08a82a2c` (mod1.bin) copies those floats for the See-a-Map
  overlay; `FUN_08acb27c` uses them for the blue ring. Live mission 66: (1610,0,1175).
- **Player entity**: `wm = R32(0x08AEF73C)`; `pe = R32(wm+0x78)`; `pe+0x08` vtable
  `0x08AEA6C0`; world position `pe+0x14/+0x18/+0x1C`. Live start (930,0,950); after
  left stick x=1.0 for 2.2 s it read (1231.5,0,950) (the map's own coordinate source;
  the old 0x08B6A08C triple read 1558,-5,1190 over the same move and is not the
  player).
- **Adapter behavior**: `FieldHudSnap` (valid only when every chain link validates and
  values stay in bounds: HP max 1..1000000, ki max 1..100000, senzu max 1..99, union
  max 1..10000000, current <= max) and `ObjSnap` (state 0 no marker, 1 active but
  unreadable, 2 live bearing). WhereAmI and Status append ` Health N of M. Ki N of M.
  Senzu N. Union stock N.` and ` Objective N units <16-point compass>.`; when the player
  entity chain fails, the proven HUD/objective values are appended after the honest
  `Dragon Walker. Position unreadable.` refusal (the field position source is the entity
  since the field-position follow-up; the old triple's garbage on pause/map is logged
  only, and the true position is spoken there).
  Status refuses ` Field HUD not readable.` and ` Objective unreadable.`; WhereAmI
  omits unproven extras. An inactive marker (byte not 1) speaks no objective line.
- **Live proof (`dbztt-live-proof`)**:
  - dump `d4_field` (field): `Dragon Walker. Position X 930, Y 0, Z 950. Not moving.
    Health 30000 of 30000. Ki 200 of 200. Senzu 2. Union stock 0. Objective 716 units
    east-southeast.` (the player entity; the old triple in that dump read 1664,-23,1180).
  - dumps `d5_pause`/`d6_map` (pause/map): the same line with the same true position,
    HUD and objective (the player entity stays valid there; the old triple was garbage
    `0, 0, -2.3e18`). WhereAmI takes the existing menu precedence and says `Menu.`.
  - dump `d8_fly` (after 2.2 s stick right): `Position X 1232, Y 0, Z 950. ... Objective
    440 units east-southeast.` (entity 1231.5; old triple 1550,-5,1190).
  - LOG line: `DBZTT fieldhud valid=1 hp=30000/30000 ki=200/200 senzu=2 union=0
    active=10 objState=2 dist=440 dir=east-southeast bearing=120.7`; field LOG line now
    reads `DBZTT field player=1231.50 0.00 950.00 entityOk=1 legacy 0x08B6A08C=... alt ...`.
- **Host suite**: `scripts/dbztt-adapter-test.sh` 487 checks, 0 failed;
  `scripts/test-strength-check.py` PASS (dbztt floor 485);
  `scripts/audit-adapter-speech.py --check` 16 files, 0 violations.
- **Remaining limits**: the field position line now uses the validated player entity
  (follow-up card, 2026-12-25); the objective bearing is horizontal 2D and is announced
  on WhereAmI/Status, not automatically as it changes; there is one marker position
  (multiple objective list entries share it); the field pause / See-a-Map overlays are
  not separately identified in RAM, so the reader reports the true (frozen) position and
  the heading ages out to stale instead of refusing; no host audio cue yet (fixed by the
  cue-snapshot card, below).

## Host cue snapshot (cue-snapshot card, live-verified 2026-12-25)

The adapter's trailing `cue_snapshot` slot is `dbztt::CueSnapshotFill`. It fills only
existing `oga::CueSnapshot` fields (Core/adapter.h), so both hosts' synths render it
unchanged: iOS `Sources/OpenGameAccess/CueSynth.swift`, Android
`app/src/main/java/com/devin/opengameaccess/PspCueSynth.kt` (both fed through
`Core/pokecore.cpp`'s one-snapshot-per-frame `CueSnap`; Android's `PspSessionJNI.cpp`
packs the same poll).

Mapping and constants (`Core/dbztt_adapter.cpp`):
- Battle (`ctx` state 4, cached array base, not paused, >= 2 slots): `battle=true`;
  when the player pair's active slot and the lock target both have readable +0xB0
  positions, `locked=true` and `dist` = the real 3D distance mapped linearly from
  `CUE_BATTLE_NEAR_UNITS` 20 to `CUE_BATTLE_FAR_UNITS` 600 onto the synth's lock band
  `CUE_SYNTH_NEAR_UNITS` 4 .. `CUE_SYNTH_FAR_UNITS` 45 (the synth's native band is
  Dissidia's; live TT lock distances measured 68, 80, 160, 500, 611, so the real value
  would saturate at 45 — MKU precedent). The synth plays a centred 660 Hz pulse at
  1.6..11 Hz across that band. No lock / unreadable position -> `locked=false` ->
  host state 1 -> silence.
- One-shot events (raised in `BattleCues`, consumed and CLEARED by the first poll that
  accepts the battle snapshot; reset with the battle watch, so a paused hit never
  sounds after resume): any HP DROP sets a hit beep whose pitch is
  `HealthPitch(lo, hi, cur, max) = lo * (hi/lo)^frac` of the damaged fighter's NEW
  health: enemies 300..1200 Hz (`CUE_FOE_*`) panned +0.8 right, the player's pair
  200..800 Hz (`CUE_OWN_*`) panned -0.8 left. Knockout lands on the floor (foe 300 Hz,
  own/partner 200 Hz); the lock target wins a same-frame foe drop, the active fighter
  an own drop. When sides are not identified (the dead-pair guard) no panned beeps are
  raised. Ki becoming full raises `focus_cue` (the gauge-full earcon) beside the
  existing "Ki full." line. First sighting of each slot primes its previous HP silently.
- Field (field screen layer vtable, no story box or tutorial popup, objective state 2
  with both positions valid): `field=true`, `kind=CUE_FIELD_KIND` 2 (the host's
  destination/city timbre, 780 Hz base), `dist` = the real objective distance (host
  field band 60..2500; live 440..716), `bearing_deg` = objective bearing MINUS the
  heading measured from the validated player entity (`ReadPlayerPos`, world manager
  -> +0x78 -> vtable 0x08AEA6C0 -> +0x14), normalised to 0..360 (0 ahead, +90 right).
  Heading tracker: anchor 15 units of displacement (`FIELD_HEADING_MIN_MOVE`), stale
  after 1500 ms (`FIELD_HEADING_STALE_MS`), reset when the field screen is not active,
  so a later field visit cannot inherit an anchor. `heading_live` and `bearing_live`
  go false when stale (host centres the pan). `elevation` from marker y - player y
  with a 10-unit deadband. The field beacon keeps sounding on the field pause and
  See-a-Map overlays (marker and player entity remain valid there, live dumps d5/d6);
  it is silent when the marker is inactive/unreadable, the player entity chain fails,
  or a story box (dialogue line or narration page) or tutorial popup is live.
- The cue snapshot never scans: battle uses `g_baseCache` only (OnFrame's LocateBase
  result; 0 -> refuse) and the field reads are the same few static-pointer chains the
  speech path validates. Cheap enough for a per-frame poll.
- Platform wiring: the per-game Settings allowed-list in both apps was missing dbztt
  (`GameSettings.swift` / `GameSettings.kt` supportedSettings) — added, so the Battle
  cue sounds row appears in the game's settings panel. Global default remains OFF.
- Platform note: the shipped field synth's comment says a stale heading has neutral
  pitch, but its code computes liveBearing=0 -> ahead=+1, giving the ahead pitch
  (+10%) and brightness (+20%) with pan centred. Measured: stale heading with a 206.6
  degree stored bearing rendered 858 Hz centred (fresh would be 710 Hz, pan -0.45).

Live evidence (PPSSPP 1.20.4, ULUS10537):
- Running session, Dragon Walker field (`live_c1..c3`): c1 player (1231.5,0,950)
  marker (1610,0,1175) -> `field=1 kind=2 dist=440.0 bearing=120.7 headingLive=0`
  (absolute bearing, no heading yet). After 1.8 s stick right: player (1474.5,0,950),
  heading east -> `dist=263.0 bearing=58.9 headingLive=1` (objective abs 148.9 - 90).
  After 1.6 s stick down (south): player (1474.5,0,1166), heading 180 -> `dist=136.0
  bearing=273.8 headingLive=1` (objective abs 93.8 - 180 = -86.2).
- Archived dumps: d4_field `dist=716 bearing=108.3 headingLive=0`; d7_fly -> d8_fly
  (player x 930 -> 1231.5 east) `dist=440 bearing=30.7 headingLive=1`; d3_field
  (About Buildings tutorial popup live) refused; d5_pause/d6_map same objective values
  as the field (documented behaviour).
- Battle dumps: battle.bin `locked=1 dist=7.42` (real 68); t25 `dist=45.0` (real 611);
  tgt3 `dist=8.22` (real 80); t42 -> t25-to-t42 real drop produced `ownBeep hz=672.4
  pan=-0.80`; train.bin `focus=1` on a ki-full transition in the dump sequence.
- Rendered bytes (`scripts/dbztt-cue-render.cpp` mirror of the shipped synth +
  `scripts/dbztt-cue-analyze.py` Goertzel): see docs/research/dbztt-adapter-gaps.md
  evidence grades (660 Hz beacon 8.15/11.0 Hz, 600 Hz foe right, 282.8 Hz own left,
  1560 Hz earcon centre, pause rms 0; field 781 Hz hard left, 858 Hz ahead 8.94 Hz,
  716 Hz behind-left 3.15 Hz, stale 858 Hz centred).

Host suite after the cue-snapshot card: `scripts/dbztt-adapter-test.sh` 476 checks,
0 failed; test-strength floor 474; speech audit 16 files, 0 violations;
`gen-android-library.sh --check` ok.

## Field position from the player entity (follow-up card, live-verified over the dumps)

The field position/heading source in `Core/dbztt_adapter.cpp` is now the validated
world-manager player entity (the same chain the objective bearing and cue heading
already used); the old `0x08B6A08C` triple is kept only as a DumpState diagnostic:

- **Predicate**: field screen layer vtable (`0x08B63CD8` -> `+0x40 == 0x08AEC540`) AND
  `ReadPlayerPos` (world manager `R32(0x08AEF73C)` -> `+0x78` player entity -> vtable
  `0x08AEA6C0` -> position `+0x14/+0x18/+0x1C` bounded by `WorldTriple`). Any broken
  link (missing pointer, wrong vtable, NaN/inf, out-of-bounds, camera constant) fails
  closed to `Dragon Walker. Position unreadable.` (WhereAmI/Status still append proven
  HUD numbers).
- **Heading**: one anchor/stale tracker on the entity position feeds both the spoken
  heading (`Moving east.` / `Stopped.` / stale) and the cue snapshot's relative
  bearing; the duplicate old-triple tracker was removed.
- **Pause / See-a-Map honest behavior**: the player entity stays valid on both overlays
  (the old triple goes garbage there, which was never a pause signal because it also
  fails while flying). The adapter now speaks the true player position and the frozen
  heading goes stale; it no longer invents a `Position unreadable.` refusal when the
  position is in fact readable.
- **DumpState**: the field LOG line is now
  `DBZTT field player=X Y Z entityOk=N legacy 0x08B6A08C=... alt 0x08B69E0C=...`.
- **Live proof over the archived PPSSPP dumps** (`dbztt-live-proof` / `dbztt-live-seq`,
  real adapter, 2026-12-25):
  - `d4_field`: player entity 930,0,950, entityOk=1, legacy triple 1664,-23,1180;
    WhereAmI/Status speak `Dragon Walker. Position X 930, Y 0, Z 950. Not moving. Health
    30000 of 30000. Ki 200 of 200. Senzu 2. Union stock 0. Objective 716 units
    east-southeast.`
  - `d5_pause` / `d6_map`: entity 930,0,950 entityOk=1, legacy triple garbage
    (`0, 0, -2.3e18` / alt `0, 1592, 50944`); the same true position + HUD + objective
    line is spoken.
  - `d7_fly` -> `d8_fly` (sequence): entity 930,0,950 -> 1231.5,0,950; the sequence
    speaks `Moving east.` and `d8_fly` proves `Position X 1232, Y 0, Z 950. ... Objective
    440 units east-southeast.` while the legacy triple read 1550,-5,1190.
  - running-session dumps `live_c1` -> `live_c2` -> `live_c3`: entity 1231.5,0,950 ->
    1474.5,0,950 -> 1474.5,0,1166 while the legacy triple was garbage at c2/c3; the
    sequence speaks `Moving east.` on c2 and the cue snapshot reads `dist=263.0
    bearing=58.9` (c2) and `dist=136.0 bearing=273.8` (c3), unchanged from the cue card.
- **Host suite**: `scripts/dbztt-adapter-test.sh` 487 checks, 0 failed; test-strength
  floor 485 (485 assertion sites); speech audit 16 files, 0 violations. New tests cover
  each entity chain link failing closed, old-triple garbage with a valid entity, old
  triple plausible with no entity, pause/map speaking the true position, and the
  updated dump line.



## Remaining menus and input (card t_5b432bfc, 2026-12-25)

All addresses below are ELF vaddrs (RAM = vaddr), live-verified in PPSSPP 1.20.4
ULUS10537; the evidence dumps are in `C:/Users/Public/dbztt-work` and the full live
narrative is at the end of `docs/research/dbztt-menus.md`.

- **MAP SELECT settings values** (Free Battle layer `0x08A83C50`, `fc = R32(layer+0x70)`):
  `fc+0xAC` Time Limit 0..4 -> 60/120/180/240/no limit (msg 512,514,515,513,516);
  `fc+0xB0` Music 0..8 -> track title msg `540+idx` (`<idx+1>. <title>`);
  `fc+0xB4` Senzu Team A 0..4; `fc+0xB8` Senzu Team B 0..4; mode word `fc+0x78` = 8 TL,
  10 Senzu A, 11 Senzu B, 9 Music, 7 stage carousel. Dumps `tl120`, `tl_next`, `m4`.
- **Dragon Walker chapter select** (layer vtable `0x08AEE090`, `ctx = R32(layer+0x14)`
  vtable `0x08AEDEA8`): `ctx+0xC0` chapter 1..31, `ctx+0xCC` title message id
  (22000..22030), `ctx+0xD0` 0xFFFFFFFF. Dumps `dw_prompt`, `probe_chapter`,
  `tutmenu_full`.
- **LOBBY summary per-slot values** (Free Battle layer `0x08A83C50`): slot i at
  `layer+0xBC+i*0x6C` — `+0x00` raw UTF-16 player name (no LUI id word), `+0x40` team
  0=A/1=B, `+0x4C` is-CPU, `+0x50` CPU level 0..4 -> msg 506..510, `+0x54` human flag;
  variant i at `layer+0x26C+i*0x18` field `+4` -> `VAR_MSG[0x08A72100][variant]` ->
  message id (70 = random -> "Random"). Dumps `lobby_now`, `probe_lobby*`.
- **Battle tutorial pages**: same page-object vtable `0x08A762A8` as the field tutorial
  (title `+0x38C`, body `+0x388`), reached via `DIALOG_PTR 0x08B63D14` while `TUT_PTR
  0x08AEF84C` is 0; page index `+0x390`, page count `+0x384`, page list `+0x84`
  (0x18 stride). Live: title 21 "About Battle", bodies 51..58, 8 pages (`battle_tut`).
- **Pause row count**: `ui+0x7C8` (cursor `ui+0x7C0`): 4 Free Battle, 3 story battle,
  6 Training; mapped through `kPauseRows` (legacy six-row list for 0/unknown).
- **Player name entry** (Option flow layer `0x08A90EF8`, `R32(layer+0x10)` ctx vtable
  `0x08A911A0`): text widget `ctx+0x120` — capacity `+0x128` (32), buffer pointer
  `+0x12C` (UTF-16, NUL-terminated), field max length `+0x134` (10), committed-name
  pointer `+4`. The buffer updates live on every OSK key; `+0x134` is the max length,
  NOT the text length (retraction in the menus doc). The grid cursor and the OSK
  dialog live in PPSSPP's HLE of `sceUtilityOsk` (host C++), so the adapter echoes the
  4x12 grid from the pad (Menu keys + OskShift/OskFinish/OskType/OskDelete/OskSpace)
  with its own 4-row table. Dumps `name0`, `ne_a`, `ne_b`, `ne_short`. OskToggle (game
  toggle 3, the Name entry button; in both allowlists) is a RE-READ key: it speaks the
  current key and typed name and does NOT reset the echoed cursor (MenuWatch resets on
  entry; resetting on toggle named the top-left key while the game's cursor sat
  elsewhere).
- **System message dialog** (`DIALOG_PTR`, vtable `0x08A75898`): title message id
  `+0x80`, body message id `+0x84` (live WLAN-off error: 434 "Communication error
  occurred." / 431 "The WLAN switch is turned off. ..."); body also copied inline at
  `+0x9C`. Dump/screenshot `mp_enter`.
- **Multiplayer (WLAN enabled)**: layer vtable `0x08ABC760`, `ctx = R32(layer+0x14)`;
  Select Room -> Create New Room -> Room waiting screen; confirm "Closing Room. Are you
  sure?" is id 421 on the existing confirm vtable `0x08A763E8`. Dumps `mp_wlan_on`,
  `mp_selroom`, `mp_room`. Not mapped (scoped negative); PPSSPP `[Network] EnableWlan`
  in `ppsspp.ini` was toggled for the run and restored to False; DATA.BIN restored from
  `DATA.BIN.bak`.
- **Locked roster cells**: no lock flag found (grid ctx `0x097CFA80` vtable `0x08A73E18`
  has no availability field; `VAR_MSG`/`CHID_VARIANT` are names only; sequence search in
  `tr_roster_live` empty). "Locked" = no name plate.
- **Option menu rows**: unmapped (layer `0x08A90EF8`, ctx vtable `0x08A74858` /
  `0x08A90D60`); only the name-entry screen is read.
- **Host suite / gates**: 544 checks, 0 failed; test-strength floor 542 (542 sites);
  speech audit 16 files 0 violations; Android library regenerated from the updated
  registry description. Live proof (real adapter over dumps): `tl120` Time Limit 120,
  `tl_next` 240, `m4` Music 4. Enigmatic Soul, `probe_chapter` Chapter 1. Unknown
  Warrior from Another Planet, `probe_lobby` Goku/team A/player 1111111111,
  `probe_lobby2` Raditz/CPU Normal, `probe_lobby3` Random/team B/CPU Normal, `battle_tut`
  About Battle Page 1 of 8, `name0` Name 1111111111, `ne_short` Name 11111111,
  `mp_enter` the WLAN-off message.


## On-device confirmation (Android emulator, 2026-12-26)

Current main (`4dcb477`) built locally and run on the Android 14 x86_64 emulator (API 34)
with the measured save `ULUS10537DAT0` (DATA.BIN sha1 `909e599f`). Same values as the
PPSSPP dumps, now read by the phone build:

- Field Where Am I: `Mission: Find Gohan!!` and `Dragon Walker. Position X 930, Y 0,
  Z 950. Direction stale. Move to refresh. Health 30000 of 30000. Ki 200 of 200. Senzu 2.
  Union stock 0. Objective 716 units east-southeast.`
- Mission / tutorials on field entry: `Mission: Find Gohan!!`; `Tutorial: About Mission.
  ... Page 1 of 10.`; `Tutorial: About Movement. ... Page 6 of 10.` (page 9 of 10 also).
- Story: `Story scene, line 6 of 156.` and `line 12 of 156.`; narration line ids resolve
  (`Eventually, after a fierce battle at the 23rd World Tournament, ... However...`); named
  dialogue from the game's nameplate (`Raditz: Just as I thought, ...`, `Goku: Hey,
  Gohan!! Where are you!? Where'd you go!? Uh-oh, this is not good...`); `Moving
  south-east.` announced once at the story-to-field transition.
- Main Menu: 7 rows mapped as before; live cursor index (`Main Menu. Option, 7 of 7.`,
  `... Battle Selection, 2 of 7.`, etc.); `Confirm. Yes or No. No/Yes is selected.`
- Dragon Walker chapter select: `Dragon Walker chapter select. Chapter 1. Unknown Warrior
  from Another Planet.` (the screen itself answered `This menu is not tracked yet.` on
  entry).
- Battle (title attract demo): names (`Goku and Teen Gohan` / `Cell and Cell Jr.`), lock-on
  changes, timer callouts, `below half` / `critical` / `knocked out`, `Ki low/full/empty`,
  `Ready.`, `Fight!`, `Post-battle menu. Rematch, 1 of 4.`
- Not tracked on device: the Dragon Walker field pause menu (Return to Game, See a Map,
  Customize, Return to Main Menu) — `Menu rows are not tracked yet.`
- Environment notes (not adapter): current build memstick is nested
  (`files/ppsspp-memstick/ppsspp-memstick/PSP/SAVEDATA`); saves pushed as root need
  `chcon -R u:object_r:app_data_file:s0:c193,c256,c512,c768` (the app's categories) or
  PPSSPP lists them as Corrupted Data. Emulator ran on the x86_64 IR interpreter at 25-80
  fps. Evidence: `C:/Users/Public/dbztt-work/evidence/android/` (local).



## App wiring and final gates (2026-12-26)

- `AdapterCommand.supported("dbztt")` (Swift) and `kSupportedDbztt` in
  `tools/android-library-gen.cpp` (which generates `AdapterLibraryData.kt`) now carry the
  same nine commands in the same order: WhereAmI, MenuNext, MenuPrev, MenuLeft, MenuRight,
  Status, NextUnactedAlly, OskToggle, DumpState. OskToggle was implemented in the adapter
  but missing from both allowlists, so game toggle 3 and the Name entry button did not
  exist; it is now reachable and is a re-read key (name-entry entry above). The generated
  Kotlin matches (`scripts/gen-android-library.sh --check` ok).
- `cue_snapshot` is used on BOTH platforms: iOS `CueSynth` / `refreshCue` calls
  `poke_cue_snapshot` and `poke_cue_snapshot_field` (`Sources/OpenGameAccess/GameSession.swift`);
  Android `PspGameSession.pollCues` -> `PspAccessibilityScript.cuePoll` ->
  `app/native-overlay/app/src/main/cpp/PspSessionJNI.cpp` `nativePspCuePoll` -> the same two
  pokecore entries. Neither platform's tones have been heard on hardware.
- Host suite `scripts/dbztt-adapter-test.sh`: 570 checks, 0 failed (test-strength floor
  raised 565 -> 570; the two added checks prove OskToggle re-reads the tracked key and
  leaves the cursor where the pad put it).


## Multiplayer room screens and Option menu rows (live-verified 2026-12-26)

All addresses are validated before use; a mismatch refuses the screen (fail closed).

### Multiplayer (layer vtable `0x08ABC760`)

| Fact | Address | Verified value / rule |
|---|---|---|
| Layer pointer | `R32(0x08B63CD8)` | `R32(layer+0x40) == 0x08ABC760` |
| Screen state | `R32(layer+0x48)`, `R32(layer+0x50)` | 1 Select Room, 3 Create New Room, 5 Room; both words equal. `+0x4C` is not a state constant (ignored). |
| Nodes | node2 `layer+0x70` vt at `+0xB0`; node3 `layer+0x254` vt at `+0x294`; node4 `layer+0x304` vt at `+0x344` | `0x08ABCA20`, `0x08ABCBC8`, `0x08ABC828` |
| Select Room row | `node2+0xC0` u16 | 1 Create New Room (desc 406); 0 room-list entry, inline UTF-16 name at `node2+0xC2` (desc 407) |
| Create New Room cursor | `node3+0xA0` | 0 Mode, 1 Use Custom Character (desc 415/416) |
| Create New Room values | `node3+0xA4` | byte0 mode 0 Free Battle (msg 410) / 1 Battle Selection (411); byte1 custom 0 No (414) / 1 Yes (413); byte2 == 1; byte3 == 0 |
| Room network state | `R32(0x08A78A28) + 0x1FF8` | derived from EBOOT `FUN_088113b0` -> `FUN_08819bbc` (+0x1D4C) and `FUN_088118ac` (+0x2AC) |
| Room slot names | `state + i*0x74` (i=0..3), UTF-16 | host = slot 0 |
| Room count/mode/custom | `state+0x1D1`, `+0x1D2`, `+0x1D3` | count 1..4; mode <4 Battle Selection (411) else Free Battle (410); custom != 0 Yes (413) else No (414) |
| Room status | message 433 / 418 | count 1 -> 433 "Waiting for players to join."; count >1 -> 418 (decompiled, unverified without a peer) |
| Closing-room confirm | `R32(0x08B63D14)` vt `0x08ABC618`; `+0x88` state, `+0x8C` which, `+0x90` cursor | state 0 / which 0 -> message 421 "Closing Room. Are you sure?"; cursor 0 Yes, 1 No |

Decompilation: runtime module `live_mp.bin` functions `FUN_08aabb70` (Room screen
update/build: reads the network state via `func_088118ac(func_08811a58())` and draws
the slots/host/mode/custom/status), `FUN_08ab1b4c` (create/wait flow copy),
`FUN_08aa5bd4` (closing-room confirm message 421), `FUN_08aa4aec` (module dialog
constructor). Retraction: the Module dialog class `0x08ABC618` is separate from the
EBOOT confirm class `0x08A763E8`; Circle on Select Room raises the latter (message
524 "End connection and return to Main Menu?"), covered by the old confirm reader.

### Title screen and first-run path (layer vtable `0x08A8E850`, live 2026-12-26)

| Fact | Address | Verified value / rule |
|---|---|---|
| Title layer | `R32(0x08B63CD8)` -> +0x40 | vtable `0x08A8E850` on the Press-START splash and the title menu; `0x08A710F8` is the attract demo layer |
| Splash vs menu state | layer+0x48, +0x4C, +0x50 | splash `(0,0xFFFFFFFF,0)` -> `(2,1,2)` -> `(3,2,3)`; opening `(4,2,4)` (~0.5 s); settled menu `(5,4,5)` steady |
| Title menu cursor | layer+0x94 | 0..2: 0 New Game, 1 Load Game (default when save data exists), 2 Install Data |
| Layer-hosted message popup | `R32(0x08B63CD8)` +0x40 | vtable `0x08A75AD8` (same class as the page-list popup): boot autosave notice (body id 878), first-run "Enter Player Name." notice (body id 1044); page +0x89C, count +0x8AC, record +0x8B0 (+0 title id, +4 body id) |
| First-run name confirm | layer+0x40 | vtable `0x08A8ECE0` ("Is this Player Name ok?"); cursor +0x7C 0 Yes, 1 No (default No); `DIALOG_PTR` 0 |
| Save confirm | layer+0x40 | vtable `0x08A763E8` (VT_CONFIRM); cursor +0x7C 0 Yes (default), 1 No; `DIALOG_PTR` 0 |
| First-run name entry | static `0x08A8F424` | `LAYER_PTR` 0 while the PSP OSK is up; ctx+0x04 class marker `0x08A8ED68`; ctx+0xB0 UTF-16 buffer pointer, +0xB4 mode 2, +0xB8 max length 10; buffer live-updates per key (`11aadd`) |
| Main Menu after New Game | static `0x08B63CD8` -> +0x40 | vtable `0x08A84748`, ctx row 0, window `[0,1,2,3,4]` |

The title menu labels have no UI message ids found; they are transcribed from screenshots.
The PPSSPP savedata dialog (NEW DATA / Load completed) is emulator UI, not game RAM.

### Option menu (layer vtable `0x08A90EF8`)

| Fact | Address | Verified value / rule |
|---|---|---|
| List ctx | `R32(layer+0x14)` | vtable `0x08A91058` |
| Cursor / window | ctx+0x70, ctx+0x74..+0x84 | cursor 0..3 inside 4 visible rows; window[0..4] consecutive mod 7; absolute row = `(window[0]+cursor)%7` |
| Description id | `layer+0xA4` | 21000..21004, 21039, 21043 (table 1 ranges 21000..21043); `0xFFFFFFFF` in a submenu |
| Settings block | `R32(0x08A7F708) + 0x52C0` | magic `R32 == 0x09090000`, bytes +4..+6 == `09 00 03`; byte +7 Install Data, byte +8 Auto Save (1 ON msg 21035, 0 OFF msg 21036) |
| Name entry | `R32(layer+0x10)` ctx vtable `0x08A911A0` | checked before the Option list; unchanged |

Decompilation: runtime module `live_optmod.bin` functions `FUN_08a87bdc` /
`FUN_08a87df4` (layer update: writes `layer+0xA4` description id and resolves it through
`func_0883ee74`), `FUN_08a89e74` (Option ctx constructor), `FUN_08a81f7c` (ON/OFF
submenu), `FUN_08a83f2c` (Install Data submenu). The module was re-imported from the
live dump at `0x08A81000..0x08AA0000` because the Option code sits in mod1.
Scoped negatives: Option submenus (Volume Settings, Controller, Camera, ON/OFF popup),
peer room joins, join-request dialogs, room-list player counts.
