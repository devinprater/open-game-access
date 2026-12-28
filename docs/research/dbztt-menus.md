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

> **UPDATE 2026-12-25 (card t_5b432bfc): the values ARE found and read live.** See
> "Remaining menus (card t_5b432bfc)" at the end: `fc+0xAC` Time Limit, `fc+0xB0`
> Music, `fc+0xB4` Senzu A, `fc+0xB8` Senzu B. The "no clean candidate" search looked
> in the right context but the fields were not diffed across a value change first.

## Multiplayer — scoped negative (needs WLAN, not reachable in single-instance emulation)

Entering Multiplayer (main menu item 3) raises the game's own dialog
"Communication error occurred. The WLAN switch is turned off. Please turn the WLAN
switch on to connect." (screenshot mpm1, dump mpm1: the layer stays the Main Menu
vtable 0x08A84748 with the dialog overlay). PPSSPP's WLAN switch is off and the
Ad Hoc mode needs a peer, so the Multiplayer menu itself was not entered and nothing
about its screens is claimed. The main menu row and its description ARE read; the
refusal is honest.

> **UPDATE 2026-12-25 (card t_5b432bfc): the WLAN-off dialog is now READ (system
> message dialog, vtable `0x08A75898`) and Multiplayer IS enterable with
> `EnableWlan = True` in PPSSPP's ppsspp.ini — Select Room, Create New Room and the
> Room waiting screen were reached live. Joining still needs a peer. See "Remaining
> menus (card t_5b432bfc)" at the end.

## t_bfeb2eb2: layer-relative contexts, Select Form / Select Color, Customize stats

### ⛔ The Customize-flow pointers were FIXED STATICS and moved between boots

The menu card's constants `CS_CTX_PTR = 0x08E33C9C` and `CU_CTX_PTR = 0x08E33CC0`
were absolute addresses that happened to be the layer object's child-table slots in
the measured boot (layer object `0x08E33A00`). In the next boot the Customize layer
sat at `0x08E33C00` and `0x08E33C9C` read **0** while the real cs ctx pointer was at
`0x08E33E9C`. Both boots have the same layer-relative slots:

```
layer + 0x29C -> character-select ctx   (cs; mode +0x78, sel +0x90, custcur +0x9C)
layer + 0x2C0 -> Customize submenu ctx   (cu; active +0x90 == 4, cursor +0x8C)
layer + 0x2C8 -> D-points / ability-limit panel (dp)
layer + 0x2D0 -> stat-gauge panel       (sp)
```

The adapter now derives all four from the active layer, so it works on both boots;
a fixture that only fills the old static refuses (host-tested). Old dumps
`czend/csc*/bk1/g*` confirm the same offsets (layer `0x08E33A00`).

### Select Form (mode 2) and Select Color (mode 3) — reached in the battle flows

Reached live in the **Free Battle flow** (vt `0x08A83C50`, ctx = R32(layer+0x70)):
roster -> cross -> **mode 2** Select Form -> cross -> **mode 3** Select Color ->
cross -> mode 4 (Custom / Default / Customize 1..3 loadout rows; its cursor is
`fc+0x9C`, 0..3, wraps: Default(0)/Customize 1..3).

- **Form cursor**: `fc + 0x94`, 0-based. Right/left move it (0->1->2), it wraps
  2 -> 0 for Goku on this save; up/down do not move it. Screenshots `fm1s/fm2s`
  match cursor 1 = Super Saiyan, 2 = Super Saiyan 2; the panel draws four tiles
  (base, SS, SS2, SS3) but SS3 was locked on this save and skipped by the cursor
  (same save-dependence as the roster/stages). The form label bar showed
  "Super Saiyan 2" at cursor 2 and is blank at base form.
- **Color cursor**: `fc + 0x98`, 0-based. Up/down move it and wrap 0..2 for Goku
  SS2 (Color 1..3 in `f_c0`, `f_c1b`, `c_d1`, `c_d2`); left/right do not move it.
  The rows are the game's own labels `Color 1`..`Color 4` (message ids 496..499).
  Gohan (dump `t14`) showed only Color 1 / Color 2 — the count is per character.
- Same fields in the **Training / lobby flow** (vt `0x08A8FEB8`): grid ctx `gc`
  modes 2/3, cursors `gc+0x94` (form) and `gc+0x98` (color). Dumps `t9` (mode 2,
  cursor 0) and `t14` (mode 3, cursor 0) verify the same layout.
- Adapter speech: `Select Form. Form N.` (1-based) and `Select Color. Color N.`
  (1-based via the measured label table). Out-of-range cursors refuse.
- **Scoped negative — form NAMES.** Searched: (a) live dumps at form cursor
  0/1/2 (`fm0/fm1/fm2`, `fx0/fx1`) diffed across the whole 24 MiB RAM — no word or
  halfword stepped to a form-name message id (1096..1098) or to the character/name
  indices; (b) the live LUI nodes named `formname` and `f_name_01/02` are byte-for-
  byte IDENTICAL across fm0/fm1/fm2 (their text is not stored in the node; the
  renderer computes the label at draw time); (c) the variant/name tables found
  (`0x08A73F60` rows, `0x08A7F294` name-id table, `0x08A72100` VAR_MSG) do not map
  a form cursor to a form-name id for the measured roster (row 0 = [0,1,2,3] did
  not resolve to Goku/Super Saiyan/SS2/SS3). The adapter speaks the form NUMBER,
  never a guessed name. The 13-name form vocabulary (`Super Saiyan`, `Super Saiyan
  2`, `Super Saiyan 3`, `Post-Transformation`, `1st..3rd Form`, `Final Form`,
  `Full Power`, `Perfect Form`, `Perfect`, `Gohan Absorbed`, `Legendary Super
  Saiyan`, ids 1096..1108) is resident in the message table but the per-character
  list was not located.
- **Scoped negative — Customize-flow sub-panels.** The Customize flow (`0x08A8E1E8`)
  exposed only mode 1 (roster), mode 4 (Custom panel) and mode `0xFFFFFFFF`
  (the opened screen); start/select/triangle/square/L/R were pressed at roster and
  no mode 2/3 appeared (dumps `bk1`, `g1..g3`, `csc*`, `cz*`, `cust3`, `dist1`).
  The adapter refuses modes 2/3 honestly in that flow.

### Customize 1..3 stat screens and Distribute D-Points

In the Customize flow mode `0xFFFFFFFF` means the opened row's own screen, named by
`cs+0x9C`: 0 = Distribute D-Points, 1 = Customize 1, 2 = Customize 2, 3 = Customize 3.

- **Stat gauges** live on the layer-relative stat panel `sp = R32(layer+0x2D0)`
  (live `0x0959C4C0`): widget pointers `sp+0x70` dpoint, `sp+0x74` attack,
  `sp+0x78` defense, `sp+0x7C` technic. Each widget is `[0]` current mapped value
  pointer, `[1]` pair table, `[2]` gauge node, `[3]` pair count (decompiled
  `FUN_08a3c458`). The pair table maps the raw stat number (key) to the gauge
  segment object (value); `FUN_08a3c458` looks the segment up from
  `FUN_08a3c320(panel, stat)` and stores it in `[0]`. Reading `[0]` back through
  the pairs gives the same number the game draws, **without measuring bars**.
  Live on Customize 3 (`cust3`, screenshot `d_l`): Attack 0, Defense 0,
  Technique 0 — matching the empty bars on the photographed screen.
- **D-points / ability panel** `dp = R32(layer+0x2C8)` (live `0x0959C000`):
  `+0x2C4` u32 apportioned D-points (live 4555), `+0x2C8` u16 Character D-Points
  now (live 0), `+0x2CA` u8 Ability Limit cap (live 2), and the Character D-Points
  limit from `ABILITY_TBL(0x08A764A0)[index]` where `index = byte[R32(0x08A7F708)
  + 0x4D0D + (R32(dp+0x2B4) & 0xFF)]` (live 10000; table measured
  `10000,10000,10000,10000,15000,20000`) — decompiled `FUN_08a44ccc`.
  Live on `dist1` (screenshot `b6`): "D 4555", "0 / 10000", ability cap 2.
- Adapter speech:
  `Customize 3. Attack 0, defense 0, technique 0. Ability limit 2. Character
  D-points 0 of 10000.` and `Distribute D-Points. D-points 4555. Ability limit 2.
  Character D-points 0 of 10000.` An unreadable gauge refuses with
  `Stat values not readable.` (host-tested).

### LOBBY summary per-slot values — scoped negative (slot list is vtable-dispatched)

Decompiled the LOBBY summary layout `FUN_08a0e210`: `param_1+0xDC` = slot count (4);
each slot is fetched through the layer vtable method at vtable `+0xAC` with the
slot index; slot fields `+0x40` character index, `+0x44` player/CPU, `+0x48` team
(0/1), `+0x4C` random flag (draws message id `0x1EB`, the `?` rows), `+0x58` slot
id compared against the focused row id `param_1+0x68`. The screen layer itself was
located (`0x08E35A40` in `lobby_live`: `+0x40` vtable `0x08A745F0`, `+0xDC` = 4,
`+0x68` = focused slot), but **the slot array was not located**: no pointer array
in the layer or flow context produced the four slot records, and the vtable method
body was not resolved (the vtable table at `0x08A745F0` does not carry a simple
function pointer at `+0xAC`). So the LOBBY rows still speak row labels only
(`1P`..`4P`, `OK?`); per-slot fighter name / CPU level / team letter remain unscoped
and are not guessed.

> **UPDATE 2026-12-25 (card t_5b432bfc): WRONG LAYER, and the slots ARE readable.**
> The decompiled `FUN_08a0e210` layout belongs to the layer `0x08A745F0`; the
> interactive Free Battle LOBBY screen is the Free Battle flow layer (`0x08A83C50`,
> `fc = R32(layer+0x70)`, mode 5), whose slot records sit directly in the layer:
> `layer + 0xBC + i*0x6C` (raw UTF-16 name, team, is-CPU, level) and
> `layer + 0x26C + i*0x18 + 4` (variant). Live-verified, read and spoken now. See
> "Remaining menus (card t_5b432bfc)" at the end.

### Other scoped negatives carried forward (re-checked, unchanged)

- **MAP SELECT settings VALUES** (Time Limit, Senzu A/B, Music): row names only;
  no value fields located in the settings screen context. **(RESOLVED 2026-12-25:
  values read live from `fc+0xAC/0xB0/0xB4/0xB8`; see the end of this file.)**
- **Multiplayer menu**: entering raises the WLAN-off dialog; not enterable in
  single-instance emulation. **(PARTLY RESOLVED 2026-12-25: the dialog is read, and
  with PPSSPP WLAN enabled the Select Room / Create New Room / Room screens are
  reachable; joining needs a peer. Those three screens are still unmapped; see the
  end of this file.)**
- **"About ..." tutorial overlay pages on menus**: `TUT_PTR` (`0x08AEF84C`) is 0
  in the Customize tutorial dumps `cz1/cz2`, so the menu overlay is a different
  object from the field tutorial popup the story card reads; the underlying menu
  still speaks. Overlay text remains unread.
- **Training-flow LOBBY "OK?" screen**: only reached in the Free Battle flow (mode 5);
  no Training-flow LOBBY OK? screen was reached.

### Verification (live dumps through the real adapter)

```
fm0/fm1/fm2 (Free Battle Select Form, cursors 0/1/2)  -> Select Form. Form 1. / Form 2. / Form 3.
f_col       (Free Battle Select Color, cursor 2)      -> Select Color. Color 3.
t9          (Training-flow Select Form, cursor 0)     -> Select Form. Form 1.
t14         (Training-flow Select Color, cursor 0)    -> Select Color. Color 1.
cust3       (Customize 3, Goku, 0/0/0 bars)           -> Customize 3. Attack 0, defense 0, technique 0.
                                                         Ability limit 2. Character D-points 0 of 10000.
dist1       (Distribute D-Points, D 4555)             -> Distribute D-Points. D-points 4555. Ability limit 2.
                                                         Character D-points 0 of 10000.
lobby_live  (LOBBY summary, OK? focused)              -> Lobby. OK?, 5 of 5.
```

Screenshots: `fm1s.png`, `fm2s.png`, `f_c0.png`, `f_c1b.png`, `c_d1.png`, `c_d2.png`,
`b5.png` (Custom panel + Ability Limit/D-Points), `d_l.png` (Customize 3 stats),
`b6.png` (Distribute D-Points). Host suite 373 checks, 0 failed.


## Remaining menus (card t_5b432bfc, 2026-12-25, PPSSPP 1.20.4 ULUS10537)

Everything below is live-verified in PPSSPP with RAM dumps and screenshots of the same
instants; dumps are in `C:/Users/Public/dbztt-work` (`tl120`, `tl_next`, `m4`,
`dw_prompt`, `probe_chapter`, `lobby_now`, `probe_lobby`, `probe_lobby2`,
`probe_lobby3`, `battle_tut`, `name0`, `ne_a`, `ne_b`, `ne_short`, `mp_enter`,
`mp_wlan_on`, `mp_selroom`, `mp_room`).

### MAP SELECT settings values — FOUND AND READ

Free Battle flow layer vtable `0x08A83C50`, `fc = R32(layer+0x70)`. The settings
screens are flow modes `8` Time Limit, `10` Senzu Team A, `11` Senzu Team B, `9` Music
(the mode word is `fc+0x78`; the row mapping in `ReadMenu` was already live):

- `fc + 0xAC` — Time Limit index `0..4` -> printed `60, 120, 180, 240, ∞`
  (message ids 512, 514, 515, 513, 516). Left/right cycles and wraps 4 -> 0.
  Screenshots `tl_montage`; dumps `tl120` (index 1 -> 120) and `tl_next` (index 3 ->
  240).
- `fc + 0xB0` — Music track index `0..8` (9 tracks, wraps 8 -> 0). The printed title
  is the game's own message id `540 + index` (540 Dragon Claw, 541 Fighting of the
  Spirit, 542 Force Majeure, 543 Enigmatic Soul, 544 Burst Open ... 548 Explosion),
  shown as `"<index+1>. <title>"` ("1. Dragon Claw" at 0). Screenshots
  `music_montage`; dump `m4` (index 3 -> "4. Enigmatic Soul").
- `fc + 0xB4` — Senzu Team A count `0..4` (wraps).
- `fc + 0xB8` — Senzu Team B count `0..4` (wraps).

A value change while the row stays focused is only announced when the host forwards
the D-pad (the adapter's MenuLeft/Right re-read the row from RAM); `on_frame` alone
sees no cursor change. Adapter speech: `Map Select settings. Time Limit: 240. Row 1
of 4.` / `Senzu Beans, Team A: 2.` / `Map Select settings. Music: 4. Enigmatic Soul.
Row 4 of 4.` An out-of-range index or an unresolvable title refuses that value:
`Time Limit. Value not readable.` (host-tested).

### Dragon Walker chapter select — FOUND AND READ

Screen layer vtable `0x08AEE090`; `ctx = R32(layer+0x14)` with vtable at `ctx+0x40 ==
0x08AEDEA8`. The chapter entry copy sits in the context: `ctx+0xC0` = chapter number
(1-based, 1..31), `ctx+0xC4`/`+0xC8` = map coords, `ctx+0xCC` = title message id
(ids 22000..22030 are the 31 chapter titles: 22000 "Unknown Warrior from\nAnother
Planet" ... 22030 "Battle for the Universe"), `ctx+0xD0` = `0xFFFFFFFF`.

Live (`dw_prompt`, `probe_chapter`, `tutmenu_full`): chapter 1 / 22000; the header
shows "10/12" style pages ("L 1/1 R"), row "Unknown Warrior from Another Planet".
Only the current chapter is listed on the measured save (1 row, 1 page); up/down do
nothing. A temp-data prompt (confirm dialog `0x08A763E8`) appears when temp data
exists. Triangle opens the Trial Adventure details screen with an "About Trial
Adventure" popup that is NOT the field tutorial class (`0x08A75AD8`, body text copied
inline at obj+0x9c, page list at obj+0x84).

Adapter speech: `Dragon Walker chapter select. Chapter 1. Unknown Warrior from
Another Planet.` (multi-line titles folded to one line). Chapter 0 / 32, a dead ctx
vtable or an unresolvable title refuse (`This menu is not tracked yet.`).

### LOBBY summary per-slot values — FOUND AND READ

Same Free Battle flow layer (`0x08A83C50`). The screen's own thunks at the vtable
(`vtable+0xAC`: `a0 + 108*i + 0xBC`, `a0 = layer`; `vtable+0xA4`: `a0 + 24*i +
0x26C`) name the records:

- slot `i` at `layer + 0xBC + i*0x6C`:
  - `+0x00` — raw UTF-16 player name (32-unit buffer, human slot only; live
    "1111111111"). **No LUI id word in front** — the first implementation reused
    `ReadU16Ascii` (which reads from node+4) and truncated the first two characters
    ("player 11111111" from "1111111111" in the live proof); fixed by decoding
    straight from the slot and host-tested with the 10-character name.
  - `+0x40` team (0 = A, 1 = B; live 0,0,1,1), `+0x4C` is-CPU (0 human, 1 CPU),
    `+0x50` CPU level index `0..4` -> messages 506..510 (Very Weak, Weak, Normal,
    Strong, Very Strong; live Normal=2, changed to Strong=3 by right on the 4P row),
    `+0x54` = 1 for the human slot only.
- character variant `i` at `layer + 0x26C + i*0x18`, field `+4`: variant < 70
  resolves through `VAR_MSG[0x08A72100][variant]` -> message id; 70 = random (live
  CPU slots 2/3 = variant 70 -> "Random"); live slot 1 variant 36 = Raditz, slot 0
  variant 0 = Goku, m4/tl120 slots 2/3 = 59 (Cell) / 65 (Super Buu).

Adapter speech (LOBBY OK? screen, rows 1P..4P then OK?):
`Lobby. 1P. Goku, team A, player 1111111111, 1 of 5.` on entry/WhereAmI and
`2P CPU. Raditz, team A, CPU Normal.` on row change. Each row fails closed on its own
(team > 1, CPU > 1, level >= 5, unknown variant, missing message, empty player name
-> the plain row label only). Live proof over `probe_lobby` / `probe_lobby2`:
`Lobby. 1P. Goku, team A, player 1111111111, 1 of 5.` and `2P CPU. Raditz, team A,
CPU Normal.`

### Battle tutorial pages — FOUND AND READ

The in-battle tutorial is the SAME page-object class as the field tutorial (vtable
`0x08A762A8`: title `+0x38C`, body `+0x388`) but reached through the modal dialog
pointer `DIALOG_PTR = 0x08B63D14`; `TUT_PTR` (`0x08AEF84C`) reads 0 while it shows.
Page list at `obj+0x84` (0x18 stride: `{id, 1, 2, bodyId, titleId, 4}`), page index
`+0x390`, page count `+0x384`.

Live story battle (ctx state 3, dump `battle_tut`): title id 21 "About Battle", body
ids 51..58, page count 8. A cross advanced body 51 -> 52 (page 0 -> 1); six crosses
closed the tutorial and ctx went 3 -> 4. `ReadTutorial` now tries `TUT_PTR` then
`DIALOG_PTR`; the speech adds `Page N of M.` when a page list is present, and the
dedup key includes the page index so two pages with the same body id cannot merge.
`TutorialPopupOnScreen` (cue/suppression) accepts either pointer. A normal confirm
dialog (`0x08A763E8`) at `DIALOG_PTR` is not claimed as a tutorial (host-tested).
Live proof: `Tutorial: About Battle. Reducing your enemy's Health to 0 in battle is
your goal. Page 1 of 8.`

### Pause list length — READ FROM THE GAME

`ui + 0x7C8` is the pause menu's row count (cursor at `ui + 0x7C0`): Free Battle 4
rows (Continue, View Skill Data, Re-select Character, Return to Main Menu), a story
battle pause 3 (no Re-select Character), Training 6. The adapter maps the cursor
through the corresponding row list; 0/out-of-range keeps the legacy six-row list
(fixtures, unseen states). Live dumps `d5_pause` and the story-battle pause show the
counts; host-tested for 4, 3 and the legacy fallback.

### Player name entry — the PSP system OSK (live: PPSSPP HLE)

The Option flow layer vtable `0x08A90EF8`; `R32(layer+0x10)` is the flow's active
ctx. When the name entry is up, that ctx has vtable `0x08A911A0`; the text-field
widget is embedded at `ctx+0x120`:

- `+0x128` capacity 32, `+0x12C` UTF-16 buffer pointer (live 0x91B6938), `+0x134`
  field max length **10**, committed-name pointer `+4`.

> **RETRACTION: `+0x134` is the field's MAX LENGTH, not the text length.** The
> earlier note ("length +0xF4 ... 0xa") read 0x134 while the text happened to be 10
> characters. Live 2026-12-25: after Circle (Delete) the buffer held 8 characters
> while `+0x134` stayed 10; typing two characters brought it back to 10; typing at
> 10 does nothing. The adapter therefore scans the NUL-terminated buffer for the
> text and uses `+0x134` only as a sanity bound (text longer than it refuses).

Grid: the dialog is PPSSPP's HLE of the PSP system keyboard (`sceUtilityOsk`), so the
cursor and in-progress text live in the emulator, not in game RAM — no RAM cursor
exists. Measured grid: 4 rows x 12 columns (normal / Shift), right wraps 12 cols
('-' -> '+' -> '1'), down wraps 4 rows (8 downs returned to row 1), entry resets the
cursor to top-left '1'. Rows: `1234567890-+`, `qwertyuiop[]`, `asdfghjkl;@~`,
`zxcvbnm,./?\`; shifted: `!@#$%^&*()_+`, `QWERTYUIOP{}`, `ASDFGHJKL:"``,
`ZXCVBNM<>?|`. (PPSSPP's shared Latin keyboard has a fifth symbol row; this field's
input type does not show it, so the adapter keeps its own 4-row table rather than
the 5-row shared `Core/osk_echo.h` grid.)

The guest buffer updates on EVERY key press, live (Circle took 10 characters to 8 at
once; Right Right Cross appended "55"; a cross at the 10-character limit did
nothing). The adapter reads that buffer as the name and speaks `Name <text>.` when it
changes; `Command::OskType/OskDelete/OskSpace` change the buffer and are announced
through the name watcher. `MenuNext/Prev/Left/Right` move the echoed grid cursor and
speak the key (`2.`); `OskShift` toggles the table (`W. Shift on.`); `OskFinish`
speaks `Finished. Name <text>.` from RAM. A non-printable or over-long buffer refuses
the screen (`This menu is not tracked yet.`). Live proof: `ne_a`/`ne_b`/`name0`
-> `Player name entry. Name 1111111111. Key 1.`; `ne_short` (after a live Delete)
-> `Player name entry. Name 11111111. Key 1.` — the 10->8 character live change
proves the scan.

Scoped negative: the first-run "Is this Player Name ok?" confirm was not reached.
The measured save saves immediately on Start and returns to the Option menu with the
header showing the new name (screenshots `opt_after`, and the load screen's "Player
Name: 1111111133"). Reaching the first-run prompt needs an empty save; an earlier
attempt that removed DATA.BIN and restarted PPSSPP did not reach it either, and the
save was restored from `C:/Users/Public/dbztt-work/DATA.BIN.bak`.

### System message dialog — FOUND AND READ (the WLAN-off error)

`DIALOG_PTR` with vtable `0x08A75898` is the game's system message dialog: title
message id at `+0x80`, body message id at `+0x84` (resolved through the UI message
table; the game also copies the body inline at `+0x9C`). One "Next" prompt.

Live (screenshots `mp_enter`, dump `mp_enter`): entering Multiplayer with PPSSPP's
WLAN off gives ids 434 "Communication error occurred." and 431 "The WLAN switch is
turned off.  Please turn\nthe WLAN switch on to connect." Adapter speech:
`Message. Communication error occurred. The WLAN switch is turned off. Please turn
the WLAN switch on to connect.` (title or body alone when only one resolves; the
plain refusal when neither does — all host-tested). The adapter never claims a
confirm dialog or a tutorial as a message.

### Multiplayer with WLAN enabled — reached live; room screens still unmapped

PPSSPP 1.20.4: `[Network] EnableWlan = False` in
`Documents/PPSSPP/PSP/SYSTEM/ppsspp.ini` is the WLAN switch the game sees; with
`EnableWlan = True` (and PPSSPP's own "Ad Hoc multiplayer: Relay server mode"
overlay) Main Menu -> Multiplayer opens the game's screens:

- **Select Room** (layer vtable `0x08ABC760`, `ctx = R32(layer+0x14)`): header
  "Select Room", the room list (empty with no peers) and a single highlighted row
  "Create New Room" with description id 406 "Create your own room, and wait for
  another player to Join." (dumps `mp_wlan_on`, `mp_selroom`).
- **Create New Room**: rows "Mode: Free Battle" (arrowed value) and "Use Custom
  Character: No", description "Select either "Battle Selection" or "Free
  Battle".", START Confirm / O Back. Confirm opens the room.
- **Room waiting screen**: header "Room", rows 1P..4P with the host's name on 1P
  ("1111111133" live) and "OK!", right side Host / Mode Free Battle / Custom No,
  message id 433 "Waiting for players to join."; O Back raises the confirm dialog
  "Closing Room. Are you sure?" (id 421, vtable `0x08A763E8` — the existing confirm
  reader covers it) (dump `mp_room`).

Card t_b864d039 mapped and implemented these three screens from live dumps; see
"Multiplayer room screens and Option menu rows (card t_b864d039)" below. Two points
from that earlier capture were retracted: the closing-room confirm raised by Circle on
the Room screen is vtable `0x08ABC618` (not the existing `0x08A763E8` confirm reader);
and the `0x08ABC760` layer state word is at layer+0x48, with node3's +0x9C stale after
leaving a room. Joining a room still needs a second PPSSPP/console on the ad hoc
network, which this single-instance environment cannot provide: peer joins, the
join-request dialogs and received room-list entries from a peer remain a scoped
negative. PPSSPP's own overlay (clock-frequency prompt, relay-server notice) is
emulator UI, not game RAM, and is outside any reader.

Live session hygiene: `ppsspp.ini` was restored to `EnableWlan = False` and DATA.BIN
restored from `C:/Users/Public/dbztt-work/DATA.BIN.bak` (sha1 match) after the run.

### Locked roster cells — still no lock flag (scoped negative)

Re-checked on `tr_roster_live` (roster grid screen) and the live dumps above: the
roster screen's grid ctx (`0x097CFA80`, vtable `0x08A73E18`, mode `+0x78`, selection
`+0x90`, name-plate pointer `+0x68`) carries no availability field; `VAR_MSG`
(`0x08A72100`) and `CHID_VARIANT` (`0x08A69720`) hold names only; a full-RAM search of
`tr_roster_live` for u8/u16/u32 arrays containing the roster's variant-id or
message-id sequence (Raditz/Nappa/Saibamen/Cui order) found none, and no per-cell
lock byte was found in the grid context. So "Locked" remains "no name plate at this
cell on this save" — the only observable — not a game lock state. Not claimed as a
lock flag.

### Option menu rows — mapped by card t_b864d039

Live on the measured save the Option list has **seven** rows: Volume Settings,
Controller, Camera, Install Data (value OFF), Change Player Name, Auto Save (value
ON) and Save. The list cursor is in the Option state object at `R32(layer+0x14)`
(vtable `0x08A91058`): `+0x70` is the focused row inside the 4 visible rows and
`+0x74..+0x84` is a 5-slot scroll window whose entries are consecutive mod 7.
`layer+0xA4` is the focused row's description message id (21000..21004, 21039,
21043 in table 1); it is `0xFFFFFFFF` while a submenu is open. Inline values come
from the shared UI manager `R32(0x08A7F708)+0x52C0`: byte +0x52C7 Install Data,
byte +0x52C8 Auto Save (1 ON, 0 OFF; message ids 21035/21036; magic bytes
`0x09090000` and `0x??030009` at +0/+4). The name-entry branch at
`R32(layer+0x10)` vtable `0x08A911A0` is unchanged and still checked first.
Details in `docs/design/dbztt-memory.md`.

### Verification (live dumps through the real adapter, 2026-12-25)

```
tl120      (MAP SELECT Time Limit index 1)   -> Map Select settings. Time Limit: 120. Row 1 of 4.
tl_next    (Time Limit index 3)               -> Map Select settings. Time Limit: 240. Row 1 of 4.
m4         (Music index 3)                    -> Map Select settings. Music: 4. Enigmatic Soul. Row 4 of 4.
probe_chapter (Dragon Walker chapter 1)       -> Dragon Walker chapter select. Chapter 1. Unknown Warrior from Another Planet.
probe_lobby   (LOBBY OK? cursor 0)            -> Lobby. 1P. Goku, team A, player 1111111111, 1 of 5.
probe_lobby2  (LOBBY OK? cursor 1)            -> Lobby. 2P CPU. Raditz, team A, CPU Normal, 2 of 5.
probe_lobby3  (LOBBY OK? cursor 2)            -> Lobby. 3P CPU. Random, team B, CPU Normal, 3 of 5.
battle_tut    (in-battle tutorial, page 0/8)  -> Tutorial: About Battle. Reducing your enemy's Health to 0 in battle is your goal. Page 1 of 8.
name0         (name entry, 10-char name)      -> Player name entry. Name 1111111111. Key 1.
ne_a          (name entry, edited to ...1133) -> Player name entry. Name 1111111133. Key 1.
ne_short      (name entry after a live Delete)-> Player name entry. Name 11111111. Key 1.
mp_enter      (Multiplayer, WLAN off)         -> Message. Communication error occurred. The WLAN switch is turned off. Please turn the WLAN switch on to connect.
```

Host suite after this card: 544 checks, 0 failed (542 assertion sites; floor 542).


## Multiplayer room screens and Option menu rows (card t_b864d039, live 2026-12-26)

Live session: PPSSPP v1.20.4, ULUS10537, `EnableWlan = True`, WLAN relay reachable;
save `DATA.BIN` unchanged (sha1 `909e599f...`). A room was created and waited
("Waiting for players to join."); no peer joined. Dumps in `C:/Users/Public/dbztt-work`:
`mp_d1` (Select Room), `mp_s_row0/1/3` (Select Room with a lingering own room entry),
`mp_c1..c6` (Create New Room), `mp_r1`/`mp_room` (Room waiting), `mp_close` (closing-room
confirm), `opt_row0..7` (Option list rows and scroll).

### Multiplayer shared layer (vtable `0x08ABC760`)

- `layer = R32(0x08B63CD8)`; `R32(layer+0x40) == 0x08ABC760`.
- Root state word `R32(layer+0x48)` (and `R32(layer+0x50) == state`): **1** Select Room,
  **3** Create New Room, **5** Room waiting. Retraction: the +0x48/+0x50 triple's
  +0x4C is **not** a state constant (`0xFFFFFFFF` in an empty Select Room, `0` once a
  room entry is listed, `2` in Create, `4` in Room); the reader ignores it. Node3's
  +0x9C is stale after leaving a room (stays 3 on Select Room), so it is not the screen
  discriminator either.
- Nodes (base = layer + rel, vtable at base+0x40): node2 at +0x70
  (vtable `0x08ABCA20`, Select Room list), node3 at +0x254 (vtable `0x08ABCBC8`,
  create/wait flow), node4 at +0x304 (vtable `0x08ABC828`, room panel). All three
  vtables are validated; a mismatch refuses the screen.
- **Select Room** (`state == 1`): node2+0xC0 u16 row flag: `1` = Create New Room
  (description id **406**), `0` = room-list entry whose inline UTF-16 name starts at
  node2+0xC2 (description id **407**). Live cursor steps changed only this flag and spoke
  `Room amle.` / `Select Room. Room amle.`; the lingering entry was our own closed room,
  not a peer. The entry's player count (`1 / 4`) was not mapped; joining and peer
  room-list entries stay scoped negatives.
- **Create New Room** (`state == 3`): focused row node3+0xA0 = `0` Mode, `1` Use
  Custom Character; settings word node3+0xA4 = bytes `[mode, custom, 1, 0]`, mode
  `0` Free Battle / `1` Battle Selection (msg **410**/**411**), custom `0` No / `1`
  Yes (msg **414**/**413**). Description ids 415/416. START opens the room. Invalid
  row/settings bytes refuse the screen.
- **Room waiting screen** (`state == 5`): network room state =
  `R32(0x08A78A28) + 0x1FF8`. Slot `i` name UTF-16 at `state + i*0x74`; +0x1D1 joined
  count (1..4), +0x1D2 mode byte (`<4` Battle Selection -> msg 411, else Free Battle
  -> msg 410), +0x1D3 custom != 0 -> Yes (msg 413) else No (414). Host is slot 0 (1P),
  the name buffer the panel draws as Host. Status: count 1 -> **433** "Waiting for
  players to join."; count > 1 -> **418** (decompiled, **unverified live** without a
  peer). Each slot/setting fails closed on its own (`2P name not readable.`, `Host
  name not readable.`, `Mode not readable.`, `Custom not readable.`, `Status not
  readable.`).
- **Closing-room confirm** (`mp_close`): Circle on Room raises a dialog whose vtable is
  `0x08ABC618` (module class, **not** the existing `0x08A763E8` confirm reader, so the
  earlier note that the existing reader covered it was wrong). Layout: +0x88 state `0`,
  +0x8C `0` (closing room -> message **421** "Closing Room. Are you sure?"), +0x90
  cursor `0` Yes / `1` No. Decompiled sibling states (1/2, join request message 419,
  etc.) are not reachable without a peer. Circle on Select Room still raises the
  old `0x08A763E8` confirm ("End connection and return to Main Menu?", message 524),
  already covered by the confirm reader.

### Option menu (layer vtable `0x08A90EF8`)

- `layer+0x10` ctx is the name-entry ctx (vtable `0x08A911A0`) when Change Player Name is
  active; otherwise `layer+0x14` ctx has vtable `0x08A91058` (Option list state).
- Cursor: `+0x70` = focused row inside the 4 visible rows (0..3); `+0x74..+0x84` (5
  dwords) = scroll window, consecutive mod 7. Focused absolute row = `(window[0] +
  cursor) % 7`. Live rows 0..7: `(0,0)->0`, `(0,1)->1`, `(0,2)->2`, `(0,3)->3`,
  `(1,3)->4`, `(2,3)->5`, `(3,3)->6`, `(4,3)->0` wrap.
- Rows: 0 Volume Settings, 1 Controller, 2 Camera, 3 Install Data (ON/OFF), 4 Change
  Player Name, 5 Auto Save (ON/OFF), 6 Save. `layer+0xA4` = focused row description id:
  21000, 21001, 21002, 21003, 21004, 21039, 21043 (table 1, ids 21000..21043);
  `0xFFFFFFFF` while a submenu is open.
- Values: manager `R32(0x08A7F708) + 0x52C0`; magic `R32 == 0x09090000`, bytes +4..+6
  `09 00 03` (byte +7 is the Install Data flag, so mask the dword for the magic check).
  Byte +0x52C7 Install Data, byte +0x52C8 Auto Save; `1` -> msg 21035 "ON", `0` -> msg
  21036 "OFF". Auto Save was toggled live ON -> OFF -> ON and the byte followed; Install
  Data OFF was read as 0, and the ON attempt was refused by the game (no Install Data on
  this memstick). Submenus themselves (Volume Settings, Controller, Camera, the ON/OFF
  popup) are not tracked yet; the Option list row keeps speaking while one is open.
- Live speech checks through the real adapter over dumps:

```
mp_d1 / mp_s_row0   Select Room, Create New Room -> Select Room. Create New Room.
mp_s_row1           Select Room, room entry       -> Select Room. Room amle.
mp_c1               Create row0, Free/No          -> Create New Room. Mode: Free Battle. Use Custom Character: No.
mp_c4               Create row0, BattleSel/Yes    -> Create New Room. Mode: Battle Selection. Use Custom Character: Yes.
mp_r1 / mp_room     Room waiting (1P host)        -> Room. 1P 1111111111, OK!. 2P empty. 3P empty. 4P empty. Host 1111111111. Mode Free Battle. Custom No. Waiting for players to join.
mp_close            Closing-room confirm          -> Confirm. Closing Room. Are you sure? No is selected.
opt_row0            Option row 0                  -> Option. Volume Settings, 1 of 7.
opt_row3            Install Data OFF              -> Option. Install Data: OFF, 4 of 7.
opt_row5            Auto Save ON                  -> Option. Auto Save: ON, 6 of 7.
opt_row6            Save                          -> Option. Save, 7 of 7.
opt_row7            wrap to Volume Settings       -> Option. Volume Settings, 1 of 7.
```

Host suite after card t_b864d039: 611 checks, 0 failed (609 assertion sites; floor
609, raised from 570).

## Title screen and first-run path (card t_72b02c94, live 2026-12-26)

**Why the Main Menu never tracked on a fresh boot.** The Main Menu check was right all
along (live: vtable `0x08A84748`, ctx row 0, window consecutive mod 7). The screen before
it was untracked: pressing START at the title raises a 3-row menu (New Game / Load Game /
Install Data) on a different layer, vtable `0x08A8E850`, so every menu key returned
kMenuNone and spoke "Menu rows are not tracked yet." With the measured save in the
memstick the default row is Load Game (1) and loads straight to the Main Menu; a fresh
install starts with New Game (0) and needs the whole first-run path.

**Measured layout.**

- Title layer: `R32(0x08B63CD8)` -> +0x40 = `0x08A8E850` on both the attract "Press
  START Button" splash and the title menu (the attract battle itself uses layer vtable
  `0x08A710F8`). The splash leaves the cursor word 0, so the menu is identified by its
  three UI animation-state fields: splash `(0,0xFFFFFFFF,0)` -> `(2,1,2)` -> `(3,2,3)`,
  opening `(4,2,4)` for ~0.5 s, settled menu `(5,4,5)` steady.
- Title menu cursor: layer+0x94, 0..2 = New Game, Load Game, Install Data. Wraps 2->0 and
  0->2. Default 0 without save data, 1 with.
- Boot autosave notice and the first-run notices ("Enter Player Name.", "Player Name has
  not been entered.") are popup class `0x08A75AD8` hosted as the ACTIVE LAYER (page 0,
  count 1; body ids 878 and 1044), not at `DIALOG_PTR`.
- "Is this Player Name ok?": layer vtable `0x08A8ECE0`, cursor layer+0x7C (0 Yes, 1 No,
  default No). "Save the Save Data to storage media?": layer vtable `0x08A763E8`,
  cursor layer+0x7C (0 Yes default, 1 No). `DIALOG_PTR` is 0 on both.
- First-run player-name entry: while the PSP system OSK is up `LAYER_PTR` is 0 and the
  name-entry context is at static `0x08A8F424` (ctx+0x04 class marker `0x08A8ED68`); the
  text field is at ctx+0xB0 (UTF-16 buffer pointer), +0xB4 mode 2, +0xB8 max length 10.
  The buffer updates on every key press (`11aadd` live).
- The PPSSPP savedata dialog (NEW DATA / Load completed) is emulator UI, not game RAM.
- After New Game is saved the Main Menu reads vtable `0x08A84748`, ctx row 0, window
  `[0,1,2,3,4]`.

**Adapter (Core/dbztt_adapter.cpp).** `kMenuTitle` ("Title menu. New Game, 1 of 3.") only
at `(5,4,5)` and cursor < 3; the splash speaks "Title screen. Press Start to open the
menu." on entry, Where Am I, Status and menu keys; the layer-hosted popup is read as a
Message through `ReadPopupPages`; the two layer-hosted confirms read through the existing
confirm path; the first-run OSK reuses `kMenuNameEntry` through `ReadNewGameNameEntry`.
Host suite: 646 checks, 0 failed (floor 646).

## Menu D-pad echo (card t_0473f8a6, live 2026-12-26)

**What was wrong.** Pressing the D-pad on a tracked menu spoke the row the cursor had
just LEFT: at the Title menu Down from Load Game said "Load Game" while the cursor moved
to Install Data; the same on the Main Menu. Two causes, both shared by every adapter's
pad echo:

1. **The echo read RAM inside the press handler, before the frame consumed the input.**
   `PspGameSession.pressButton` calls `set_button` then `forwardPadEcho` -> `poke_command`,
   and the adapter's `Command` ran synchronously there. PPSSPP latches and polls the pad a
   frame or two later again (measured on-device: 2 core frames alone still raced, and a
   held D-pad can move the cursor more than once), so `ReadMenu` saw the old cursor.
2. **The frame watcher's correction could be lost, and there was no shared value key.**
   Both the echo and `MenuWatch` passed `Say(text, "menu", ...)` with NO dedup key
   (`dbztt_adapter.cpp` `Say`), so the queue's dedup was not what dropped the line: the
   watcher's Normal row line (default 1500 ms expiry) expired while the High echo's
   estimated speech (~2 s for "Title menu. New Game, 1 of 3.") was still in flight. The
   announcement queue's dedup contract is that the VALUE belongs in the key anyway.

**Fix.** `Core/pokecore.cpp` defers pad-echo commands (`MenuNext/Prev/Left/Right` and the
`Osk*` echoes) queued by `poke_command` and dispatches them in `EndFrame`, after the frame
that consumed the button and after every player pad button is released (plus two frames),
before the adapter `on_frame` hook. The echo therefore reads the settled state and the
frame watcher runs after it. `Core/dbztt_adapter.cpp` puts the settled menu state in the
dedup key (`MenuRowKey`: kind, cursor, item index, panel, hash of the row line) shared by
the echo and `MenuWatch`: an identical repeat of the row the echo just spoke is suppressed
as a duplicate, a moved cursor or changed value gets a new key and always speaks.

**Verified on the Android emulator** (AVD test34, x86_64, Android 14, fresh local build,
`dbztt.cso` and the measured save). Speech is the app's `[speech]` logcat line; Where Am I
was checked after every press:

- Title menu: Where -> "Title menu. Load Game, 2 of 3."; Down -> "Title menu. Install Data,
  3 of 3." (Where: Install Data); Down -> "Title menu. New Game, 1 of 3." (Where: New
  Game, wrap 2->0); Down -> "Title menu. Load Game, 2 of 3." (Where: Load Game).
- Load Game (Cross on the PSP Load screen, Circle to close) -> Main Menu: Where -> "Main
  Menu. Dragon Walker, 1 of 7."; Down -> "Main Menu. Battle Selection, 2 of 7." (Where:
  Battle Selection); Down -> "Main Menu. Free Battle, 3 of 7." (Where: Free Battle); Down
  -> "Main Menu. Multiplayer, 4 of 7." (Where: Multiplayer).

Host suite after the change: 651 checks, 0 failed (floor 649); `announce-test.sh`,
`systems-test.sh`, and `audit-adapter-speech.py --check` clean.

