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
is 0/1 on character select and 3 on Game Settings; that phase is part of the live gate,
so the reader refuses instead of naming a character over another screen.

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
