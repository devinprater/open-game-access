# Another Road — the rest of the field HUD: city names, field health, timer, mission text

This is the record of the field-mode remainder work (2026-12-23) on `Core/dbzar_adapter.cpp`.
It states what was read from the running game, how each piece was checked, and what was NOT
found — with the search that produced each negative.

Live target: PPSSPP v1.20.4, ULUS10234, Windows. Dumps used for the real-data run of the
adapter: `field_fresh.bin` (mission start, tick 1), `field_play.bin` (tick 3601, Time Up),
`field_timeup.bin` (a Time Up savestate from the field-cue work).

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
  the quotes and folds `%%`. Live (chapter index 0):
  `Clear condition: Defeat Dabura in a limited time!` and
  `Mission: Don't let any city's health fall below 70%!`.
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
| the clear/mission INDEX mapping for chapters beyond index 0 | **UNVERIFIED** — see scoped negative |
| sides are slot ranges | **decompile** (`FUN_0001946c`, `FUN_0001964c`, mission HUD) + **LIVE** (Dabura slot 3 team 1) |
| adapter output on real RAM | host binary run on the three real dumps (`dbzar-livedump`), plus 328 synthetic checks |

## Scoped negatives (what was searched, and what it can and cannot say)

- **Senzu Bean counters — NOT FOUND.** Searched: the decompiled field module and HUD functions
  (`FUN_00018420`, `FUN_000198ac`, `FUN_0001adf4`, `FUN_0001bf08`, `FUN_00022cb8`, `FUN_0002279c`,
  `FUN_00022ad0`, `FUN_00022f7c`, `FUN_0002305c`, `FUN_0002151c`), the `!FLD` stage container header
  and spawn/city tables, the AR state struct at mission start and at Time Up, and the entity
  fields. The HUD's two Senzu boxes read `Left / 0` for both sides throughout chapter 1, so no
  live nonzero value was ever seen; a zero in RAM cannot be told from an absent field by
  inspection alone. Scope: chapter 1 only, static decompile of the listed functions plus the AR
  state/heap scan — **not** a whole-binary store scan, so this is "not found under this method".
  The adapter speaks `Senzu count not tracked yet.` when an ally is read rather than omitting it.
- **Which enemy is attacking which city — NOT STORED.** `FUN_0001964c` loops the enemy slots
  inside the city's radius and writes the damage; it never records which entity. The only
  per-entity trace is `entity + 0x80` bit 0, which `FUN_0001adf4` clears for every live entity
  each tick and `FUN_0001964c` sets while the entity is in range — a transient in-range bit, not
  a pair. Recorded as still open.
- **Clear Condition / Mission index mapping for chapters beyond index 0 — UNVERIFIED.**
  `AR_CHAPTER` is a 7-entry story-chapter index (`0x089B51D8`), while `MSG_AR_CLEAR` holds 24
  strings and `MSG_AR_MISSION` 72 entries (24 chapters x 3 variants). The chapter-1 field was
  the only stage reached live, and index 0 -> CLEAR_00 / MISSION_01_00 matched it exactly. The
  index rule is therefore spoken ONLY when `AR_CHAPTER == 0`; any other chapter gets
  `Mission text not mapped for this chapter.` Closing this needs one live field in a second
  chapter (or the function that selects the clear/mission id) — the 38-byte tables at
  `0x089B3BD3` / `0x089B3C23` map 38 slots to ids 0..24 with `0xff` holes, but were not tied to
  the field's index yet.

## Tooling

- `Core/dbzar_adapter_test.cpp` — 328 checks (`scripts/dbzar-adapter-test.sh`), including the new
  city-name, health-band, timer-threshold, mission-text, Senzu-refusal and dump cases.
- A local harness (not committed) links the adapter against a real 24 MiB dump and prints what
  the reader says for it; on `field_fresh.bin` / `field_timeup.bin` it produced the live lines
  quoted above.
