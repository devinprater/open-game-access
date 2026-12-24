# Another Road — the rest of the field HUD: city names, field health, timer, mission text

This is the record of the field-mode remainder work (2026-12-23) on `Core/dbzar_adapter.cpp`.
It states what was read from the running game, how each piece was checked, and what was NOT
found — with the search that produced each negative.

Live target: PPSSPP v1.20.4, ULUS10234, Windows. Dumps used for the real-data run of the
adapter: `field_fresh.bin` (mission start, tick 1), `field_play.bin` (tick 3601, Time Up),
`field_timeup.bin` (a Time Up savestate from the field-cue work).

> **UPDATE 2026-12-24 — the two scoped negatives below are superseded.**
> - **Senzu Bean counters FOUND.** The HUD's two bottom boxes are drawn by `FUN_0001cc50` ->
>   `FUN_0001c928`: each box picks row `count` of a 72x120 sheet, and the count is
>   **entity `+0x68`** of the entity named by that side's HUD plate (`FUN_000219c8(side)` =
>   `0x08A8ADE0 + side*0xC`, word 0 = entity slot). `FUN_00025f10` loads `+0x68` from the
>   stage record's `+0x1D8` at field start; `FUN_0000dd6c` / `FUN_0000d198` decrement it when
>   that side loses a battle (removing the entity at `-1`); `FUN_000250f8` (the "Give <name> a
>   Senzu Bean?" transfer) moves one bean from the player entity to a fallen ally. The 38
>   `!FLD` stage containers in `data_sys_us.afs` carry the per-entity start count at record
>   `+0x20` (== stage `+0x1D8`): the chapter-1 mission loaded live is stage 492, whose count
>   is 0 (both sides), matching the HUD's `Left / 0`; many later stages carry 1..3.
>   LIVE: at the Time Up field the plates read slots 0 and 3, both entities read `+0x68 = 0`,
>   and the HUD boxes read `Left / 0`. A live field with a NONZERO count was not reached
>   (chapter 1's two reachable nodes both load stage 492; the chapter-1 boss battle was reached
>   but not won, and a second chapter was not reached), so the nonzero case is decompile +
>   stage data only. The adapter now reads the count for both sides and refuses
>   (`Senzu count not tracked yet.`) only when the plate/entity does not validate.
> - **Clear Condition / Mission index mapping CLOSED.** The selector is not chapter-based:
>   `FUN_00015f40` / `FUN_00015efc` / `FUN_00016000` read the current field/mission **slot** at
>   `0x08A85160` (`iRam00001610`, live = `FUN_00031848()`), look it up in the 38-byte
>   slot->mission-id table at **`0x089B1ACF`** (the game's own relocated instruction computes
>   `lui 0x089b / addiu 0x1ad0`, `lbu -1(base+slot)`; the same 38 bytes also appear at
>   `0x089B3BD3`), and index `MSG_AR_MISSION` by `missionId*3 + step` (step at `0x08A85164`,
>   `-1` while idle, so 0 during a field). `MSG_AR_CLEAR` (24 entries) is 1:1 with mission ids
>   (0..23). Table values `255` and `24` are the game's own "no mission" sentinels
>   (`FUN_00015230` rejects ids `>= 0x18`). LIVE: field slot word = 1 -> table[1] = 0 ->
>   CLEAR_00 "Defeat Dabura in a limited time!" / MISSION_01_00 (70% rule), exactly the pair
>   the reader spoke. Non-zero mission ids are host-tested (id 1 -> CLEAR_01 / MISSION_02_00 /
>   step 1 -> MISSION_02_01) but were not live-sighted; the container names are sequential
>   `MSG_AR_MISSION_01_00 .. _24_02` and only variant 0 of each mission holds real text
>   (variants 1 and 2 are "Mission 0" placeholders on all 24 missions, checked in the loaded
>   container). The chapter-0-only gate is gone; the refusal is now
>   `Mission text not mapped for this stage.` when the slot/table yields no mission.

## What the reader now speaks

- **City names.** `city + 0x04` is an `i32` name id into the loaded `MSG_AR_CITY` container.
  The reader takes the index's UTF-16 text from the container the game's own AR message table
  points at (`0x08A8B408`). Live check against the HUD's ALERT panel on a real stage:
  `city[0] +0x04 = 1` -> **South Village**, `city[1] +0x04 = 0` -> **City A**,
  `city[2] +0x04 = 2` -> **City B** — three for three, and the HUD printed `56% / 100% / 100%`
  against the RAM `840/1500`, `1500/1500`, `1500/1500`. The city HUD draw (`FUN_0001bf08`)
  passes `psVar2[2]` (byte `+0x04`) to its name lookup, which is what pins the offset.
  Falls back to `City N` when the container or the id is absent.
- **Player-side field health.** `entity + 0x5C` (current) and `+ 0x60` (max) are INTs;
  `FUN_0001964c` adds the repair/damage amount to `+0x5C` and clamps it to `+0x60`.
  Live values: Future Trunks `2500/2500`, Dabura `3000/3000`. Spoken in `Status` / `WhereAmI`,
  on the ring targets, and announced when health falls through the game's 80/50/30 ladder
  (same latch/re-arm as cities; recovery near a city re-arms silently).
- **Mission countdown.** `AR state = 0x08A8A6E0` (the LIVE return of `FUN_000213c4`:
  `lui v0,0x08a9` / `addiu v0,v0,0xa6e0`; the decompile's `0x6b90` is the relocation addend).
  `+0x00` is the mission clock in frames (`+1` per update, `FUN_000253e0`), and `+0x6F4` is a
  pointer to a pointer to the limit **in seconds**; the HUD timer (`FUN_00022df4`) and the
  result screen (`FUN_0002e900`) compute `limit * 0x3c - tick`, clamped at 0.
  Live cross-check: limit `60`; tick `1442` -> `2158` frames = `35.97 s` remaining, HUD read
  ~`32.9 s` about three seconds later; tick `2937` -> `11.05 s`, HUD read ~`7.9 s` about three
  seconds later; tick `3601` (Time Up) -> `0` and the HUD printed `000:00`. Spoken on request
  and at 30 / 10 / 5 s and time up, once each.
- **Clear Condition and Mission text.** From the loaded `MSG_AR_CLEAR` and
  `MSG_AR_MISSION` containers via `0x08A8B4FC` and `0x08A8B4F4`. The container strings are
  printf templates (quoted, `\n` line breaks, `%%` for a literal percent); the reader strips
  the quotes and folds `%%`. Selection follows the game: field slot (`0x08A85160`) -> 38-byte
  slot->mission-id table (`0x089B1ACF`) -> mission id -> CLEAR[id] and
  MISSION[id+1]_[step] (step at `0x08A85164`). Live: `Clear condition: Defeat Dabura in a
  limited time!` and `Mission: Don't let any city's health fall below 70%!` (slot 1 -> id 0).
- **Senzu Bean counters.** Both sides' counts are read from the HUD's own plates
  (`0x08A8ADE0`, word 0 = entity slot) and entity `+0x68`. Alive at chapter-1 Time Up:
  both 0 -> "No Senzu beans left." / "N Senzu beans left." on the ally (your beans) and
  enemy ring reads; refusal only when the plate/entity fails to validate.
- **Sides fixed.** The old reader treated `team >= 2` as the enemy side. Live, Dabura stands
  in entity slot 3 with `team == 1` on the enemy side; the old count said `0 enemies` while he
  was on the map. The game's own side split is by SLOT index: `FUN_0001946c` / `FUN_0001964c`
  walk `0..2` (player side) and `3..0x24` (enemy side), and the mission HUD's "all enemies
  defeated" check counts `team == 1` among slots `3..`. Sides are now slot ranges.

## Evidence grades

| claim | grade |
|---|---|
| city `+0x04` is the name id; values 1/0/2 = South Village / City A / City B | **LIVE** (HUD panel vs RAM) + decompile (`FUN_0001bf08`) |
| entity `+0x5C/+0x60` are field health, ints | **decompile writer** `FUN_0001964c` + **LIVE** values (2500/2500, 3000/3000) |
| health **falling** through 80/50/30 was announced on a live field | **NOT OBSERVED** — the captured field window had no player-side health loss; host-tested only |
| timer = `limit*60 - tick`, limit via `**(int**)(AR+0x6F4)` | **decompile** (`FUN_00022df4`, `FUN_0002e900`) + **LIVE** match against the HUD at three points incl. Time Up |
| clear/mission strings from the loaded containers | **LIVE** (text matches the chapter-1 mission the game was running: Dabura, 60 s limit) |
| clear/mission index = table[slot] (CLEAR by id, MISSION by id*3+step) | **decompile selector** (`FUN_00015f40`/`00015efc`) + **LIVE** at id 0 (slot 1); ids > 0 host-tested only |
| Senzu count = entity `+0x68` via HUD plate slot | **decompile** (`FUN_0001cc50`/`0001c928`, `FUN_00025f10`, `FUN_0000dd6c`, `FUN_000250f8`) + **LIVE** zero match (plates 0/3, HUD `Left / 0`); nonzero only in stage data |
| sides are slot ranges | **decompile** (`FUN_0001946c`, `FUN_0001964c`, mission HUD) + **LIVE** (Dabura slot 3 team 1) |
| adapter output on real RAM | host binary run on the three real dumps (`dbzar-livedump`), plus 340 synthetic checks |

## Scoped negatives (what was searched, and what it can and cannot say)

- **Senzu Bean counters — NOT FOUND (two passes, 2026-12-23; SUPERSEDED 2026-12-24, see UPDATE
  above: found as entity `+0x68` via the HUD plate).** The field HUD draws two bottom
  boxes (one per side), each a green bean icon + the word-picture `Left /` + one digit, over a
  two-row bar frame. Live crops (2-3x) of both boxes at Time Up transcribe `Left / 0`; the
  game showed 0 for both sides for the whole of chapter 1 (the only field reachable without
  progressing the story). Searched, pass 1: the field module / HUD functions `FUN_00018420`,
  `FUN_000198ac`, `FUN_0001adf4`, `FUN_0001bf08` (city panel draw: name via `FUN_0001d388`,
  percent via `FUN_0001d44c`), `FUN_0001c180` (radar), `FUN_00022cb8`, `FUN_0002279c`,
  `FUN_00022ad0`, `FUN_00022f7c`, `FUN_0002305c`, `FUN_0002151c`, the `!FLD` stage container
  header and spawn/city tables, the AR state struct at mission start / mid-mission / Time Up,
  and the entity fields. Pass 2 added: the `[AR MSN] UPDATE` mission state machine
  (`FUN_00015e78` + its whole jump table `PTR_LAB_001a0348`), the `[AR] Info Display` module
  (`FUN_00017bec`/`FUN_00017c0c`), the HUD init (`FUN_0001b0a4`: `memset(0x6a40,0,0x20)`,
  `memset(0x6a60,0,0xd0)`) and the whole `[AR] FORE GND DRAW` chain (`FUN_00022df4` ->
  `FUN_0001e674`, `FUN_0001f7cc`, `FUN_0001e368`, `FUN_0001bf08`, `FUN_0001c180`,
  `FUN_0001cab0`, `FUN_000161e8` with its banner jump table `PTR_LAB_001a0378`), the box/switch
  draw helpers (`FUN_0001e368`, `FUN_0001e3c0`, `FUN_0001e4a0`, `FUN_0001f7cc`), the HUD state
  update `FUN_0001f554` (its 0x6b58/0x6b60 pair is a 0x78-frame nameplate popup on character
  switch, not a counter), the battle FIX HUD record at `0x08B24600` from a live battle dump
  (no senzu field; offsets 0x74..0x78 zero), the AR chapter/progress area `0x089B51B0..5340`
  (unchanged across fresh/play/Time Up/battle), the resolved AR `!MSG` containers (incl.
  `MSG_AR_FIELDPLAY` 268 entries: `MSG_AR_FIELDPLAY_004..027` = "Give <name> a Senzu Bean?",
  `_244..267` = "<name> has left the field." — the two strings the Senzu rule would emit), and
  the `MSG_CHARACTER_*` container ("Senzu :" at index 25).
  One concrete lead NOT yet closed: `FUN_0002305c` copies a u16 at `entity + 0x4C` into the
  battle-start record (`local_4c = *(u16*)(local_30[1] + 0x4C)`) — both field entities read 0,
  and no other reader of `entity + 0x4C` was found among the decompiled functions. Its meaning
  is unknown; it remains the best candidate for a per-side, per-fight count.
  Limit of the negative: chapter 1 only, static decompile of the listed functions plus the AR
  state / HUD / progress / container / heap scans — **not** a whole-binary store scan and **no
  live state with a nonzero Senzu was ever reached**, so a zero cannot be told from an absent
  field by inspection. The adapter speaks `Senzu count not tracked yet.` when an ally is read
  rather than omitting it.
- **Which enemy is attacking which city — NOT STORED.** `FUN_0001964c` loops the enemy slots
  inside the city's radius and writes the damage; it never records which entity. The only
  per-entity trace is `entity + 0x80` bit 0, which `FUN_0001adf4` clears for every live entity
  each tick and `FUN_0001964c` sets while the entity is in range — a transient in-range bit, not
  a pair. Recorded as still open.
- **Clear Condition / Mission index mapping — UNVERIFIED (SUPERSEDED 2026-12-24, see UPDATE
  above: closed via the field slot + the 38-byte table at `0x089B1ACF`).**
  `AR_CHAPTER` is a 7-entry story-chapter index (`0x089B51D8`), while `MSG_AR_CLEAR` holds 24
  strings and `MSG_AR_MISSION` 72 entries (24 chapters x 3 variants). The chapter-1 field was
  the only stage reached live, and index 0 -> CLEAR_00 / MISSION_01_00 matched it exactly. The
  index rule was therefore spoken ONLY when `AR_CHAPTER == 0`; any other chapter got
  `Mission text not mapped for this chapter.` Closing this needs one live field in a second
  chapter (or the function that selects the clear/mission id) — the 38-byte tables at
  `0x089B3BD3` / `0x089B3C23` map 38 slots to ids 0..24 with `0xff` holes, but were not tied to
  the field's index yet.

## Tooling

- `Core/dbzar_adapter_test.cpp` — 340 checks (`scripts/dbzar-adapter-test.sh`), including the
  city-name, health-band, timer-threshold, mission-text (slot -> id -> CLEAR/MISSION index),
  Senzu-count (ally, enemy, single/zero, plate refusal) and dump cases.
- A local harness (not committed) links the adapter against a real 24 MiB dump and prints what
  the reader says for it; on `field_fresh.bin` / `field_timeup.bin` it produced the live lines
  quoted above.
