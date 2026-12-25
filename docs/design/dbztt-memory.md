# DBZ: Tenkaichi Tag Team (PSP, ULUS10537) — memory map for the adapter

Companion to `docs/reverse-engineering/dbz-tenkaichi-tag-team.md` (the chronological
research log: the full record, with retractions; its older status blocks are stale).
This file is the MAP THE ADAPTER USES: every constant in `Core/dbztt_adapter.cpp`,
how it was observed, and which grade of evidence stands behind it.

Updated by the battle-reader card (2026-12-24). The battle map below was measured
against a live PPSSPP 1.20.4 session driving Free Battle, Training and Dragon Walker
from the existing save, with RAM dumps through the debugger and screenshots of the
same instants.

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
  0) and the field position triple is plausible (adapter says Field; dump
  `ram-1798157002496.bin`: X 1575, Y -7, Z 1141). A story BATTLE was not reached:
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

## What is NOT in the adapter (honest refusals)

- **Fighter identity** (which character is in which slot): unresolved; fighters are
  spoken by number (Fighter 1..4), never by name. The HUD nameplate shows the target
  name, but no stable name->slot map was verified.
- **Story battle team membership**: target-derived rule measured in Free Battle and
  Training; not observed in a story battle (see above).
- **Menu rows/cursors**: the main menu, the 1P battle pause menu and the post-battle
  menu (`Rematch / Change Character / Rearrange Team / Return to Main Menu`, reached
  live) have no confirmed cursor address; the four menu commands answer
  `Menu rows are not tracked yet.` The post-battle menu also could still show
  context state 7 in the captured dump, so the adapter cannot separate it from the
  result screen yet.
- **Story dialogue / current-line cursor**: unresolved; the resident script region
  is not spoken from.
- **Cue snapshot**: none yet (no host-side audio cue data).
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
| `FIELD_POS` / `FIELD_POS_ALT` | `0x08B6A08C` / `0x08B69E0C` |
| `FP_UI_NAME` / `FP_ROSTER` | `0x08A73AD0` / `0x08C85C82` |
| `MENU_SENTINEL` | `0x3F800000` (legacy fixed array only) |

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
position are live-verified against captured RAM + screenshots. Critical/KO bands,
partner-down, ki bands and the pause-resume line remain synthetic-only. Story-battle
team membership, fighter identity, menu cursors and the stats block's meaning remain
open (scoped negatives above).

## Field (Dragon Walker flight) position

| address | grade |
|---|---|
| `0x08B6A08C` | the field phase gate; live-this-session read 1575, -7, 1141 in the story overworld (alt copy 1556, -6, 1164) |
| `0x08B69E0C` | second copy, logged only |

The objective position is not found in RAM; the chevron bearing estimator (~92%,
discrete 180° flip) is not part of this adapter.

## Read-only

The adapter only reads RAM and never writes it. The forced-WIN probe used the
debugger to zero enemy HP solely to observe the game's WIN result screen; that was a
research probe, not adapter behaviour.
