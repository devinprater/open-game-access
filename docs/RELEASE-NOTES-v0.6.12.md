# Open Game Access v0.6.12 — Dissidia 012 Final Fantasy, the reader audited and heard on a device image

**The short version:** Dissidia 012's native reader now covers the whole of Main Scenario 012
(Prologue through Chapter 7, the Epilogue and the ending), Main Scenario 013 through Chapter 3,
Quick Battle (1-on-1 and Party), the system menus, Data Config, Options and its Battle Tutorials,
the Shop, the PP Catalog, Reports, the field Guide with on-foot routes and a beacon, and the
battle HUD, cues, gauges, VS and Opponent Info. The app now exposes Guide on R3 and the Next
Ally / Next Enemy foe query for this game on both platforms. An Android emulator pass found and
fixed three device-only failures (the save-state load wait, R3/Guide reachability, and — on the
separate touch-controls branch — the movement pad default). The adapter's own coverage and notes
text and a new gap map say exactly what is read and what is still open.

## What a blind player can do in Dissidia 012 now

### Story and gateway boards

- Main Scenario 012 (The Twelfth Cycle) is readable end to end: the scenario select, the chapter
  cards with each lead's name and level, the chapter notices, the Prologue, Chapters 1-7, the
  Epilogue's Player Select party-order screen and Bonus Line box, its six boards, its optional
  blue gateways, and the ending. The chapter cards, captions, narration, subtitles and the walking
  areas' dialogue are read.
- 53 gateway boards are tabled with their discs and neighbours, Engage prompts, Scan cursor, KP
  and Gil changes, chests, pieces, Emblems, assists, Stigma finishes and banners. That includes
  Main Scenario 013's Prologue, all of Chapter 1, Chapter 2 and ALL of Chapter 3 through the Kefka
  finish and the chapter-select return, plus Chapter 4's first board and Gateway to the Shore to
  its disc 41 fight.
- Reports read their page, aqua terms, and story box (and play the story as a scene).
- Where Am I reads the disc you stand on and each neighbour, the scene subtitle, the report page.

### The field

- Where Am I gives your position, the open gateways with on-foot routes on the game's own collision
  mesh (height-aware, so cliffs are routed around), and the nearby light-orb spawn points.
- Guide (R3) walks a fixed cycle: the nearest gateways first, then orbs, then a talk-prompt NPC,
  wrapping. Each press speaks the target's kind and place, its on-foot route length and first
  stretch, or a straight compass line when there is no readable mesh.
- With the cues on, the selected field target is a beacon: pulse rate for distance, pan for bearing
  relative to your walking heading, timbre for gateway versus orb/NPC. Walking into walls or cliff
  edges adds "Wall ahead.", "Cliff ahead." and "Map edge ahead." warnings plus a thud cue.

### Menus and systems

- Title, setup questions, the nickname keyboard (Latin keys and each typed letter), Subtitle
  Language and the Prologus transfer; the moogle's tutorial dialogue.
- The start menu with help lines and submenus, the Save and Quit box, the Load screen and firmware
  message boxes, the firmware Save list raised by an autosave, and Data Config's transfer "There is
  no data".
- All 26 Options rows with values, help lines, the Start defaults box, and the Battle Tutorials'
  picture pages opened from Options.
- Data Management's Save and Delete screens; Data Config's eight rows, Party Settings, Friend Card
  Settings with its message keyboard and Export, Original Rules and the rule editor.
- The Help Manual, the start menu's notices and manual, the pause menus and the Retry/Flee menu.

### Customization, Shop, PP Catalog

- Customization: its banners, introduction page, list with help lines, Abilities' slots and
  ability lists, Equipment and Accessories' slots, item lists and sorts, the Assist screen, Adjust
  Level, Summons' first list, and the Yes/No boxes.
- The Shop: Buy/Sell, categories, prices, held and trade counts, stat lines and descriptions, the
  quantity box with totals and remaining gil, the equip and trade boxes.
- The PP Catalog: all five tabs, cost and description, locked/not-enough/bought states, the buy
  box, the unlock page with the character's blurb, and the "New items added" banner.

### Battle

- On each hit a beep pitched by the health left (the foe on the right, you on the left), spoken
  milestones at 75/50/25 percent and nearly gone, and BREAK who was broken.
- The message line across the top, pop-up banners (EX Revenge, Assist Lock and the like, with
  "Foe" in front of the foe's), Bravery/EX/Assist Break announcements.
- Lightning's Paradigm (yours and the foe's), Cecil's form, Vaan's weapon switches, the EX gauge
  and EX Mode, the Assist gauge, the assist's name, the Assist Lock timer.
- The centred lock-on beacon quickens as the locked foe nears. The Next Ally / Next Enemy query
  speaks the foe's distance, camera-relative side and height.
- The voiced pre-fight line, the VS screen (fighters, levels, stage), Opponent Info (stats,
  Equipment/Accessories/Battlegen pages, gear, effect box, Battle BGM), the tutorial picture pages,
  Victory or Defeat with the winner's line, the results (items, AP, gil, PP, materials) and the level
  ups, and the Next prompt once a fight has loaded.

### Quick Battle

- 1-on-1: Player Select (grid, look, set, random cell), the character box with role and
  description, CPU Select, the battle setup rows and values, then VS and Opponent Info.
- Party: the five saved parties, slot list, grid with random/reset, Job Bonus Settings (jobs and
  effects), CPU Select, the Tournament/Round-Robin setup with five match rows and each match's
  settings box.

### The commands on both platforms

iOS's `AdapterCommand.supported("dissidia012")` and the regenerated Android
`AdapterLibraryData.kt` expose the same four commands: Where Am I, Guide (R3), Next Ally and Next
Enemy (the fight's foe query). The reader's menu, keyboard and firmware-screen echoes arrive on the
host's automatic pad forwarding.

## Still open

- Main Scenario 013 from Gateway to the Shore's disc 41 fight onward, Chapter 4's remainder,
  Chapters 5-10 and 013's Epilogue; Gateway to the Shrine's entry.
- Scenario 000 (An Untold Tale): its scenario-select row is read; nothing inside it is mapped.
- Arcade Mode, Labyrinth, Online Lobby, Group Battle, Friend Cards, Artifacts, Communications,
  Collection, Museum and Creation: submenu rows and help lines only.
- The fresh scenario-unlock notices (both test saves already had everything unlocked), the PP
  Catalog's Complete percentage and NEW marks, the deeper Summons screens, Original Rules' item
  lists, the Battlegen chance and stats panel on Opponent Info.
- A physical phone, iOS VoiceOver, the TalkBack/SandFly screen-reader path on a real device, and
  the audible beacon tones (the emulator pass ran with no audio).

Details and links: `docs/research/dissidia012-adapter-gaps.md` (the map) and
`docs/research/dissidia-012-start.md` (the research log, addenda 1-158).

## Heard on a device image

In an Android 14 x86_64 emulator (Pixel build, headless, PPSSPP on the IR interpreter, the app's
own APK built from main plus the touch-controls branch), the reader spoke the start menu and every
Options row, the scenario select and a chapter card's lead and level, the Epilogue's story scene
subtitles, the field Where Am I with position, gateway routes and orbs before and after a walk, the
Guide cycle (gateways then orbs), the save-state load ("State loaded."), and kept PSP audio alive
across HOME and Settings. The phone's own build carries the same Kotlin and native paths; the
emulator pass is not a physical-phone, iOS or screen-reader proof.

## Measured

    Dissidia 012 adapter host tests                 3,297 checks, 0 failed
    every adapter host suite                        pass
    iOS device IPA, built from this tag             verified by the release workflow
    Android APK, built from this tag                verified by the release workflow
