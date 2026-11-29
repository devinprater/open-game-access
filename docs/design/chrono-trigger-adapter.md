# Chrono Trigger (SNES, USA) — adapter design

Status: **first slice written (2026-11-28)** — `kChronoTrigger` in `Core/ct_adapter.cpp`,
keyed `crc:2d206bf7` (the 4 MiB headerless USA cartridge), host test
`Core/ct_adapter_test.cpp` via `scripts/ct-adapter-test.sh`. Every address it reads was
read live on the owner's cartridge through this app's own SNES core, most of them after
two earlier emulators had measured them (`reverse-engineering/ctds/snes-verify.md`, and
TODO's Chrono Trigger entries).

## What the reader does

| Speaks | When | From |
|---|---|---|
| Each text box, page by page, in the game's words; a choice's highlighted answer | as it opens, as each page turns, as the cursor moves | `$0129`/`$012A`/`$012B` + the ROM's strings (see "Text boxes") |
| The place's name ("Crono's Kitchen.") | on arrival, once the location has held 20 frames and no transfer is pending | `$0100` (9 bits) + the scene table |
| "World map: Present, 1000 A.D."; "Truce Inn. A enters."; Guide to each place | arriving on a world map (`$1F0`–`$1F7`); stepping onto an entrance; on request | the era; the entrance records and the ROM's place names (see "The world map") |
| "Naming screen. A types a letter; Start keeps the name shown." | the naming screen opens | `$0D13 = 1D` with `$0117` bit 6, field only |
| Where Am I: place, exit count, "The game has control." | on request | the above + the ROM's exit table + `$011F` |
| Guide: "To Crono's Kitchen: 4 tiles left, 3 down, then 3 down-right. 1 of 1." | on request, cycling the exits | the ROM's exit records + a route over the room's collision planes (see "Routes") |
| Status: each member's level, HP and MP; gold | on request | `$2980`–`82`, `$2600 + 0x50 × id`, `$2C53` |
| Next / Previous Ally: one member, "2 of 3" | on request | the same |

Silent on purpose: the title's **attract demo** (it visits scenes from the whole game, none
of them the player's; gated on `$7F0057` bit 2, the gate the game's own scripts branch on),
the load screen, places the scene table has no name for (logged instead), and a lead
position outside the room's own map (the naming screen leaves it at garbage).

Every place, exit and member line is the game's state; nothing is inferred.

## Addresses (work RAM is `$7E0000`; `$7F` follows it)

| Address | Meaning | Evidence |
|---|---|---|
| `$0100` | location id, low 9 bits | three emulators; the scene table is keyed by it |
| `$0117` | bit 7 transfer pending (the exit latch), bit 6 naming screen | the ROM's exit path `C0/9CA1`/`9D24`; probes 26-37 |
| `$011F` | explore flag: 0 = the game has control | the field VM's `E3 00/01`, probe 7 |
| `$0197` | the lead's byte offset in the object tables | probes 16-18 (02 upstairs, 04 downstairs) |
| `$1800+off` / `$1880+off` | lead x / y, 8.8 fixed point (tile = >> 8) | probes 9, 43-55 |
| `$1D1E` / `$1D1F` | the room's width / height masks in tiles | the decomp's map-header staging; `3F/3F` in the house |
| `$0D13` | context; `1D` = name entry (the world map reuses the byte) | probes 1-2, 26-37 |
| `$2980`–`$2982` | party character ids, `80` empty | the Compendium; live `00 80 80`, then `00 01` |
| `$2600 + 0x50×id` | stat block: HP +3, max +5, MP +7, max +9, level +0x12 | live 70/65/75 at `$2603`/`$2653`/`$26A3` |
| `$2C53` | gold, 3 bytes | the decomp's recipe expect, live 400 |
| `$7F0057` bit 2 | the attract demo is running | the decomp (`sequence_table.md`); live trace below |
| ROM `$E5:0000` | exit table: 512 u16 pointers (bank-local), then 7-byte records | the decomp (`field.c`, `field_exit_scan_guard.md`); live |

### The exit record, read live

`x, y, size, dest-low, dest-high|facing, arrival-x, arrival-y`. `size` low 7 bits = length − 1,
bit 7 = vertical; the destination is `b3 | (b4 & 1) << 8`. Read through the SNES core's new ROM
window (below) on the owner's cartridge:

| Room | Record | Decoded |
|---|---|---|
| Crono's Room (002) | `17 0D 81 01 16 0C 06` | column 23, rows 13-14 → 001 Crono's Kitchen |
| Crono's Kitchen (001) | `0A 0D 01 F0 03 37 23` | columns 10-11, row 13 → 1F0 the Present world map |
| Crono's Kitchen (001) | `09 03 81 02 14 14 0C` | column 9, rows 3-4 → 002 Crono's Room |

These match, tile for tile, the trigger plane the earlier probes walked by hand (TODO, probes
23-25), and the doors Crono actually took.

## The SNES core's ROM window

`snes_read` served work RAM and save RAM only. It now also serves the cartridge ROM,
read-only, at `0xC00000 + offset` (`SNES_ROM_BASE`, `Core/snes_core.h`) — for a HiROM cartridge
like Chrono Trigger that is the CPU's own address, so the adapter reads `$E5:0000` as the
disassembly names it. Read directly from the loaded image (no bus side effects) and refused past
its end, like the other windows. This keeps game data out of the repository: the exits come from
the player's own cartridge at run time. The same window will serve the dialogue text and the
chest table later.

## The names

`Core/ct_scene_names.inc` is generated by `tools/gen-ct-scene-names.py` from
`third-party/ctviewer/data/snes_na_scenes.txt` (ctviewer, Dennis Meuwissen, MIT). 496 of the 512
ids are named; some are descriptive rather than in-game names ("Special Purpose Area"). The world
maps are spoken by era instead of their table names.

## Live verification, 2026-11-28

Harness: a scratch driver linking `Core/snes_core.cpp` and the real reader over the host build,
replaying the decomp project's pad-only recipe chain (`third-party/belthasar/tools/recipes/fx_a_*`)
from power-on, with every recipe's own `expect` checked:

- power-on → title → New Game → bedroom (002) → down to the kitchen (001): every expect matched
  (location, gold `90 01`, `$011F = 01`) on the first runs;
- the reader said "Crono's Room.", "Crono's Kitchen.", the naming screen line, and, in the bedroom,
  "To Crono's Kitchen: 1 tile left, 5 down. 1 of 1." — the stairs the recipe then takes;
- three defects found and fixed: the attract demo's scenes were announced ("Prison Catwalks",
  "Courtroom", …); on the naming screen the lead's position read as (114, 107), which Guide
  turned into directions; and at the title the party bytes hold the DEMO's party (Crono, Marle,
  Ayla at level 18, 800 HP), which Status read out — it now says "No game in progress." on the
  title, the load screen and during the demo;
- the attract gate, traced live: `$7F0057` went `00 → 04` at frame 2168 (the title, loc `1B1`)
  and back to `00` at frame 11236; across those ~9,000 frames of demo the reader said nothing.

⚠ **The replay harness is not frame-exact.** Mesen emulates on its own thread and `snes_frame`
waits for its frame counter to move, so how many emulated frames pass per call depends on the host
loop. Two uncapped runs matched every recipe expect through the kitchen; a later uncapped run with
more per-frame work, and a capped run, both diverged (the capped one never left the title). Treat
the replay as a way to reach states, verified by their expects, not as a frame-exact oracle. The
chain also drifts on the 1000 A.D. world map (Crono stops below Leene Square instead of entering
the fair) — the same drift the MCP harness saw.

## Text boxes (added 2026-11-28)

The field's text box is a state machine in the field's direct page `$0100` (the decomp's
`disasm/notes/textbox.md` and `text.md`, then read live here):

| Address | Meaning |
|---|---|
| `$0129` | the box machine: 0 none, 1-5 opening, 6 typing, 7 waiting for A, 8-C turning the page, D+ closing |
| `$012A` | the string's index in the scene's table |
| `$012B`-`$012D` | the scene's 24-bit string table (set by script op `B8`): u16 bank-local pointers |
| `$2C23 + 6 x id` | the character names the text prints (6 bytes, NUL-padded, the game's codes; Epoch at id 7) |
| `$0200` | the number a `{num}` code prints (1-3 bytes, consecutive for several) |
| ROM `0x1EFA00` | the 128-word dictionary (u16 pointers, each - `0xFA00` -> `[len][tokens]`) |

A string is decoded from the ROM through the core's ROM window: `00` ends; `01`/`02` + a literal;
`03` a wait; `05`-`0A` line breaks; `0B`/`0C` page breaks that wait for A and `09`/`0A` pages that
turn themselves; `0D`-`0F` numbers; `13`-`19`, `1A`, `20` names; `1B`-`1D` the party's slots;
`21`-`9F` dictionary words; `A0`-`F3` characters. The reader splits the string at the page breaks,
speaks page 0 when the box opens (`$0129` leaves 0), and each next page when the machine enters
state 8 — so speech keeps step with the box as the player presses A.

**Live (2026-11-28, the opening on the owner's cartridge):** the reader spoke the opening's lines
page by page — "Crono...", "Crono!", "Good morning, Crono!", then the mother's lines — every page
turn arriving as a state-8 entry, the names from the RAM buffer, the dictionary words decoded, and
the speaker as the game writes it ("MOM: ..."). The trace showed the scene's table at `$F7:0000`,
strings 05-09. (No dialogue is stored in this repository: the test uses strings of its own.)

⚠ The page turn runs through states 8-C (five frames). The reader counts a turn on entering that
range: LIVE, the replay host skipped frames and saw state 9 without 8, and a reader watching for 8
alone spoke an option from the wrong page.

### Choices

The decision box's input machine (the decomp's `textbox.md`, "`$0162` is the decision-box input
machine"):

| Address | Meaning |
|---|---|
| `$0162` | 0 none, 1 requested, 2 cursor live, 3 confirmed |
| `$0163` | the highlighted option's LINE on the page (retired to 4 after a confirm) |
| `$0164` / `$0165` | the first / last option line |
| `$0166` | the confirmed line (the script's result goes to `$7F0A80,X`) |

When the cursor goes live the reader queues the highlighted option behind the question ("Yes. 1 of
2."); each move is spoken at once, interrupting ("No. 2 of 2."); confirming says nothing. The ROM
arms the cursor only on the string's last page (`C0/2024` waits for `$0215 == 0`), so if the reader
is still on an earlier page when it arms — a missed page turn — it reads the last page first and
takes the option from it.

**Live (2026-11-28):** Marle's pendant question (string `0x29`, table `$FC:BA00`: a page, then the
question with two answers on lines 1-2) — the reader read the question, then "Yes. 1 of 2."; driven
Down, Up, Down, Up it said "No. 2 of 2.", "Yes. 1 of 2.", "No. 2 of 2.", "Yes. 1 of 2." at each press,
and nothing on the confirm. Her next question (`0x2B`, answers on lines 2-3) gave "Sure. 1 of 2.".
The same run's Guide in Leene Square named its exits "To Millennial Fair: 1 tile left, 8 down" and
"To Telepod Exhibit: 2 tiles left, 13 up" — the plaza's exits the earlier probes mapped.

### Names inside text (added 2026-11-28)

Read the way the ROM's text engine reads them (its control table at `C2/5903`), from the ROM's
own name tables — 11-byte records in the menu font (letters as in dialogue, `FF` a space, `EF` the
pad, `73`-`7C` digits, icons below `A0` not spoken):

| Code | Handler | Prints |
|---|---|---|
| `1F` {item} | `C2/5B9B` | the item whose id is the low byte of script local 0 (`$7F0200`), from `$CC:0B5E + id x 11`, skipping the record's icon byte, up to the first pad |
| `12 00` | `C2/5A8E` | a technique: the id is the next byte at the number cursor (`$0200`, shared with `{num}`), from `$CC:15C4 + id x 11`, an icon `2F` skipped, up to the first pad |
| `12 01` | `C2/5AD0` | an enemy, the same cursor, from `$CC:6500 + id x 11`, all 11 bytes (trailing pads not spoken) |
| `12 08+` | `C2/5A58` | a dictionary entry by a computed index; not read (no name is invented) |

**Checked against the owner's ROM:** every item, technique and enemy record, decoded through the
reader's own text path, against the decomp's `assets/text.py` decoder: 630 records, the same names
("Wood Sword", "Cyclone", "Reptite", ...) except where the ROM itself stops early — two technique
records carry a pad before a trailing "2" ("Ice Sword" `EF` "2"), which the ROM's length helper
(`C2/5D34`) stops at, so dialogue prints "Ice Sword"; and item ids past the item table's 242 records
(which run into the technique table, as the ROM's own arithmetic does). No dialogue box naming an
item was reached live yet: the replay chain's boxes (the opening to Marle's naming) have none.

## Routes (added 2026-11-28)

Guide now speaks a walking route to the selected exit in counted legs — "To Crono's Kitchen: 4
tiles left, 3 down, then 3 down-right. 1 of 1." — following `docs/design/navigation-prior-art.md`
(buu420's Foresight, ideas only): the heading is part of the search state so that among the
shortest routes the one with the fewest turns wins (cost = steps x 256 + turns), and a long route
says its first three legs and how many more.

The graph is the room's own collision data, read from work RAM at `(y << 8) | x` (the decomp's
`collision.md`, §6):

| Plane | Meaning |
|---|---|
| `$7E30C0` | shape byte: shape = `b0 >> 2`; 0 open, 1 solid, 2-`0x17` slopes (the stairs), `0x18`/`0x19` half walls, `0x1A`-`0x1E` corners and the conveyor |
| `$7E7040` | height byte: the walk tail's plane `b2 & 3` (`& 4` = ignore height), the solid tail's `(b2 & 0x18) >> 3` (`& 0x20`) |
| `$7E70C0` | treasure plane: bit 7 clear = a chest, solid (`C0/9AA1`) |
| `$7E0155` | the player's height plane |

A step onto a tile is allowed when the ROM's height gate (`C0/9C37`) lets the player's plane onto
it, and the player's plane becomes the tile's. Four rules came from walking live:

1. **Part tiles need both parts open.** A slope is part walk tail and part solid tail (the
   slope tables at `C0/9BF5`). The stairs are a band of them; only the diagonal of tiles whose
   BOTH tails pass the gate is walked. Pressing into a half-open one (the kitchen stairs' foot,
   height `0x81`) stopped Crono dead, and passing one slid him out of the route's column.
2. **The stairs are diagonal.** Pressing up on the kitchen stairs carried Crono up-left, and right
   on the bedroom stairs down-right. So a route may step diagonally where a stair tile is (and
   nowhere else), and says it: "3 down-right".
3. **Half walls are not crossed.** `0x19` is solid by the sub-tile Y (`C0/9B86`), so it is not
   crossed up-down; `0x18` not left-right. The bedroom's stair railing is a row of `0x19`, and the
   first route walked down through it and stopped.
4. **A door is walked through.** The front door's exit fires when Crono keeps walking past the
   tile's centre, not on arrival there; the notes tell the player to keep walking.

**Live (2026-11-28), each walked leg by leg as spoken, by a scratch walker holding the leg's
direction until the lead reached its tile:**

| From | Spoken | Result |
|---|---|---|
| Crono's Room (24,8) | "4 tiles left, 3 down, then 3 down-right" | arrived (23,14); "Crono's Kitchen." |
| Crono's Kitchen (13,7) | "1 tile up, 1 left, then 3 up-left" | arrived (9,3); "Crono's Room." |
| Crono's Kitchen (13,7) | "2 tiles left, then 6 down" | at the door (11,13); one more step down: the Present world map |

### The walker's probes (revised 2026-11-29)

The first route rule ("a part tile is used only when both its parts are open") came from the house's
stairs, and in caves it was far too strict: in Algetty five of six exits, and Mt. Woe's chain, said
"no walkable route found". The rule now follows the game's own code, disassembled from the
cartridge:

- **A tile's shape is decided per sub-tile point** (`C0/9AD3`): 0 walk, 1 solid; 2-`0x17` slopes by
  the ROM's tables at `C0:9BF5`/`9C0B`/`9C21` (`a = (x >> k) [^ FF] + add - (y >> 2)`, xor, walk when
  bit 7 is clear; the sub-tile bytes only); `0x18` solid in its left half, `0x19` its top half,
  `0x1A`-`0x1D` one quarter; `0x1E` (the climbing chains and ladders: a conveyor that carries the
  walker) and beyond walk. The point's part takes the walk or the solid tail's plane to the height
  gate.
- **A cardinal step is the walker's own probes** (`C0/8A6D`'s handlers): it stands at X fraction
  `0x80` with its feet at Y fraction `0xFF`; up or down it probes `0x70` either side of X, `0x70` ahead
  of the feet going up; left or right one point `0x70` ahead of X, `0x40` above the feet. The sweep
  samples those across the tile walked; the step's plane is the arrival point's (`0x80`, `0xBF`).
- **A diagonal** stays the stairs' rule, but must **land** on a stair tile: LIVE in Algetty a
  diagonal off a corner slope (`0x0C`) onto the floor did not move.

**Live (2026-11-29), each followed from the reader's own turn lines:** the three house routes
again, unchanged; in Algetty, the Commoner Grotto (11 legs, up two ladders and one stair diagonal)
and the Beast's Nest; from the fair's entrance, Leene Square. A centre-point-only first try had
allowed a route to the Algetty Inn that stopped two tiles up; the probes refuse it.

⚠ Still unreached: Mt. Woe's Summit from the Upper Eastern Face (its chain to the summit starts in
an eastern area this room does not join), several Algetty rooms (the Inn, the Elder's Grotto, the
Shop, the Entrance), and Bekkler's Lab from the fair's entrance (the crowd?). Each says "no walkable
route found" or goes off the route; none has been walked by hand yet.

**Following the route.** Guide speaks the whole route once; as the player walks it, each turn
says what is left from there ("3 tiles down, then 3 down-right."), the prior art's "only the new
leg at each turn". Reaching the end of a later leg (a corner cut) moves on to it; straying more
than a tile from the leg being walked says "Off the route." and stops following (Guide plans a new
one); arriving says nothing more (the exit, or the world map's "A enters", says the rest); a new
room or map, or Guide again, ends it; nothing is said while a text box is up or the game has
control. **Live:** down the bedroom stairs the reader said "3 tiles down, then 3 down-right." and
"3 tiles down-right." at the two turns; to Leene Square on the world map, "6 steps up, 2 right,
then 1 up.", "2 steps right, then 1 up.", "1 step up." and then "Leene Square. A enters."; walking
up instead of left in the kitchen, "Off the route."

**People** are in the graph too, by the ROM's own actor check `C0/9923` (disassembled from the
cartridge): it walks the slots from `$7F2000 x 2` down to 2, skipping a slot not on screen (`$0F00`
= 0), inactive (`$1100` bit 7) or in the party (`$0197`/`$0199`/`$019B`); a slot with `$1B01` bit 0
blocks the player within `0xE0` of the point stepped to, on both axes. The route avoids every tile
whose centre a solid person blocks. People move, so when only people block the way the route
through them is given with ", but someone is in the way". **Live:** in the kitchen save Mom stood
at (11,11), on the door's column; Guide said "1 tile left, 5 down, 1 left, then 1 down", which,
walked, went round her and out the door. Forty frames later she had moved, and Guide gave the
straight "2 tiles left, then 6 down".

No route found says the straight offset with "no walkable route found", and logs the case.

## Footsteps and wall bumps (added 2026-11-28)

Two sounds, through the cue snapshot (`CueSnapshot::footstep` / `wall_bump`, the hosts'
poll bits 32 and 64; the recipes are in `docs/design/cue-synth.md`):

- **A footstep per tile walked**, the unit the routes count in, so "4 tiles left" is four
  steps (the prior art's rule: guidance and footsteps share one unit). From the lead's own
  position, the larger axis per frame, so a stair's diagonal tile is one step; the fraction
  survives a pause; more than a tile in one frame is a jump and discards it; a new room or
  lead starts afresh. Only the player's own walking: nothing while the game has control
  (`$011F` = 0), a text box is up, on the naming screen or in the demo.
- **A wall bump** when the player pushes and does not move: the d-pad dispatch's intent
  (`$1D2C`/`$1D2D`) is set, the game's applied velocity (`$1D32`/`$1D33`) is zero, and the
  position holds — once when the push starts (two frames), then every 30 frames.

**Live (2026-11-28):** walking "4 tiles left" gave four steps; the kitchen's "1 tile up, 1
left, then 3 up-left" gave five. Held left against the bedroom wall: a bump at the push and
every half second after, and none elsewhere. The first version took any still frame with
intent for a wall: LIVE, a walk's first frames and its hitches hold the position still for a
few frames with the applied velocity still set; requiring it to be zero removed both.

## The world map (added 2026-11-28)

The overworld is its own engine (the decomp's `ow_camera.md`, M3-C the mover and M3-D location
entry, read again here on the owner's cartridge):

| Address | Meaning |
|---|---|
| `$0D84` / `$0D88` | the walker's position in pixels (the lead block `$0D70` + `$14`/`$18`); a 1536 x 1024 torus |
| `$7E5800` | the BG2 block grid, 96 blocks a row |
| `$7E7000` | per-block props, 2 bytes a block, a nibble per 8-pixel cell (high for an even column): bits 0-1 solid, bit 2 the entrance bit |
| `$7E7E00` | the entrance records, 7 bytes each (count `$1B38`): column \| `0x80` active, row (16-pixel cells), name id, destination (`& 0x1FF`), its tile |
| `$1B32` | the record the walker stands on, as a byte offset (LIVE: `001C` at Crono's house, record 4); `FFFF` none |
| `$027C` | 1 = the player has the walker (3 while a place is being entered) |
| `$00F8` | the walker's d-pad word: up `0800`, down `0400`, left `0200`, right `0100` (LIVE) |
| ROM `$06:F400` | the place names: 112 u16 pointers into the bank, the dialogue encoding ("Crono's house", "Truce Inn", "Leene Square") |

On foot the walker moves in 8-pixel steps, cardinal only. A position is walkable by the mover's own
test (`C2/39D5` + `C2/39C3`): the two cells above it, `(x/8 - 1, y/8 - 1)` and `(x/8, y/8 - 1)`,
both have props bits 0-1 clear. **Checked live:** walking left from Crono's house stopped at x =
368 and up there was refused, both where the test said.

What it does:

- **Where Am I** adds the nearest place ("World map: Present, 1000 A.D. Nearest: Crono's house."),
  or, standing on an entrance, "At Crono's house; A enters."
- **Arriving on an entrance** (the latch `$1B32`) says its name: "Truce Inn. A enters." Once per
  place, so a door's several cells do not repeat it.
- **Guide** cycles the places, nearest first, one per destination, with the walking route in
  8-pixel steps, the walker's unit: "To Leene Square: 4 steps left, 6 up, 2 right, then 1 up. 5 of
  32." The goal is the cell where the game takes A (both top nibbles' entrance bit). A place with no
  route on the map says the straight offset and "no walking route on the map; the way may go
  through another place": Guardia Castle, Heckran Cave and Melchior's Hut from Truce, which in the
  game are reached through Guardia Forest and over Zenan Bridge, not across the map.
- **Footsteps** are one per 8-pixel step there, and a **bump** is the d-pad word held without
  moving (four frames, past the walker's start-up), then every half second.

**Live (2026-11-28), from outside Crono's house, each walked as spoken and then A:**

| Spoken | Result |
|---|---|
| "To Truce Inn: 2 steps down, then 2 left" | "Truce Inn. A enters."; A: Truce Inn (Present) |
| "To Leene Square: 4 steps left, 6 up, 2 right, then 1 up" | "Leene Square. A enters."; A: Millennial Fair |
| "To Market: 1 step down, then 10 left" | "Market. A enters."; A: Truce Market (Present) |
| "To Guardia Forest: 9 steps left, 3 down, 11 left, then 4 up" | "Guardia Forest. A enters."; A: Guardia Forest (Present) |

The three routes' 51 steps sounded 51 footsteps, and no bump; held against the terrain east of the
house, a bump at the push and every half second.

### The ferry, and arriving on the world map (added 2026-11-29)

Paying at a ticket office sets `$7F01F0` bit 2 (Truce to Porre) or bit 3 (Porre to Truce); the
world load copies it to `$1BA7` (`C2/26D6`), and with either bit set the map is a crossing sailed
by script, with no walker and no entrances (the decomp's `ow_ferry.md`). The reader says "The ferry
to Porre." on arriving, and Where Am I and Guide say it during the crossing; no footsteps sound.

The world map's own arrival line was never spoken before this: the reader waited for the field's
transfer bit (`$0117` bit 7) to clear, and LIVE the world map keeps it set the whole time it is up.
On a world map the settle is now the only wait.

**Live (2026-11-29):** from outside Crono's house, Guide's route to the Ticket Office, followed leg
by leg by the scratch walker from the reader's own turn lines, then A; at the clerk (from (4,59),
facing up) "It's 10 G to Porre. Hop aboard? Yes. No.", "Yes. 1 of 2.", A; then "The ferry to
Porre." and, ~1,800 frames later, "Porre Ticket Office." Walking out of the Truce office now says
"World map: Present, 1000 A.D." on its own. `$1BA7` read `04` and `$027C` `00` on the crossing.

⚠ **The Epoch is not read.** It is far into the game and no save that far exists here, so nothing
about it could be measured; the vehicle records at `$7E8300`/`$7E8180` (counts `$1B39`/`$1B3A`)
stay unparsed until one does.

## Battles (added 2026-11-29)

A field battle runs inside its location (the decomp's `battle_menu_synthesis.md`, `battle_actionfx.md`,
`battle_atbmode.md`, `battle_item_slice.md`, `battle_multitarget_cursor.md`, read again live here):

| Address | Meaning |
|---|---|
| `$0117` bit 0 | a battle is running (op `D8` sets it; LIVE: `01` from the fight's start to its end) |
| `$AEFF` | the seats: character ids, `FF` empty |
| `$5E2D + seat x 0x80` | a member's battle block: +0 id, +3 HP, +5 max HP, +7 MP, +9 max MP (LIVE: Crono 70/70, Marle 65/65) |
| `$AF02 + slot` | the eight enemy slots' ids, `FF` gone (LIVE: Gato `92` in slot 3) |
| `$5FAD + slot x 0x80` | an enemy's block: +3 HP, +5 max HP (LIVE: Gato 76/76) |
| `$95D5` | the seat whose command menu is open; `FF` none, `80` out of battle (`00` from the boot's clear, then `FF`) |
| `$95DC` | its cursor row: 0 Attack, 1 Tech, 2 Item |
| `$95DB` | the list open: 1 techs, 2 items |
| `$9609` / `$A62D` | 1 while choosing a target / the target under the hand: 0-2 a seat, 3-10 an enemy slot + 3 (LIVE: `06` on Gato; `$960D` read `07`, not a combatant) |
| `$1580` | the battle's item list, 5-byte records (+0 id, +3 count); the cursor `$95E6` + `$95E5` |

The reader says the start ("Battle: Gato.", grouped: "2 Imp, Gato") once the boot has staged
(`$95D5` goes to `FF`); each member's turn with the row ("Crono's turn. Attack."), each cursor move,
"Tech list." / "Item list." and the highlighted item ("Tonic, 2."); the target under the hand with its
HP ("Gato, HP 76 of 76."); every HP change ("Crono, HP 61 of 70."), "Crono is down.", "Gato
defeated."; and "Battle over." Where Am I lists the foes and their HP; Status reads the battle's own HP;
Guide says "In battle."

**Live (2026-11-29), the Gato fight on the owner's cartridge** (the decomp's recipes from Marle's
join, every expect matched, then A to start the fight): "Battle: Gato.", "Crono's turn. Attack.",
Down/Down/Up/Up "Tech." "Item." "Tech." "Attack.", A: "Gato, HP 76 of 76.", "Marle's turn. Attack.",
then each hit ("Crono, HP 61 of 70.", "Gato, HP 60 of 76.", ...) to "Gato, HP 0 of 76.", "Gato
defeated.", "Battle over.", and Gato's own closing box. With two Tonics and a Heal put in the inventory
before the fight (a test fixture; the game built its own battle list from them): "Item list.",
"Tonic, 2.", "Heal, 1.", "Empty.", and on choosing Heal, "Crono, HP 70 of 70." then "Marle, HP 65 of
65." for its target.

**The tech list and the rewards (2026-11-29, from a save further in).** The tech list's highlighted
entry is resolved by the game (`C1/0D4D`) into `$9EE3`, its first byte the tech id (FF empty), a few
frames after each move; the reader says its name (`$CC:15C4`). The rewards are the fight's totals,
added as each foe dies (`battle_results_window.md`): experience `$B28C`, gold `$B2A5`, tech points
`$B2DB`, the drops at `$B2A7`; when the last foe falls the reader says them at once ("Victory: 648
experience, 18 tech points."). **Live:** a fight with three Gargoyles on Mt. Woe, from Fantasyanime's
SNES save #9 (slot 3): "Tech list.", "Cyclone.", "Slash.", "Lightning.", "Spincut.", "Lightning2.",
then "Victory: 648 experience, 18 tech points."

⚠ **Not read in battle yet:** who struck whom, and the level-up and tech-learned lines.

## The main menu (added 2026-11-29)

The menu is the C2 menu program, run with the field frozen (`menu_phase2.md`, `menu2_item_rest.md`):

| Address | Meaning |
|---|---|
| `$0A00` | `0x0601` while the menu is open (LIVE: the bytes `01 06`; the notes give them in memory order) |
| `$0067` | the screen: 0 the ribbon, then 1 Equip, 2 Item, 3 Tech, 4 Config, 5 Form, 6 Save (the ribbon's A sets option + 1) |
| `$0411` | the ribbon's option, 0-5 |
| `$0054` | the Item screen's one cursor: rows 0-9 the list (slot `$0416` + row, in `$2400`/`$2500`), `0x0A` Use/Move, `0x0B` Organize, `0x0C` up the member (`$0054 - $0DBB`) |

The reader says "Menu. Equip." on opening, each ribbon option, the screen opened ("Items."), and on
the Item screen the highlighted item and count ("Tonic, 2."), "Empty.", "Use or move.", "Organize.",
and the member an item would go to; then "Menu closed."

**Live:** X in Gato's exhibit: "Menu. Equip.", Right/Right/Left "Items." "Techs." "Items.", A
"Items." and "Pendant, 1.", Down "Tonic, 2.", "Empty.", B "Use or move.", B "Menu. Items." The
Items screen sets its cursor the frame after its screen id (LIVE: `$0054` still held the ribbon's
option for a frame), so the first read waits that frame.

**The Tech screen** (`menu2_tech_screen.md`): `$0054` `0x0B`-`0x0D` the character panel (the row
`$0419`), 0-7 the list; `$0F4C` the highlighted tech (FF none), its name and, for a single tech, its MP
(`$CC:253B` + id); `$7700` + id bit 6 = not learned. **Live** (the same save): "Crono.", "Marle.",
"Lucca.", then "Flame Toss, 1 MP.", "Hypno Wave, 1 MP.", "Fire, 2 MP." -- the game's own costs.

⚠ **Not read in the menu yet:** the Equip, Config, Form and Save screens' contents (their names only),
and item descriptions.

## Not yet read (the reader stays silent)

- Shops, chests, save points; in battle the tech list's entries and the results; in the menu
  the screens past Items.
- The Epoch and the other vehicles (`$7E8300`/`$7E8180`): no save that far to measure them on.
## Next

1. The world map's walkability on the other eras' maps: on the 2300 A.D. map (save #9 slot 1, outside
   Keeper's Dome) the step up that LIVE latched the dome reads as blocked, so every place there says no
   route. The block grid's row stride (96) and the 1536 x 1024 torus were measured on the 1000 A.D. map
   only. The walker's position is now the scanner's copy `$0283`/`$0285` (the lead block `$0D70` read 0
   on the 2300 A.D. map), and the nearest place is right there.
2. The Epoch (save #9 slot 1 stands outside Keeper's Dome; slots 2-3 are after it).
3. Menu: the Equip and Save screens.
4. The routes still unreached (Mt. Woe's summit, Algetty's upper rooms).
