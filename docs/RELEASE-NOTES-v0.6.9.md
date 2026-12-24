# Open Game Access v0.6.9 — Dragon Ball Z: Another Road, the whole story readable

**The short version:** Another Road now has a reader for everything a player meets from the main
menu to the credits roll: the front-end menus, story cutscenes, the flying field mode with its
radar cue, the 1v1 battle HUD, pause menus and the post-battle result screen. Both the iPhone and
Android apps expose the same reader commands.

## What a blind player can do in Another Road now

### Menus

The main menu and its children are read from the game's own menu structures: Arcade, Z Trial,
Network Battle, Profile Card and its screens (Battle Data, Battle Log, Friend List, the editor),
Options and its submenus, character and partner select, Stage Select with node names, availability
and cleared flags, Team Edit, Customize, Booster Album, and the Booster Shop with its tabs, item
names, prices and your money. Pause menus speak for battle, training and the story field.

### Story cutscenes

The reader follows the game's own line counter through a story scene and speaks each new line as
you advance, announces "Story scene." on entering one, and answers Where Am I and Status with the
line, its number and how many there are. It skips empty and control lines, refuses outside a scene,
and falls back to its own line position when the counter cannot be read. Speaker names are not
mapped, so lines are spoken plain.

### Field mode and the radar cue

The flying map speaks the city in the worst shape first, how many cities are critical or hurt, the
enemy count, the full city list worst-first, each city's name, your own health, the mission
countdown and the Clear Condition and Mission text, the Senzu Bean counts for both sides, and the
nearest city in distance bands. The radar cue carries a bearing: stereo placement for direction,
pulse rate for distance and front or back, and a different tone for each kind of target. It also
reports altitude with a rising or falling chirp, so you can hear whether you are climbing.

### Battles and results

The 1v1 fight reader gives both fighters' names, health percent and ki, the timer, and announces
the matchup, the below-half and critical thresholds for each side, knockouts and "Time up." The
post-battle result screen speaks the rank, the Health, Time and Tech stars, and the zenie total and
award.

### The same commands on both platforms

iOS and Android now expose every query the adapter answers: Where Am I, Next and Previous item,
Previous and Next value, Status, Next and Previous enemy, Next waiting ally, and Copy state to log.

## Measured

On the host, against the game's live memory for the addresses and synthetic memory for the reader:

    Another Road adapter host tests                     423 checks, 0 failed
    every adapter host suite                            pass
    Android APK, built from this tag                    verified by the release workflow
    iOS device IPA, built from this tag                 verified by the release workflow

The addresses, the screen captures and the negative searches are recorded in
`docs/research/dbzar-menus-adapter.md`, `docs/research/dbzar-field-mode.md`,
`docs/research/dbzar-field-remainder.md` and `docs/research/dbzar-adapter-gaps.md`.

## What is still not proven

**No phone has run this reader yet.** Every address was measured through a desktop PSP emulator,
and every reader check is a host test. The on-device speech and cue check on iOS and Android is
still owed, and so is the Android build heard through TalkBack.

Inside the game, these are still open and are refused or silent rather than guessed:

- Chapter Select node names and the availability and cleared flags.
- The Booster pick screen, which has not been seen in a story battle.
- Option toggle values and the sound-volume slider values.
- Battle intro calls, guard-breaks, counters, ring-out bounds and in-fight distance.
- Story cutscene speaker names.
- The "+Zenie" row field on the result screen, which reads zero.
- Mission objects such as the Dragon Balls, mission completion state, and which enemy is attacking
  which city.
- A nonzero Senzu Bean count, read from the game's data rather than seen live.

## Also in this release since v0.6.8

This tag also carries the work landed since v0.6.8: the Dissidia 012 reader, Mortal Kombat
Unchained and Mortal Kombat Trilogy, A Link to the Past on SNES, Chrono Trigger and Chrono Cross,
the Pokémon Stadium reader, Sega Genesis support, and the Android work that brings settings, input,
the game picture, the DS and PSP sessions, and the shared Core to the Android app. The
[README](https://github.com/devinprater/open-game-access#readme) lists the state of every game and
console.
