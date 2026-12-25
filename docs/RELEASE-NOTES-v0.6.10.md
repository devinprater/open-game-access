# Open Game Access v0.6.10 — Dragon Ball Z: Tenkaichi Tag Team, the menus, battle and field readable

**The short version:** Tenkaichi Tag Team now has a reader for the front-end menus, character
select, MAP SELECT, character customization, the 2v2 tag-team battle with named fighters and
health and ki cues, the result screens, the Dragon Walker field position and heading, and the
story cutscene lines with the game's own speaker names. Both the iPhone and Android apps expose
the same reader commands. Every address was measured live in the PPSSPP core on the development
machine, and every reader check is a host test.

## What a blind player can do in Tenkaichi Tag Team now

### Menus

The main menu (all seven rows) and its ladders are read from the game's own menu contexts:
Battle Selection, Training, the Yes/No confirm dialog, the Free Battle team setup and LOBBY
summary, the 1P pause menu, the post-battle menu, the Customize submenu, the Character Select
roster grid (48 cells, with the character's name read from the screen's own name plates) and
Custom panel, the MAP SELECT stage carousel (11 stage slots) and its settings rows, plus the
1P pause and the result screen's post-battle menu. The highlighted row is announced when it
changes and re-read on the menu keys, and the MAP SELECT settings row names (Time Limit,
Senzu Team A/B, Music) are spoken.

### Battles and results

The 2v2 tag-team battle reads the four fighter slots from their heap-located array, resolves
each character's name from the game's own character-to-name chain (Goku, Vegeta, Saibamen,
Dodoria, Android #19, Dr. Gero and others), and speaks the matchup, both teams' health and the
timer on Where Am I, exact health and ki per fighter on Status, and the lock-on target. Damage
bands (below half, critical), partner down, knockouts, ki full/empty/low and the 30, 10 and 5
second countdown callouts are announced as they cross, with "Time up." at the end. On the WIN
and LOSE result screens the reader speaks the outcome, health percent, max hits, max damage,
total points and total score, then the post-battle menu row.

### Dragon Walker field

The field screen speaks position, the measured heading (stale after a stop, and "Stopped." is
spoken), the live mission title and objective list, the "About Mission" tutorial pages when
they appear, and refuses cleanly with "Dragon Walker. Position unreadable." when the position
triple is intermittent, as it is while flying. There is no positional cue for this field yet.

### Story cutscenes

The reader follows the game's own dialogue and narration line ids and speaks each new line as
you advance, with the speaker's name when the game provides one. Where Am I and Status give the
line, its number and how many there are in the run; Next and Previous item (and Left and Right
in a cutscene) preview the adjacent line; "Story scene." is announced on entry.

### The same commands on both platforms

iOS and Android now expose every query this adapter answers: Where Am I, Next and Previous
item, Previous and Next value, Status, Next waiting ally (the re-read key) and Copy state to
log.

## Measured

On the host, against the game's live memory for the addresses and synthetic memory for the
reader:

    Tenkaichi Tag Team adapter host tests                 353 checks, 0 failed
    every adapter host suite                              pass
    Android APK, built from this tag                      verified by the release workflow
    iOS device IPA, built from this tag                   verified by the release workflow

The addresses, the screen captures and the negative searches are recorded in
`docs/design/dbztt-memory.md`, `docs/research/dbztt-adapter-gaps.md` and the research log
`docs/reverse-engineering/dbz-tenkaichi-tag-team.md`.

## What is still not proven

**No phone has run this reader yet.** Every address was measured through the desktop PPSSPP
core, and every reader check is a host test. The on-device speech check on iOS and Android is
still owed.

Inside the game, these are still open and are refused or silent rather than guessed:

- Story-battle team membership: the side rule is measured in Free Battle and Training only.
- Battle event calls: Ready/Fight intro calls, guard-breaks, counters, ring-out bounds and
  in-fight distance.
- Field HUD numbers: the Dragon Walker health bar, ki gauge and badge counts are not tracked
  yet and the reader says so.
- Objective position or direction in the field, and any positional audio cue for this game
  (no host-side cue snapshot exists for it yet).
- Menus not mapped: Select Form and Select Color sub-panels, Multiplayer (the game's WLAN-off
  dialog was the only reachable state), the MAP SELECT settings values, Dragon Walker chapter
  select, the Customize stat gauges, LOBBY per-slot fighter names and tutorial pages shown
  inside battle screens.
- Story narration carries no speaker name, and "line N of M" needs the contiguous id run found
  in the loaded chapter script.

## Also in this release since v0.6.9

- R3 (Guide) now falls through from the Menu state to Guide for adapters that select with it,
  and in Another Road R3 selects the field beacon target, pinned by identity.
- The merged Android app calls itself Open Game Access rather than melonDS Dev.
- DQ9's adapter had no case in the iOS command allowlist; its full command set is now exposed
  on both platforms.
- The [README](https://github.com/devinprater/open-game-access#readme) lists the state of every
  game and console.
