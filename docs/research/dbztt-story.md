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
   - `narr+0x98` active narration segment count (measured 1..3; the class ctor's
     `+0x94` capacity is 8 and the renderer loops `k = 0..count-1` over
     `+0x74 + k*4`, i.e. up to `+0x90`).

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
- Only the four list slots the UI manager exposes are read. The story script adds and
  removes entries through `0x08A8253C` (add to the first empty byte) and `0x08A825F4`
  (remove, compacting later bytes down); a live list is therefore packed from byte 0,
  and the adapter now refuses a list with a non-zero byte after an empty one
  ("Mission text not readable.") instead of truncating it. Multi-objective missions are
  not reachable on the measured save; see the 2026-12-25 section below.
- The narrator's nameplate (speaker id on narration pages) is always 0; narration is
  spoken without a speaker. Only the dialogue node names speakers, from the game's own
  nameplate id. The decompiled narration class has no speaker/title id field at all;
  see the 2026-12-25 section below for the precise negative.
- Line N of M depends on the loaded chapter script being resident as runs of validated
  VM push-message records; when no run is found, or the runs disagree, the adapter
  reports the line without a number rather than guessing. See the 2026-12-25 section.
- Control tutorial pages inside battle screens ARE read (in-battle tutorial, live page
  1 of 8); the field and chapter-select "About ..." popups are read. The Dragon Walker
  chapter select's Trial Adventure details reward list ("Cleared a stage", "Obtained
  Item") is still DROPPED (scoped negative below).


## 2026-12-25 story remainders (card t_dd3dbb22)

Four remainders from the previous story card: the narration speaker question, the
multi-objective "then" join, robustness of "Line N of M", and other-context "About ..."
pages / dropped text.

### 1. Narration pages carry no speaker: scoped negative (decompiled)

Checked in the decompiled runtime module (`C:\Users\Devin Prater\oga-ghidra-ttmod`,
programs `modules.bin` 0x08AA0000..0x08B60000 and `mod1.bin` 0x08A81000..0x08A9FFFF)
and EBOOT (message resolver):

- **Narration class** (vtables 0x08AEE2F8 / 0x08AEF150). Constructor `FUN_08ae5264`
  initializes `+0x68`, `+0x6C` (-1), `+0x70`, `+0x94` (capacity 8), `+0x98` (count 0),
  `+0xC0` (1), `+0xC4` (0); `FUN_08ae547c` sets `+0x94` only. It has no name/speaker id
  field. Renderer `FUN_08ae5e00` reads count `+0x98` and the ids `+0x74 + k*4` (up to
  eight at `+0x74..+0x90`), resolves each with `FUN_089d09b4` -> `FUN_0883ee74(id,
  -1)` and draws them as one centred text block. It never reads or draws a name id.
- **Dialogue class** (vtable 0x08AED040). Constructor `FUN_08acc478`; renderer
  `FUN_08acdb94` (called through the vtable; the earlier note's `0x08acd800` is inside
  the neighbouring `FUN_08acd574` in Ghidra's view) reads the name message id at
  `+0x90` and the line id at `+0x94`, both through `FUN_089d09b4`, and draws the name
  as the title and the line as the message. No line-count/index field exists in the
  class either (fields `+0x80..+0x8C` are LUI child nodes, `+0x98` a u16 style word,
  `+0x9C` a scroll/counter, `+0xA0/+0xA4` a small state).
- **Message records** (`FUN_0883ee74`): the resolver takes an id, finds the table
  whose `u16` min/max (header `+2/+4`) contains it, indexes the per-language offset
  table at `+0x48` and returns a pointer to the UTF-16LE string. A record is text
  only -- there is no speaker field in the record format. Speaker names are separate
  message ids (e.g. 1131 "Raditz") pushed by the script and stored on the dialogue
  node's `+0x90`.
- **Live dump**: `d2.bin` (prologue narration page, count 3, ids 10907/10908/10909)
  reads `node+0x90 = 0` and `node+0x94 = 0` while the narration box is up; the adapter
  speaks the page with no speaker prefix.

Conclusion: narration pages truly have no speaker; the reader keeps speaking them
without a speaker, and the dialogue path keeps using the game's nameplate id. The old
"narration count 0..3" limit was replaced by the object's own capacity of 8 (ids at
`+0x74..+0x90`); pages with 4..8 segments now join in order (host-tested with 8).

### 2. Multi-objective "then" join: scoped negative, script-proven for chapter 1

The list itself is real (four packed bytes at `ui manager + 0x4230`, id = 0x41 + byte;
`FUN_08a825f4` fills the first empty byte, `FUN_08a8253c` removes and compacts), so two
or more entries can coexist structurally. They never did in any live dump, and the
loaded chapter 1 script shows why: the event-script VM (records `[u8 op][u8 flags]
[u16 argc][u32 args]`, parseable forward from the first push record at 0x08ffa038 in
`d2.bin`/`pro_cur.bin`/`dw_ch.bin`, 5,762 records to 0x09006108) adds and removes the
mission ids strictly one at a time through natives 0x10014 (add) and 0x10015 (remove):

- ADD 66 "Find Gohan!!" @0x8ffaf9c -> REM 66 @0x8ffbf7c
- ADD 67 "Head for Kame House!" @0x8ffc0d4 -> REM 67 @0x8ffca5c
- ADD 68 "Defeat Krillin!" @0x8ffcc40 -> REM 68 @0x8ffcff4
- ADD 69 @0x8ffed30 -> REM 69 @0x8fffd30
- later script section: ADD 96 -> REM 96, ADD 67 -> REM 67, REM 69 (no two ADDs between
  any two REMs)

No consecutive ADDs occur anywhere in the parsed stream, so no mission in the loaded
chapter 1 script has two live objectives at once. Missions tried live across the story
cards: 66 (found the field), 67 (talk event completed), 68 (story battle reached),
69 (only in the script, not driven live). The measured save lists only chapter 1 on the
Dragon Walker chapter select (1 row, 1 page), so no later chapter can be selected to
probe a multi-entry mission. The " then " join therefore remains host-tested (synthetic
two-entry packed list, ordered); it is not claimed live-verified. The list reader was
hardened: a non-zero byte after an empty byte (mid-update/stale image) now refuses as
"Mission text not readable." rather than silently truncating the objectives
(host-tested with pack 0x0100).

### 3. "Line N of M": validated push records, agreement, cache anchors

`StoryBlock` was rewritten. The old scan treated any aligned u32 word in the story
table's id range as a script id, split them into ascending-consecutive runs, required
at least two, and took the longest run containing the id. It had three weaknesses,
all fixed:

- **Record validation.** A candidate id now counts only when the four bytes directly
  before it are the VM push-message record header `00 0C 01 00` (op 0, flags 0x0C,
  argc 1). That is exactly how the loaded chapter script stores each line. Measured
  effect on the saved dumps: coincidental in-range words in `probe_chapter.bin` produced
  four bogus runs under the old scan (11051..11053, 11053..11054, 11052..11053 x2) and
  produce zero runs now; the real chapter-1 runs (10907..11062 = 156 ids, 10000..10023
  in blocks, 10729..10735, 11074..11079, 11080..11208) all carry the header, each
  present twice (two resident script copies) with identical numbers.
- **Agreement, not longest.** Every validated run that contains the current id must
  agree on (N, M). Two copies of the same chapter agree and still report "line 2 of
  16"; an id reused by two different blocks with different totals is refused
  ("Story scene." without a number), and more than 16 matching runs is refused too.
  A single validated push is not a sequence (it would read "line 1 of 1" for
  interleaved talk lines like 10731), so M >= 2 is still required.
- **Re-entry / chapter change.** The cache stores three anchors (the hit record, the
  run's first record, the run's last record) and re-validates them on every use
  (header plus id). A reloaded chapter or a moved script copy therefore rescans
  instead of answering from the old block; a rewrite that turns id 10011 from line 2 of
  16 into line 1 of 15 is reported correctly on the next call (host-tested). The
  scene-entry reset of `g_storyBlockGen` is unchanged.

Limit recorded rather than guessed: a scene whose story ids are NOT consecutive in the
script (e.g. the Turtle talk event, which interleaves 10729..10735 with 10000..10023)
is counted per contiguous push run (the observed sub-run); the VM scene boundary is
still not decoded, and no total is invented across a gap.

### 4. Other "About ..." pages and dropped text

- **Read now: the page-list popup** (class vtable 0x08A75AD8) reached through
  `DIALOG_PTR` (0x08B63D14): the Dragon Walker chapter select's "About Trial
  Adventure" help. Decompiled in EBOOT: ctor `FUN_08a2ebfc`, page-list fill
  `FUN_08a2f7cc` (8 page records at `obj+0x8B0`, stride 0x1C: `+0x00` title message
  id, `+0x04` body message id; count at `+0x8AC`, page index at `+0x89C`), inline
  body copy `FUN_08a2f264` (resolves `+0x04` and copies UTF-16 into `obj+0x9C`), draw
  `FUN_08a2fc3c` (resolves `+0x00` for the title line of the page and draws the inline
  body in the body widget). The adapter resolves each page's title id and body id
  through the UI message table and speaks `Tutorial: <title>. <body> Page N of M.`
  (1..3 live: title 142 "About Trial Adventure", bodies 143/144/145). It suppresses the
  chapter-select/field chatter and the field beacon like other tutorials, and the cue
  snapshot treats it as a popup on screen.
  - Live evidence: `tutmenu_full.bin` (PPSSPP live RAM dump, 2026-12-25 22:10) with
    the matching screenshot `shots/ch_details.png` (same instant: popup shows "About
    Trial Adventure" / "Many Trial Adventures await you on the stage."). The rebuilt
    adapter over the dump speaks `Tutorial: About Trial Adventure. Many Trial
    Adventures await you on the stage. Page 1 of 3.` Page 2/3 advance is covered by
    the host suite over the decompiled page layout; re-triggering the popup in this
    session's live run did not happen because the save already had it dismissed (the
    live chapter-select object at `layer+0x10` is the same class but with count 0 and
    `-1` page ids, and the adapter stays silent there -- verified on a fresh live dump
    `story_trial_details.bin` from this session while the Trial Adventure details
    panel was open).
  - Note for the record: the popup object is held at `layer+0x10` on the chapter
    select layer (vtable 0x08AEE090) and copied into `DIALOG_PTR` when active; on the
    boot "This game supports autosave" notice the same class IS the active layer
    (`layer+0x40 == 0x08A75AD8`). The adapter only claims the class at `DIALOG_PTR`
    with 1..8 valid pages, so the boot notice and other non-page uses stay untouched.
- **Read already (re-verified live on this session's dumps)**: the field "About ..."
  tutorial pages (`TUT_PTR` 0x08AEF84C, class 0x08A762A8; live `pro_cur.bin` and
  `d3_field.bin`: "Tutorial: About Mission. Missions are given at a stage. When the
  mission is completed the story progresses, Page 1 of 10.") and the in-battle tutorial
  (same class at `DIALOG_PTR`, 8 pages).
- **Dropped, scoped negative: Trial Adventure details reward list.** The chapter
  select Details panel (Triangle from the chapter select) shows "Trial Adventure" with
  rows "Cleared a stage" (message id 201) and "Obtained Item" (id 171), live dump
  `story_trial_details.bin` + screenshot `shots/trial_details.png`. Those ids occur in
  static/data tables (e.g. a (6, id, -1) table pattern) but no live widget/row array
  holding the current list was identified; the panel has no cursor and its text is
  assembled from the trial-adventure data, not from the tutorial page class. Left
  unspoken (the chapter select line is still spoken); recorded as the next screen to
  map rather than guessed.
- **Dropped, scoped negative: story battle result narrative.** No live story-battle
  result-screen dump was captured this session (the card's path is the field battle);
  the result reader still speaks the result record (outcome, health %, max damage, max
  hits, points), and no separate narrative text id was observed on a result screen.
  Message ids 2254..2261 near "Mission accomplished." (2255) are story-table dialogue
  lines (not referenced by the result record), so nothing is claimed for a results
  narrative.

### Host tests for this card

`Core/dbztt_adapter_test.cpp` (567 checks, 0 failed; baseline updated): the planted
script run is now written as real VM push records (`00 0C 01 00 <id>`); new checks
cover header-less in-range words being ignored (the old false-positive shape), a single
validated push yielding no number, two identical script copies agreeing, two conflicting
runs refusing the number, a rewritten script invalidating the cache and renumbering,
an 8-segment narration page joining in order (and unchanged eight-segment page staying
quiet), narration count above 8 refusing, the page-list popup at `DIALOG_PTR` (page 1/2/3
speech, unchanged page quiet, WhereAmI, page past count, count above 8, unresolvable
body), and a gapped mission list refusing.
