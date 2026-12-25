# DBZ Tenkaichi Tag Team story, tutorial and mission reading

Research record for the story/cutscene reader, the tutorial popup reader and the live
mission title/objective list in `Core/dbztt_adapter.cpp`. Game: ULUS10537 v1.00 (USA).
Everything below is read-only main-RAM inspection plus host tests; the adapter never
writes RAM. Memory map constants live in `docs/design/dbztt-memory.md`.

## Why the earlier "no line cursor" negative was wrong

The earlier pass scanned the resident UTF-16LE text for changes between two dumps 25 s
apart and found the text corpus static, so it concluded the displayed line could not be
tracked. That probe answered a narrower question: the *text bytes* never change. The game
does hold the *current line's message id* in the live cutscene UI objects, and the objects
are reached through the field screen layer it already knew.

## How the live line was found

1. A log-only CPU breakpoint on the engine message resolver `FUN_0883ee74` showed which
   ids fire during a cutscene: 10907/10908/10909 with `ra=0x089d09c4` (prologue
   narration page) and 10913 with `ra=0x08acdfe4`/`0x08ace0bc` (dialogue box). The
   resolver receives the id in `$a0`, so it identifies the message table and the ids.
2. Disassembling the draw routine at `0x08acd800..0x08ace2c4` showed it reading the
   message id from the node fields `+0x90` (speaker name id) and `+0x94` (line id) and
   resolving them through `0x089d09b4`.
3. The objects were located by scanning RAM for their vtable words and then confirmed
   through the static layer pointer chain:
   - `layer = R32(0x08B63CD8)`, `layer+0x40 == 0x08AEC540` (field screen layer)
   - `node = R32(layer+0x90)`, `node+0x40 == 0x08AED040` (dialogue node)
   - `node+0x90` speaker name id, `node+0x94` line id
   - `link = R32(node+0x0C)`, `narr = R32(link)`, `narr+0x40 == 0x08AEE2F8`,
     `narr+0x44 == 0x08AEF150`
   - `narr+0x98` active narration segment count (0..3), ids at `+0x74/+0x78/+0x7C`.

## Live observations (PPSSPP v1.20.4, WebSocket debugger)

- Prologue narration page: `narr+0x98 = 3`, ids 10907/10908/10909, node line id 0.
- Chapter page: `narr+0x98 = 1`, id 10916 ("Goku was heading for Kame House with his
  son Gohan, born to him and Chi-chi..."), then 10917 after one cross press.
- Raditz dialogue: `node+0x90 = 1131` ("Raditz"), `node+0x94 = 10913`; narration count 0.
  Pressing cross advanced to name id 1109 ("Goku") and line 10918 ("Hey, Gohan!! Where
  are you!?..."), later lines through 11062 in the same chapter.
- Field after the cutscene: node line id 0, narration count 0, layer still the field
  layer; the story reader stays silent and the field reader owns the screen.
- Re-entry: restarted the story and re-advanced to the same pages; the same ids appeared
  on the same objects, and a fresh RAM dump again resolved to the same lines.

### Trap: `node+0x18` is not an active flag

In the first session `node+0x18` read `0x00010000` on the Raditz line. In a re-entry
session the identical Raditz line (name 1131, line 10913) had `node+0x18 = 0`. A reader
gated on that bit fails silently on the second boot. The line id at `node+0x94` is the
liveness signal: the game clears it to 0 when the box closes or a narration page shows.
The host test fixture therefore writes 0 there, matching the re-entry observation.

### Trap: a one-word "run" is the node itself

The story-script ids live in contiguous runs in the loaded chapter script (copy at
0x08FFA03C..0x08FFF6B0: 10907..11062 = 156 ids; a second copy at 0x08F9ECFC holds the
same run). A naive scan of aligned u32 words in the story id range also matches the
dialogue node's own `+0x94` line id, producing a bogus "line 1 of 1" whenever no script
run is present. Requiring a run of at least two consecutive ids removes that false
positive; real runs are dozens of lines. Non-id words between the script records are
ignored (the records carry other fields between the ids), so the scanner only breaks a
run when a new in-range value is not `previous + 1`.

## Story text resolution

The engine's resolver scans the 16-pointer array at `0x08A78EF8` for a table whose id
range contains the id. In the measured session the story lines were in `MSG_TABLES[1]`
(ids 10000..11208, UTF-16LE, `\n` line breaks) while UI texts (menu rows, tutorial
pages, mission titles, speaker names) were in `MSG_TABLES[0]` (`0x08C73540`, ids
40..109 and names). The adapter:

- validates a message table header exactly like the engine's loader (byte 0 = 100, u16
  min/max, per-language u16 base, offset table from +0x48, offsets at least header size);
- resolves story lines only through the story table and all other live strings through
  whichever table holds the id;
- decodes UTF-16LE flexibly: line breaks and whitespace fold to one space, control units
  and U+2026 ellipsis / U+00AE registered sign become spaces, other non-ASCII is UTF-8
  encoded (curly apostrophe U+2019 survives), and any line with no letter or digit is
  rejected; speaker names are strict printable ASCII, one line, under 30 chars.

## Tutorial / help popup

The "About Mission" pages over the field map are a separate page object (decompiled
renderer `FUN_08a39240` at `0x08a39240`):

- static `0x08AEF84C` holds the page object (heap; observed `0x09A71280` and
  `0x09A712C0` in two sessions);
- `R32(obj+0x40) == 0x08A762A8`;
- title message id at `obj+0x38C` (13 = "About Mission");
- body message id at `obj+0x388` (23 = "When a number of missions are accomplished,
  stage is cleared."; 24 = "Press the START button at any time to confirm the current
  Mission.");
- inactive page holds `0xFFFFFFFF` in the fields (or 0).

Screens captured live: page 1 "About Mission" + the mission-count explanation; page 2
same title + the START-button explanation; a following page "About Movement" + "Fast
Movement uses Ki...". The adapter announces "Tutorial: <title>. <body>" once per page
change, suppresses the field reader while the popup is up, and repeats the page on
WhereAmI/Status/NextUnactedAlly.

## Mission title / objective list

The pause banner ("Mission / Find Gohan!!") is rendered by the shared UI manager:

- `mgr = R32(0x08A7F708)`;
- `pack = R32(mgr + 0x4230)`; four bytes, each 0 = empty or message id `0x41 + byte`;
- getter `0x08A824C8(index) -> id`, count fixed at 4 by `0x08A82534`;
- the story script adds/removes entries through `0x08A8253C` / `0x08A825F4`; the
  decompiled callers are `FUN_08849e4c` (add objective) and `FUN_08849cb8` (remove
  objective), which also update the field HUD objective through `0x08ACF018`;
- the pause banner loop at `0x08AD92D4` calls `0x08A824C8` and resolves ids >= 0x42
  through the resolver.

Live values measured across nine dumps from two sessions: `pack = 0x00000001` (id 66
"Find Gohan!!") throughout the field, during the tutorial popup and with the field pause
open; `pack = 0` during the prologue, chapter narration and the Raditz dialogue. The
manager object address `0x08E0D700` was identical in all nine dumps. The adapter
announces "Mission: <title>" when the list appears or changes while the field owns the
screen, and WhereAmI/Status include it.

## Host tests

`Core/dbztt_adapter_test.cpp` sections 17, 18 and 19 use synthetic RAM for the layer,
node, link, narration, tutorial page and UI manager objects, the story/UI message tables
and a planted script run. They cover: story entry and line advance with speaker names,
unchanged frames staying quiet, line N of M, WhereAmI/Status, re-read, next/previous
preview and block-edge refusals, narration multi-segment join and stale trailing slots,
newline folding, UTF-8 apostrophe, punctuation-only and control-only lines skipped,
unnamed dialogue, out-of-table narration slot refusal, wrong node/layer vtables, missing
script run fallback, scene re-entry, tutorial page changes, body-only pages, unreadable
tutorial bodies and mission list changes/refusal.

## Scoped negatives and limits

- The story-battle mission id field behind the battlefield is not used; the packed
  objective list is the live mission state the pause banner renders. No battle-specific
  mission id was tested.
- Mission title announcements are gated to the field screen (not cutscenes, tutorials or
  battles); WhereAmI/Status include the mission line whenever it is live and no story or
  tutorial popup is showing.
- Only the four list slots the UI manager exposes are read; whether later chapters use
  more than one simultaneous objective entry was not observed live (all live dumps
  showed one entry), so the "then" join is host-tested with synthetic two-entry data.
- The narrator's nameplate (speaker id on narration pages) is always 0; narration is
  spoken without a speaker. Only the dialogue node names speakers, from the game's own
  nameplate id.
- Line N of M depends on the loaded chapter script being resident as ascending id runs;
  when no run is found the adapter reports the line without a number rather than
  guessing.
- Control tutorial pages inside battle screens (if any) were not reached; only the field
  "About ..." popup was verified live.
