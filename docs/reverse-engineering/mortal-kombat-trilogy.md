# Mortal Kombat Trilogy (PlayStation, USA, SLUS-00330)

Reader: `Core/mkt_adapter.cpp`, map: `Core/mkt_adapter.h` (the shipped map is the table below).
Host test: `Core/mkt_adapter_test.cpp` (`scripts/mkt-adapter-test.sh`). Measured 2026-11-24 and 25
on the owner's own copy of the disc, run headless in the repo's PCSX ReARMed core with
`tools/ps1-map-harness.cpp`. The disc and BIOS were read from where they live and never copied
into the repo.

## How it was measured

`scripts/ps1-map-harness.sh DISC.cue BIOSDIR OUTDIR SCRIPT` boots the disc, plays a script of pad
presses (`tap`, `hold`, `run`), and writes named 2 MiB RAM images (`dump`), screenshots (`shot`),
and whole-machine states (`save`/`load`). `tools/ps1-ramdiff.py` and a few throwaway scripts then
diffed the images. The method for every address was the same:

1. put the game in a known state a few times (cursor on each item, a hit taken, a round lost);
2. find the addresses whose value follows the state, in the images from those states;
3. confirm the survivor in *other* images (a different fighter, another arena, other menus) and
   against the screenshot taken at the same frame;
4. only then put it in the map.

The harness can also attach the real reader to the live RAM (`adapter on`, `cmd where`, `cue`) and
print everything it says with its frame number. That run, through the title screen, main menu,
character select, a whole fight (round start, hits, three milestones, a lost round, round 2) and
the pause, is what the speech list below was checked against. The HLE BIOS was used (the core
found no BIOS in the folder it was given, and the game boots on it).

All addresses are KSEG0 (`0x80......`), little-endian. "N states" counts the saved RAM images the
address was checked in.

## The shipped map

| Field | Address | Value | Confirmed |
| --- | --- | --- | --- |
| screen id, byte A | `0x800283BC` | main menu 2, options hub 1, Game Konfigure 11 (and Choose your destiny), character select 33, continue 0. In a fight it is **not** a screen: 29, 7, 1 and 2 were all seen (see below) | 30+ states, six screens |
| screen id, byte B | `0x80028408` | 2, 4, 11, 5, 29, 0 (same order) | same states |
| main menu cursor | `0x80032662` | 0 Mortal Kombat, 1 2 on 2, 2 8 Player, 3 Options | 7 states; stays on 3 after you leave through Options, so it is only read on screen 2 |
| options hub cursor | `0x80033638` | 0 Game, 1 Kontrol, 3 Sound and Music, 4 Exit (the "?" icon is skipped when moving, so 2 was never seen) | 9 states. `0x800334C6` and `0x800334CA` held the same values |
| Game Konfigure row | `0x80033676` | 0 to 6 seen, rows in screen order | 7 states, the only match. Row 11 (Exit) is inferred from the row count |
| difficulty | `0x800324A4` | 0 very easy, 1 easy, 2 medium, 3 hard, 4 very hard | followed the setting in 5 states; the reader was run through easy, very easy and the wrap to very hard (left from very easy) |
| character select slot | `0x80033ACE` | 0 to 29 seen | 30+ states |
| slot to fighter table | `0x800FA8D6` | 32 halfwords: 23, 29, 8, 1, 28, 26, 0, 18, 4, 22, 19, 2, 7, 13, 16, 11, 9, 14, 3, 6, 20, 21, 5, 10, 32, 25, 24, 30, 31, 15, 12, 17 | found by searching RAM for the slot to fighter pairs measured below; 14 slots |
| fight flag | `0x80032478` | 1 in every fight image (inc. between rounds and paused) **and on the ladder between two fights of a climb**; 0 on every menu, select, the ladder before the first fight, loading and continue image | 113 fight images, plus a whole climb (2026-12-01) |
| P1 / P2 fighter id | `0x80032198` / `0x80032310` | 0 Kano, 1 Sonya, 2 Jax, 3 Nightwolf, 4 Sub-Zero, 5 Stryker, 6 Sindel, 7 Sektor, 8 Cyrax, 9 Kung Lao, 10 Kabal, 11 Sheeva, 12 Shang Tsung, 13 Liu Kang, 14 Smoke (the cyborg), 15 Kitana, 16 Jade, 17 Mileena, 18 Scorpion, 19 Reptile, 20 Ermac, 21 Sub-Zero (the classic one), 22 Smoke (the human), 23 Noob Saibot, 26 Rain, 28 Rayden, 29 Baraka, 31 Johnny Cage | each id read off the on-screen health bar name in a fight (17 fighters); 22 by picking his select slot and doing his own finishers. Not seen: 24, 25, 27, 30, 32 |
| P1 / P2 health | `0x8003219E` / `0x80032316` | halfword, full = 166 (`0xA6`), 0 = empty | hits, KOs and the refill, two fights, two characters. Matches the published GameShark codes for the v1.0 pressing |
| round timer | `0x80031EB4` (tens), `0x80031EB6` (ones) | halfwords, each 0 to 9 | found by dumping RAM every frame for 75 frames and keeping addresses that change by one exactly at the screen's ticks (33 frames apart): the ones digit went 8, 7, 6. Then the tens digit sat just before it. Matched the on-screen timer in 17 images (96, 84, 72, 60 in round 1; 85 in round 2) |
| P1 / P2 round wins | `0x800321A4` / `0x8003231C` | word | P2's went 0, 1, 2, 0 over a whole lost match. P1's went 0 to 1 when the foe was knocked out, in a saved state whose foe health was patched to 3 (the reader then said "You win the round. 1 to 0."), and a state with P1 wins patched to 1 gave "You win the match." on the next KO |
| pause menu highlight | `0x801FFFCC` | word, 0x801 = Continue, 0x800 = Quit, anything else = the menu is not open | a STACK slot of the game's pause loop, found by decompiling that loop in Ghidra and then searching the stack for its 0x801/0x800 values in 3 pause-menu states; 0 while paused with no menu, cleared when the menu closes. Only read while the pause flag is up |
| quit confirm highlight | `0x801FFFC8` | word, 0x801 = No, 0x800 = Yes | another stack slot, 3 states (No, Yes, No) |
| P1 / P2 object pointer | `0x8003218C` / `0x80032304` | pointer into main RAM | the two fighter objects swap slots between fights (`0x800293E8` and `0x8002939C`), so positions are read through these. Seen both ways round |
| x position | object + `0x12` | signed halfword, whole units (the high half of a 16.16 fixed-point word at +0x10) | followed the fighter in 113 images against screenshots. Larger x is further right |
| arena gap | | near 20, far 250 | smallest gap seen 13, median 130, largest 247 |
| pause flag | `0x800327A4` | 1 while paused | 12 states, 0 in 30+ others |
| ladder cursor | `0x80033634` | word. On Choose your destiny: 0 Novice, 1 Warrior, 2 Master, 3 Champion (right stops at Champion, no wrap). Once a tower is picked the same word holds 16, then 42, during the climb | 6 states against the screen, the only match; the climb values in a frame trace (2026-12-01) |
| finishing move kind | `0x8003253C` | byte: 0 through a round; 1 fatality, 4 friendship, 5 babality, set on the very frame of the move's last press (other values, such as a brutality, animality or stage fatality, were not seen) | 35 fatalities, 18 friendships and 2 babalities done on the disc in the harness (2026-12-01); 0 through a Finish Him window that ran out with no move |
| P1 press records | `0x800321AC` (buttons), `0x80032200` (directions) | each a word (KSEG0 pointer just past the last entry) then up to 20 entries of (halfword frame, halfword code): 0 HP, 1 LP, 2 BL, 3 HK, 4 LK, 5 RN, 6 up, 7 down, 8 left, 9 right. A third record at `0x80032254` holds releases | read at all 35 fatalities: merging the two by frame and matching the end against each of the fighter's two fatality inputs picked the right one 35 times out of 35 |
| continue countdown | `0x80033634` | the same word on the continue screen: the digit the screen shows, 9 down to 0, about 96 frames a step. It is written about 50 frames after the screen's id pair settles | 12 states against the screen (9, 9, 9, 8, 8, 7, 7, 6, 6, 6, 5, 5), the only match; then a full count to 0 with the reader attached |

### Fighter names

Ids 0 to 20, 21, 23, 26, 28, 29 and 31 were each read off a health bar. So were two ids above the
table, as the first foe of a Warrior tower (2026-12-01): **35 RAYDEN** and **36 KANO** (the classic
Kano, in white). The WINS table below has no entry past 32, so 33, 34 and anything higher are
spoken as numbers until seen. The game's own
"`<NAME> WINS`" string table (`0x80013A68`) runs two entries behind the ids from 23 up (Noob Saibot
is its entry 21 but id 23), which gives the unseen ones: 24 Motaro, 25 Shao Kahn, 27 Chameleon,
30 Kintaro, 32 Goro. Those five are **inferred, not seen**. Id 22 is the human Smoke: his select
slot gives it, and his Teleport Decap, Explosive Possession and No Smoking Allowed all worked on
the disc (the cyborg Smoke, 14, has Armageddon, Smoke Bomb and Foghorn). Id 21 shows the name
SUB-ZERO on the bar, like id 4: it is the classic Sub-Zero, whose Ice Stalagmite and Snowman in a
Box worked as him.

### Other tables found in RAM (not used yet)

| What | Address |
| --- | --- |
| `<NAME> WINS` strings, then DRAW, FLAWLESS VICTORY, DOUBLE FLAWLESS | `0x80013A68` |
| arena names, `KOMBAT ZONE: ...`, 19 of them | `0x800FA992` |
| main menu words (MORTAL, KOMBAT, 2 ON 2, 8 PLAYER, OPTIONS) | `0x800F846A` |
| Game Konfigure labels and the value words (ON, OFF, ENABLED, ANYONE - LOAD ...) | `0x800F8C39` |
| pause menu words: PAUSED, CONTINUE, QUIT, QUIT GAME?, YES, NO | `0x8001037B` |
| round phase (byte) | `0x800324AA`: 0 fighting, 1 the round is over (winner's pose, and the whole ladder between fights), 3 the "FINISH HIM" window (about 250 frames), 2 after a finishing blow landed. Seen through a won and a lost match in frame traces (2026-12-01). The game's own announcer already says "Finish him", so the reader does not use it yet |

## A whole climb (2026-12-01)

Played headless from the title through character select, Choose your destiny, the climb, a won
match (the foe's health patched to 0 with the harness's `poke`), the ladder, a lost match and the
continue countdown to 0, with the reader attached. What that showed:

- **The screen id pair is not a screen in a fight.** It read 29/29 in the first measuring run's
  arena, 7/3 in The Bank, 1/27 on the ladder between fights, and **2/2 in the second fight** of
  the climb, which is the main menu's pair: the shipped reader said "Main menu. Mortal Kombat."
  in the middle of that fight. Fixed: while the fight flag is up the settled screen is the fight
  and no menu speaks.
- **The continue screen was only said after an arena whose pair happened to be 29/29**, because
  "came from a fight" was read from the pair. Fixed: the fight flag says a fight came first.
- **The ladder before the first fight** is the Konfigure pair (11/11) reached from character
  select; the reader now reads it as Choose your destiny. The foe's id (`0x80032310`) holds a
  stale value there and changes to the first opponent during the climb animation, before the
  LOADING card, so that change is "Next opponent".
- **Between two fights** the fight flag stays up, the round wins clear to 0, the phase byte reads
  1, and the foe's id changes to the next opponent while the ladder is shown; the bars refill at
  the next fight's start.
- **Character select:** the picking button is Circle in this harness's pad map (Cross did not
  pick). The "KOMBAT ZONE: THE BANK" line under the grid names the next arena; its index was not
  found (the arena-string table index, 3 for The Bank and 20 for The Portal, matched no stable
  address).

## Finishing moves (2026-12-01)

Each fighter's moves were done in the harness from a saved Finish Him state (P1 against Ermac or
Reptile), with `press` and `release` for held buttons, from several distances; the kind byte
above says whether a move landed, and a run of screenshots after it showed what happens. The
moves, their presses and the descriptions are in `Core/mkt_lore.h`. A move that never landed
keeps its name and gets no description, so the reader never describes what it has not seen.

**Seen on the disc (described):** Sonya (both fatalities), Jax (both), Nightwolf (Spirit Light,
Raiden Transformation), Sub-Zero unmasked (both), Stryker (both, Crossing Guard), Sindel (both,
Field Goal), Cyrax (both, The Charleston), Kung Lao (both, Go Fetch), Kabal (Head Inflate), Sheeva
(Nail Driver), Liu Kang (both, Shadow Puppet), Smoke cyborg (both, Foghorn), Scorpion (both, Skull
in the Box), Reptile (Snake in the Box), Ermac (Telekinetic Massacre, Magic Trick), classic Sub-Zero
(Ice Stalagmite, Snowman in a Box), Smoke human (all three), Noob Saibot (all three), Rain (all
three), Rayden (Kid Thunder), Baraka (all three), Johnny Cage (all three). Babality, from Scorpion
and from Kano.

**Not landed in the harness (name only):** everything of Kano, Sektor, Shang Tsung, Kitana, Jade and
Mileena; Reptile's two fatalities; Ermac's Decap Uppercut; classic Sub-Zero's Spine Rip; Rayden's
two fatalities (both need a long hold); Kabal's Heart Attack and Marshmallow; Sheeva's Skin Rip and
Spinning Plates; Nightwolf's Lightning Summon; the friendships of Sonya, Jax and the unmasked
Sub-Zero. Brutalities, animalities and stage fatalities were not tried. The bosses have none.

Harness notes: an up press makes the fighter jump unless Block is held through it; letting go of
Block and pressing Block with Run on the same frame drops the second press, so a frame or two
between them is needed.

## What the reader speaks

- **Main menu.** "Main menu. Mortal Kombat." then each box as the highlight moves.
- **Options.** "Options. Game Konfigure." then each icon.
- **Game Konfigure.** "Game Konfigure. Difficulty, Medium." then each row, and the difficulty again
  when it changes. Rows are only read after arriving from the options hub, because the "choose your
  destiny" ladder shows the same screen id.
- **Character select.** "Choose your fighter. Noob Saibot." and then each fighter as the cursor moves.
  Where Am I there adds a line on the highlighted fighter: "A ninja in solid black, like a shadow.
  Throws dark orbs and teleports." (so the two Smokes and two Sub-Zeros can be told apart).
- **Choose your destiny.** "Choose your destiny. Novice." and then each tower as the cursor moves
  (Warrior, Master, Champion). Once a tower is picked, "Next opponent: Kano." as the climb lands.
- **The ladder between fights.** "Next opponent: Sonya.", then "Round 1. Baraka versus Sonya." when
  the fight starts. Where Am I on that ladder says the next opponent, not the last fight's bars.
- **Fight.** "Round 1. Sub-Zero versus Sindel." at the start; a pitch-mapped beep on every hit (foe on
  the right, you on the left, MKU's pitch range), with "Your health 75 percent" and the other
  milestones at 75, 50, 25 and nearly gone; the closeness beacon (MKU's fight-proximity cue,
  silent while paused); "Foe on your left." when the foe crosses over; "Foe wins the round. 0 to 1.",
  "You win the round. 1 to 1.", "Jade wins the match."; "Round 2." after the refill; "Paused." and
  "Resumed."; the timer at 30, 10 and 5 seconds; a finishing move as it lands, "Fatality: Toasty!
  Scorpion pulls off his mask to show a skull and breathes fire, burning Ermac down to a
  skeleton.", "Friendship: Go Fetch. ...", "Babality: Ermac turns into a baby." (a fatality is
  named only when the presses clearly match one of the winner's two, and only for player 1;
  otherwise just "Fatality."); the pause menu ("Pause menu. Continue.", "Quit.", "Quit game? No.", "Quit game? Yes."); "Continue? Press start." after a lost match, then the countdown as it drops ("9.", "8." ... "0."), and Where Am I there says the seconds left.
- **Where Am I / Status / Menu state.** The screen and cursor, or in a fight the round, both
  health bars, where the foe is, and the time left. Dump writes the map state and a text scan to the reading log.

## Character voices in the stereo field

The game's sound engine (the Psy-Q SPU library, with `SPU:T/O [%s]` and a 24-voice allocator)
keys its fight voices with equal left and right volume: every fight key-on read 0x1F6A on both
sides. The SPU lets the two volume registers be set separately, so the reader sets them after
each key-on.

The speaker comes from the stack at the key-on. The core wraps PCSX ReARMed's SPU write
function, so it sees each key-on write (0x1F801D88 / 0x1F801D8A) with the game's CPU still
inside the sound request. The fighter object pointer is on that stack: measured across a fight
(Noob Saibot versus Reptile), player 1's sounds had 0x800293E8 on the stack and the foe's had
0x8002939C, matching the object pointers at 0x8003218C and 0x80032304. Announcer and stage
voices (sample starts 0x95DE and 0x75E8) had neither. The captured window is 32 words from
SP; the pointer sat at word 27 in every fighter voice measured, but the reader searches the
whole window for either current object pointer rather than relying on the index.

The reader leaves a voice alone unless one of the two fighter pointers is on its stack, so the
announcer and stage sounds keep the game's centre. A fighter voice is placed by the live
`x` gap: the foe's voice goes to the foe's side, at least 0.55 away from centre and growing to
1.0 across the arena, with its gain falling to 0.72 far away; player 1's own voice stays near
centre, 0.12 toward the foe. The pan is applied by attenuating the far side (`left = base *
(1 - pan)` for a pan to the right, `right = base * (1 + pan)` for a pan to the left). A tracked
voice is recomputed every other frame while it lasts (up to 4 seconds) so its side follows the
fighter across the screen; if the game rewrites the voice's volumes, tracking stops and the
game owns the voice again.

On the real disc the key-on observer, the stack pointers and the panned volumes were seen in
the harness's SPU dump (`adapter on` plus `spulog on`): foe voices changed from 0x1F6A/0x1F6A
to e.g. 0x02ED/0x18EA and followed the fighter, own voices to 0x1BA5/0x1F6A, and the announcer
and stage starts stayed at 0x1F6A/0x1F6A.

## Not confirmed

- **Ids 24, 25, 27, 30, 32** (names inferred).
- **The pause menu is read from two stack slots**, so it is only as steady as the game's call
  path while paused. It was checked in four runs of the real game (open, move, quit confirm,
  Continue, pause again). Select never closes it; Continue (Cross) does.
- **Game Konfigure values other than the difficulty.** Left, right, Cross, Circle, Triangle, Square, R1 and Start,
  tapped or held, did nothing visible on the other rows in the harness (Blood stayed ON through ten
  different presses), so their value addresses were never found. Those rows may not change from
  a plain pad in this build. Their words are in RAM (`0x800F8C39`); the settings block sits
  around `0x80032470` to `0x800324E0` (difficulty is at +0x34).
- **Hub icon 2 ("?")** was never reached by the cursor, so its index is a guess; it is called
  "Secret Konfigure", after a string in RAM.
- **The second player** (versus mode): the harness has only pad 1 (the core wrapper reads port 0
  only), so a second human and P2's character select cursor were never seen. A candidate is
  `0x80033BAE`, one 0xE0-byte process record after P1's slot at `0x80033ACE`; it holds 108 (not a
  slot) in every one-player select image, and writing a slot number there in a saved state
  showed no second cursor, so it is unconfirmed. The P2 fighter id, health, wins, and object are confirmed
  as the foe in a one-player fight.
- **Flawless and draw lines.** The strings exist (see tables). The announcer voices them itself.
- **Finishing moves by player 2**, and the kind byte's value for a brutality, animality or stage
  fatality (said as "Finishing move." until seen). Player 2's press records were not looked for.
- **Ids 33, 34 and above 36**, and whether 35 is a second Rayden or the same one under another id.
- **The arena** (Kombat Zone) index.
- **A second pressing.** The published v1.1 GameShark codes put P1 health at `0x80032146` and
  fighter ids at `0x800282E2`/`0x8002832E`. This disc is the v1.0 layout (health matched v1.0's
  `0x8003219E`). A v1.1 disc would read wrong values; the fight flag and health gate would likely
  fail closed (health above full is refused), but it has not been run.

## Using Ghidra on a RAM image

A RAM dump from the harness imports into Ghidra as a raw binary (`BinaryLoader`, language
`MIPS:LE:32:default`, base `0x80000000`). It has no entry points, so seed functions at every
`addiu sp,sp,-N`, then look for the code that builds an address (`lui` plus a low half). That
found the pause loop (it builds the "PAUSED" string address) and read its pad bits and its
cursor values, which led to the stack slots above. Two limits: the game's own code is only in
RAM while its overlay is loaded (menu code lives above `0x80100000` and only in a menu image),
and the decompiler mis-reads this game's calling convention, so the output is for orientation,
not for copying.

## Candidates for later

- The Game Konfigure value words and the 2P cursor. The method that found the timer (a dump per
  frame, keep the addresses that change on the screen's own tick) is the one to try on a menu
  image once a second pad is possible.
- Arena name on character select / the ladder (the table above).
- Winning streaks (the "WINS: 01" counter at the top left of a fight).
- The whole tower's list of opponents. No list of fighter ids in tower order was found in RAM
  (searched bytes, halfwords and words, strides 1 to 16, forwards and backwards, for the
  measured first two, Ermac then Mileena); the icons may be drawn from another table.
