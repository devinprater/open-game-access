# DBZ: Tenkaichi Tag Team (PSP, ULUS10537) — menu readers

Research record for the MENU card. Companion to `docs/design/dbztt-memory.md` (the
adapter constants) and `docs/reverse-engineering/dbz-tenkaichi-tag-team.md` (the full
chronological log). Everything below was measured live in PPSSPP 1.20.4 (debugger on
ws://127.0.0.1:12345/debugger) by stepping the D-pad, screenshotting the highlighted
row at each step, and matching the RAM value to the photographed row. A RAM value is
only trusted once a screenshot shows the row it claims.

## Method that worked (and the traps it avoided)

1. **The UI is a stack of screen contexts.** Static `0x08B63CD8` holds the ACTIVE UI
   layer object; `layer+0x40` is that screen's vtable (a build-constant address in the
   ELF's static data), and `layer+0x14` is the screen's main context. The contexts are
   HEAP-allocated and MOVE: the Main Menu context sat at `0x08FE7140` on one entry and
   `0x08FE7100` on the next (same PPSSPP run), so every read goes through a pointer.
   The layer object itself moved too (`0x08E4BE00` -> `0x08E33A00` between menu
   entries), which is why the static slot `0x08B63CD8` is the entry point.
2. **A menu cursor is found by the photographed highlight**, never by "looks like a
   small int": step the D-pad, dump after each step, and require the value to equal
   the photographed row index (or the resolved item). On the character-select grid the
   first attempt (right x2, down) matched four different addresses; only the address
   whose value was `[0,1,2,6]` tracked the screenshot's (row,col) `(1,1),(1,2),(1,3),(2,3)`.
3. **The character-select "cursor doesn't move" negative from the earlier log was a
   FLOW problem.** In the Customize flow the right panel starts as the 4-row Custom
   list (`Distribute D-Points, Customize 1..3`); the roster grid appears after leaving
   it. In the Training / Free Battle flow the crosshair starts on the roster grid and
   `right`/`down` move it at once. Both flows share the SAME screen layout and the
   SAME 47-entry name table; only the layer/vtable and the context chain differ.
4. Every context read is gated on its structure (consecutive scroll window, mode word,
   readable player-name text node), and a failed gate refuses rather than guessing.

## Screen predicates (adapter: `ReadMenu` in `Core/dbztt_adapter.cpp`)

All values live-verified; the table below lists the measured chain for each screen.

| screen | predicate | cursor | rows |
|---|---|---|---|
| Main Menu | `layer=R32(0x08B63CD8)`, `R32(layer+0x40)==0x08A84748`; ctx=`R32(layer+0x14)`; row=`R32(ctx+0x70)<4`; `R32(ctx+0x74+i)` consecutive for i=0..4 and `win[0]<=5` | `row`; item `= win[row]` | 6: Dragon Walker, Battle Selection, Free Battle, Multiplayer, Customize, Training |
| 1P pause menu | battle state 4 + pause flag (`base slot 0 +0x610 == 8`); ui root `R32(0x08A7B850)` valid; `R32(ui+0x7C0)<6` | `R32(ui+0x7C0)` | 6: Continue Battle, View Skill Data, CPU, Reset standing location, Re-select Character, Return to Main Menu |
| post-battle menu | state 7; ui root valid; `mc=R32(ui+0x810)` valid; `R32(mc+0x6C)<4` | `R32(mc+0x6C)` | 4: Rematch, Change Character, Rearrange Team, Return to Main Menu |
| Character Select roster (Customize flow) | `R32(layer+0x40)==0x08A8E1E8`; `cs=R32(0x08E33C9C)` valid; `R32(cs+0x78)==1`; `R32(cs+0x90)<48`; `R32(cs+0x68)` -> player-name text node | `R32(cs+0x90)` | 48 grid cells; 47 names (below), slot 47 unnamed |
| Character Select Custom panel (Customize flow) | same layer; `R32(cs+0x78)==4`; `R32(cs+0x9C)<4`; name node readable | `R32(cs+0x9C)` | 4: Distribute D-Points, Customize 1, Customize 2, Customize 3 |
| Customize submenu | same layer; `R32(cs+0x78)` neither 1 nor 4; `cu=R32(0x08E33CC0)`; `R32(cu+0x90)==4`; `R32(cu+0x8C)<2` | `R32(cu+0x8C)` | 2: Customize Character, Item Shop |
| Character Select roster (Training / Free Battle flow) | `R32(layer+0x40)==0x08A8FEB8`; `ctx0=R32(layer+0x14)`; `st=R32(ctx0+0xD0)`; `gc=R32(st+0x14)`; `R32(gc+0x78)==1`; `R32(gc+0x90)<48`; name node readable | `R32(gc+0x90)` | same 48 cells / 47 names |
| Team setup (lobby) | same layer; `R32(gc+0x78)==0`; `R32(gc+0x8C)<4` | `R32(gc+0x8C)` | 4 panels: 1P, 2P CPU, 3P CPU, 4P CPU |
| Select Form / Select Color | same layer; `R32(gc+0x78)==2` (or 3) | not mapped | refusal: "This menu is not tracked yet." |

The player-name field is a LUI text node: an id word at `+0` (`0xFFFFFFFF` in the
Customize flow, `7` in the Training flow) and the UTF-16 text from `+4`
(`1111111111` on the measured save, matching the header on screen at every shot).

The Customize-flow character-select context (`cs`) is `0x095A0500` in this session;
its own layout is the one `FUN_08a02a3c` reads as `param_1 = cs + 0x28`:
`+0x68` of that = `cs+0x90` = the selection index — the decompile's `ctx+0x68`
resolved to a live address and confirmed by moving the grid.

### Scroll window

The Main Menu shows 4 rows of 6. `ctx+0x74` is a 5-slot window of item indices
(`win[0]` = the top visible item); `win[4]` is the next item (prefetch, can be 6 =
past the end). The cursor `ctx+0x70` is the row WITHIN the window (0..3), not the
item index: at "Customize" it read 3 while `win = [1,2,3,4,5]`. Reading `ctx+0x70`
alone would have named the wrong row after the list scrolled — the item is
`win[row]`, and the adapter reads the pair, never the row alone.

## Roster grid and the name table

The grid is 4 columns x 12 rows = 48 cells; the selection index (`+0x90`) is the
row-major cell index. Right/down wrap inside the grid (right from column 4 goes to
column 1 of the same row in the measured walk, and down scrolls/wraps).

The names are NOT stored in a pointer-indexed table in RAM (the earlier log's
scoped negative holds: zero pointers into the roster text table). They were
therefore read off the screen by walking all 48 cells, screenshotting the name
plate at each highlighted cell, and tiling the crops into labelled contact sheets.
Display order (slot 0..46) and name:

```
 0 Goku                 11 Goten           22 Raditz          33 Frieza
 1 Vegeta               12 Piccolo          23 Nappa           34 (locked)
 2 Vegeta (Scouter)     13 Krillin          24 Saibamen        35 Dr. Gero
 3 (locked)             14 Tien            25 Cui             36 (locked)
 4 Kid Gohan            15 Chiaotzu         26 Zarbon          37 (locked)
 5 Teen Gohan           16 Yamcha           27 Dodoria         38 (locked)
 6 Gohan                17 Videl            28 Recoome         39 Android #19
 7 (locked)             18 (locked)         29 (locked)        40 Cell
 8 (locked)             19 (locked)         30 (locked)        41 (locked)
 9 Trunks (Fighting     20 (locked)         31 Guldo           42 Demon King Dabura
    Teen)               21 (locked)         32 (locked)        43 Majin Buu
10 Kid Trunks                                44 (locked)
                                             45 (locked)
                                             46 (locked)
```

Locked cells were spoken as "Locked." in the adapter. This is a save-dependent
table: the 18 "(locked)" slots had no name plate on the measured save ("?" portrait).
If a save unlocks them, those slots keep speaking "Locked." until the table is
extended — measured, not assumed: the lock state was NOT found in RAM (see negatives).

## Verification log (live dumps fed to the real adapter)

`scripts/dbztt-live-proof` run over the captured dumps (`docs/design/dbztt-memory.md`
lists the dumps and the screenshots):

```
mp0  (Main Menu, Dragon Walker highlighted)  -> Main Menu. Dragon Walker, 1 of 6.
mp4  (Main Menu, Customize highlighted, scrolled) -> Main Menu. Customize, 5 of 6.
cs1  (Main Menu, Free Battle highlighted)    -> Main Menu. Free Battle, 3 of 6.
x1   (Customize submenu, row 1)              -> Customize. Customize Character, 1 of 2.
czend/csc3 (Custom panel, rows 1 and 4)      -> Character Select, Custom: Distribute D-Points / Customize 3, 4 of 4.
bk1  (Customize-flow roster, Goku)           -> Character Select. Goku, 1 of 48, player 1111111111.
g2   (Customize-flow roster, Vegeta Scouter)-> Character Select. Vegeta (Scouter), 3 of 48, player 1111111111.
t4/t7 (team setup, 1P / 3P CPU)              -> Team Setup. 1P / 3P CPU, panel N of 4, player 1111111111.
t8/t13 (Training-flow roster, Goku / Gohan)  -> Character Select. Goku, 1 of 48 / Gohan, 7 of 48, player 1111111111.
t9   (Select Form)                           -> This menu is not tracked yet.
t14  (Select Color)                          -> This menu is not tracked yet.
t2   (Training mode menu)                    -> This menu is not tracked yet.
pa0/pa5 (pause rows 1 and 6)                 -> Battle paused. Continue Battle, 1 of 6. / Return to Main Menu, 6 of 6.
pm0/pm3 (post-battle rows 1 and 4)           -> Result. You lose. ... Post-battle menu. Rematch, 1 of 4. / Return to Main Menu, 4 of 4.
```

Screenshots proving each step: `C:/Users/Public/shots/` (mp0..mp4, pm0..pm3,
czend, csc1..csc3, bk1, g1..g3, x1..x3, t4..t7, t8..t14, pa0..pa5; grid walk in
`grid_*.png` and the tiled name sheets `sheet_*.png`).

## Scoped negatives (what this card did NOT map, and what was searched)

1. **Select Form (mode 2) and Select Color (mode 3) sub-panels.** Reached live
   (screenshots t9, t14); their context is the same `gc` object but their cursor
   field was not located. The adapter announces the screen as untracked and refuses
   the menu keys. Not searched beyond one dump pair (t8/t9 differ at `gc+0x78`
   and `gc+0xF4`; the form cursor was not pursued).
2. **Lock state of roster cells.** Searched: exact 47/48-entry arrays (u8/u16/u32)
   indexed by display slot OR by the internal character id (the f1 permutation
   `0..46` read at `ctx+0x28/+0x2C`-style fields) over the whole 24 MiB dump of the
   roster screen — zero candidates. The only measured availability signal is the
   name plate's absence on screen. So the table marks those slots "Locked." and the
   limitation above stands.
3. **Training mode menu** (Battle Guide / Free Training), **Battle Selection**
   menu, **Free Battle** menus, **Multiplayer** lobby, **stage select**, **Dragon
   Walker** chapter select, **Customize stat gauges** (attack / defense / technic /
   DP): NOT mapped. Reached live: Training mode menu only (screenshot t2) and the
   Customize tutorial overlay (cz1/cz2), which sits over the Customize submenu and
   whose text pages are not read (the underlying menu cursor is what speaks).
   The stat gauges are set through `FUN_08a3c458` from LUI nodes resolved by name
   (`gauge_attack`, `gauge_defense`, `gauge_technic`, `gauge_dpoint`); the node
   values were not walked and no gauge is spoken.
4. **First-run flow (accessibility gap, recorded not solved):** profile creation
   is a keyboard grid with no spoken accept control, the "Is this Player Name ok?"
   confirm's Yes/No only becomes visible after the screen scrolls, and the
   save-complete screen ignores every button tried. The adapter reads nothing on
   those screens; this remains the first-launch blocker for a blind player.
5. **Lobby values beyond the focused panel.** The team-setup screen shows each
   slot's team letter and character; only the focused panel row (`1P`, `2P CPU`,
   ...) is read. CPU level and team letter values were not resolved.
6. **Tutorial overlay detection.** While an "About ..." tutorial page is up over the
   Customize submenu, the adapter still reports the Customize submenu rows (the
   menu behind is live). The overlay pages themselves are not detected or read.

## Decompile cross-check

`FUN_08a02a3c` (character-select panel builder) reads `selection = *(int *)(ctx+0x68)`
and compares it with each panel's `+0x58` char id, indexing a per-panel flag array at
`+0x5c + selection*4`. The live context it runs on is `0x095A0528` (`cs+0x28` of the
Customize-flow context `0x095A0500`); `ctx+0x68` = `0x095A0590` = the measured grid
selection. The function is reached only through a vtable, which is why no direct
callers or literal references exist.

## Added screens (same session, after the first commit of this card)

- **Main Menu has SEVEN items, not six**: Dragon Walker, Battle Selection, Free Battle,
  Multiplayer, Customize, Training, **Option** (index 6). Live-verified: at "Option" the
  scroll window read `[5,6,0,1,2]` and at "Free Battle" after wrapping it read
  `[6,0,1,2,3]` — the window is consecutive MODULO 7, and the item index is
  `(win[0] + row) % 7`. The first adapter pass had six rows and refused index 6; the live
  dump `r3` (Option highlighted) caught it.
- **Battle Selection** — layer vtable `0x08AA7298` (layer `0x08E21200` this session);
  cursor `layer+0x6C` (0..2, wraps). 3 rows: Battle 100, Survival, Score Ranking
  (screenshots + dumps bs1..bs4; cursor 0,1,2,0).
- **Training mode menu** — inside the Training/Free Battle flow layer
  (`0x08E33A80`, vtable `0x08A8FEB8`): a statically placed context at `0x08E33C00`
  with vtable `0x08A90748` at +0, back-link `+0x64 == layer+0x14`, cursor `+0x54`
  (0..1). 2 rows: Battle Guide, Free Training (dumps t2/t3). ⛔ The context is NOT
  cleared on leaving the screen, so the vtable + back-link alone made the dormant menu
  speak over the roster; the discriminator is the flow state `R32(layer+0x14)+0xD0` ->
  `+0x4C == 0xFFFFFFFF`, measured `0xFFFFFFFF` on t2/t3 and 0 on the ten lobby /
  roster / Select Form dumps t4..t13.
- **Yes/No confirm dialog** (measured on the pause menu's "Return to Main Menu":
  "Exit? Yes / No") — static `0x08B63D14` -> P (0 in menus); the dialog context is at
  `P+0x40` whose vtable is `0x08A763E8`; cursor at `P+0x7C` (0 = Yes, 1 = No;
  dumps q1 = No, q3 after left = Yes; screenshot crops confirm Yes/No positions). The
  prompt text ("Exit?") is drawn from a message id, not readable in the dump, so the
  adapter speaks "Confirm. Yes or No. <option> is selected." and never invents the
  question. The dialog is checked before the pause flag: the battle is still state 4
  with the pause flag set underneath.
- **Free Battle flow** — layer vtable `0x08A83C50` (layer `0x08E33B80`);
  `ctx = R32(layer+0x70)` (moves; `0x09624040` this session); mode `ctx+0x78`:
  0 = team setup (panel cursor `ctx+0x8C`, 0..3), 1 = roster grid (selection
  `ctx+0x90`, 0..47; right wraps inside the row as in the Training flow, dump sequence
  6,7,4,8), 5 = LOBBY summary (`ctx+0xA0`, 0..4: 1P, 2P CPU, 3P CPU, 4P CPU, OK?).
  No player-name text node was located in this flow (the name field reads 0), so the
  roster line in this flow names the character without the player name.
- **LOBBY summary** (header "LOBBY", reached after picking characters in Free Battle:
  `1P 1111111111 A Kid Gohan`, `2P CPU:Normal A Dr. Gero`, `3P` empty,
  `4P CPU:Normal B ?`; "OK?" highlighted): only the row cursor is read (row labels
  1P..4P, OK?); the per-slot fighter names, CPU levels and team letters are NOT read.
  Screenshot fs1, dumps fs1..fs3 (cursor 4 -> 0 -> 1).

## Stage select — resolved above (was a scoped negative before the Free Battle path was completed)

Not reached in this session. Searched: Free Battle lobby -> character select (1P..4P)
-> LOBBY summary -> OK? -> character select for the next slot; the stage-select element
name `40_stage_select_cursor_%02d` is resident at `0x08A73AD0` (the attach
fingerprint) but no live stage-select screen was entered, so no predicate or cursor is
claimed. The stage-select rows and cursor remain unknown; the adapter refuses.

## STAGE SELECT (MAP SELECT) — reached and mapped

Reached from the Free Battle flow: character select for the slots -> LOBBY summary ->
OK? row (press UP from 1P to reach the OK? row, index 4; the cursor wraps 4 -> 0 on
down) -> cross on OK? -> **MAP SELECT**. (The earlier failure to reach it was pressing
cross on a slot row, which opens that slot's character select instead.)

- Screen identity: the Free Battle layer vtable is unchanged (`0x08A83C50`, layer
  `0x08E33B80`); the flow context mode `R32(layer+0x70)+0x78` reads **7** on the stage
  carousel and **9** after pressing down (the right-hand settings rows).
- Stage cursor: static `0x08E33E4C` (0..10, wraps 10 -> 0). Verified by seven right
  presses: 2,3,4,5,6,10,0 with the name ribbon photographed at each step (v1..v4,
  vw0..vw10). It is NOT in the Free Battle flow context; it lives in the flow's static
  context region, so it is only trusted while mode == 7.
- 11 stage slots; names read off the ribbon at each highlighted cell (not resident as
  plain text in RAM — `Wasteland` is absent from the dump in both encodings):

```
 0 Wasteland          4 Planet Namek (Land)      8 (locked)       10 Random
 1 Rocky Area         5 Planet Namek (Village)   9 (locked)
 2 Island             6 Planet Namek Destroyed
 3 City Ruins         7 (locked)
```

  Indices 7..9 were skipped by the cursor on the measured save (6 -> 10) and speak as
  "Locked stage." — like the roster, the stage list is save-dependent. (The RAM text
  bank at `0x08C852AC` holds Rocky Area, Island, Mountain Road, Cell Games Arena,
  Planet Namek (Village), Planet Namek Destroyed, Supreme Kai's World — NOT the
  display order: it lacks Wasteland, City Ruins and Planet Namek (Land) and carries
  the three skipped stages by name, so it is a different table and was not used.)
- The right-hand settings rows (Time Limit 60, No. of Senzu Beans Team A/B 1, music
  "1. Dragon Claw") in mode 9 are NOT mapped: the adapter says "This menu is not
  tracked yet." for mode 9. Scoped negative.
- Multiplayer menu: never entered in this session; scoped negative.

## MAP SELECT settings rows — mapped (row names only)

The flow context mode `R32(layer+0x70)+0x78` also names the focused right-hand row,
measured by stepping up/down from the stage carousel (mode 7): up -> 11 -> 10 -> 8
(stops at 8), down -> 9 (stops at 9). The panel's visual order is Time Limit,
Senzu Team A, Senzu Team B; the music row sits below the carousel. So:

```
8  Time Limit          10 Senzu Beans, Team A      11 Senzu Beans, Team B      9 Music
```

(Pressing right while mode 10 is focused changed the Team A value 1 -> 2, and mode 8
shows Time Limit 60 focused; screenshots w0..w3, x0..x3, dumps y0, x3.) The adapter
speaks the focused row ("Map Select settings. Time Limit, 1 of 4." / "Senzu Beans,
Team A." etc.). **The VALUES are not read** (Time Limit 60, Senzu 1/1, music
"1. Dragon Claw"): a targeted search for the 60/2/1 backing fields found no clean
candidate, so the adapter names the row and never guesses a number.

## Multiplayer — scoped negative (needs WLAN, not reachable in single-instance emulation)

Entering Multiplayer (main menu item 3) raises the game's own dialog
"Communication error occurred. The WLAN switch is turned off. Please turn the WLAN
switch on to connect." (screenshot mpm1, dump mpm1: the layer stays the Main Menu
vtable 0x08A84748 with the dialog overlay). PPSSPP's WLAN switch is off and the
Ad Hoc mode needs a peer, so the Multiplayer menu itself was not entered and nothing
about its screens is claimed. The main menu row and its description ARE read; the
refusal is honest.
