# Pokémon Stadium — adapter design

Status: **lineup + battle reader, run live (2026-11-26)** — `kPokemonStadium`
in `Core/n64_adapter.cpp`, keyed `n64:NPOE:2` (cartridge ID + header
revision), host test `Core/stadium_adapter_test.cpp` via
`scripts/stadium-adapter-test.sh`. Driven headless on the owner's Rev 2
cartridge through the app's own N64 core from boot, through the lineup (three
picks) and three battle turns, with the reader attached. What it said is in
"What the live run spoke" below.

## Live findings, 2026-11-26 (this app's core, owner's cartridge)

These were measured from full RDRAM dumps and per-frame watches, with
screenshots for each claim. They correct or extend the bench record:

- **Screens are identified by the overlay loaded.** `gFragments[]` at
  `0x800A58F0` (8 bytes each, u32 base first): the **lineup** loads fragment
  94, the VS screen 97, a battle 42 and 89. "Fragment 94 loaded" is the lineup
  signature; the store-full/HUD-0 shape also holds on the ladder and VS
  screens, so it cannot be the signature on its own.
- **Lineup pick count:** lineup fragment base `+0x37AA`, and a second copy at
  `+0x37BB`; 0, 1, 2, 3 as picks land. The reader needs both to agree.
- **Lineup buttons:** the screen draws each team as B, C-left, C-up / A,
  C-down, C-right, in the store's roster order (all twelve Pokémon matched).
  The picks are made with those buttons; earlier "only the first pick
  registers" was the driver pressing during the ladder and VS screens.
- **Team count:** the byte at store − `0x1A` (`0x800AE676`, `0x800AE892`)
  reads 6 before battle and **3 in battle**, where the store is in **pick
  order** with the three unpicked Pokémon left behind it in slots 3–5. The
  team, the switch list and the walks use only the first *count* records.
- **The store is full before battle** — on the ladder, VS and lineup screens,
  with both HUD words 0 (not only "at battle setup").
- **The "HUD" words are the target, the record is the bar.** On a hit the
  word jumps to the new HP at once; the record's HP holds for several hundred
  frames while the attack animates, then drains to it (142 → 124 → 89 → 53 →
  52). Damage is spoken from the record, once it has held still. The battle
  gate must not require the two to match after entry (an earlier gate did,
  dropped out of battle mid-hit, and spoke no damage).
- **Phase word:** 0 also covers the send-out intro before the command menu.
- **Moves are picked with the C buttons** (C-up, C-right, C-down, C-left for
  slots Up, Right, Down, Left). The d-pad does not pick a move.
- **Nicknames** sit at record `+0x30`, NUL-terminated ("CHOP-MA"; the ♀/♂
  glyph is a non-ASCII byte).
- **The game's battle text is ASCII in RAM**: lines `0x40` apart from
  `0x802860F9` (eight read). An action's lines are written together as it
  resolves, slightly ahead of the animation; a line is cleared by zeroing its
  first byte. The template table nearby holds the full set ("It's super
  effective!", "Its attack missed!", "It's confused!", "But, it failed!").
- **A fainted Pokémon keeps its status byte.**
- Species bytes are national dex numbers; types sit at `+0x06/+0x07`.

### What the live run spoke (the reader attached, unedited)

> Choose your team. B, Bulbasaur. C-left, Ivysaur. C-up, Venusaur. A,
> Charmander. C-down, Charmeleon. C-right, Charizard. / Picked 1. / Picked 2.
> / Picked 3. / Go! Enemy Machop! / Your Charmander, 126 of 126. Enemy Machop,
> 142 of 142. / C-up, Flamethrower, 15 PP. C-right, Slash, 20 PP. C-down, Dig,
> 10 PP. C-left, Fire Spin, 15 PP. / Charmander used Flamethrower! It was
> burned! / Enemy Machop is burned. / Enemy Machop took 98. 44 of 142. / Enemy
> Machop used Karate Chop! It's hurt by the burn! / Your Charmander took 14.
> 112 of 126. / Enemy Machop took 8. 36 of 142. / … / Charmander used Slash!
> Critical hit! Enough! Come back! / Enemy Machop fainted. / Go! Enemy
> Hitmonlee! / Enemy sent out Hitmonlee.

(The one wording it got wrong, "Enemy Machop, burned, 0 of 142" after the
faint, is fixed: a fainted battler is read as fainted.)

## Reader behaviour and its sources

Ideas taken from `docs/accessibility-tricks.md`:

| Behaviour | Source |
|---|---|
| The game's own battle text, enemy nickname → "Enemy" + species | §15.12 (game's words first) |
| The lineup read as a menu, buttons named, picks counted | §2.4 (decision screens are menus) |
| Team walks say "2 of 3" | §1.8, §15.1 (item, then position) |
| **Brief battle speech** setting: HP only below half / a quarter, moves without PP, no reader lines the game's text carries | §1.7, §3.2, §4.4, §25.4 |
| Status = the long form (every move with PP, moved stages) | §3.2 (detail on request) |
| In battle, the enemy walk names only Pokémon that have been on the field | §25.1 (parity) |
| Unreadables go to the reading log once (`UNREAD stadium: ...`) | §25.3 |

Brief battle speech is a per-game setting (`stadium_brief_speech`, default
off = full), pushed at session start through `poke_set_stadium_brief_speech`
on both platforms (docs/design/per-game-settings.md).

### ⛔ Address translation (read before comparing with the code)

The bench behind the evidence doc snapshotted RDRAM **raw**: host-order
32-bit words, values read little-endian. The app's reads (`n64_read`) return
the N64 CPU's big-endian view. An aligned u32 is the same in both; a raw byte
at R is the CPU byte at `R ^ 3`; a raw little-endian u16 at R is the CPU
big-endian u16 at `R ^ 2`. The addresses in this document are the bench's
(raw); `Core/n64_adapter.cpp` carries the CPU addresses with the raw figure
beside each. In CPU terms a party record is a naturally aligned Gen 1 struct:

| CPU offset | Field | Raw (this doc) |
|---|---|---|
| +0x00 | species (national dex number) | +0x03 |
| +0x02 | current HP, u16 | u16 LE +0x00 |
| +0x04 | level | +0x07 |
| +0x05 | status | +0x06 |
| +0x06/+0x07 | types (Gen 1 ids: Grass 0x16, Poison 0x03, Fire 0x14) | — |
| +0x09..+0x0C | moves, slots Up, Right, Down, Left | +0x0A, +0x09, +0x08, +0x0F |
| +0x20..+0x23 | PP, slots Up, Right, Down, Left (low 6 bits; top 2 = PP Ups) | +0x23 .. +0x20 |
| +0x26 | max HP, u16 | u16 LE +0x24 |
| +0x28..+0x2E | Attack, Defense, Speed, Special (u16) | — |

The "PP in L, D, R, U order" quirk below is this byte swap, not the game:
moves and PP run in the same slot order. The stage array likewise reads
Attack, Defense, (Speed), Special at CPU `0x80285318..1B`. Measured live
2026-11-26 on the lineup screen (Bulbasaur `01 00 0084`, `32 00 16 03`, moves
Leech Seed / Toxic / Body Slam / Razor Leaf with PP 10/10/15/25, max HP 132;
the foe's six matching the on-screen reversed nicknames one for one).

Every address and format below is crowned —
measured on the running game and verified against the screen — in
`docs/reverse-engineering/pokemon-stadium.md`, which is the evidence record
behind this spec. Anything not proven there is listed under "Not yet known"
and the adapter must stay silent about it, per the house rule: model the
game, not the screen; announce only what the state proves.

## Game identity

- Pokémon Stadium (N64), USA Rev 2.
- ROM MD5: `6dc6820cef755fc1253d06df45c9bd2a`.
- Addresses are Rev 2 addresses. Layouts may transfer to other revisions;
  addresses do not (the project's BSS-shift lesson from the PSP work applies
  here too — re-derive per build, never inherit).

## State the adapter reads

### The party store (both teams, all six)

Player block at `0x800AE690`, foe block at `0x800AE8AC`; six records each,
stride `0x54`, in store order (not pick order). Per record:

| Offset | Field |
|---|---|
| +0x00 | current HP (u16, little-endian) |
| +0x03 | species id → name via the Gen 1 table |
| +0x06 | status byte (below) |
| +0x07 | level |
| +0x08/+0x09/+0x0A/+0x0F | move ids, slots Down/Right/Up/Left (Gen 1 indices) |
| +0x20..+0x23 | current PP, in **Left, Down, Right, Up** order — not slot order; mind this |
| +0x24 | max HP |

Status byte: sleep = low bits (turn counter), `0x08` poison, `0x10` burn,
`0x20` freeze (encoded, never yet observed live), `0x40` paralysis.
Poison and burn are verified live against the panel; sleep and paralysis
likewise.

The active battler is the record whose HP matches the HUD word; records keep
their own Pokémon across switches, so bench speech reads the store directly.

### Battle state words

- HUD HP (u32): player `0x800FCC58`, foe `0x800FCC5C`. These lag nothing and
  anchor the dialog signature below.
- Battle-phase word `0x80285294`: 0 = command menu, 1 = move menu,
  2 = switch screen, 3 = turn executing. Garbage outside battle — **gate all
  battle speech on it.**
- "Keep battling?" dialog word `0x800A85D0`: 0 = Continue, `0xFFFFFFFF` =
  Save and Quit. It lags the cursor and can read −1 spuriously at battle
  intro; trust it only with the dialog signature (player HUD HP > 0 AND foe
  HUD HP == 0 AND hand words in range, X 100–130, Y 104–110). At a
  confirmation snapshot, hand X == 123 alone authorizes reading it as Save
  and Quit. This signature banked battles 1–3 via Save and Quit.

### Stat stages (player's active battler)

Array `0x80285318..1F`, eight bytes, stage + 7 encoding; mirror at
`0x801E8B0C` (can lag a turn across switches — read the main array).

| Index | Stat | Effective word |
|---|---|---|
| 0 | Special | `0x802852EE` |
| 2 | Defense | `0x802852EA` |
| 3 | Attack | `0x802852E4` |

Indices 1, 4, 5, 6, 7 (Speed, Accuracy, Evasion among them) and the foe's
stage array are **not yet mapped** — see "Not yet known". Speech about a
stage change is allowed only for indices 0, 2, 3 until the rest are crowned
the same way (a move stepping exactly one index, the effective word
laddering by the stage multiplier, HP untouched).

## Speech formats

Turn start (phase word 0, on entry):

> "Your Charmander, 111 of 126. Enemy Rhyhorn, paralyzed, 44 of 152."

Species, status, current/max HP — from the store plus the HUD words.

Move menu (phase word 1):

> "Flamethrower, 24 PP. Slash, 20. Dig, 10. Fire Spin, 15."

The four moves by name with PP left, from the active record (mind the PP
order quirk above).

Bench queries (on demand, both teams): every record's species + HP, e.g.
"Bulbasaur 132 of 132. Ivysaur 95 of 141." CPU teams show reversed nicknames
on screen; speech always says the species.

Events, announced from state changes only: damage dealt/taken (HP deltas),
a status landing (status byte transition), a faint (HP reaches 0 + the
active slot changes), a switch, a stat-stage change (stage array diff, known
indices only). Anything the state cannot prove — a miss versus an immunity,
why a move failed — stays unspoken.

Between battles: the "Keep battling?" prompt speaks its two options with the
selection, but only under the dialog signature above.

## Cues (OGA pattern)

- A soft chime when the command menu is waiting (phase word 0): the game
  otherwise sits silent, so a blind player needs an "it's your move" signal.
- A low-health warning tone off the crowned HP words.

Both are cheap because the underlying words are already crowned; levels and
shapes follow `docs/design/cue-synth.md`.

## Not yet known (the adapter stays silent on all of these)

- **On the app's pad, C-up has no button** (`Core/oga_core.cpp`, the N64
  pad table), so the move in the Up slot cannot be picked in the app, and
  neither can the C-up Pokémon on the lineup. The honest fix is a wider
  shared pad, recorded there; until it lands, the library notes say so.
- The switch screen's input (which button sends which Pokémon in).
- The "Your move" chime: CueSnapshot has no field for it; the command-menu
  line stands in.
- Confusion as state — never observed. (The game's own text, "It's
  confused!", is read when it appears.) No trainer through battle 4 carries a fishable
  confusion move; the hunt climbs the cup ladder, reading each trainer's
  full six first and fishing only when a confusion move is present.
- Freeze (status bit encoded, never seen live) and substitute.
- The foe's stat-stage array, and stage indices 1, 4, 5, 6, 7.
- The continues-remaining count (the dialog's "Continue = 1" line is static
  text, not the count).
- Road screens: division-select cursor, Gym Leader Castle position, the VS
  Mewtwo entry screen, the rental grid's already-picked state.
- The second send-in's input rules (battle 4 blocker): the first send-in
  works with one D-pad Down per fainted pick above the target, then A; the
  second send-in has never landed with that pattern, and the pick screen's
  actual input semantics are unproven. No adapter behaviour depends on this
  — it is bench knowledge, recorded here so it is not re-derived. (The
  LINEUP's picks are now understood: one button per Pokémon, above.)

## Acceptance

The Dissidia standard, from the completion plan's Phase 5: a blind player
completes the Poké Cup Poké Ball division and the first Gym Leader Castle
gym screen-unavailable, on speech + cues alone. Every moment the player had
to guess becomes a gap item against this spec. The C-up gap above fails this
standard today for any Pokémon whose best move sits in the Up slot.
