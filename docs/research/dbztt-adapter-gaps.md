# DBZ: Tenkaichi Tag Team — what is left before a blind player can finish the game

This is the working gap map for the Tenkaichi Tag Team adapter (`Core/dbztt_adapter.cpp`,
`ULUS10537`, registry id `dbztt`). It exists to be checked and amended, not trusted: read
the current code and the live docs it links. Companion records:
`docs/design/dbztt-memory.md` (the adapter constants and evidence grades),
`docs/research/dbztt-menus.md`, `docs/research/dbztt-identity.md`,
`docs/research/dbztt-field.md`, `docs/research/dbztt-story.md`, and the chronological log
`docs/reverse-engineering/dbz-tenkaichi-tag-team.md`.

## Status at the v0.6.10 release (2026-12-24)

- 1. Battle (2v2 tag teams): DONE; live-verified in Free Battle and Training and on the
  WIN and LOSE result screens. Open: story-battle team membership (never observed live),
  Fight intro calls, guard-breaks, counters, ring-out bounds, in-fight distance.
- 2. Fighter identity: DONE; live-verified (four names from the game's own chain in two
  Free Battles, Training and on the result screen). Open: LOBBY summary per-slot fighter
  names, story battle, locked roster cells on the measured save.
- 3. Menus: DONE for the mapped screens; live-verified. Open: Select Form and Select
  Color sub-panels, Multiplayer (WLAN), the Map Select settings VALUES, Dragon Walker
  chapter select, Customize stat gauges, LOBBY summary per-slot values, tutorial pages
  inside battle screens.
- 4. Dragon Walker field: DONE for position, measured heading, screen predicate and
  mission text; live-verified. Open: field HUD numbers, an objective position or
  direction, a host-side cue snapshot.
- 5. Story / cutscene, tutorial popups and mission list: DONE; live-verified. Story
  remainders card (2026-12-25): narration speaker is a decompiled NEGATIVE (the narration
  class has no name field and its renderer never reads one); multi-objective "then" join
  is a scoped NEGATIVE (chapter 1's script adds/removes missions one at a time, all live
  dumps held one entry); "line N of M" now counts only validated VM push records,
  requires every run containing the id to agree, and re-validates cache anchors; narration
  pages read up to the object's 8-slot capacity; the chapter select's "About Trial
  Adventure" popup (class 0x08A75AD8 at DIALOG_PTR) is READ (live dump + screenshot);
  mission lists with a gap refuse. Still DROPPED: the Trial Adventure details reward list
  ("Cleared a stage", "Obtained Item") and any story-battle result narrative (scoped
  negatives).
- 6. App integration: DONE on iOS and Android — the command allowlists, library text and
  this map ship in the same commit; shipped in v0.6.10 with CI-built IPA and APK on the
  tag. On-device speech check: DONE on an Android x86_64 emulator (2026-12-26, see the
  last section); a physical phone, TalkBack's screen-reader path and iOS remain open.

## Status after the battle-completeness card (2026-12-25)

- 1. Battle: DONE; live-verified in Free Battle and Training, on the WIN and LOSE result
  screens and on the new pre-fight intro (ctx state 3 -> 4) and in-fight distance
  (fighter positions at +0xB0). Open: story-battle team membership (still never observed
  live; the adapter now fails closed to "Teams not identified." when the derived player
  pair is empty while the other pair is alive), guard-breaks, counters and ring-out
  bounds (scoped negatives grounded in the decompiled battle HUD/state machine and the
  live message tables; not announced).
- 4. Dragon Walker field: field HUD numbers, objective position/direction and a host
  cue snapshot remain open (separate field card).

## Status after the encounter-trigger card (2026-12-25)

- 1. Battle: **story-battle team membership is now LIVE-VERIFIED.** The Dragon Walker
  story battle "Defeat Krillin!" was reached and captured (ctx state 3 -> 4, base
  `0x08FAFF20`, target 2 -> enemy pair 2/3, player pair 0/1; Goku in slot 0, CPU
  Krillin in slot 2, slots 1/3 empty). The target-derived rule HOLDS in story; slot
  `+0x70` player numbers (1/2 player, 3 CPU) agree. Adapter `LocateBase`/`ChainOk`
  fixed to accept the sparse story array (the old adjacent-slot rule reported "Not in
  a battle"); live proof on two story dumps speaks the right teams and HP. Host suite
  405 checks, 0 failed.
- Field/mission trigger mechanism: DONE live (objective proximity for mission 66;
  the X talk prompt inside the 3D objective glow for mission 67; objective arrival
  loads the battle scene for mission 68). Navigation for the field card: use the
  "See a Map" overlay's cyan player arrow and blue objective ring; the `0x08B6A08C`
  triple is NOT a player position.

## Status after the field-gaps card (2026-12-25)

- 4. Dragon Walker field: **field HUD numbers are now READ LIVE and spoken**, and the
  **objective distance/bearing is now READ LIVE from RAM** (the shared UI manager's
  marker position plus the world-manager player entity; live: 716 units east-southeast,
  440 after a 2.2 s stick-right leg). Status/WhereAmI append `Health N of M. Ki N of M.
  Senzu N. Union stock N. Objective N units <compass>.`; the old position triple still
  fails closed on pause/map/transitions and proven HUD/objective values follow the
  honest `Position unreadable.` refusal there. The former field HUD and objective
  scoped negatives below are superseded. Still open: no host-side audio cue snapshot;
  the position line still uses the 0x08B6A08C triple instead of the new validated
  player entity; no separate team-count number exists in the HUD data (DW_TEAM layout
  node only); the objective bearing is not announced automatically on change.

## Status after the cue-snapshot card (2026-12-25)

- 4. Dragon Walker field and battle cues: **`kDbztt.cue_snapshot` is implemented**
  (`dbztt::CueSnapshotFill`, registered in the adapter's trailing slot) using only
  existing `oga::CueSnapshot` fields, so both shipped hosts (iOS `CueSynth.swift`, Android
  `PspCueSynth.kt`) render it with no synth change. Battle: a centred lock beacon whose
  pulse RATE carries the distance to the locked enemy (real distance mapped from
  [20, 600] world units onto the synth's 4..45 band; live lock distances measured 68,
  80, 160, 500, 611), health as one-shot hit beeps whose PITCH is the damaged fighter's
  new health fraction (enemies 300..1200 Hz panned +0.8 right, your team 200..800 Hz
  panned -0.8 left; knockout at the range floor, partner down as a left floor thud), and
  `focus_cue` when ki fills. Field: the mission objective marker as the field beacon
  (kind 2, the destination timbre) with pan = bearing RELATIVE to a heading measured
  from the validated player entity's recent movement, pulse rate = distance, elevation
  chirp from the marker's y; a stale heading sets `heading_live` false so the host
  centres the pan. Silence: paused, result, no lock or an unreadable target position,
  an inactive or unreadable objective, a broken player entity, and a live story box or
  tutorial popup. Still spoken rather than sounded: the countdown callouts, the ki-low
  and ki-empty warnings and the named damage bands — the snapshot has no one-shot field
  for them (adding one means a new CueSnapshot field plus code in both synths, a
  platform change).
- Per-game Settings: dbztt was missing from BOTH apps' `supportedSettings` battle-cues
  list, so its per-game panel showed no Battle cue sounds row (the global default
  already worked). Added to iOS `GameSettings.swift` and Android `GameSettings.kt`.
- Platform note (not changed here): the shipped field synth's comment says a stale
  heading gets neutral pitch, but its code computes `liveBearing = 0` -> `ahead = +1`,
  so a stale heading is rendered with the AHEAD pitch (+10%) and brightness (+20%) and
  only the pan centred. Measured in the cue render: a stale heading with a 206.6 degree
  stored bearing rendered 858 Hz centred (vs 710 Hz / pan -0.45 while the heading was
  fresh). dbztt reports `heading_live=false` honestly; the pitch nuance is the shared
  synth's behaviour and was not touched because it also serves Another Road.
- Gates run at this pass: `scripts/dbztt-adapter-test.sh` 476 checks 0 failed;
  `scripts/test-strength-check.py` PASS (dbztt floor 474); `scripts/audit-adapter-speech.py
  --check` 16 files 0 violations; `scripts/gen-android-library.sh --check` ok.

## Status after the field-position follow-up card (2026-12-25)

- 4. Dragon Walker field: **the position line and heading now read the validated
  world-manager player entity** (`R32(R32(0x08AEF73C)+0x78)`, vtable `0x08AEA6C0`,
  position `+0x14/+0x18/+0x1C`), the same chain the objective bearing and cue heading
  already used. The predicate is the field screen layer vtable plus that validated
  entity position; every broken link fails closed to `Dragon Walker. Position
  unreadable.` The old `0x08B6A08C` triple is read only in `CmdDump` as a diagnostic
  (`DBZTT field player=... entityOk=N legacy 0x08B6A08C=... alt ...`). The separate
  old-triple heading tracker was removed: one entity tracker feeds both the spoken
  heading and the cue snapshot's relative bearing. HUD and objective readers were NOT
  changed. Pause/See-a-Map overlays keep the player entity valid, so the adapter now
  reports the true (frozen) position there with HUD/objective intact and the heading
  ages out to stale, instead of a false refusal; the overlays are not separately
  identifiable in RAM (documented limit). Live proof over the archived PPSSPP dumps:
  `d4_field`/`d5_pause`/`d6_map` speak `Position X 930, Y 0, Z 950. Not moving. Health
  30000 of 30000. Ki 200 of 200. Senzu 2. Union stock 0. Objective 716 units
  east-southeast.`; `d8_fly` speaks `Position X 1232, Y 0, Z 950. ... Objective 440
  units east-southeast.` with the legacy triple at 1550,-5,1190; `d7_fly -> d8_fly` and
  `live_c1 -> live_c2` speak `Moving east.` while c2/c3's legacy triple was garbage
  `(0, 1592, 50944)`. Gates: `scripts/dbztt-adapter-test.sh` 487 checks 0 failed;
  `scripts/test-strength-check.py` PASS (dbztt floor 485); `scripts/audit-adapter-speech.py
  --check` 16 files 0 violations; cue live proof values unchanged. Still open: no host
  audio cue for the countdown/ki-low lines (see cue card), objective bearing not
  announced automatically, DW_TEAM has no numeric feed.

## Status after the remaining-menus card (2026-12-25)

- 2/3. Menus: **all seven remaining gaps closed or scoped.** Implemented and
  live-verified from PPSSPP dumps through the real adapter:
  - MAP SELECT settings values from the Free Battle flow context `fc = R32(layer+0x70)`:
    `+0xAC` Time Limit 0..4 (60/120/180/240/no limit), `+0xB0` Music index 0..8 with the
    game's track title message `540+idx`, `+0xB4`/`+0xB8` Senzu Team A/B 0..4. Spoken as
    the value (`Map Select settings. Time Limit: 240. Row 1 of 4.`, `Music: 4. Enigmatic
    Soul.`); an out-of-range value or missing title refuses (`Value not readable.`).
  - LOBBY summary per-slot values: slot i at `layer+0xBC+i*0x6C` (raw UTF-16 player name
    at +0x00, team +0x40, is-CPU +0x4C, CPU level +0x50 -> messages 506..510), variant i
    at `layer+0x26C+i*0x18+4` through `VAR_MSG` (70 = random -> "Random"; above 70
    refuses). Spoken as
    `Lobby. 1P. Goku, team A, player 1111111111, 1 of 5.` / `2P CPU. Raditz, team A,
    CPU Normal.`; each row fails closed on its own. Fixed a live-found truncation: the
    first cut reused a node+4 reader and spoke "player 11111111" for "1111111111".
  - Battle tutorial pages: the field tutorial page class (`vtable 0x08A762A8`) reached
    through `DIALOG_PTR` with `TUT_PTR` 0; title +0x38C, body +0x388, page index +0x390,
    count +0x384 (live: About Battle, bodies 51..58, page 0/8). Speech adds `Page N of
    M.` and the dedup key includes the page; cue/suppression accepts either pointer.
  - Dragon Walker chapter select: layer vtable `0x08AEE090`, `ctx=R32(layer+0x14)`
    vtable `0x08AEDEA8`; `ctx+0xC0` chapter number 1..31, `ctx+0xCC` title id
    (22000..22030). Spoken `Dragon Walker chapter select. Chapter 1. Unknown Warrior
    from Another Planet.`; only the current chapter is listed on this save.
  - Player name entry: the PSP system OSK (PPSSPP HLE). Layer vtable `0x08A90EF8`,
    `R32(layer+0x10)` ctx vtable `0x08A911A0`; text field at ctx+0x120 (cap +0x128,
    buffer +0x12C, max length +0x134 = 10). The guest buffer updates on every key
    (live-verified), so the name is read live and spoken when it changes; the grid
    cursor is host-side in the OSK, so the 4x12 grid key is echoed from the pad
    (Menu keys, OskShift, OskFinish). Retracted the earlier "+0x134 is the length"
    note: it is the field max length, constant through deletes and typing.
  - Pause row count now follows the game: `ui+0x7C8` = 4 Free Battle / 3 story battle /
    6 Training; 0 or out of range keeps the legacy six-row list.
  - System message dialog (WLAN-off error): `DIALOG_PTR` vtable `0x08A75898`, title id
    +0x80 (434), body id +0x84 (431); spoken `Message. Communication error occurred. The
    WLAN switch is turned off. Please turn the WLAN switch on to connect.`
  - Multiplayer with PPSSPP `EnableWlan = True`: reachable live — Select Room (layer
    vtable `0x08ABC760`), Create New Room (Mode Free Battle / Use Custom Character No),
    Room waiting screen (1P host name, Host/Mode/Custom, "Waiting for players to
    join."), confirm "Closing Room. Are you sure?" (id 421, read by the existing
    confirm reader). Joining a room still needs a peer. These three screens are NOT
    mapped; the adapter is silent there.
- 5. Locked roster cells: still no lock flag (scoped negative restated in
  `dbztt-menus.md`: grid ctx `0x097CFA80` vtable `0x08A73E18` has no availability
  field; `VAR_MSG`/`CHID_VARIANT` hold names only; a full-RAM sequence search in
  `tr_roster_live` found no per-cell lock array). "Locked" = no name plate, spoken as
  such.
- 6. Name entry confirm prompt: WAS a scoped negative — the measured save saves
  immediately on Start and the first-run "Is this Player Name ok?" prompt was not
  reached. Reached from a fresh no-save boot on 2026-12-26 (first-run path section at the
  end of this file): the name confirm, the save confirm and the first-run player-name
  entry are now read.
- Also found unmapped: Option menu rows (layer `0x08A90EF8`, ctx vtable `0x08A74858` /
  `0x08A90D60`); only the name-entry screen under Change Player Name is read.
- Gates run at this pass: `scripts/dbztt-adapter-test.sh` 544 checks 0 failed;
  `scripts/test-strength-check.py` PASS (dbztt floor 542, 542 assertion sites);
  `scripts/audit-adapter-speech.py --check` 16 files 0 violations;
  `scripts/gen-android-library.sh --check` ok; live proof `dbztt-live-proof` over
  `tl120`, `tl_next`, `m4`, `probe_chapter`, `probe_lobby*`, `battle_tut`, `name0`,
  `ne_a`, `ne_short`, `mp_enter`. Live session: PPSSPP restarted via a scheduled task
  in session 1 (session 0 has no window to screenshot), `ppsspp.ini` restored to
  `EnableWlan = False`, DATA.BIN restored from `DATA.BIN.bak` (sha1 match).

## What already works (measured)

- Battle reader: the battle context (`0x08A7B854` -> context, state `+0x80`, timer
  `+0x194`), the four-fighter heap array located by its measured layout on every battle
  entry (observed bases `0x0973E660`, `0x0973D260`, `0x0973CF20`; stride `0x1A90`; HP
  `+0x14/+0x18`, ki `+0x20/+0x24`), the manager's lock-on target (`base - 0x1A90`,
  `+0x80/+0x84`), sides derived from the lock, the result record (`UI root + 0x8E0`:
  outcome, health percent, max hits, max damage, acquired points, total points, total
  score) verified against the printed LOSE and WIN screens. Speech covers the battle
  summary (Where Am I), exact health and ki (Status), the lock-on target, timer with
  30/10/5-second callouts and "Time up.", below-half, critical, knocked-out and partner
  down bands with hysteresis, and the ki full/empty/low bands.
- Fighter identity: the game's own chain `0x08B61178[i]` (marker `+4 == 0x101`, character
  id `+8`, 0-based slot `+0xC`) -> variant table `0x08A69720` -> message-id table
  `0x08A72100` -> the loaded message table. Live names measured: Goku, Vegeta, Saibamen,
  Dodoria, Android #19, Dr. Gero. Every link fails closed: an unresolved slot is
  "Fighter N", never a guessed name.
- Menu readers: Main Menu (7 rows, 4-row window), Battle Selection (3), Training (2),
  Yes/No confirm, post-battle menu (4), 1P pause (6), Customize submenu (2), Character
  Select roster grid (48 cells, 47 names from the screen's own name plates) and Custom
  panel (4), team setup (4 panels) and Free Battle LOBBY summary (5 rows), MAP SELECT
  stage carousel (11 slots), and the MAP SELECT settings row names. Each cursor was
  found by stepping the D-pad and matching the RAM value to the photographed row; rows
  are announced when they change and re-read on the menu keys.
- Dragon Walker field: the field screen layer predicate (`0x08B63CD8` -> layer,
  `layer+0x40 == 0x08AEC540`) plus the validated world-manager player entity position
  (`ReadPlayerPos`: `R32(0x08AEF73C)` -> `+0x78` -> vtable `0x08AEA6C0` -> `+0x14/+0x18/
  +0x1C`, bounded). Every link fails closed with "Dragon Walker. Position unreadable."
  Heading is measured from the same entity's recent movement (15 units of displacement
  commits a heading; 1.5 s without it makes it stale and "Stopped." is spoken). Field HUD
  numbers are read live from the field HUD layer
  (`0x08AEF748` -> vtable `0x08AED3E8`, manager at +0x104): HP 30000/30000, ki
  200/200, senzu 2, union stock 0, active slots 1,0. The objective marker is read
  live from `R32(0x08A7F708)+0xA8E0` (active byte +0xA8F0) and the player entity
  from `R32(R32(0x08AEF73C)+0x78)` (vtable `0x08AEA6C0`, position +0x14); the bearing
  is spoken as "Objective N units <16-point compass>." (live 716 units
  east-southeast; 440 after flying east).
- Story, tutorial and mission readers: cutscene dialogue (speaker name id `node+0x90`,
  line id `node+0x94`) and narration (segment count `narr+0x98`, up to 8 ids at
  `+0x74..+0x90`, the ctor's `+0x94` capacity) resolved from `MSG_TABLES[1]`; narration
  pages carry no speaker (decompiled negative; renderer `FUN_08ae5e00` reads only the
  ids). "Story scene." on entry, each new line as the player advances, "line N of M"
  from runs of validated VM push-message records (`00 0C 01 00 <id>`; live chapter run
  156 ids, 10907..11062, normally resident twice and agreeing); runs containing the id
  must agree, a single push gives no number, conflicting runs or >16 runs refuse, and the
  cache re-validates its record anchors every call. Adjacent preview with Next/Previous
  item (and Left/Right in a cutscene). Field tutorial pages from the live page object
  (`0x08AEF84C`, title `+0x38C`, body `+0x388`; live 1 of 10); in-battle pages at
  `DIALOG_PTR` (same class, live 1 of 8); the page-list popup class `0x08A75AD8` at
  `DIALOG_PTR` ("About Trial Adventure": title `+0x00`/body `+0x04` of page records at
  `+0x8B0` stride 0x1C, index `+0x89C`, count `+0x8AC`; live 142 + 143/144/145, page 1 of
  3). Mission title/objective list from the shared UI manager (`0x08A7F708 -> +0x4230`,
  id `0x41 + byte`; live id 66 "Find Gohan!!"; add fills first empty byte, remove
  compacts, so a gapped list refuses as unreadable).
- App wiring: iOS `AdapterCommand.supported("dbztt")` and the generated Android
  `AdapterLibraryData.kt` expose Where Am I, Next/Previous item, Previous/Next value,
  Status, Next waiting ally (the re-read key) and Copy state to log. The pad echoes and
  the stick clicks reach the same commands. The allowlist sweep also found DQ9's
  adapter had no case in the Swift switch, so its full command set is exposed too.
- Host suite: `scripts/dbztt-adapter-test.sh`, 487 checks, 0 failed (485 assertion
  sites; floor 485). Live proof scripts: `scripts/dbztt-live-proof.cpp`,
  `scripts/dbztt-live-seq.cpp`, `scripts/psp-tt-live-proof-main.cpp`, and the cue
  proofs `scripts/dbztt-cue-live-proof.cpp` (snapshot over live dumps),
  `scripts/dbztt-cue-render.cpp` (renders the snapshot through a mirror of the shipped
  synth to WAV) and `scripts/dbztt-cue-analyze.py` (Goertzel/pan/rate/level).

## What a blind player can do now

- Start a battle and hear the matchup, then ask Where Am I for both teams' health and
  the timer, or Status for exact health and ki per fighter. Every fighter is named from
  the game itself when its definition resolves. Damage bands, partner down, knockouts,
  ki full/empty/low and the countdown are announced as they cross.
- Win or lose a fight and hear the result panel's outcome, health percent, max damage,
  max hits, total score and points, then the post-battle menu row.
- Move through the front-end menus and hear the screen, the highlighted row and its
  place; character select and the team setup screens name the character under the
  cursor; MAP SELECT names the stage under the cursor and its settings values (time
  limit, both Senzu counts, the music track title); the LOBBY summary names each
  slot's fighter, team and CPU level; the Dragon Walker chapter select names the
  chapter; the Customize stat screens read attack, defense, technique and D-points;
  the pause menu uses the game's own row count for the mode; a game message dialog
  (such as the Multiplayer WLAN-off error) is spoken in full.
- Enter a player name: the name-entry screen reads the live text buffer as you type
  and announces the key under the OSK cursor from the pad echo; Start speaks the final
  name, and the Name entry command (game toggle 3) re-reads the current key and the typed
  name without moving the echoed cursor.
- Fly the Dragon Walker field and ask Where Am I or Status for position, measured
  heading and the live mission title/objectives; movement start, direction changes and
  stopping are announced.
- Turn on Battle cue sounds and hear, without speech: a centred pulse that quickens as
  you close on the locked enemy, hit beeps pitched by how much health the damaged
  fighter has left (enemies right, your team left, a knockout at the bottom of the
  pitch), an earcon when ki fills, and on the Dragon Walker field a destination beacon
  that pans to the objective relative to your heading and chirps for height.
- Read story cutscenes and narration line by line with the game's own speaker names;
  preview the next or previous line with the item keys. Read "About Mission" tutorial
  pages when they appear, and ask for them again.

## What a blind player still cannot do (and the scope of each negative)

- Story-battle team membership: OBSERVED LIVE (2026-12-25, Dragon Walker "Defeat
  Krillin!"): the target-derived rule holds (target 2 -> enemy 2/3, player 0/1; the
  fighting pair is sparse, slots 0 and 2 populated, 1/3 empty). The reader now locates
  sparse story arrays and speaks both teams; the "Teams not identified." guard stays
  for the older dead-pair arrangement.
- Battle events: Ready and Fight intro calls and the in-fight distance to the lock
  target ARE spoken now (ctx state 3 -> 4, fighter positions +0xB0). Caveat from the
  live Dragon Walker story battle: the live slots' +0xB0 positions read all-zero there
  (only the empty slot 1 held a value), so distance honestly falls back to "Distance
  unreadable." in that battle; the movement proof is from Free Battle and Training. Guard-breaks,
  counters and ring-out bounds are NOT announced: a scoped negative across the live
  battle UI asset set (HP/ki/senzu/hits/radar/defeat/resttime only), the live message
  tables ("Counter"/"Guard" are move-list labels, 454..482 mission objectives) and the
  battle state machine; combat action code was not exhaustively decompiled.
- Field HUD numbers: READ LIVE by the field-gaps card (health, ki, senzu, union stock
  from the field HUD layer; see above). Status appends the values or
  "Field HUD not readable." when the chain fails validation. No separate team-count
  number exists in the HUD data (`DW_TEAM` is a layout node only); the green and blue
  `2`s are the senzu count and the yellow `0` is union stock.
- Objective position/direction: READ LIVE by the field-gaps card (shared UI manager
  marker + world-manager player entity). Spoken as "Objective N units <compass>." on
  WhereAmI/Status, with "Objective unreadable." on Status when the active marker's
  positions fail validation. `scripts/psp-tt-bearing.py` / `psp-tt-beacon.py` stay
  host-side/screenshot-based and are not wired into the adapter, which reads no
  pixels.
- Field position on pause/See-a-Map: the player entity stays valid and true there, so
  the reader reports the frozen position (and the heading goes stale) instead of
  refusing; the overlays are not separately identified by a RAM flag (the old triple's
  garbage on them was never a pause signal because it also fails while flying). The
  `Position unreadable.` refusal now fires only when the entity chain fails.
- Cue snapshot limits (the snapshot itself is implemented; see the cue-snapshot status
  above): no timer tick and no earcon for low/empty ki (speech covers them; there is no
  CueSnapshot field for either), the hit-beep pitch IS the health-band readout rather
  than a separate "below half" earcon, the field beacon keeps sounding on the field
  pause and See-a-Map overlays because the marker and player entity stay valid there,
  and Battle cue sounds still defaults OFF on both platforms.
- Menus not mapped: the Multiplayer room screens (Select Room, Create New Room, Room
  waiting screen) — reached live with PPSSPP `EnableWlan = True`, dumps `mp_wlan_on`,
  `mp_selroom`, `mp_room`, but their cursors/rows were not mapped, so the adapter is
  silent there; joining a room needs a second PPSSPP/console on the ad hoc network,
  which this environment cannot provide. The Option menu rows (Volume Settings,
  Controller, Camera, Install Data, Change Player Name) are not mapped either; only
  the name-entry screen under Change Player Name is read. Select Form and Select Color
  in the Customize flow still refuse honestly ("This menu is not tracked yet.") — they
  were reached and read in the Free Battle and Training flows only.
- Story narration pages never carry a speaker name id, so narration is spoken without a
  speaker. Scoped negative with decompiled evidence: class 0x08AEE2F8 has no name field;
  renderer `FUN_08ae5e00` reads only count `+0x98` and ids `+0x74+k*4`; the dialogue
  class 0x08AED040 is the only one with a name id (`+0x90`, drawn by `FUN_08acdb94`);
  message records are plain text (`FUN_0883ee74`). Live `d2.bin` narration page reads
  `node+0x90 = 0`.
- Multi-objective "then" joining is host-tested on synthetic two-entry data only — every
  live dump held one objective entry, and the loaded chapter 1 VM script adds and removes
  mission ids 66/67/68/69 strictly one at a time (natives 0x10014 add / 0x10015 remove, no
  consecutive adds in the parsed 5,762-record stream). Missions tried live: 66, 67, 68;
  69 is in the script only. The measured save lists only chapter 1 on the chapter select,
  so later chapters cannot be selected to probe a multi-entry mission.
- "Line N of M" counts runs of VM push-message records (`00 0C 01 00 <id>`) in the loaded
  chapter script; a single push is not a sequence, every run containing the id must agree
  on (N, M), and conflicts or >16 runs say "Story scene." without a number. A scene
  whose ids are non-consecutive in the script (the Turtle talk event interleaves
  10729..10735 with 10000..10023) is counted per contiguous push run; the VM scene
  boundary is not decoded, so no total is invented across a gap.
- Dropped text, scoped negatives: the Trial Adventure details reward list (live dump
  `story_trial_details.bin`, screenshot `shots/trial_details.png`: "Trial Adventure" /
  "Cleared a stage" (id 201) / "Obtained Item" (id 171)) has no identified live widget
  or row array holding the current list, so the reader speaks only the chapter-select
  line there; and no story-battle result-screen narrative was observed (the result
  reader speaks the result record; ids 2254..2261 near "Mission accomplished." are
  story-table dialogue lines, not result-screen text).
- Roster cells with no name plate on the measured save are spoken "Locked."; no lock
  flag was found in RAM (see the remaining-menus status: grid ctx, name tables and a
  full-RAM sequence search came back empty). Player-name entry IS read now (live text
  buffer plus echoed OSK keys); the first-run "Is this Player Name ok?" confirm was not
  reached (scoped negative above).
- On-device speech: heard on an Android x86_64 emulator (2026-12-26, last section) —
  battle, menus, the chapter select line, story narration and named dialogue, tutorials
  and field Where Am I. Still NOT proven: a physical phone, TalkBack's screen-reader path
  (it was off; speech went through the app's own TTS bridge), the iOS VoiceOver path (not
  run), and the cue tones (the emulator has no audio output; the WAV render is the proof
  of rate, pan and timbre). New on-device gaps: the Dragon Walker field pause menu is not
  tracked ("Menu rows are not tracked yet."), entering the chapter select screen answers
  "This menu is not tracked yet.", the title attract-demo battle re-speaks the full lineup
  as its timer falls, and the app header shows "No game loaded" after visiting Settings or
  Games while the session keeps running.

## Evidence grades

- Live-verified in PPSSPP 1.20.4 (RAM dumps plus screenshots of the same instants):
  battle state, fighter array layout and moving bases, lock-on target, result record,
  fighter identity chain (two Free Battles, Training, WIN result screen, LOBBY),
  every menu listed above, the field predicate/position/heading and its refusals, story
  dialogue and narration lines, "line N of M" run, tutorial pages, mission list.
- Host-only (synthetic RAM in `Core/dbztt_adapter_test.cpp`): most refusal paths,
  edge cases and state transitions, including multi-objective joining, unreadable-box
  refusals, queue routing, and the command allowlist behaviour.
- Live-verified by the battle-completeness card: fighter world positions (+0xB0 move
  during play), the pre-fight intro state (ctx 3 -> 4) and the lock-target distance
  (Status/WhereAmI, 160 units in the captured intro sample).
- Live-verified by the field-gaps card (2026-12-25): the field HUD chain and values
  (HP 30000/30000, ki 200/200, senzu 2, union stock 0, active 1,0) across field, pause
  and map dumps and after flight; the field objective marker (1610,0,1175) and player
  entity position (930,0,950 -> 1231.5,0,950 after stick right) with the resulting
  bearings (716 units east-southeast -> 440 units east-southeast); the real adapter
  over live dumps speaks them (`dbztt-live-proof`).
- Live-verified by the cue-snapshot card (2026-12-25): the field cue snapshot over the
  running PPSSPP session (live dumps live_c1..c3: player entity 1231.5,0,950 ->
  1474.5,0,950 heading east gave relative bearing 58.9 deg and distance 263; then
  1474.5,0,1166 heading south gave relative bearing 273.8 deg and distance 136) and over
  the archived dumps (d4_field 716 units; d7_fly -> d8_fly heading east, relative
  30.7 deg, 440 units; d3_field had the About Buildings tutorial popup live and the
  snapshot refused — live confirmation of the popup suppression; d5_pause/d6_map gave
  the same objective values as the field, documented). Battle snapshot over real battle
  dumps: battle.bin lock distance 68 -> 7.42 on the synth band, t25 611 -> 45.0, tgt3
  80 -> 8.22, t42 -> 37.9 with own beep 672.4 Hz left (health fell between the t25 and
  t42 captures). The rendered cue bytes over a mirror of the shipped synth measured by
  Goertzel: battle beacon 660 Hz centred at 8.15 Hz (200 units) and 11.0 Hz (10 units),
  foe beep 600 Hz right-dominant, own beep 282.8 Hz left-dominant, KO beep 300 Hz,
  ki-full earcon 1560 Hz centred, pause rms 0; field 781 Hz hard left (heading east,
  target left), 858 Hz centred ahead at 8.94 Hz, 716 Hz behind-left at 3.15 Hz, and a
  stale heading rendered 858 Hz centred with the 206.6 degree stored bearing ignored.
- Not proven anywhere yet: on-device speech, guard-break/counter/ring-out calls, and
  the audio cue path on a real phone (the snapshot and its rendered bytes are verified
  against a mirror of the shipped synth; no phone has heard it). Story-battle team
  membership was proven live by the encounter-trigger card (2026-12-25); the live
  proof is two story-battle dumps read by the real adapter.
- Live-verified by the field-position follow-up card (2026-12-25): the real adapter over
  the archived PPSSPP dumps reads the player entity (930,0,950 in d4/d5/d6; 1231.5,0,950
  in d8/live_c1; 1474.5,0,950 and 1474.5,0,1166 in live_c2/c3) and speaks it as the field
  position while the legacy 0x08B6A08C triple is ignored (1664,-23,1180 in d4; garbage in
  d5/d6/c2/c3; 1550,-5,1190 in d8). Sequence proofs d7->d8 and live_c1->live_c2 speak
  "Moving east." on the entity move; pause/map speak the true frozen position with HUD
  and objective intact; each broken entity-chain link fails closed in the host suite.
  The cue snapshot values over those dumps are unchanged (440/120.7 -> 263/58.9 ->
  136/273.8).

## Ground rules that keep biting on this title

- The ELF is pre-linked (`RAM = ELF vaddr`), but the fighter array, story objects, tutorial
  page, menu contexts and UI root are HEAP objects reached through static pointers and
  move between entries and sessions. Never pin a heap address.
- `EBOOT.dec` is relocatable for static code references: read LIVE instructions, not
  static immediates (the DBZ Another Road rule, same engine family).
- The field predicate is the layer vtable PLUS the validated world-manager player
  entity position (`R32(R32(0x08AEF73C)+0x78)` -> vtable `0x08AEA6C0` -> `+0x14`); every
  link fails closed. The old `0x08B6A08C` triple is NOT the player position: it is
  intermittent while flying, garbage on the field pause and map overlay, and logged
  only as a diagnostic. The HUD chain and the objective/player-entity chain validate
  themselves. The player entity stays valid on pause/map, so the adapter reports the
  true frozen position + stale heading there (the overlays are not separately
  identifiable in RAM).
- `node+0x18` is NOT a story-box active flag; the line id at `node+0x94` is the liveness
  signal. `node+0x94` alone can also read as a one-line run, so a run needs at least two
  consecutive ids.
- Menus are a stack of screen contexts: read `layer+0x40` vtable and the cursor from the
  current context; never assume a cursor pair on another screen is the same screen's.
- The host suite uses synthetic RAM and stub hosts; a passing host test is not a live
  proof. Grade claims as loads / reads real state / speaks separately.
- Never commit ROMs, saves, BIOS files or decompiler output. Research constants live in
  `docs/design/dbztt-memory.md`; the public repo carries derived facts only.
- The vision-model traps apply here: trust transcribed strings and counts, magnify crops
  before believing a negative, and settle screen identity from RAM or a pixel diff.

## Gates run at the field-position follow-up pass (2026-12-25)

- `scripts/dbztt-adapter-test.sh`: 487 checks, 0 failed.
- `scripts/test-strength-check.py`: PASS (dbztt floor 485, 485 assertion sites).
- `scripts/audit-adapter-speech.py --check`: 16 files, 0 violations.
- Live proof: `dbztt-live-proof` over `d4_field`, `d5_pause`, `d6_map`, `d8_fly`,
  `live_c1`; `dbztt-live-seq` over `d4_field -> d5_pause -> d6_map -> d7_fly -> d8_fly`
  and `live_c1 -> live_c2 -> live_c3 -> live_c4`; `dbztt-cue-live-proof` over
  `d4_field..d8_fly` and `live_c1..live_c3`. Outputs in docs/research/dbztt-field.md.

## Gates run at the field-gaps pass (2026-12-25)

- `scripts/dbztt-adapter-test.sh`: 421 checks, 0 failed.
- `scripts/test-strength-check.py`: PASS (dbztt floor 419).
- `scripts/audit-adapter-speech.py --check`: 16 files, 0 violations.
- Live proof `dbztt-live-proof` over dumps `d4_field`, `d5_pause`, `d6_map`, `d8_fly`
  speaks the field HUD values and objective bearing; see docs/research/dbztt-field.md.

## Gates run at the 2026-12-24 pass

- `scripts/dbztt-adapter-test.sh`: 353 checks, 0 failed.
- `scripts/adapter-tests.sh`: all suites PASS, 0 FAIL lines (including the launcher
  contract and the announcement-queue mutation suites).
- `scripts/test-strength-check.py`: PASS (dbztt floor 348, now 351 assertion sites).
- `scripts/audit-adapter-speech.py --check`: 16 files, 0 violations.
- `scripts/oga-ops-check.py`: PASS (all ops tables hold 26 entries).
- `scripts/verify-core-lists.sh`: PASS (every source list word-splits into real paths).
- `scripts/gen-android-library.sh --check`: ok, the generated Kotlin matches the registry.
- `scripts/check-no-roms.sh`: run on a clean archive of the commit.
- `scripts/build-core.sh`: iOS device core archive builds with the new code.

## Release v0.6.10 (verified 2026-12-24)

Release: https://github.com/devinprater/open-game-access/releases/tag/v0.6.10
(tag `v0.6.10` = `99c6824`; `git merge-base --is-ancestor` confirmed every adapter
commit `661a725` through `99c6824` is inside the tag). Both assets were built by CI
from the tag, downloaded back, and checked on the downloaded bytes:

- `OpenGameAccess-v0.6.10.ipa`: 43,647,967 bytes,
  sha256 `18561201f9f42ffb74fa6cc6583bdb9d6d3e5c07a63d16e6539178428d07b1d9`.
  `scripts/verify-ipa.sh` PASS: platform `ios` (device), unsigned, gba-lua 207 files,
  nes-lua 17 files, 33 cue WAVs, `oga_play_sound` present, no game data. The binary
  carries 100 `oga::dbztt` symbols (including `kDbztt`) and the dbztt adapter strings
  and description (126 string hits naming `dbztt` / Tenkaichi / Dragon Walker).
- `app-gitHub-prod-debug.apk`: 69,675,385 bytes,
  sha256 `9b4774cea9e6db6ad6054aee26d622025a468dd26d771d9a62583c602d16ef55`.
  `dbztt` is in `classes16.dex` (the generated `AdapterLibraryData.kt` entry with the
  Tenkaichi description) and in the arm64-v8a and x86_64
  `libmelonDS-android-frontend.so` (14 dbztt strings each). The armeabi-v7a library
  carries no PSP core (the Android PSP core builds for arm64-v8a only, with x86_64
  present from the same build); the dex entry is ABI-independent.
- Both files are also in Devin's Windows Downloads as
  `OpenGameAccess-v0.6.10-dbztt.ipa` and `OpenGameAccess-v0.6.10-dbztt.apk` with the
  same sha256 values above.

Still not proven on hardware: no phone has run the dbztt reader yet. (Emulator run
2026-12-26: see the last section — real reader speech was observed on Android, not on a phone.)


## On-device speech check — Android emulator (2026-12-26)

Run: current `main` at `4dcb477` built locally with `scripts/android-build-local.sh`
(APK 114,807,512 bytes, sha256
`e511c86a20b5b2df2ba29afe617d69ab012fe1471d561ff5491e0644bbed43a8`), installed on the
Android 14 (API 34, x86_64, google_apis) emulator `test34`, with the Tag Team CSO picked
through the app's SAF picker and the measured save `ULUS10537DAT0` (DATA.BIN sha1
`909e599f`) in the app's memstick. PPSSPP ran on the x86_64 IR interpreter (`PSP core:
IR interpreter (JIT not engaged)`), measured 25-80 fps — usable, not locked real-time.
TalkBack was off, so speech went through the app's TextToSpeech bridge
(`com.google.android.tts`); every line below is the app's own `[speech] say|queue:`
logcat line (tag `PokemonAccess`). The shipped v0.6.10 APK was run first and showed the
same reader behaviour.

Observed on-device speech (verbatim logcat):

- Session: `Game started.`, `Not in a battle.` (dbztt attached, ULUS10537).
- Battle (title attract demo): `Ready.`, `Fight!`, `Battle. Your team: Goku and Teen
  Gohan. Enemy team: Cell and Cell Jr.. 45 seconds left.`, `Locked on Cell.`, `Locked on
  Cell Jr..`, `30 seconds left.`, `10 seconds left.`, `Cell Jr. below half.`, `Cell Jr.
  critical.`, `Cell Jr. knocked out.`, `Ki empty.`, `Ki low.`, `Goku below half.`,
  `Post-battle menu. Rematch, 1 of 4.` (v0.6.10 spoke the same family: `Battle. Your
  team: Vegeta and Trunks (Sword). Enemy team: Dr. Gero and Android #19. 45 seconds
  left.`, `Locked on Android #19.`, `Locked on Dr. Gero.`, `Ki low.`).
- Menus after loading the save: `Main Menu. Dragon Walker, 1 of 7.`; on D-pad changes
  `Main Menu. Battle Selection, 2 of 7.`, `Main Menu. Free Battle, 3 of 7.`, `Main Menu.
  Multiplayer, 4 of 7.`, `Main Menu. Option, 7 of 7.`; `Confirm. Yes or No. No is
  selected.` / `Confirm. Yes or No. Yes is selected.`; `Dragon Walker chapter select.
  Chapter 1. Unknown Warrior from Another Planet.`; then `Dragon Walker.`, `Story
  scene.`
- Story: narration pages (`Eventually, after a fierce battle at the 23rd World
  Tournament, he defeated King Piccolo, who wanted world domination... He had brought
  peace back to the world... However...`), `Story scene, line 6 of 156.`, `Raditz: Just
  as I thought, the creatures here are still alive... That Kakarot...`, `Goku: Hey,
  Gohan!! Where are you!? Where'd you go!? Uh-oh, this is not good...`, `Story scene,
  line 12 of 156.`, and `Moving south-east.`
- Field: `Mission: Find Gohan!!`, `Tutorial: About Mission. Missions are given at a
  stage. When the mission is completed the story progresses, Page 1 of 10.`, `Tutorial:
  About Movement. Use the analog stick to move your Character. Page 6 of 10.`, and Where
  Am I: `Mission: Find Gohan!!` then `Dragon Walker. Position X 930, Y 0, Z 950.
  Direction stale. Move to refresh. Health 30000 of 30000. Ki 200 of 200. Senzu 2.
  Union stock 0. Objective 716 units east-southeast.`
- Where Am I on the title screen: `Not in a battle.`

On-device findings (new gaps, recorded honestly):

- The Dragon Walker field pause menu (Return to Game, See a Map, Customize, Return to
  Main Menu) is NOT tracked: opening it is silent and a D-pad move answers `Menu rows are
  not tracked yet.`
- The Dragon Walker chapter select screen itself answered `This menu is not tracked yet.`
  when entered; the reader's own `Dragon Walker chapter select. Chapter 1. ...` line was
  spoken when the stage was confirmed.
- The attract-demo battle re-spoke the full `Battle. ... N seconds left.` lineup as the
  timer fell (45, 41, 40, 39, 26, 14, 13, 11, 6, 5, 3 seconds left); v0.6.10 spoke the
  lineup once per battle.
- After visiting Settings or Games with readers while a PSP game runs, the header shows
  `Game screen / No game loaded` while the session keeps running and the game stays
  controllable (cosmetic header state).
- Emulator run notes (environment, not adapter): in the current build the memstick is
  nested (`files/ppsspp-memstick/ppsspp-memstick/PSP/SAVEDATA`); files pushed as root need
  `chcon -R u:object_r:app_data_file:s0:<app categories>` or PPSSPP lists the save as
  Corrupted Data (SELinux `avc: denied { open }` on PARAM.SFO).
- Not proven: iOS (no simulator VoiceOver run), a physical phone, TalkBack's
  screen-reader path (was off), and the cue tones (emulator has no audio output).

Evidence (local): `C:/Users/Public/dbztt-work/evidence/android/` — README, 12 screenshots
and logcat captures.



## Final status after the app-wiring, docs and release card (2026-12-26)

Grades: live-verified = read from live RAM in PPSSPP (and, where noted, heard in the
Android emulator run); host-only = exercised only by the synthetic host suite; open = a
named gap with its scope above.

- 1. Battle: DONE; live-verified in PPSSPP and heard on the Android emulator (lineup,
  Ready/Fight, lock-on changes, health and ki bands, countdown, knockouts, result menu).
  Open: guard-breaks, counters and ring-out bounds (scoped negatives above); the story
  battle reads "Distance unreadable." when the live slots' positions are zero.
- 2. Fighter identity: DONE; live-verified in PPSSPP and on the Android emulator. Open:
  the roster-cell lock flag (scoped negative above).
- 3. Menus: DONE for every mapped screen; live-verified in PPSSPP and on the Android
  emulator (Main Menu rows with position, Yes/No confirm, chapter select line, Customize,
  Map Select values, LOBBY, pause row counts, system message). Open, each with its scope
  above: the Dragon Walker field pause menu (Return to Game, See a Map, Customize, Return
  to Main Menu) is not tracked and answers "Menu rows are not tracked yet."; entering the
  Dragon Walker chapter select screen itself answers "This menu is not tracked yet." (its
  line is spoken on Where Am I and when the stage is confirmed); Multiplayer Select Room,
  Create New Room and the Room waiting screen are unmapped; the Option menu rows are
  unmapped; Select Form and Select Color are read in the Free Battle and Training flows
  only.
- 4. Dragon Walker field: DONE and live-verified (position and measured heading, mission
  title and objective list, HUD numbers, objective distance and compass bearing). The cue
  snapshot (field objective beacon, battle lock beacon, health-pitched hit beeps, ki-full
  earcon) is host-rendered to WAV and polled on BOTH platforms: iOS `CueSynth` /
  `refreshCue` -> `poke_cue_snapshot` / `poke_cue_snapshot_field`; Android
  `PspGameSession.pollCues` -> `PspAccessibilityScript.cuePoll` ->
  `PspSessionJNI.cpp` `nativePspCuePoll` -> the same pokecore entries. Open: the cue tones
  are not heard on hardware (the Android emulator has no audio output), Battle cue sounds
  defaults off, and the field pause / See-a-Map overlays keep the last valid position and
  beacon.
- 5. Story, tutorial popups and mission list: DONE; live-verified in PPSSPP and heard on
  the Android emulator (narration pages, named dialogue, line counts, mission and tutorial
  pages). Open (scoped negatives above): narration has no speaker name in the game,
  multi-objective "then" joining is host-only, the Trial Adventure reward list and any
  story-battle result narrative are dropped.
- 6. App integration: DONE. iOS `AdapterCommand.supported("dbztt")` and the generated
  Android `AdapterLibraryData.kt` list the same nine commands in the same order: Where Am
  I, Next item, Previous item, Previous value, Next value, Status, Next waiting ally, Name
  entry (OskToggle), Copy state to log. Name entry was implemented in the adapter since
  the remaining-menus card but had no allowlist entry on either platform, so game toggle 3
  and the Name entry button did not exist; it is now allowed and is a re-read key (it
  names the current OSK key and typed name and no longer resets the echoed cursor to the
  top-left key). `scripts/gen-android-library.sh --check` passes with the regenerated
  Kotlin. `cue_snapshot` is used on both platforms (item 4). On-device speech check: DONE
  on an Android x86_64 emulator; a physical phone, TalkBack's screen-reader path and iOS
  remain open.

## Gates run at the app-wiring pass (2026-12-26)

- `scripts/dbztt-adapter-test.sh`: 570 checks, 0 failed.
- `scripts/adapter-tests.sh`: every suite PASS, exit 0, no failure lines.
- `scripts/test-strength-check.py`: PASS (dbztt floor raised 565 -> 570).
- `scripts/audit-adapter-speech.py --check`: 16 files, 0 violations.
- `scripts/oga-ops-check.py`: PASS (every ops table matches the struct slot count).
- `scripts/verify-core-lists.sh`: PASS (every source list word-splits into real paths).
- `scripts/gen-android-library.sh --check`: ok, the Kotlin matches the registry.
- `scripts/check-no-roms.sh`: run on a clean archive of the release commit.
- `scripts/build-core.sh`: iOS device core archive builds; `libpokecore.a` carries the
  `dbztt` symbols.

## Release v0.6.11 (verified 2026-12-26)

Release: https://github.com/devinprater/open-game-access/releases/tag/v0.6.11
(tag `v0.6.11` = `6287ade`; `git merge-base --is-ancestor` confirmed every commit from
`ab858a5` through `6287ade` — the dbztt gap-closure cards and the Dissidia 012 / PSP audio
changes — is inside the tag). Both assets were built by CI from the tag (the iOS device IPA
and Android APK workflows both concluded success), downloaded back, and checked on the
downloaded bytes:

- `OpenGameAccess-v0.6.11.ipa`: 43,669,111 bytes,
  sha256 `daca900191e501d9d8d55dd21ae38db63c2f62238f3853cd5217659601a87965`.
  `scripts/verify-ipa.sh` PASS: platform `ios` (device), unsigned, gba-lua 207 files,
  nes-lua 17 files, 33 cue WAVs, `oga_play_sound` present, no game data. The binary carries
  136 dbztt symbol lines including `oga::kDbztt`, 165 strings naming `dbztt` /
  Tenkaichi / Dragon Walker, the name-entry literals (`Player name entry. Name`,
  `Finished. Name`), the `poke_cue` bindings, and the `Name entry` command title.
- `app-gitHub-prod-debug.apk`: 69,709,037 bytes,
  sha256 `42631feb847f7af2acee14e22a6c0595e7ce29f0b0f2d12bd280050550f110ed`.
  `dbztt` and `Name entry` are in `classes16.dex` (the generated `AdapterLibraryData.kt`
  entry; the dbztt command list now includes 31). The arm64-v8a and x86_64
  `libmelonDS-android-frontend.so` each carry 7 `dbztt` strings, 5 Tenkaichi strings, the
  `nativePspCuePoll` JNI symbol, `poke_cue_snapshot`, and the `Player name entry. Name`
  literal. The armeabi-v7a library carries no PSP core (unchanged from v0.6.10).
- Both files are also in Devin's Windows Downloads as
  `OpenGameAccess-v0.6.11-dbztt.ipa` and `OpenGameAccess-v0.6.11-dbztt.apk` with the same
  sha256 values above.

Still not proven on hardware: no physical phone has run the reader, TalkBack's
screen-reader path was off, iOS VoiceOver has not run it, and the cue tones are not
audible in the emulator (no audio output).

## Title screen and the first-run path (fresh-boot bug fix, 2026-12-26)

**The bug.** On a fresh install (Devin's phone, and Sarah's clean sarah-phone AVD with the
same hash-verified build) the Main Menu was never tracked: after "Game started." every
menu key answered "Menu rows are not tracked yet." 50 times. The kMenuMain check itself was
never wrong — live RAM at the Main Menu reads layer vtable `0x08A84748`, ctx row 0, window
`[0,1,2,3,4]` (fresh) or `[6,0,1,2,3]` (scrolled), consecutive mod 7. The player simply
never got there: the title screen's START menu (New Game / Load Game / Install Data) is a
different layer (`0x08A8E850`) that `ReadMenu` did not know, so the screen stayed
untracked. Earlier PPSSPP and emulator checks all had the measured save in the memstick
and a human/scripted operator who walked past the title menu visually; with a save the
default row is Load Game (row 1), which loads straight into the Main Menu, so the gap
never showed.

**Mechanism (live, PPSSPP 1.20.4, ULUS10537, fresh no-save boot + measured-save boot).**

| state | layer+0x40 | +0x48/+0x4C/+0x50 | +0x94 | spoken |
|---|---|---|---|---|
| attract demo | `0x08A710F8` | - | - | (no title layer) |
| Press START splash | `0x08A8E850` | `(0,0xFFFFFFFF,0)` -> `(2,1,2)` -> `(3,2,3)` | 0 | Title screen. Press Start to open the menu. |
| menu opening (~0.5 s) | `0x08A8E850` | `(4,2,4)` | stale 0 | (silent) |
| title menu | `0x08A8E850` | `(5,4,5)` steady | cursor 0..2 | Title menu. New Game, 1 of 3. |
| Enter Player Name popup | layer = popup `0x08A75AD8` | page 0 count 1, body id 0x414 | - | Message. Enter Player Name. ... |
| name entry OSK | LAYER_PTR = 0; ctx `R32(0x08A8F424)` | field ptr +0xB0, maxlen +0xB8 = 10 | - | Player name entry. Name (empty). Key 1. |
| Is this Player Name ok? | `0x08A8ECE0` | cursor +0x7C: 0 Yes, 1 No (default No) | - | Confirm. Yes or No. No is selected. |
| Save the Save Data...? | `0x08A763E8` | cursor +0x7C: 0 Yes (default), 1 No | - | Confirm. Yes or No. Yes is selected. |
| Main Menu (after New Game) | `0x08A84748` | ctx row 0, window [0,1,2,3,4] | - | Main Menu. Dragon Walker, 1 of 7. |

The three state fields are the only splash/menu difference (the splash leaves the cursor
word at 0); the adapter claims the title menu only at `(5,4,5)`, so the splash never speaks
a row. The boot autosave notice and the first-run name notices are the page-list popup
class (`0x08A75AD8`) hosted as the active layer (not at `DIALOG_PTR`), so `ReadPopupPages`
decodes them as a Message. The two first-run confirms are the confirm class hosted as the
active layer with `DIALOG_PTR` 0. The first-run name entry's text field is at
ctx+0xB0/+0xB8 and updates on every OSK key press (live `11aadd`), so the existing name
entry speech and key echo work there too.

**Live proof through the real adapter over the fresh-boot RAM dumps** (`live_titlesplash`,
`live_titlemenu_fresh`, `live_bootpopup`, `live_namepopup`, `live_osk_empty`,
`live_osk_typed`, `live_nameok`, `live_saveconf`, `live_mainmenu_newgame` in
`C:/Users/Public/dbztt-work/`):

```
live_titlesplash       -> Title screen. Press Start to open the menu.
live_titlemenu_fresh   -> Title menu. New Game, 1 of 3.
live_bootpopup         -> Message. This game supports autosave. When your storage media access indicator is flashing, ...
live_namepopup         -> Message. Enter Player Name. Player Name can be changed anytime from the Option Menu.
live_osk_empty         -> Player name entry. Name (empty). Key 1.
live_osk_typed         -> Player name entry. Name 11aadd. Key 1.
live_nameok            -> Confirm. Yes or No. No is selected.
live_saveconf          -> Confirm. Yes or No. Yes is selected.
live_mainmenu_newgame  -> Main Menu. Dragon Walker, 1 of 7.
```

Gates: `scripts/dbztt-adapter-test.sh` 646 checks, 0 failed (floor raised 609 -> 646);
`scripts/test-strength-check.py` PASS; `scripts/audit-adapter-speech.py --check` 0
violations; `scripts/gen-android-library.sh` regenerated (the adapter notes now list the
title menu, first-run name entry and notices). Still open: the PPSSPP savedata dialog
(NEW DATA / Load completed) is emulator UI, not game RAM; the title menu labels are
transcribed from screenshots (no UI message ids were found for them).
