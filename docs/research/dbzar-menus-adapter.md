# DBZ Another Road — the menu and character-select reader (adapter, 2026-12-22)

Status: **implemented in `Core/dbzar_adapter.cpp`**, host-tested (100 checks in
`scripts/dbzar-adapter-test.sh`), and the shipped logic was re-checked against the
running game through the PPSSPP debugger on every screen below.

This page records what was measured, how, and what is still open. It supersedes the
address claims in `dbzar-menu-routes.md` and `dbzar-submenus.md` (corrections below).

## The finding that unlocked everything: the state struct and its real cursor

The decompile (`FUN_000e1afc`, `FUN_000e312c`, `FUN_000e314c`, `FUN_000e316c`) puts the
whole menu engine behind ONE heap struct `S`. The "active menu holder" `H` that the old
reader located by signature is a field **inside** `S` at `+0x198`:

```
H = S + 0x198
H+0x00 = &menu descriptor table[menuId]     H+0x04 = menuId
```

That `(tableRow, menuId)` word pair is unique in a full 24 MiB RAM dump while a menu is
on screen, which is what makes `S` locatable per boot: scan for the pair, `S = H - 0x198`.
(In the decompile the holder's static address is a Ghidra artifact; it is really a field.)

Fields of `S` (offsets from the decompile accessors, then checked live):

```
S + 0x070   menuId        (1 main menu, 6 Options, 14 Assign Buttons, 15 Sound,
                           16 Save/Load, 18 Screen Display, 20 Connection Style,
                           ... — each verified live by entering the screen)
S + 0x994   item COUNT    (0..16; FUN_000e316c initialises exactly 0x10 slots)
S + 0x998   SELECTED INDEX — the real list cursor. Down moves it +1, up -1.
S + 0x214   item descriptors, stride 0x78; item i:
              +0x2a, +0x2c shorts  (layout ids)
              +0x2e short          index into the loaded #MSG container = the text
S + 0xA80   the loaded #MSG container: '!MSG', u16 count at +0x12, names ptr array
            at +0x14 (ASCII "MSG_MN_TOP_0" ...), UTF-16 text ptr array at +0x18
```

⛔ **Correction to the older docs:** the "+0x70 screen id / +0x74 selection" fields they
read were `H+0x70` and `H+0x74`, i.e. `S+0x208` and `S+0x20C` — unrelated memory. That is
why `+0x74` read 0 on the main menu and counted down in Options: it was never the
selection, and the real selection is `S+0x998`.

## What the reader speaks (and where every word comes from)

Item labels: the game's own #MSG description read from RAM for every screen, because the
game stores each item's description there (the same text the game prints under the list).
Two screens (the main menu and Options) draw their big labels from pre-rendered sprite
blocks — a full-RAM scan in both encodings finds no "Another Road"/"Arcade"/"Options"
string — so those two use the verified on-screen labels, keyed by `(menuId, index)`.

Wording (one line per event):

```
WhereAmI / Status   <Screen>, item N of M: <label>. <game description>
MenuNext / MenuPrev  Item N of M: <label>.
frame watch (change) <Screen>, item N of M: <label>.   (screen change)
                      Item N of M: <label>.             (cursor move)
NextEnemy            <Screen>, M items.  then "1. <label>" ... one line each
zero-item screen     <Screen>.
unknown menuId       Menu N, item N of M: <label>.  (never a guessed screen name)
no item text         Menu N, item N of M: Item N.
```

Change detection is `(menuId, count, sel)`; first sighting announces, a repeat of the same
state is silent, leaving the menu resets the watch, re-entering announces again.

### Screens verified live this pass (entered by hand through the PPSSPP debugger)

```
menuId  screen            items  item text ids / notes
 1      Main menu          7      MSG_MN_TOP_0..6
 2      Arcade             3      MSG_MN_AC_0..2
 3      Z Trial            3      MSG_MN_ZT_0, _1, _3
 4      Network Battle     0      connection screen, no list
 5      Profile Card       5      MSG_MN_PC_0..4
 6      Options            6      MSG_MN_OPT_0..3, _6, LOC_01 (display order confirmed)
14      Assign Buttons     8      no #MSG text (ids -1) — speaks position only
15      Sound              3      MSG_MN_OPT_SL_14..16
16      Save/Load          5      MSG_MN_OPT_SL_0..4
18      Screen Display     3      MSG_MN_OPT_SL_6, _7, _5
20      Connection Style   6      MSG_MN_OPT_SL_9..13, last row no text
```

`menuId` values 7..13, 17, 19, 21..23 are mapped in the decompiled descriptor table
(their handlers' item text ids: 7/8 course lists `MSG_MN_ZT_TA_*`, 21 Options sub-list
`MSG_MN_OPT_SL_18..`/`OPT_5`) but were NOT entered by hand in this pass, so the reader
names them "Menu N" and still speaks their item descriptions (the game's own text).

Live drive output (port of the shipped logic run against the live debugger,
`live_reader.py` + `drive_live.py`, 2026-12-22):

```
Main menu, item 1 of 7: Another Road. An original story that takes place after "Trunks Another Story."
Main menu, item 2 of 7: Arcade. In this mode, you fight CPU opponents one after the other at the World Tournament.
Main menu, item 3 of 7: Z Trial. Participate in battles with various conditions and test your limits.
Options, item 1 of 6: Assign Buttons. Change controls in a battle as desired.
Sound, item 3 of 3: Return volume to default settings.
Profile Card, item 1 of 5: Buy materials for creating Profile Cards.
Select Characters, item 1 of 16: Goku.
Select Characters, item 4 of 16: Future Gohan.
```

(see the drive log in the kanban comment for the full run.)

## Character select

The engine struct `S` is FREED on character select (it reads garbage). The reader uses
the screen's own cursor:

```
"PLAYER\0\0COM\0" starts 0x10 before the cursor word; cursor = roster name-table id
display order ids: 0,1,2,18,3,4,23,5,6,7,8,9,19,10,11,12   (16 selectable)
24 = Random (measured in this build; -1 also treated as Random)
roster names: UTF-16 pointers at 0x08A243F0 (build-static); some end "®" — skipped
```

Live-verified sequence: 0 → 1 → 2 → 18 → 3, back 18 → 2 → 1 → 0, up again → 24 (Random)
→ 12 (Broly). The reader says
`Select Characters, item N of 16: <name>.` / `Select Characters: Random.`

⛔ **The anchor lingers.** On Game Settings and the training pause menu the same anchor
still sits in RAM with a stale id and zeroed tail words. The phase word at `cursor-0x20`
is a MODE (0 player, 1 partner, 2 Team Edit, 3 Game Settings); see the second-pass section
below — the gate was corrected to refuse phase 3 and to speak phase 2 as Team Edit.

## Honest negatives (what was searched and what is still unknown)

- **Pause menus do NOT use the engine menu struct `S`.** Checked live on the Training
  pause menu (Continue / COM Action / COM Level / Def. Ki Blast Wv / Counterattack /
  Break-fall / Display / Assign buttons): no holder pair anywhere in a full RAM dump, and
  the lingering character-select anchor has phase 3. Field pause and battle pause were
  not reached; the Training pause is the evidence for "pause menus are not `S`".
- **Game Settings** (Training pre-fight: STAGE / Rounds / Time Limit) also has no `S`;
  the reader correctly stays silent there (it is not in this card's scope).
- **Chapter Select**: not reached this pass. Existing record stands
  (`dbzar-chapter-select-map.md`): it is a 32-node graph with no list cursor; the chapter
  index `0x089B51D5` is readable only once a chapter is entered.
- **Customise / Booster screen, Booster Shop, post-battle Booster pick, results/ranking**:
  NOT reached live (they sit deep in Another Road / after battles). They will read through
  `S` automatically IF they are engine menus (menu rows 7..13, 17, 19, 21..23 are dynamic
  screens in the descriptor table that look shop/list-like); if they are not, the reader
  refuses (no `S`, no anchor). Unverified either way — stated as open, not claimed.
- **Toggle rows** (Options "Voice Select", Screen Display rows, Connection Style rows):
  the reader speaks the row, but cannot read the current *value*: the option texts are
  not in the loaded #MSG container and the value index is not located.

## Host tests (synthetic RAM) — 100 checks, all passing

New cases cover: main menu naming/position/description, navigation echo, item list,
frame-watch first sighting / cursor move / no-repeat / leave-and-reenter, Options order,
unverified menuId as "Menu N", item with no text as "Item N", zero-item screen, four
validation refusals (holder missing, count 33 vs 16, menuId copy mismatch, row 24), field
wins over menu state, character select names/positions, Random (24 and -1), character
list, the phase-3 stale-anchor refusal (command and frame), garbage-tail text copy, and
the character frame watch.

Two gates are mutation-tested: raising `CS_PHASE_MAX` fails 2 checks; raising the count
bound fails the count gate while the 16-slot case still passes.

## What is left

- Reach Another Road's Customise / Shop / Booster / results screens and confirm whether
  they drive `S` (the reader already handles them if so — only their screen names and
  whether their item text ids are loaded is unknown).
- Locate pause-menu selection (Training pause verified as not `S`).
- Toggle-row values (see above).
- Chapter Select node selection.

---

# Second pass, same day: phases, partner select, Team Edit, Stage Select, remaining negatives

Everything below was measured live in PPSSPP and is implemented in `Core/dbzar_adapter.cpp`
(121 checks in `scripts/dbzar-adapter-test.sh`). `verify_live2.py` and `verify_partner.py`
re-run the shipped logic against the live debugger and print PASS/FAIL; both all-PASS.

## The anchor's phase word is a MODE, not a liveness flag

`R32(cursor - 0x20)` on the character-select screen (live, both Training and Another Road):

```
0   Select Characters, choosing the PLAYER   id word = player roster id
1   Select Characters, choosing the PARTNER  id word = (partner id << 16) | player id
2   Team Edit                                id word = the character id (high half 0)
3   Game Settings                            anchor LINGERS with a stale id -> REFUSED
```

⛔ **The earlier `phase <= 2` gate was a plausible lie on Team Edit**: phase 2 has a VALID
anchor and cursor id, and the reader would have said "Select Characters, item 8 of 16:
Future Trunks" while the game was on Team Edit. Caught live by reaching Team Edit in Another
Road. The gate is now: 0/1/2 accepted, 3+ refused; and each phase has its own wording:

```
phase 0  Select Characters, item N of 16: <name>.     (item echo: "Item N of 16: <name>.")
phase 1  Select Characters, partner: <p>. Player: <pl>.   (echo: "Partner: <p>.")
phase 2  Team Edit. <name>.                              (echo: "<name>.")
```

In Another Road one CROSS from phase 0 goes to Team Edit (phase 2); the partner-select
phase 1 is on the Training path (char select -> cross -> partner -> cross -> Game Settings).
Both paths verified live (`verify_live2.py`, `verify_partner.py`).

## Stage Select (Another Road's chapter map) — implemented

Decompile (`FUN_000328c4`, `FUN_000089d4`, `FUN_00031484`, `FUN_000314a8`, `FUN_00008590`,
`FUN_00032c10`) + live:

```
0x089B51D5  chapter index (0..6)
0x089B51D6  SELECTED NODE INDEX  — DAT_001b11d6, passed to the map renderer and to
                                    FUN_00007cc0 to centre the camera. Verified live: left
                                    from node 1 -> node 0; right/up/down gated by links.
0x089B4B18  pointer to the chapter records (runtime 0x09AC65C0), 0x140 bytes per chapter
record      node table: 32 entries x 10 bytes
              [0]  grid position, x<<4 | y
              [1]  flags (bit 2 = special marker drawn by FUN_00007f00)
              [2]  terminator: 0xFF after the last node (0..k-1 are real)
              [3]  kind / icon id (0x15 = battle stage, 0x00 START, 0x01/0x02/0x03 events)
              [4..6] links (left/up/down), [7..9] links (right); 0xFF = none
0x089B02A8  map-module pointer A } NONZERO on Stage Select, ZERO in the opening cutscene,
0x089B02B4  map-module pointer B } on character select and on Team Edit (diffed across two
                                   boots). Together with AR_MODE=1 and FieldIsLive()==false
                                   they are the map's liveness gate.
```

Live chapter 1 record = 5 nodes (0 `START` at (0,2) → 1 battle at (1,2) → 2 at (2,2)/
3 at (2,3) branch, 4 at (3,3)); chapter 2 record = 8 nodes; node [3] kinds as above.

Spoken lines:
```
WhereAmI/Status  Stage Select, chapter 1, node 1 of 5. Links: 2.
node move echo   Node 2 of 5. Links: 1, 3, 4.
Next Enemy       Chapter 1, 5 nodes.  then one line per node: "Node 2 links to 1, 3, 4."
```
The reader speaks chapter, node number and the node's structural links. It does NOT claim
availability/cleared state (the per-chapter availability table `chapter*0x4A + 0x99dae` is
an overlay-relative address not yet resolved at runtime; the decompile gates movement on
that table's bit 0 of the target and bit 1 of the current node, which is why right from the
fresh `START` node sometimes does nothing) and it does NOT name the node: node labels are
drawn as icons/portraits (the `START`/`NEXT` captions are sprites; no node name string is
in RAM at that screen). Both are recorded negatives, not guesses.

## Remaining negatives, with their scope

- **Pause menus.** The Training pause screen's widget was located live by an ordinal hunt:
  the highlighted row (which skips disabled rows: 0→1→3→4) is `R32(W + 0x10)` for a widget
  at `W = 0x08B44D20` in that session, with a row-pointer table at `W+0x30` and a code
  pointer at `W+0x2C`. Its labels are sprite blocks (no "Continue"/"COM Action" string in
  RAM in either encoding) and there is NO static pointer to the widget: a full-RAM pointer
  scan found only CPU-STACK slots (0x09FFF508, which holds different values on every
  screen — it is the stack, not a global). A reader located by ordinal shape would be a
  guess, so pause is NOT implemented; the training pause rows are known on screen
  (Continue, COM Action, COM Level, Def. Ki Blast Wv, Counterattack, Break-fall, Display,
  Assign buttons, +2 rows below the fold) and the struct layout is recorded here for
  whoever maps it properly.
- **Shop / Booster Shop / Profile Card children.** Profile Card rows 0..4 enter menuId
  9, 10, 11, 12, 13 (row 0 = the shop). The engine state `S` exists on those screens with
  `menuId` set but `count = 0`, and the `#MSG` container at `S+0xA80` is STALE (still the
  main-menu 80-message container). They are custom screens drawn by their own code.
  NAMING (done): the screen's own title is a sprite block, so the reader speaks the game's
  own Profile Card description of the opening row (MSG 36..40), verified live: menuId 9
  "Buy materials for creating Profile Cards.", 10 "Edit your profile card for network
  battles.", 11 "View your battle records.", 12 "View the results of your network
  battles.", 13 "View the profile cards of your friends and rivals." A UTF-16 scan of RAM
  on menuId 9 and 11 found no screen text beyond the static engine/save strings (no list
  rows in RAM), so their item CURSOR and values are still unmapped — recorded negative.
- **Customise / Team Edit boosters and partners.** The Team Edit VIEW is now recognized
  (phase 2) and its character named. Its booster grid / partner slots did not respond to
  d-pad/square/triangle in the anchor region (no RAM change seen); not mapped.
- **Post-battle results, Booster pick, ranking screens.** Not reached in this pass (the
  path requires clearing a stage battle). Unmapped; the engine-menu reader will cover them
  automatically if they use `S`.
- **Chapter switching on the map** (up/down changing `DAT_001b11d5` per `FUN_000325e8`) did
  not move live on the fresh profile; chapter index is read, chapter switching unverified.

## Live evidence (2026-12-22, second pass)

`verify_live2.py`:
```
PASS booted to main menu (reader found S)
map state: {"chapter": 0, "node": 0, "count": 5, "rec": 162293184} | Stage Select, chapter 1, node 1 of 5. Links: 2.
PASS Stage Select gate live, chapter 1 node 1 of 5, links 2
PASS opening cutscene is refused by the map gate
char select after 16 presses: {"phase": 0, "id": 23, "player": 23} | Select Characters, item 7 of 16: Future Trunks.
PASS character select phase 0 speaks the player
after down: {"phase": 0, "id": 5, "player": 5} | Item 8 of 16: Krillin.
PASS cursor move speaks the new character
team edit: {"phase": 2, "id": 23, "player": 23} | Team Edit. Future Trunks.
PASS Team Edit phase 2 speaks Team Edit and the character name
```

`verify_partner.py` (Training path):
```
training char select: {"phase": 0, "id": 0, "player": 0} | Select Characters, item 1 of 16: Goku.
PASS character select phase 0 (Training)
partner select: {"phase": 1, "id": 0, "player": 0} | Select Characters, partner: Goku. Player: Goku.
PASS partner select phase 1 names partner and player
partner down: {"phase": 1, "id": 1, "player": 0} | Partner: Teen Gohan.
PASS partner cursor move speaks the new partner
after cross (Game Settings?): null | None
PASS Game Settings (phase 3) is refused by the char-select gate
```

Mutations (all caught, restored): `CS_PHASE_MAX 2→3` fails 2 checks; dropping map pointer B
fails 1; `node >= k → >` fails 1; disabling the partner branch fails 3.


## Third update: Profile Card child names verified live

`live_reader` + the running emulator (Profile Card menuId 5):
```
Profile Card, item 1 of 5: Buy materials for creating Profile Cards.
row 2 -> menuId 11: View your battle records.
row 0 -> menuId 9:  Buy materials for creating Profile Cards.
```
Host suite now 123 checks (`scripts/dbzar-adapter-test.sh`). Team Edit's own screen
(phase 2) is animated background at ~50k changed words with NO input, so a full-RAM diff
cannot isolate its booster cursor; its booster grid/partners remain mapped-open in
continuation card t_ad872ad9.
