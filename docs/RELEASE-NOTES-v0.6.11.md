# Open Game Access v0.6.11 — Dragon Ball Z: Tenkaichi Tag Team, the gaps closed and heard on device

**The short version:** Tenkaichi Tag Team's reader grew the pieces v0.6.10 left open — the Dragon
Walker field HUD numbers and the objective's distance and bearing, sound cues (a centred battle
lock-on pulse, health-pitched hit beeps, a ki-full earcon, and a field objective beacon), the
remaining menus (Map Select values, Dragon Walker chapter select, LOBBY per-slot values,
in-battle tutorial pages, Customize stat gauges, Select Form/Color, player name entry), battle
intro calls and lock-target distance, live-verified story-battle teams, and the story line-count
remainders. The Name entry command now exists on both platforms and no longer moves the echoed
keyboard cursor. And for the first time the reader SPEECH was heard end to end on a device
image: an Android 14 x86_64 emulator ran Tag Team from the title screen through battle, menus,
story and the Dragon Walker field, speaking real reader lines.

## What a blind player can do in Tenkaichi Tag Team now

### Battle

Hear the matchup and the pre-fight Ready and Fight calls, then ask Where Am I for both teams'
health and the timer, or Status for each fighter's exact health and ki. Fighters are named from
the game's own character definitions. Lock-on changes, damage bands (below half, critical,
knocked out), partner down, ki low/empty/full, the countdown, and the distance in world units to
the fighter you are locked on are announced; with Battle cue sounds on, a centred pulse
quickens as you close on the locked enemy and hit beeps follow each damaged fighter's health
(your team on the left, enemies on the right), with an earcon when ki fills. Story-battle team
membership is now live-verified as well as Free Battle and Training. Win or lose and hear the
result panel's outcome, health percent, max damage, max hits, total score and points, then the
post-battle menu row.

### Dragon Walker field

Hear where you are (X, Y, Z), which way you are moving (measured from your recent movement, and
it says when the direction is stale), the live mission title and objective list, your health,
ki, Senzu and union stock, and the objective's distance and compass bearing. With Battle cue
sounds on, a destination beacon pans to the objective relative to your heading, quickens as you
close in, and chirps for height. Mission and tutorial pages are announced as they appear.

### Menus, story and name entry

The main menu and its ladders, the pause menu with the game's own row count, the post-battle
menu, Battle Selection, Training, Yes/No confirm, Customize and its stat gauges, Character
Select, Select Form and Select Color, the team setup and LOBBY summary with each slot's fighter,
team and CPU level, the Map Select stage carousel and its settings values (time limit, both
Senzu counts, the music track title), the Dragon Walker chapter select, the system message
dialog, and the in-battle About Battle tutorial pages are all read. On the player name entry
screen the live typed name and the key under the OSK cursor are echoed from the pad, Start
speaks the final name, and the Name entry command (game toggle 3) re-reads the current key and
name without disturbing the cursor. Story cutscenes and narration are read line by line with the
game's own speaker names, with line position and previous/next line preview; the About Trial
Adventure popup pages are read.

### The same commands on both platforms

iOS and Android expose the same nine commands: Where Am I, Next and Previous item, Previous and
Next value, Status, Next waiting ally (the re-read key), Name entry (game toggle 3) and Copy
state to log. The cue snapshot that drives the battle and field tones is polled by both
platforms.

## Heard on device

In an Android 14 x86_64 emulator (PPSSPP on the IR interpreter, Google TTS, TalkBack off), the
current main build spoke, through the app's own speech bridge: `Game started.`, `Not in a
battle.`, `Ready.`, `Fight!`, the battle lineup with fighter names, lock-on changes, `below
half`, `critical`, `knocked out`, `Ki low`, countdown callouts, `Post-battle menu. Rematch, 1 of
4.`, Main Menu rows with position (`Dragon Walker, 1 of 7` through `Option, 7 of 7`), the
Yes/No confirm, `Dragon Walker chapter select. Chapter 1. Unknown Warrior from Another Planet.`,
story narration and named dialogue (`Raditz: ...`, `Goku: ...`), `Story scene, line 6 of 156.`,
mission and tutorial pages, and field Where Am I: `Mission: Find Gohan!!`, `Position X 930, Y 0,
Z 950. Direction stale. Move to refresh. Health 30000 of 30000. Ki 200 of 200. Senzu 2. Union
stock 0. Objective 716 units east-southeast.`

## Measured

    Tenkaichi Tag Team adapter host tests                 570 checks, 0 failed
    every adapter host suite                              pass
    iOS device IPA, built from this tag                   verified by the release workflow
    Android APK, built from this tag                      verified by the release workflow

The addresses, screen captures, negative searches and the emulator run are recorded in
`docs/design/dbztt-memory.md`, `docs/research/dbztt-adapter-gaps.md` and the research log
`docs/reverse-engineering/dbz-tenkaichi-tag-team.md`.

## What is still not proven

- **No physical phone has run this reader**, TalkBack's screen-reader path was off (speech went
  through the app's own TTS bridge), iOS VoiceOver has not run it, and the cue TONES have not
  been heard on hardware (the emulator has no audio output; the rate, pan and timbre are
  proven by a host WAV render against real game audio).

Inside the game, these remain open and are refused or silent rather than guessed:

- The Dragon Walker field pause menu (Return to Game, See a Map, Customize, Return to Main
  Menu) is not tracked: it answers "Menu rows are not tracked yet."
- Entering the Dragon Walker chapter select screen itself answers "This menu is not tracked
  yet."; the chapter line is spoken on Where Am I and when the stage is confirmed.
- The Multiplayer room screens (Select Room, Create New Room, Room waiting) and the Option menu
  rows are unmapped.
- Guard-breaks, counters and ring-out bounds are scoped negatives; the roster-cell lock flag was
  not found; Select Form and Select Color are read in the Free Battle and Training flows only.
- Story narration carries no speaker name (the game has none), multi-objective joining is
  host-tested only, and the Trial Adventure reward list and any story-battle result narrative
  are not read.
- The title attract-demo battle re-speaks the full lineup as its timer falls; the app header
  shows "No game loaded" after visiting Settings or Games while a session keeps running.

## Also in this release since v0.6.10

- Dissidia 012: field position follows the copy that is actually moving and says "Position not
  updating; last known X, Z." when every copy stalls while you walk; the Start menu and Options
  resolve their menu arena from the live arena word; Where Am I lists pint orbs and R3 (Guide)
  steps through nearby gateways and orbs with the field beacon. (Not live-verified on device.)
- PSP audio: the audio ring's lead bound is halved to 50 ms and the core ring cut to 93 ms to
  remove the measured phone-speaker lag, and a dry ring now writes silence up to the lead bound
  so a Compose frame-clock stall on the Settings screen can no longer underrun and disable the
  AudioTrack.
