# DBZ Another Road — the menu and character-select reader (adapter, 2026-12-22)

Status: **implemented in `Core/dbzar_adapter.cpp`**, host-tested (130 checks in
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
- **Toggle rows — RESOLVED 2026-12-24** (see `dbzar-budokai3-inspired.md`): the item
  descriptor's `+0x24` is the widget type (1 = two-value toggle), `+0x38` the value index
  and `+0x3C` the value count. Verified live: Options row 5 Voice Select (0 Japanese,
  1 English), Screen Display row 0 Gauge Display (0 Off, 1 On) and row 1 Display
  Priority (0 Front, 1 Behind), Connection Style row 0 Accept Battle (0 On, 1 Off).
  Left/right on a toggle row now speaks `<row>: <value>.` when the index changes. Sound
  volume sliders (type 4/5, 8 levels) are still unspoken.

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
- Toggle-row values are DONE (above); Sound volume sliders are still open.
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
              [1]  flags (bit 2 = special marker drawn by FUN_00007f00; bits 0/1 observed
                   as record flags, not used by the reader)
              [2]  terminator: 0xFF after the last node (0..k-1 are real)
              [3]  kind: special node (flags bit2) -> 0 START, 1 NEXT CHAPTER, 2 END
                   (labels read off the Stage Select screen); normal node -> roster
                   character id 0..23 (portrait drawn only when the node is available;
                   while locked the map draws the word BOSS instead); 24 (0x18) is a
                   separate non-roster sprite (0x9502168)
              [4..6] links (left/up/down), [7..9] links (right); 0xFF = none
0x089B02A8  map-module pointer A } NONZERO on Stage Select, ZERO in the opening cutscene,
0x089B02B4  map-module pointer B } on character select and on Team Edit (diffed across two
                                   boots). Together with AR_MODE=1 and FieldIsLive()==false
                                   they are the map's liveness gate.
0x08B1D8FE  per-chapter PROGRESS table (0x4A bytes per chapter; static 0x99dae in the
            relocated data segment whose runtime delta is 0x08A83B50, resolved from the
            live code of FUN_000314a8: lui s1,0x8a9; addiu s0,s1,-0x4670 = 0x08A8B990
            for static 0x7e40). Record: [0] saved node index, [1..9] other chapter state,
            +10 + node*2 = progress byte: bit0 AVAILABLE (icon lit/unlocked; targets must
            have it to be moved onto), bit1 CLEARED (clear marker; moving right/up/down
            off a node also requires it), byte+1 low nibble = clear-marker variant.
0x08B1D8FC  unlocked CHAPTER COUNT byte (static 0x99dac; 1 on a fresh save, used by
            FUN_000325e8 to clamp the chapter index). Read as a sanity check on the
            progress table: outside 1..7 the adapter treats the state as unknown.
```

Live chapter 1 record = 5 nodes (0 `START` at (0,2) → 1 battle at (1,2) → 2 at (2,2)/3 at (2,3) branch, 4 at (3,3)); chapter 2 record = 8 nodes.

Spoken lines:
```
WhereAmI/Status  Stage Select, chapter 1, node 1 of 5: Start. Links: 2.
                 Stage Select, chapter 1, node 2 of 5: Dabura. Available. Links: 1, 3, 4.
                 Stage Select, chapter 1, node 1 of 5: Start. Cleared. Links: 2.
                 Stage Select, chapter 1, node 2 of 5: Boss. Locked. Links: 1, 3, 4.
node move echo   Node 2 of 5: Dabura. Available. Links: 1, 3, 4.
Next Enemy       Chapter 1, 5 nodes.  then one line per node: "Node 1: Start. Cleared.
                 Links to 2." / "Node 2: Dabura. Available. Links to 1, 3, 4."
```

**Node names (third pass).** There is no node-name caption anywhere: full-screen captures of
Stage Select show only `Stage Select`, `Chapter 1`, `START`/`BOSS`/`NEXT CHAPTER`/`END` and
character portraits; a selected battle node shows its portrait and no name, condition or
prompt. The AFS message tables have no node-name family (only chapter/story/city/clear
strings), RAM at Stage Select holds only the banner and roster strings plus three
`MSG_FLDSEL_DLG` placeholder names, and the 10-byte node record has no message id. The name
the reader speaks comes from the game's own identifier: normal node `[3]` is the roster
character id whose portrait the map draws (live: node 2 kind 0x15 = 21 -> Dabura portrait,
roster table id 21 = "Dabura"), and special nodes are the three screen labels START/NEXT
CHAPTER/END. While a normal node is NOT available the map draws `BOSS` instead of the
portrait, so a locked node is spoken as "Boss" and never leaks the hidden opponent; kind 24
has its own sprite with no roster name and falls back to "Boss". (The `START`/`BOSS`/
`NEXT CHAPTER`/`END` words are sprite blocks, not strings in RAM — the names are spoken from
the node record and roster table, not OCR.)

**Availability / cleared (third pass).** The progress table was located through the live
relocated instruction rather than a RAM hunt: static overlay data 0x99dae becomes 0x08B1D8FE
(delta 0x08A83B50). Same address across a PPSSPP restart; live transitions:
- fresh save: every node state byte 0;
- press cross on START: node 0 becomes 0x01 (bit0 AVAILABLE);
- finish the chapter intro and return to the map: node 0 becomes 0x03 (bit0|bit1 CLEARED)
  and node 1 becomes 0x01; selection moves to node 1;
- circle back to Chapter Select: the selected node index is saved in record byte 0
  (`FUN_00032a0c`), and returns on re-entry;
- left from node 1 works even though node 1 has bit1 clear, because the left branch of
  `FUN_000089d4` checks only the target's bit0/bit1; right/up/down require the current
  node's bit1 and the target's bit0. The reader speaks `Available` (bit0), `Cleared` (bit1),
  `Locked` (neither, normal node and non-START special markers), and omits the state word
  for START on a fresh save because START is enterable with neither bit.

**Chapter switching (third pass, verified; not reachable on a fresh profile).**
`FUN_000325e8` is the `AR_MODE == 0` Chapter Select screen handler, not the map
(`AR_MODE == 1`): on the map, up/down move between nodes; on Chapter Select, down/up read
the held-pad variable `uRam00099cbc` (0x40 down, 0x10 up) and change `0x089B51D5`, clamping
to the byte at `0x08B1D8FC`. Live on the fresh profile that byte is 1, so down/down/up left
`0x089B51D5` at 0 — up/down cannot move because there is only one unlocked chapter.
The chapter table at `0x089B51D8` holds seven nonzero per-chapter ids then 0, matching the
seven valid chapter records (0..6; record 7 exists but the game's index range and table say
0..6, so `AR_CHAPTERS = 7` is right). The only chapter title the game draws is `Chapter N`
(sprite text, verified `Chapter 1` on both Chapter Select and Stage Select); the message
tables contain no proper chapter-name strings. Chapter switching with more than one unlocked
chapter is therefore reachable in code but was not exercised live (no progressed save); the
map reader already reads `0x089B51D5` and speaks the chapter number whenever it changes
while the map is live.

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
- **Chapter switching** is only on the Chapter Select (`AR_MODE == 0`) screen and is gated
  by the unlocked-chapter count at `0x08B1D8FC`; a fresh profile has count 1, so up/down
  cannot move `0x089B51D5` (live verified). With count > 1 it is reachable in code but
  unverified live (no progressed save); see the Stage Select section for the full scope.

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

## Fourth update: Stage Select names, availability/cleared, chapter-switching verdict

Host suite now **130 checks** (`scripts/dbzar-adapter-test.sh`). New checks cover the
locked-node "Boss/Locked" wording, available portrait name (Dabura), cleared START,
per-node state in the Next Enemy list, never naming a locked opponent even with the roster
loaded, NEXT CHAPTER and END marker labels, and the invalid-chapter-count fallback.

Live (`live_reader.py` updated to the shipped logic; PPSSPP, fresh boot):

```
fresh map:      Stage Select, chapter 1, node 1 of 5: Start. Links: 2.
after clearing: Stage Select, chapter 1, node 2 of 5: Dabura. Available. Links: 1, 3, 4.
left to START:  Stage Select, chapter 1, node 1 of 5: Start. Cleared. Links: 2.
back right:     Stage Select, chapter 1, node 2 of 5: Dabura. Available. Links: 1, 3, 4.
```

Re-checked after a PPSSPP restart: the progress table is still at 0x08B1D8FE and pressing
cross on START changes node 0's byte 0x00 -> 0x01 at that address. The fresh-save chapter
count byte at 0x08B1D8FC was 1, up/down on Chapter Select left the chapter at 0, and full
screenshots confirm the Chapter Select title is the sprite text "Chapter 1" with no proper
chapter names in the message tables. Details and the relocation derivation are in the
Stage Select section above.


---

# Third pass, same day: pause menus mapped (battle/training and Another Road field)

Pause screens do NOT use the engine menu struct `S` (checked live: the holder pair is absent).
They are two separate static state machines, both found by decompile and confirmed live.
Implemented in `Core/dbzar_adapter.cpp` and covered by the host suite (162 checks, 0 failed).

## Battle / training pause — static state `0x08B44D20`

- **Locator.** Static `0x0c11d0` + relocated data base `0x08A83B50` (the same relocation
  delta as `AR_PROGRESS_TABLE`), verified across PPSSPP restarts. It is not heap: the earlier
  "heap, per boot" guess was wrong; the only pointers to it are CPU-stack locals.
- **Struct fields read.**
  - `+0x00` task ptr `"[PAUSE] MAIN"`, `+0x04` task ptr `"[PAUSE] DRAW"` — content signature.
  - `+0x08` row-page descriptor ptr; `+0x0E` u16 phase (`1` = menu fully open; transitions
    0/2/3/4/5 are refused); `+0x10` u16 row cursor.
  - `+0x20` five u16 value indexes for rows 1..5 (training value pages only, modes 3 and 7).
- **Row page descriptor.** `+0x00` = pointer to 12-byte row entries `{label_id, action, arg}`,
  `+0x08` = row count. Two live pages were read:
  - battle pause (mode 1, Arcade live): `0x089BC39C`, 5 rows, labels `0,21,20,4,3`
    (Continue Battle / Assign buttons / Camera Angle / Check Command List / Main Menu).
  - training pause (mode 3, Training live): `0x089BC3EC`, 13 rows, labels
    `1,6,7,8,9,10,11,21,20,5,12,4,3`
    (Continue / COM Action / COM Level / Def. Ki Blast Wv / Counterattack / Break-fall /
    Display / Assign buttons / Camera Angle / Change Character / Reset Position /
    Check Command List / Main Menu).
  - Row 2 (COM Level) is skipped by the game's own cursor when COM Action value < 3
    (`FUN_000a2bd0`), so the cursor simply never lands on it in that state.
- **Labels are sprite blocks.** `FUN_0009f394` / `FUN_0009f204` draw row labels as pre-rendered
  sprite rects (`DAT_001b84d8 + label_id*6`); no label string exists in RAM in either encoding.
  The spoken label map is the on-screen text verified row by row. An unknown label id speaks
  `row N of M` and still speaks a readable value.
- **Values (training modes 3/7 only; battle mode 1 is plain).** Read from the struct word as
  above; Display (row 6) reads its index from static `0x08B24A80` (`0x0a0f30`). Value words are
  the verified on-screen sprite text:
  - COM Action: Do Nothing, Guard 1, Guard 2, Practice, Match
  - COM Level: Very Weak, Weak, Average, Strong, Very Strong, Z
  - Def. Ki Blast Wv: Do Nothing, Deflect, Deflect-Back
  - Counterattack: Off, On
  - Break-fall: Off, On
  - Display: Status & Command, Status, Command, No Display
- **Gate (fail-closed):** active flag `0x08B248F4` == 1, both task-name strings match,
  phase == 1, page/row pointers in RAM, count 1..32, cursor < count.

## Another Road field pause — static state `0x08A8A6C4`

A different module (`FUN_000204cc` / `FUN_0001ffe4`), not the battle pause widget.

- **Struct fields read.** `+0x00` i32 row cursor (0..2), `+0x04` i32 confirm cursor,
  `+0x08` panel width (`0x88` fully open), `+0x0C` height (`0x48`), `+0x18` state
  (`4` = 3-row pause active; `5/6` transitions; `7` = 2-row confirm prompt; `0` closed).
- **Rows (on-screen text):** Resume Game / Set Boosters / Return to Stage Select.
- **State 7 confirm prompt:** two rows with sprite labels not verified on screen, so it is
  spoken positionally as `Confirm, row N of 2` (no invented Yes/No wording).
- **Gate:** `FieldIsLive()` (AR_MODE plus the field live pointer), state == 4 with width
  `0x88` and height `0x48` and cursor 0..2, OR state == 7 with confirm cursor 0..1.
- The pause frame watch runs before the field logic, so the pause is announced while
  `FieldIsLive()` is true; when closed, field commands and city logic resume.

## Live evidence (2026-12-22, this pass)

Port of the shipped logic (`~/dbzmenu/live_pause_check.py`) run against the live debugger:

```
Training pause (Training battle, mode 3):
  Pause, row 1 of 13: Continue.
  Pause, row 2 of 13: COM Action. Do Nothing.
  Pause, row 2 of 13: COM Action. Match.        (after right x4)
  Pause, row 3 of 13: COM Level. Weak.          (enabled at Match)
  Pause, row 13 of 13: Main Menu.

Battle pause (Arcade, mode 1):
  Pause, row 1 of 5: Continue Battle.
  Pause, row 2 of 5: Assign buttons.
  Pause, row 5 of 5: Main Menu.

Field pause (Another Road field, state 4):
  Field pause, row 1 of 3: Resume Game.
  Field pause, row 2 of 3: Set Boosters.
  Field pause, row 3 of 3: Return to Stage Select.
```

All checks PASS. The field pause state address was identical before and after a PPSSPP restart.


---

# Fifth pass, same day: Team Edit, Customize, Booster Album, and Profile Card's children

All of the below is implemented in `Core/dbzar_adapter.cpp` and covered by the host suite
(**209 checks, 0 failed**, `scripts/dbzar-adapter-test.sh`). The live checks ran the shipped
logic ported to Python (`~/dbzmenu/live_verify_pc.py`, `live_verify_tb.py`,
`live_verify_album.py`) against the running PPSSPP debugger.

Address rule used throughout: the relocated data base is `0x08A83B50`; an ELF addend below
`0xDC218` is relative to it, a larger addend is relative to `0x08804000`. Every address below
was confirmed live, not taken from the decompile alone.

## The stale character-select anchor (a real bug fixed here)

After leaving Team Edit (cross on row 0 = Change Char), the anchor at `PLAYER\0\0COM\0` keeps
**phase 2** on Stage Select, the main menu and Profile Card — measured live. The old
`CharSelRead` accepted phase 2 with no other gate, so the reader would have said
"Team Edit. Future Trunks." over the main menu. Phase 2 is now gated on the Team Edit
module's own bytes:

```
0x08AB9E00 byte  1 while Team Edit or Customize is up, 0 otherwise (also 0 on Profile Card)
0x08AB9E01 byte  1 on the Customize booster grid
0x08AB9439 byte  1 while the Booster Album is up
```

## Team Edit / Customize / Booster Album (Another Road)

One module, static state:

```
0x08AB9E00 byte   module live (Team Edit or Customize)
0x08AB9E01 byte   Customize grid open
0x08AB9E03 byte   Team Edit row selector: 1 = row 0 (character), 0 = row 1 (OK)
0x08AB9F68/6C     Customize grid cursor: i32 column, row (0..2), both started at 1 (centre)
0x08AB9B2C        Customize grid slots: 9 x 0x4c, index col*3+row; +0 i32 booster id (-1 =
                  none); the decoded booster info follows at +4 (see FUN_00105288)
0x08ABA2F8 u32    lock mask: bit (row*3+col) set = slot LOCKED (padlock). Live 0x27 = bits
                  0,1,2,5 = the 4 padlocks on the screen (top row x3 + middle-right).
0x08AB9B24 ptr    booster definitions: u16 count at +2 (110 live), u32 entries at +4:
                    bits 0..10 points; 11..13 stat 0..7; 14..15 category
                    (0 Normal = 72, 1 Power Up = 20, 2 Ultimate = 18); 16..19 rank 1..9;
                    20..23 target; 24..31 flags. id 0 = stat0 Health rank1 1pt; id 27 =
                    stat3 Rush rank1; id 63 = stat7 Special ATK rank1.
0x08B22B10        SAVED per-character boosters: 24 chars x 0x12 bytes (9 u16); 0x8000 =
                  empty, else id = low 9 bits; index row*3+col (live char 23: all empty
                  but slot 4 = id 0)
0x08AB9439 byte   Booster Album live
0x08AB943A s16    album category 0..3 (3 = Booster Shop)
0x08AB943C        per-category blocks stride 0x206: u16 ids[256] at +0, count u16 at +0x200,
                  cursor u16 at +0x202, top u16 at +0x204
```

- **Team Edit** is the anchor's phase 2 screen. Its selectable rows are `Future Trunks` and
  `OK` (the nameplates on the left; confirmed by pixel-diff + vision: down moves the gold
  highlight from the name to OK and changes the prompt bar from Customize/Change Char to
  Confirm). D-pad up/down wraps a 2-row list. Triangle on row 0 opens Customize; cross on
  row 0 is Change Char; circle is Return to Stage Select (confirm dialog).
- **Customize** (triangle) draws the 3x3 booster grid; the centre slot is selected. Cross on
  a slot opens the **Booster Album** picker; square is Remove. The grid's first-time tutorial
  is a sequence of King Kai pages dismissed with cross.
- **Booster Album** has 4 category tabs (Normal Booster, Power Up Booster, Ultimate Booster,
  Booster Shop) cycled left/right and a list of owned boosters per category (`NO.%d` where
  the number is id+1). The `Booster Album` category names for 0 and 1 were confirmed on
  screen; 2 and 3 follow the same loaded string table and the code's `category == 3` shop
  path (not independently screen-read).

Spoken lines (live output):
```
Team Edit. Future Trunks. Row 1 of 2: Future Trunks.
Team Edit. Future Trunks. Row 2 of 2: OK.
Row 1 of 2: Future Trunks.   /   Row 2 of 2: OK.
Team Edit boosters. 5 of 9 slots unlocked, 1 booster set.
Row 1 column 1: locked. ... Row 2 column 2: Health up, 1 point. ... Row 3 column 3: empty.

Customize. Row 2, column 2: Health up, 1 point.
Customize. Row 2, column 3: locked.
Customize. Row 3, column 3: empty.

Booster Album. Normal Booster, item 1 of 3: NO.1, Health up, 1 point.
Booster Album. Normal Booster, item 2 of 3: NO.28, Rush up, 1 point.
Booster Album. Normal Booster, item 3 of 3: NO.64, Special ATK up, 1 point.
Booster Album. Power Up Booster. No boosters.
Booster Album. Booster Shop. Not tracked yet.
```
When the booster definition table or an id is unreadable the label falls back to the album's
own `Booster N` (id+1), never a guessed effect; an invalid lock mask (bits above 0x1FF) says
`Lock state unknown` and never claims locked/empty.

## Profile Card children — what is read, what is not

The engine menu `S` is live on each with `count = 0`; each has its own state:

- **menuId 9 Shop** — `*0x089ED8E0` -> 0x5064-byte state: tab at `+0x503C` (0..4), money at
  `+0x5048`; per-tab block stride `0x100C`: cursor at +0, count at `+0x1008`, items at +8
  stride 16 = `{u32 item_id, u32 price, ...}`. Tabs in cycle order: Stamp: S Size, Stamp: L
  Size, Title, Stamp: M Size, Sheet (Sheet is empty on a fresh save). Live: NO.1 1200,
  NO.17 1500; right -> Stamp: L Size NO.1 1000.
- **menuId 11 Battle Data** — tab at `0x08AB7D44` (0..3: Game Info, Another Road, Network
  Battle, Challenge). Game Info: play-time seconds at `0x08B1D8F8`, power level
  `0x08B1DFF8`, max power `0x08B1DFFC` (live 0:00:00, 10000, 10000). Another Road: u16
  battles, victories, consecutive wins, max consecutive at `0x08B1E000..0x08B1E006`, ratio
  = victories / battles. **Not read:** Success ratio on Game Info (computed by
  `FUN_0011e45c` from stats not isolated) and Current Title; tabs Network Battle and
  Challenge speak the tab name plus `Not tracked yet.`
- **menuId 12 Battle Log** — `*0x08AB7D4C` -> `{i32 selected, i32 top}`; 20 records at
  `0x08B1E010` stride 0x1E0. Name is 7 ASCII bytes at +0x10 (`NO DATA` when empty). Power
  level u32 at +0x1C8, wins u16 +0x1D8, losses u16 +0x1DA — offsets from `FUN_000dc9e4`;
  only the empty-record state was observable on a fresh save, so populated records are
  tested on synthetic RAM, not live. Cursor moves live (row 1 -> 2, `no data`).
- **menuId 13 Friend List** — `*0x08AB8024` -> `{i32 selected, i32 top}`; 20 records at
  `0x08B20590` stride 0x1E0, same 7-byte name at +0x10. Cursor moves live.
- **menuId 10 Profile Card editor** — a graphical editor (icon tabs, dropdowns, stamp tools);
  no list or cursor mapped. Keeps the screen-name-only behaviour (scoped negative).

Scoped negatives kept: Battle Data ratio/title; Battle Log/Friend List record fields on a
populated record (decomp offsets only); Booster Shop list; battle controls; Profile Card
editor.

## Host tests added this pass

47 new checks (209 total): Team Edit row 0 / row 1 / slot list / invalid-mask wording, the
stale phase-2 anchor refusal with the module gone and with the album flag set, Customize
cursor in range / locked / empty / list / frame-watch first sighting, move and no-repeat /
out-of-range refusal, Booster Album category / position / number / effect / echo / list /
unreadable-table fallback / Booster Shop refusal / frame-watch first sighting, move and
no-repeat, Shop item/price/money/tab/empty/echo/list/unreadable fallback, Battle Data both
readable tabs / refusal tabs / frame watch first sighting + tab change, Battle Log and
Friend List empty and populated rows, list-only-with-data, no-data message, frame watch
first sighting / move / no-repeat, and the unreadable-state fallback to the engine screen
name.

---

# Sixth pass, same day: Battle Data fields, Profile Card editor tabs, Booster Shop (decomp)

All of the below is implemented in `Core/dbzar_adapter.cpp` and covered by the host suite
(**230 checks, 0 failed**, `scripts/dbzar-adapter-test.sh`). Live checks used one PPSSPP
instance (a second PPSSPP instance — PPSSPPLive — can bind debugger port 12345 too and make
a screenshot show the wrong window; kill it or check the `(instance: N)` title suffix).

## Battle Data (menuId 11) — ratio, title, tabs 2 and 3

Decompile: `FUN_000db368` (Game Info), `FUN_000daec4` (Network Battle), `FUN_000dbd68`
(Challenge), `FUN_0011e45c` (Success ratio).

```
0x08B1DBB4/0x08B1DBB8  FUN_0011e45c counters (both 1 on a fresh save)
0x08B1D8FE +1 + i*0x4A 7 s8 chapter bytes added to both sides (all 0 fresh)
0x08A12B08             7 s8 weights, live 2,4,6,5,10,6,5 (base 14 -> 52)
0x08B44F18 -> modeptr  four mode tables: pointer at +0x10+i*4, u16 count at +2
0x08B1DBE4 + i*0x40  2-bit per game result bitmap (value 2 = win), 16 games per u32
ratio = (v3 - 3) / (v4 - 3) * 100, drawn "%3.1f%%"
0x08B1DB5A/5C          Network Battle u16 battles / victories, drawn "%3.2f%%"
0x08AB7D48             Challenge cleared count (0x341f8)
0x08B22FA0/A4/A6       Challenge time (frames at 60 fps), hits u16, damage u16
0x08B1DFE4             current title id (0 = none; the game creates no title widget)
0x08B44EDC -> +0xA8 -> +0x18  menu container's string table (UTF-16 pointers)
```

Live evidence (fresh save unless noted):
- Success ratio formula computed 0.0% (matches screen); patching `0x08B1DBB4` 1 -> 101
  made the formula 21.1% and the screen displayed **Success Ratio 21.1%**.
- Current Title: patching title id 0 -> 1 before entering Battle Data made `S+0x9A4`
  become a live widget (0x8c05700) and the table string at index 1 is `Elite Warrior`.
  With id 0 the row is not drawn; the reader says "No current title."
- Network Battle: patching battles 10 / victories 4 displayed **10**, **4**, **40.00%**.
- Challenge: patching cleared 2, time 3723, hits 12, damage 4567 displayed **2**,
  **00:01:02**, **12HIT**, **04567dmg**. Time is frames at 60 fps:
  `hours=(t/3600)/60, minutes=(t/3600)%60, seconds=(t/60)%60` (3723 -> 00:01:02).

## Profile Card editor (menuId 10)

```
0x08B44ED8 -> module; stage at +0x04
stage 1  icon-tab menu: tab 0x089BD8C8 (0..4), option 0x089BD8CC
         option counts live from 0x08AB71D0 + tab*0xC0 + 0xBC: 3,2,3,3,0
stage 5  Change Sheet: 0x08AB75A4 -> {i32 selected at +0, entries +8 stride 8,
         i32 count at +0x808} (live 1 sheet, selected 0)
stage 6  Background Color: 0x08AB7594 -> i32 channel 0..2 at +0, R/G/B i32 at +4/+8/+12
stage 2  Arrange Stamp, 3 Erase Stamp, 4 Edit Stamp, 7 Edit Comments (setup functions
         in the 0x1B9830 table: 0xCB7DC, 0xCA084, 0xCA30C, 0xC8228)
```

Live screenshots read the tab option labels:
- Tab 1 Stamps: Arrange Stamp / Erase Stamp / Edit Stamp
- Tab 2 Card Layout: Change Sheet / Background Color
- Tab 3 Comments: Edit Comments / Arrange Title / Delete Title
- Tab 4 Save/Load: Save / Load / Initialize
- Tab 5 Exit: no submenu (cursor does not move; count 0)

Live state checks: stage 1 with tab/option 0..4; Change Sheet stage 5 (list count 1);
Background Color stage 6 (128,128,128; Right incremented red 128->129, Down moved the
channel cursor 0->1). The stamp and text sub-screens keep the scoped refusal.

## Booster Shop (album category 3) — mapped from decomp, not live-verified

Source: `FUN_000fbcd4` (init), `FUN_000fc050` (build lists), `FUN_000fd120` (input),
`FUN_000fc74c/000fc920/000fcb84` (draw). Runtime base `0x35114 + 0x08A83B50 = 0x08AB8C64`
(0x634 bytes), cleared by `FUN_000fbc9c`.

```
+0x00   byte  exit flag (set to 1 by cross; album callback then clears the shop)
+0x04   3 blocks stride 0x208: u16 ids[256] at +0 (999 = empty sentinel appended to each
        category), i32 count at +0x200, s16 cursor at +0x204, s16 top at +0x206
+0x61C  i32 tab 0..2 (cycled left/right, wraps)
+0x620  i32 money in zenie
+0x630  i32 has-any-booster flag (FUN_000fc250)
Price: FUN_00102ab4 reads points from the booster table (value & 0x7FF); FUN_000fd120's
affordability check compares points * 100 with the money word, so price = points * 100.
```

The album's category-3 shop path was not reached live this pass (the Another Road route
reached Customize but the album did not open in the recorded run); the reader is wired
only when album category 3 is live and the shop state is populated (exit flag 0, tab 0..2,
count 1..257, cursor in range), so it falls back to the old refusal otherwise. Needs a
live confirmation of item ids, prices and the shop tab names.

## Remaining scoped negatives

- Battle Log / Friend List populated records: offsets remain from `FUN_000dc9e4`; a
  synthetic record plant in RAM did not complete a clean screenshot pass, so no new live
  claim. No natural save with records was available.
- Booster Album categories 2 (Ultimate Booster) and 3 (Booster Shop) names remain from the
  string-table order/code path; not independently screen-read live.
- Post-battle Booster pick / results / ranking screens: not reached (needs an Another Road
  battle win).

---

# Seventh pass, same day: Booster Shop, album category names, populated records live-verified

Shipped in `Core/dbzar_adapter.cpp`, covered by the host suite (**232 checks, 0 failed**;
`test-strength-check.py` PASS). All live checks ran in one PPSSPP instance (ULUS10234),
screenshots DPI-captured from that pid.

## Route used (needed for any future live pass)

Main menu -> Another Road -> Chapter Select (Chapter 1) -> Stage Select chapter 1 ->
node 2 (Dabura) cross -> Team Edit -> cross on "Begin Field Play?" (cross = Yes) ->
overworld field -> Start -> field pause state 4 (0x08A8A6C4: cursor at +0, width 0x88,
height 0x48, state at +0x18 = 4) -> down to row 2 "Set Boosters" -> cross -> Team Edit
module (0x08AB9E00 = 1) -> triangle on row 0 opens Customize (0x08AB9E01 = 1) ->
18 King Kai tutorial pages dismissed with cross -> cross on the centre slot opens the
Booster Album (0x08AB9439 = 1).

Field confirm prompt (state 7): cursor at +0x04, 0 = Yes, 1 = No (default). Cross with
cursor 1 returns to the pause menu; up then cross returns to Stage Select.

## Booster Album category names (all four screen-read)

Album state `0x08AB943A` s16, pressing right steps 0 -> 1 -> 2 -> 3. The tab arc is
staggered, so the highlighted name was read from a screenshot of each state:
- 0 Normal Booster (owned list on a fresh save: NO.1, NO.28, NO.64)
- 1 Power Up Booster (empty on a fresh save)
- 2 Ultimate Booster (empty on a fresh save)
- 3 Booster Shop (its own screen)
`kAlbumCategories` already matched this order; the names are no longer inferred.

## Booster Shop live state (album category 3, opened with cross)

State at 0x08AB8C64:
- Open (fresh save, 0 zenie): exit flag 0, has-any-booster 0x630 = 1, money +0x620 = 0,
  tab +0x61C = 0.
- While the shop is open 0x08AB9439 stays **1** and album category 0x08AB943A stays **3**.
- Tab blocks (stride 0x208, ids at +0, count +0x200, cursor +0x204, top +0x206):
  - tab 0: count 9, ids 0, 9, 18, 27, 36, 45, 54, 63, 999
  - tab 1: count 1, ids 999
  - tab 2: count 1, ids 999
- Right cycles tab 0 -> 1 -> 2 -> 0 (wraps); left goes back to 0.
- Down moved cursor +0x204 0 -> 1 -> 2 -> 3 and the selected id 0 -> 9 -> 18 -> 27;
  walking to the bottom reached cursor 8 = id 999.
- Screen text: header `Booster Shop`, zenie `ZENIE000000000`, tabs Normal Booster
  (tab 0), Power Up Booster (tab 1), Ultimate Booster (tab 2); rows `NO.1` .. `NO.64`
  each `100`, last row `Unlock slot` `5000`. Tab 1 and tab 2 show only `Unlock slot`
  (the 999 row).
- Patching +0x620 to 123456 drew `ZENIE000123456` and read back 123456.
- Circle closed the shop: exit flag returned to 0, blocks cleared, album live stayed 1
  and category stayed 3. A second circle closed the album (0x08AB9439 = 0); the module
  (0x08AB9E00) was still live in Customize.

So 999 is not an empty sentinel: the game appends it to every category and draws it as
a buyable `Unlock slot` row at a fixed 5000 zenie. The reader speaks that row with its
fixed price; every other row's price is points * 100 (points from the booster table at
0x08AB9B24).

## Battle Log and Friend List populated records (RAM-planted, live)

Record layout 0x1E0 bytes: name +0x10, power +0x1C8 (u32), wins +0x1D8 (u16),
losses +0x1DA (u16); pointers at 0x08AB7D4C (Battle Log, records 0x08B1E010) and
0x08AB8024 (Friend List, records 0x08B20590).
- Battle Log row with name VEGETA, power 1234567, wins 12, losses 3 and its first four
  u32 all zero drew `VEGETA` with dashes for power/WIN/LOSE.
- Setting the first u32 to 1 (the `FUN_0011fea0` presence word) made the same row draw
  1234567, 12WIN, 3LOSE.
- Friend List row with name GOKU and power 98765, first word zero: the list drew `GOKU`
  but the detail panel stayed empty. With the first word set to 1 the panel showed
  `Power Level 98765`. The Friend List screen does not draw wins/losses.

Reader change: a record counts as present only when any of its first four u32 is
nonzero; the Friend List line now includes `Power level %u`; Battle Log keeps
wins/losses.

## Profile Card editor: stage 2 reached live

From the editor tab menu (stage 1, tab 0 Stamps, option 0 Arrange Stamp) cross enters
stage 2. The screen is the stamp selector: S/M/L category icons at top left (S
highlighted), `Remaining 8 Stamps`, prompt `Please select stamp.`, bottom bar
`Change Category` (left/right), `Select` (up/down), L/R Skip, cross Confirm, circle Back.
Left/right changed the highlighted category, up/down changed the selection. A live diff
of the module (0x92ebb00, 0x4000 bytes), 0x08AB7400..0x08AB8000 and
0x089BD8C0..0x089BD940 found no scalar cursor: the visible change is a palette block at
0x089BD900..0x089BD91F plus a per-press animation counter at 0x08AB7688/0x08AB768C. No
reader is wired for stage 2; it still refuses.

Still scoped refusals: editor stages 3 (Erase Stamp), 4 (Edit Stamp) and 7 (Edit
Comments) were not reached live (cross on option 1 Erase Stamp from a returned stage 1
did not enter a new stage in that run).

## Still open after this pass

- Post-battle Booster pick / results / ranking screens: not reached (needs an Another
  Road battle win; entering a stage node in this session started a battle that ended in
  Time Up / Clear Condition Failed).
- Profile Card editor stages 2/3/4/7 state and speech (stage 2 screen and entry are
  verified; no cursor variable is mapped yet).
- Battle controls.

# Eighth pass, same day: editor sub-screens (Arrange Stamp, Erase Stamp, Edit Stamp, Edit Comments) live-verified

Shipped in `Core/dbzar_adapter.cpp`, covered by the host suite (**248 checks, 0 failed**).
All live checks ran in one PPSSPP instance (ULUS10234, debugger port 12345), driven through
`/home/devin/dbzmenu/live.py` (read + `input.buttons.send/press` + `memory.write`).

## The rule that unlocked the editor: the stamp lists are EMPTY on a fresh save

The seventh pass reached Arrange Stamp and found no scalar cursor, because on a fresh save
the save owns no stamps: the per-category lists are length 0, so up/down cannot move
anything. The state block is built on entry by `FUN_000cb8e4` from the 2-bit "owned"
bitmap at `0x08B1DBE4` (`FUN_0011ec70(cat, idx)` returns 2 = owned). Planting
`0xAAAAAAAA` into the cat-0 words (`memory.write`, restored afterwards) filled the S list
with 32 stamps on re-entry, and the cursor then moved exactly as the decompile says.

## Route used

Main menu -> Profile Card -> Card Collection (menuId 10) -> editor stage 1 (tab 0 Stamps,
option 0 Arrange Stamp) -> cross -> stage 2. With a stamp selected, cross PLACES it and
enters stage 4 (placing branch). From stage 1, option 1 (Erase Stamp) cross -> stage 3
(**only once a placed stamp exists** — with none, cross does nothing and stays in stage 1;
that is why the seventh pass could not enter stage 3). Tab 2 Comments, option 0 Edit
Comments cross -> stage 7.

## Editor state (all addresses read live, statics are + 0x08A83B50)

```
module pointer 0x08B44ED8 -> module; stage at +0x04
placed-stamp table: pointer at module + 0x500 (0x08B44ED8 target + 0x500)
  cat 0 (S): 8 slots at +0x08; cat 1 (M): 5 slots at +0x68; cat 2 (L): 3 slots at +0xa4
  slot stride 0xC; record { i32 state (nonzero = occupied; 2 after placing), ptr stamp_obj,
  ptr slot_info }. FUN_000c6894 fills the LAST free slot (live: cat 0 slot 7).
  slot_info is 0x10 bytes: +0 s16 x, +2 s16 y, +4 u32 (transparency = byte +7),
  +8 s16 rotation 0..359, +0xb s8 scale, +0xc u8 category, +0xd u8 stamp index,
  +0xe u8 invert flags (bit 0 horizontal, bit 4 vertical).
max stamps per category: 0x089BD820 (rodata static 0x1b9820): 8, 5, 3
  ("Remaining N Stamps" = max - occupied placed slots, FUN_000c6804 / FUN_000c6818)
```

### Stage 2 Arrange Stamp
- block pointer **0x08AB7670** (static 0x33b20, 0x1834 bytes):
  - `+0x1824` i32 category cursor 0..2 (live: right 0->1->2, left 2->1; S, M, L icons)
  - `+0x1828` frame counter, `+0x182c` delay counter, `+0x1830` preview handle
  - per category at `cat*0x80c`: `+0` i32 selected, `+4` i32 top, `+8` entries stride 8
    `{ u32 stamp index, f32 alpha }`, `+0x808` i32 count
- Live: with 32 owned S stamps, down moved sel 0->1->2 and up 2->1; right switched to M
  (whose list was empty so down did nothing). The "Remaining 8 Stamps" text matches
  max(S)=8 minus 0 placed.

### Stage 3 Erase Stamp
- `0x08AB75A8` (static 0x33a58) = pointer to the SELECTED placed record.
- Live: reached with one placed stamp (record `0x08c288ac` = list + 0x5c = cat 0 slot 7);
  screen prompt "Select stamp to erase."; with one stamp left/right do nothing (L/R skip in
  `FUN_000ca1b8` walks via `FUN_000c6a74`/`FUN_000c6adc`).

### Stage 4 Edit Stamp
- `0x08AB75AC` (static 0x33a5c): 1 = placing a new stamp (from stage 2), 0 = editing an
  existing one; `0x08AB75B0` (static 0x33a60): edit MODE 0..5; `0x08AB75B4` (static
  0x33a64): the placed record.
- Mode select screen: "Select edit mode.", left/right cycles 0..5 (wraps), cross enters
  the mode; the screen's own banner texts, read live from screenshots:
  | mode | banner text | slot field | live change |
  |---|---|---|---|
  | 0 | Edit stamp position. | +0 s16 x, +2 s16 y | up+right: x 0->3, y 0->-2; square resets 0,0 |
  | 1 | Rotate stamp. | +8 s16 | right: 0->1->2->3; left 3->2 (0..359 wrap) |
  | 2 | Scale stamp. | +0xb s8 | up x2: 0->4 (step 2; range -90..100) |
  | 3 | Edit stamp label order. | none (reorders the placed table: draw order) | — |
  | 4 | Change transparency. | +7 u8 (high byte of word +4) | left: 255->254 |
  | 5 | Invert stamp. | +0xe flags byte | right: +1 (H), up/down: +0x10 (V) |
- Live: entered by placing a stamp from stage 2 (33a5c=1); cross in a mode opens the mode
  select, circle backs out, circle again leaves to stage 1.

### Stage 7 Edit Comments
- The game opens the **PSP on-screen keyboard** over "Edit Card Comments." (PPSSPP's
  emulated OSK; `sceUtility` text dialog). Widget pointer **0x08ABCBBC** (static 0x3906c);
  state words at 0x08ABCBC0.. (0x39070/74/78/7c; live `+8` = 2 while open, result word
  -1); text buffer UTF-16 at widget + 0x74 (empty on a fresh card). Start closes the OSK
  and returns to editor stage 1.

## Battle (1v1) and post-battle — what this pass observed live

Reached an Another Road battle live and fought it; this is the first live battle for the
adapter work (no battle reader is wired yet).

- Field entry: Stage Select node 2 (Dabura) -> Team Edit (down to row 2 OK, cross ->
  "Begin Field Play?" cross = Yes) -> field (king kai dialogue, cross to advance to
  "Mission" popup "Don't let any city's health fall below 70%!" cross to dismiss) ->
  hold `up` + `cross` (dash) toward the alert city; the player flew from (2383,141) to
  the world edge (-2712,-1608) and the field tore down (`FIELD_LIVE` 0 -> battle).
  Movement: `up` (or `input.buttons.send` held) moves; buttons.send pulses of ~0.3 s with
  `input.buttons.press` do not move the flight.
- Battle HUD live: "Majin Buu" vs "Trunks", hp bars, ki counters (0..6), timer shows the
  infinity symbol for this mission, floating "%d dmg." popups (460 dmg seen).
- After the fight the mission counted as CLEARED: progress table ch0 node 1 = 0x03, nodes
  2/3 = 0x03 / 0x01, selection moved to node 3; the game returned to Stage Select.
- NOT mapped: the fighter HP/KI addresses (the EBOOT `FUN_000dbd68` statics 0x341e8/
  0x341f0 read 0 in battle — the battle runs from an overlay, and two RAM candidate scans
  over double-deref chains produced only table noise), and the post-battle Booster pick /
  results / ranking screens were not captured (the battle was still running when this pass
  stopped; the next pass should win with the HP word or grab the result screen right after
  a KO).
- On DEFEAT the game shows `CONTINUE?` with `Yes` / `No`; cross on Yes restarted the
  same battle with fresh health and ki (Trunks vs Majin Buu again). That prompt is the
  battle failure flow, not a results screen.
- A "Prologue Complete" interstitial screen was also observed and skipped with cross during
  the Chapter 1 intro flow.

## Still open after this pass

- Battle controls: fighter HP, ki, timer, win/loss hand-off (needs the battle overlay's own
  data base; the EBOOT statics read 0 in battle).
- Post-battle Booster pick / results / ranking screens: still not reached in screenshot.
- Editor stages 8..16 and the Arrange Title / Delete Title rows: still scoped refusals.
- Stamp names: the game draws stamp art, not names; the reader speaks category + number.

# Ninth pass, same day: the 1v1 battle HUD mapped live, a battle WON, results + post-battle flow captured

Shipped in `Core/dbzar_adapter.cpp` (BattleRead / BattleSpeak / BattleFrameWatch / BattleCmd),
covered by the host suite (**280 checks, 0 failed**; test-strength PASS). All live reads ran in
the running PPSSPP instance (ULUS10234, debugger port 12345) through `~/dbzmenu/live.py`.

## Where the battle state lives (and why the eighth pass read zeroes)

The battle runs from EBOOT itself — `OVL_BATTLE_APP.ELF` is **not resident** during a story
battle (searching live RAM for its strings, e.g. `PTC_WALL.sequence` and `.ovl_battle_app`,
returns nothing). The HUD is EBOOT's own **"FIX" HUD module**, found by its runtime task names:
the heap task list at battle time holds `[FIX] GAUGEDRAW`, `[FIX] DRAW`, `[FIX] MAIN`,
`[FIX] TRAINING`, `[PLY] …`, `[AR] MAIN` — and each task struct carries its code pointer at
`+0x20` (e.g. `[FIX] GAUGEDRAW` → `0x0889ef10` = `FUN_0009af10`, the timer-digit drawer). From
that decompile (`FUN_00099d20` registers the tasks only when `0x0a0f1c == 2`, `FUN_0006b7a4`
fills the HUD records from the fighter objects, `FUN_0009af10` reads the timer) the whole HUD
map fell out in one pass:

```
HUD(i) = 0x08B24600 + i * 0x178       i = 0 = YOUR fighter, 1 = the opponent
  +0x00 u16 name id     roster index (FUN_0009df7c: param * 0x18 + 0x32b28 sprite table;
                        live: 19 "Majin Buu" left, 23 "Future Trunks" right)
  +0x04 i32 max HP
  +0x08 i32 HP          LIVE; goes NEGATIVE on a KO (the KO test is hp <= 0)
  +0x0C i32 display HP  (the bar's drain animation, lags +0x08)
  +0x10 i32 ki max      (7000 = seven stocks)
  +0x18 i32 ki          thousandths; the drawn counter is ki / 1000
0x08B24A68 u32  bit 0 = the HUD is suppressed (pre-fight intro, battle pause, KO prompt,
                results). Flips 1 -> 0 when the round actually starts (Arcade measured).
0x08B24A6C i32  the FIX HUD module state: 2 while it is resident, 0 after a battle ends
                (FUN_00099d20 registers the [FIX] tasks only when it reads 2)
0x08B24A70 i32  battle timer in 60ths of a second, counting DOWN; -1 = no time limit
                (the HUD draws the infinity sprite). Arcade measured: -105 in 1.75 s,
                and the drawn "83.71" matched 5034 -> 5034/60 = 83 s.
0x08B24A7C i32  battle mode: 8 = Another Road 1v1, 1 = Arcade 1v1, 6 = the arcade demo
0x08B2310C ptr  the battle context (0 outside a battle; a story battle and a real Arcade
                battle both had it non-zero — the attract demo had 0)
```

**Live evidence.** During an Another Road battle (chapter 1, the node 2 fight) the records fell
as damage landed — 4500 → 4155 → 3697 → 932 → 498 for Majin Buu, 3000 → 2913 → 2751 for Future
Trunks — and the on-screen ki digits matched `ki / 1000` (3012 → "3", 4198 → "4", 2232 → "2").
The timer read −1 while the HUD showed ∞. In an Arcade fight the same records read Goku
3000/3000 ki 3 vs Piccolo 3000/3000 ki 3, with `timer 5400` → the HUD's "90" and the countdown
confirmed tick by tick.

**Authoritative copies (for reference):** the fighter objects behind `0x08B230FC` (array of two
pointers, `+0x38` → object) hold the floats `FUN_0006b7a4` reads: `+0x4DC` HP, `+0x4E0` max HP,
`+0x4E4` display HP, `+0x4EC` ki, `+0x4F0` ki max. The HUD records above are their integer
mirrors, refilled every frame, which is why writing `+0x08` does not stick (the game overwrote
it from the float within a frame). Writing the float did lower the bar, and the game heals a
KO'd-but-not-finished fighter back up at ~70/s — so do not read a momentary low value as a
win.

## ⛔ THE LIVENESS GATE IS THE MODULE STATE WORD (0x08B24A6C == 2)

Not the HP, not the mode word, and not the context pointer:

- **After a won battle, back on Stage Select**, the mode word still read 8 and both HUD records
  still held the last battle's HP and ki (4400 and −500). A reader gated on those speaks a dead
  battle over the chapter map. `0x08B24A6C` was 0 there, and 0 on the results/new-items screens.
- **The context pointer is story-only.** In the arcade demo battle (Android #18 vs Krillin) the
  HUD records updated live with `0x08B2310C == 0` and mode 6 — gating on the pointer refuses
  every non-story fight. The module state word stays 2 in both real battle modes (story and
  Arcade).
- The record sanity checks (name id < 24, 0 < max HP ≤ 30000, HP ≤ max HP, 0 ≤ ki ≤ ki max)
  are the second gate, as `FIELD_LIVE` was for the field.

## ⛔ WHO IS "YOU": entry 0, NOT the side the screen calls the player

Idle test (no input, Arcade/story): **entry 0 lost all HP and the CONTINUE? prompt appeared
while entry 1 stayed at full**. On a win the opposite — entry 1 went negative and the screen
showed `YOU WIN!!` with entry 0's character in the victory pose. So entry 0 is the human's
fighter in both modes (and in the story fight that character was Majin Buu, id 19, against
Future Trunks — the HUD's left side is the player's).

## Winning, and the post-battle flow (first capture)

Lowering the opponent's HP float and keeping the player's HP topped up while mashing attack
won the fight. The flow after the KO was:

1. `YOU WIN!!` (victory pose, no HUD) — `0x08B24A6C` goes 0, records freeze.
2. **RESULT screen**: winner portrait crowned (Majin Buu) and loser greyed (Trunks), **RANK A**,
   star rows **TIME 4 / TECH 2 / Health 7**, `+Zenie 0`, **Total 455**. (Live screenshot; the
   rank/stars/zenie words are NOT mapped in RAM yet.)
3. **"3 new items are now available in the shop! [X] OK"** — a shop-unlock notice, dismissed
   with Cross.
4. Back on **Stage Select**: the cleared node carries the **A** rank badge; the story continues
   (chapter 1 cutscene). A cleared mission had set the progress table (node 0x03, next 0x01).
5. On **defeat** the same prompt as before: `CONTINUE? Yes / No`, with entry 0's HP negative and
   the HUD hidden (`0x08B24A68` bit 0 set).

## What the adapter now says (battle)

- `WhereAmI` / `Status` (and `NextUnactedAlly`): `Battle.` → `You: <name>, N percent health,
  ki K.` → `Opponent: <name>, N percent health, ki K.` → `No time limit.` or
  `N seconds left.` (`timer / 60`, the HUD's own seconds part).
- `NextEnemy` reads the opponent only; `PrevEnemy` reads your fighter only.
- Frame watch: `Battle. <you> against <opponent>.` on first sighting; each side crossing below
  half and critical (the reader's own two bands — a fight has none in the game) once per fall,
  re-armed five points above the band; `You are down.` / `Opponent is down.` on a KO. All
  latches reset when the HUD module goes away, so the next fight announces from its own state.
- Host tests: 32 new checks covering the gate (stale records, wrong module state, HP above max,
  unknown name id, ki above max), both battle modes, the timer, band latching and the KOs.

## Still open after this pass

- **Results screen** (RESULT / RANK letter / TIME-TECH-Health stars / zenie total): seen live,
  not mapped in RAM. Next step: freeze or re-fight to the RESULT screen and diff its module
  (the `[AR] RESULT PROC` / `[BTL] RSLT CHARA` tasks are in the task list then). [Mapped in
  the tenth pass below.]
- **Editor stages 8..16 and Arrange Title / Delete Title**: still scoped refusals. The editor's
  own prompt strings live UTF-16 in `data_sys_us.afs` at 0x1D5B5xx (`Edit stamp position.`,
  `Select edit mode.`, `Change Title`, `Select Title`, `Delete Title`, `Overwrite old profile
  card?`, `Changes will be lost. OK?`), which names the remaining screens; reaching them needs
  the title rows entered and the stage word read. [Stage 8 and the title rows mapped in the
  tenth pass below; the title-list fields are still open.]
- **Battle pause row values**: the pause rows are read (third pass); no values exist in battle
  mode (training only).
- The arcade attract demo (mode 6, module state 0) is refused by design; it is not a playable
  fight.

# Tenth pass, same day: the post-battle RESULT record mapped live, editor stage 8 + title rows mapped

Shipped in `Core/dbzar_adapter.cpp` (ResultScreenUp / ResultRead / ResultSpeak / ResultFrameWatch /
ResultCmd, and editor stage 8), covered by the host suite (**299 checks, 0 failed**;
test-strength PASS). Live reads ran against a fresh PPSSPP boot (pid 36732, same ULUS10234) via
`~/dbzmenu/live.py`; the old save slot (2026/09/13) was loaded from the title menu (Start -> LOAD
GAME -> Cross, Cross to back out).

## The RESULT record at 0x08AB48C0 (static BSS)

Found from the game's own code: `FUN_000738cc` computes the rank and the battle award,
`FUN_00073b64` computes the star bytes from the fighter objects, and `FUN_000730c0` /
`FUN_000731d4` commit the totals (Ghidra decompiles them as `cRam00030d94..` etc. — the
decompiler's data names are the module base + 0x30dxx).

```
0x08AB48C0
  +0x04 i32  state: 0x22 while the RESULT record is live; 2/1/0 during battle; 2 again on Cross
  +0x08 u32  Total (the panel's "Total" number) — LIVE PATCH 2190 -> 7777 redrew the panel as
             7777
  +0x0C u8   RANK index 1..5 = D, C, B, A, S; live panels: 5 = S, 4 = A
  +0x18 u32  total score = +0x3C (before) + +0x40 (this battle)
  +0x24 u8   Health stars, +0x25 TIME stars, +0x26 TECH stars (0..7 each) — LIVE PATCH writing
             Health 2 / TIME 6 / TECH 3 redrew the rows as TIME 6, TECH 3, Health 2
  +0x28 u32  zenie total before this battle, +0x2C u32 this battle's award
             Total (+0x08) = +0x28 + +0x2C
  +0x3C u32  score before, +0x40 u32 score this battle
```

Three RESULT screens captured live (each with a full RAM dump while the panel was up):

| battle | RANK | TIME / TECH / Health | +0x28 before | +0x2C award | Total |
|--------|------|---------------------|--------------|-------------|-------|
| Goku vs Piccolo (first win) | S (rank 5) | 7 / 1 / 7 | 0 | 1280 | 1280 |
| Goku vs Majin Buu (cheat win) | A (rank 4) | 4 / 1 / 7 | 1280 | 910 | 2190 |
| Goku vs Gohan, sloppy round-2 win | C (rank 2) | 6 / 1 / 0 | 2190 | 350 | 2540 |

- **The liveness gate is the committed total.** The state word goes 0x22 while the `YOU WIN!!`
  splash is still up (~4 s before the panel draws): rank and stars are already computed then,
  but Total still equals the previous total. The panel is live only when
  `Total == +0x28 + +0x2C`. Measured on the YOU WIN screen: state 0x22, rank 2, stars
  00 06 02, Total 2190, before 2190, award 350 → refused until it committed 2540.
- **The frozen battle HUD records stay live through the result screens** (module state
  `0x08B24A6C` still 2, HUD-suppressed flag `0x08B24A68` bit 0 set). The adapter now refuses
  `BattleRead` while `ResultScreenUp()` (state 0x22) so the dead HUD records never speak over
  the panel.
- **`+Zenie` row: NOT mapped.** The drawn row read `+0` in all three live results. Patching
  every candidate field in the record (`+0x10..+0x54`, one at a time, with a screenshot diff
  of the panel) never changed it, so its source is outside this record (or only set at panel
  init). The adapter speaks the award (`+0x2C`, the amount Total rose by this battle) and does
  not speak a `+Zenie` number the game's own row did not show.
- Routing: win the fight with the HP cheat (player object +0x4DC = 4400, opponent = −500 every
  ~0.3 s while mashing Cross / Up+Cross / Circle) → `YOU WIN!!` → Cross or wait ~4 s → RESULT.
  The fresh boot ran the emulator at ~0.2x speed (13 fps, ticks ~48M/s vs 222M/s), so every
  wait and press took ~5x the wall time; the addresses and frames were identical.

## Editor stages: only 1..8 exist; stage 8 = Arrange Title ("Select Title")

- The menu's per-row stage ids live at `0x08AB7214 + tab*0xC0 + opt*0x24`: tab 0 = 2/3/4,
  tab 1 = 5/6/−1, tab 2 = 7/8/−1, tabs 3 and 4 all −1. The stage table `0x089BD830` has records
  0..8 only and `FUN_000c7c08` is the only writer of module+4 (watched with a memory write
  breakpoint: PC 0x088cbc8c = `FUN_000c7c08`). So the stage word never exceeds 8; the adapter's
  bound is tightened to 1..8.
- **Stage 8 (tab 2 row 2, Arrange Title)** live-verified: screen "Select Title" — logo preview,
  banner `Select Title`, prompts Select / L R Skip / X Confirm / O Back. With this save (0
  zenie, no titles owned) Cross, Square, Triangle, d-pad and L/R all did nothing; Circle
  returns to stage 1. The title-list fields were not located (no owned title to measure), so
  stage 8 speaks the screen name only.
- **Delete Title (tab 2 row 3)** does NOT change the stage: it stays at stage 1 with the banner
  `Delete Title`; with no titles owned Cross did nothing (`Delete Title. OK?` is in the prompt
  strings). **Save (tab 3 row 0)** opens `Overwrite old profile card? X Yes / O No` over stage
  1; **Load (row 1)** and **Initialize (row 2)** open `Changes will be lost. OK? X Yes / O No`
  (status bars `Get stored cards.` / `Card initialization.`). Edit Comments (stage 7) is the
  PSP on-screen keyboard and Start finishes it.

## What the adapter now says (result + editor)

- `WhereAmI` / `Status` on the RESULT panel: `Result. Rank S. Time 7 stars, Tech 1 star,
  Health 7 stars. Zenie total 1280, plus 1280 this battle.` `NextEnemy` / `PrevEnemy` speak
  the same line without the screen name. During the `YOU WIN!!` splash WhereAmI says
  `Victory screen.` Frame watch announces the panel once per result.
- Editor stage 8: `Profile Card editor. Arrange Title. Select Title.` (echo
  `Arrange Title. Select Title.`); stages above 8 are refused.
- Host tests: 19 new checks (result fixture + 5 rank results, refused rank/star/state/total,
  splash refusal, dismissed record, battle-over-result precedence, result frame watch once and
  again; Arrange Title speech/echo/list and out-of-range refusal).

## Still open after this pass

- **`+Zenie` row field**: unchanged by every patch of the result record; not located.
- **Arrange Title / Delete Title title lists**: this save owns no titles, so the list fields
  and the Delete Title confirm flow are unmeasured. Need a save with a title (buy one in the
  Shop's `Purchase Title` tab or find the ownership field).
- **Confirm dialogs** (`Overwrite old profile card?`, `Changes will be lost. OK?`,
  `Delete Title. OK?`) are drawn over stage 1; their Yes/No state word is not mapped, so the
  adapter does not read them.
- **Booster pick screen**: still never seen in a story battle.
- **Battle pause row values**: pause rows are read (third pass); no values exist in battle
  mode (training only).
- The arcade attract demo (mode 6, module state 0) is refused by design; it is not a playable
  fight.

