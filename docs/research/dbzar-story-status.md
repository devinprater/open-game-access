# DBZ Another Road — story mode: FINAL STATE (parked here deliberately)

This is the one-page handoff for the Another Road (story mode) work. It states what is **solved**,
what is **open**, and exactly where to start if it is picked up again. Read this first; the
per-topic documents are linked at the bottom.

## Solved — verified against the running game

### The message text is readable (MSG-ID → text)

`FUN_000da040` is the loader, and its decompile **is** the format spec:

```
byte 0     '#' = not loaded, '!' = loaded      (measured: '#' on disk, '!' in RAM)
+0x01      "MSG"
+0x12 u16  COUNT
+0x14 u32  RELATIVE offset -> array[COUNT] of u32, relative to base  = message NAMES (ASCII)
+0x18 u32  RELATIVE offset -> array[COUNT] of u32, relative to base  = message TEXT (UTF-16LE)
```

`text(id) = base + rel( array_at(base+0x18)[id] )`.

⛔ **The text is UTF-16LE.** A plain NUL scan truncates every string to one character.

**Resolved: 7,485 messages** — 3 containers in `EBOOT.dec` (160) and **287 in `data_sys_us.afs`
(7,425)**. English, original line breaks.

Id structure:

| pattern | meaning |
|---|---|
| `MSG_AR_<chapter>_<scene>_<line>` | story cutscene line |
| `MSG_AR_CLEAR_<nn>` | the 24 chapter clear conditions ("Defeat Dabura!", "Gather 7 Dragon Balls…") |
| `MSG_AR_CITY_<nn>` | the 24 city names (East Village, Dende's Village, …) |
| `MSG_AR_FIELDPLAY_<nnn>` | in-level strings (Senzu prompts, Dragon Ball finds, "Clear Condition") |
| `MSG_AR_AFBT_<n>` | 528 battle quips |
| `MSG_MN_ZT_CH_<n>` | Z Trial conditions |
| `MSG_DR_<nnn>_<A\|B>_<nnn>` | the drama script — **still JAPANESE in the US build** |

### Story-mode state

| what | ELF vaddr | RAM | note |
|---|---|---|---|
| Another Road mode flag | `0x1B11D4` | **`0x89B51D4`** | measured **0 → 1** on entering |
| chapter index | `0x1B11D5` | `0x89B51D5` | does **not** move when browsing |
| chapter table | `0x1B11D8` | `0x89B51D8` | 7 entries `0x601C5, 0x601C5, 0x601C3, 0x601C4, 0x601C8, 0x601C6, 0x601C7`, then 0 |
| chapter records | `DAT_001b0b18` | — | 320-byte (`0x140`) records, via `FUN_00031484` |
| pointer to the active story container | — | **`0x8AB7C0C`** | equals the container base; advanced `0x70` on a scene change |

The whole `[AR]` state machine is decompiled and tabulated (FIELD EVENT, BATTLE MODE, BTL START,
GAMECLEAR, GAMEOVER, BACK TO MENU, FIELD RESULT, CITY UPDATE/DRAW, PAUSE, ESCP MSG). AR state
struct base = `0x6b90` (`FUN_000213c4` returns it; 33 callers).

### The story reader

`psp-ar-story-reader.mjs` — reads the live story text off the running game. Modes: `--probe`,
`--list`, `--speak`, `--json`, and a follow mode.

**Verified against the screen four times:** on-screen "Goku suffered and died of a hea…" ↔
`MSG_AR_000_00_001`; "It is a world overcome with despair…" ↔ `_002`; "This world's lone surviving
war…" ↔ `_003`; "In the ensuing battle with the androids…" ↔ `_004`.

**Mechanism:** story containers load **on demand** — at the menu only the 3 system containers are
resident; a cutscene loads an extra `#MSG` container from `data_sys_us.afs`. The reader finds it and
parses it directly.

## Open — and this is where it was parked

### 1. "Which line is showing right now" — breakpoint probe executed; adapter ships its own position

**Still open as an automatic signal, but the breakpoint lead is now MEASURED** (2026-12-24):

- A READ data breakpoint on the container's text-pointer array (`container + 0x18`,
  `size = count * 4`, `type:"read"`) **does fire** — once per line advance, when the engine
  fetches the line's text pointer. At the halt `s3` = container base, `s0` = the line's name
  string, `s1` = the entry INDEX (e.g. 14), `s4` = index * 4, PC inside `FUN_000d9c54`.
- The call chain is the script VM: `FUN_000d9c54(name, NULL)` <- `FUN_000cf870` (a VM string
  opcode) <- the VM dispatch at RAM `0x08949C20`. The name comes from the VM context:
  `name = [ctx + 0x20] + *([ctx + 0x2C])` (`ctx` was heap, e.g. `0x09AEC040`; string pool
  `0x08BA13E4`). After resolving, the opcode calls `FUN_00136C04(0, 0, textPtr)` to queue the
  text for drawing.
- **Why it still cannot drive the adapter**: an adapter cannot set a debugger breakpoint; the
  VM context is transient (it advances past the operand within a frame — read between lines it
  is idle, `+0x2C` zeroed); and full-RAM scans found NO word outside the container pointing at
  the current line's name or text. The two-slot cache the opcode writes
  (`0x08AB7B14` index, `0x08AB7B20` slots) holds **text render objects**, not a line index.
- **What the adapter ships instead** (2026-12-24): the active story container pointer
  `0x08AB7C0C` (static `0x33FBC` + relocation `0x08A83B50`) is live-verified — it equals the
  container base (`0x08BA2340`, 27 entries `MSG_AR_001_04_000..026`) while a cutscene's dialogue
  is on screen and reads 0 in field play, battles, menus and after the scene unloads. The
  adapter validates the container (`!MSG`, count, both pointer arrays, every name as
  `MSG_AR_<digits>_<digits>_<digits>`), announces "Story scene." plus the first readable line
  on a scene change, and keeps its **own line position** for the reader keys: Next/Previous
  item step, the re-read key repeats the current line, WhereAmI/Status give position and line.
  The game's own advance button is NOT echoed, so the reader never claims the screen shows its
  line. Proof on a live cutscene RAM dump: `scripts/dbzar-story-proof.cpp` (the real adapter,
  real container, 27 lines).

⛔ Do **not** hook `FUN_000d9bdc`. Do **not** chase `0x8AB7C10`.

### 2. Chapter Select's browse cursor

**Answered structurally, not as an address.** `FUN_00008590` is a **map/graph renderer**: it walks
32 ten-byte entries from the 320-byte chapter record, each holding a grid position in nibbles (high
= X, low = Y) plus up to 3 links to other nodes, drawing links when a node is inside the camera
window (`DAT_001ac2a1`/`DAT_001ac2a2`). So Chapter Select is a **map, not a list** — which is why
every list-shaped hunt returned nothing. A map has no linear cursor to find.

A story reader does not need it: entering a chapter sets `DAT_001b11d5`, which is readable.

## ⛔ The recurring trap on this game (now written into the skill)

**A RAM diff is worthless unless the screen is first CONFIRMED SETTLED.** Cutscene text animates
continuously and scenes transition; three separate diffs were saturated this way (50,301 / 58,433 /
101,917 words changed, when a cursor move is a handful). Verify two screenshots are byte-identical
before trusting any diff, and advance exactly one line between dumps.

## Project conventions worth keeping

- `RAM = 0x08804000 + ELF vaddr` for **this build** (derived 5 ways). Derive per build — do not inherit.
- ⛔ The ELF has a uniform **`+0x74` file-offset ↔ vaddr skew**. Searching the file by vaddr finds
  nothing; add `0x74`.
- ⛔ `iRam`/`cRam` addresses from Ghidra are **not** trustworthy here (`FUN_000213c4` "returns
  0x6b90"; `cRam00099dac` lands in `.text`). Trust only `.data` addresses a live probe confirms.
- `FUN_00008590`'s chapter records are **graph nodes**, not a list (above).

## Topic documents

| document | contents |
|---|---|
| `dbzar-msg-resolver.md` | the `#MSG` format, the resolver, all 7,485 messages |
| `dbzar-story-reader.md` | the working reader + how it was verified |
| `dbzar-vm-hook.md` | **the PPSSPP breakpoint/register/stepping API map** (fully measured) |
| `dbzar-line-index-positive…` → `dbzar-line-index-negative.md` | the `0x8AB7C10` dead end |
| `dbzar-chapter-select-map.md` | Chapter Select is a map |
| `dbzar-story-mode.md` | the `[AR]` state machine and chapter data |
| `dbzar-charsel-reader.md` | the character-select reader (16 selectable / 8 locked) |

## Tooling (repo `scripts/` and `scripts/dbzar/`)

`psp-ar-story-reader.mjs` · `dbzar-story-proof.cpp` (real adapter vs a live RAM dump) · `msg_resolve_elf.py` · `msg_resolve_afs.py` · `psp-ar-containers.mjs` ·
`psp-ar-currentline.mjs` · `psp-ar-arrayptr.mjs` · `psp-ar-loghook.mjs` · `psp-ar-vmhook*.mjs` ·
`psp-ar-currentmsg.mjs` · `psp-ar-counter.mjs` · `psp-ar-story.mjs` · `pps-ar-anchor…` · plus the
Ghidra scripts `DisStory*.java`, `DisText.java`, `DisMsgApi.java`, `DisLookup.java`, `DisChSel.java`.
