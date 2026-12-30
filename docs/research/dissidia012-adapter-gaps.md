# Dissidia 012 Final Fantasy — what a blind player can do, and what is still open

This is the single map of the Dissidia 012 Final Fantasy adapter (`Core/dissidia012_adapter.cpp`,
PSP, `ULUS10566`, registry id `dissidia012`). Read it with the code and the live record, not as a
claim of completeness. Companion records:

- `docs/research/dissidia-012-start.md` — the chronological research log (addenda 1-158): every
  address, screen capture, live walk and sabotage result.
- The adapter's own `coverage` and `notes` strings (shown in the app's Adapter Library on both
  platforms); they are kept in step with this file.
- `README.md`'s games list and `TODO.md`'s Dissidia 012 entry.

## Evidence key

- **Live-verified**: driven on the disc in PPSSPP through a host driver wired to the real PSP core,
  or on the Android emulator where named, with the shipped adapter speaking the result.
- **Host-tested**: covered by `scripts/dissidia012-adapter-test.sh` (the suite on synthetic RAM, with
  sabotage passes for the readers' guards). Host tests do not boot a game.
- **Open**: not read, or not walked; the scoped negative says how that was established.
- **Not proven on hardware**: host/emulator evidence only; no physical phone, iOS VoiceOver or
  TalkBack/SandFly listener has run it.

## Status at a glance

- **Main Scenario 012 (The Twelfth Cycle)**: DONE and live-verified end to end — Prologue, Chapters
  1-7, the Epilogue, its optional blue gateways and the ending. One scoped negative: a fresh
  Scenario 013 unlock notice was never observed (the 100% save already had 013 unlocked).
- **Main Scenario 013 (The Final Battle / "Light to All")**: PARTLY DONE and live-verified through
  Prologue and Chapters 1-8 (Chapters 6, 7 and 8 walked with their boards tabled; Chapter 8 does
  not clear on its post-Garland field) and the Epilogue's party creation, opening scene and first
  four boards. Chapters 9-10, the Epilogue's last four gateways, ending, credits and unlocks, the
  Teleport Stone Destination list and Teleport? box, and the chapter-ending movies remain OPEN
  with scoped negatives in addenda 168-170. Gateway to the Shrine (Chapter 2) could not be entered.
- **Scenario 000 (An Untold Tale)**: OPEN. Its scenario-select row is read; no field, board or
  screen inside it has been entered or tabled.
- **Reports**: live-verified in the story flow (page, aqua terms, story box, the story it opens);
  the scenario-select Reports entry is read as a row only. See the Report notes below.
- **System menus**: DONE and live-verified — title, setup, nickname keyboard, start menu and
  submenus, Load screen and firmware message boxes, Options, Data Management, Data Config and its
  sub-screens, Original Rules and the rule editor, Help Manual, notices, pause menus.
- **Customization / Shop / PP Catalog / Collection**: Customization, the Shop and the PP Catalog are
  DONE and live-verified (with the small open items below). Collection, Museum and Creation are
  read only as menu rows/help lines; they have not been opened.
- **Battles**: DONE and live-verified for the HUD, speech, cue snapshot, VS and Opponent Info
  screens, results and level ups; a handful of items below remain unmeasured.
- **Quick Battle (1-on-1 and Party)**: DONE and live-verified for selection, job settings, setup
  and VS/Opponent Info.
- **Arcade, Labyrinth, online/multiplayer rows, Creation**: labels and help lines only; not opened
  (Labyrinth and Museum were not even unlocked on the measured save).
- **App wiring**: both platforms expose Where Am I, Guide and the Next Ally/Next Enemy foe query;
  the Android library data matches the Core registry; an Android emulator pass confirmed reader
  speech on the device image (see "Hardware evidence").
- **Hardware**: Android emulator only. A physical phone, iOS, the TalkBack/SandFly screen-reader
  path and the audible beacon tone are not proven.

## Story

### Main Scenario 012 — The Twelfth Cycle

DONE and live-verified. The Prologue, Chapters 1-7 and the Epilogue (including its Player Select
party-order screen, its Bonus Line play box, its six boards and its optional blue gateways) were
walked on the disc from the opening through the ending, on both the 100% save and the older
"Chapter 6" save:

- Prologue — Path to Sanctuary; Chapter 1 — A New Threat; Chapter 2 — Stern Eyes; Chapter 3 —
  Clues; Chapter 4 — Where Memories Wait; Chapter 5 — Decision; Chapter 6 — Indiscernible Truth;
  Chapter 7 — Ally; Epilogue — An Undocumented Battle. The chapter carousel reads each card's
  title, place, synopsis, lead character's name and level, and (for Scenario 013) difficulty.
- Every board of the story was walked and tabled: the gateway boards, the chapter-opening boards,
  Stigma finishes, chests, Emblems, assists, late-switching discs, and the boards entered from the
  chapter shell. 53 board definitions are in `kKnownBoards`.
- Chapter 7's later boards (Frozen Continent, Snow of Sorrow, Ryukahn) and the Epilogue's optional
  blue gateways (Gateway of Lost Innocence, Recurring Tragedy) are live-verified; the field route
  grid now keeps ground height (addendum 153), which was a real defect on the Chapter 7 snowfield.
- The Epilogue was walked to the ending (Conflicting Virtues -> Inherited Memories -> Gateway of
  Artificial Life -> To a Foreign World floors 1-3 -> the five fixed battles -> the ending), on
  both saves; the report "A new report has been unlocked!" was heard.
- The fresh-unlock notice ("A new tale has been added to Story Mode!" / the Scenario 013 unlock
  screen) was NOT observed on either save: both already had Scenario 013 unlocked. The chapter
  card's notice banner reader (addendum 155) speaks "A new tale has been added to Story Mode!"
  when the flag pair is up, and was proved live on the old save's card; the fresh 013 unlock screen
  itself remains OPEN.
- The firmware Save list raised by a Stigma autosave is now read (addenda 150/154), via the host's
  utility-dialog flag; Data Management's own Save and Delete lists keep their separate witness.
- Unreachable pieces on some boards (no neighbour disc in the live set) are recorded as
  `kPieceNone` in the board tables and are not identified; those discs stay empty rather than
  being named by guess.

### Main Scenario 013 — The Final Battle ("Light to All")

PARTLY DONE. Live-verified through Prologue, Chapter 1, Chapter 2 and Chapter 3 complete:

- The scenario select reads The Twelfth Cycle (1 of 4), The Final Battle (2 of 4), An Untold Tale
  (3 of 4) and Reports (4 of 4). Main Scenario 013's chapter select has twelve rows; every chapter
  card was read live with its lead and level and its difficulty (the epilogue's six stars read
  "6 of 6").
- Prologue — A Final Hope (Forsaken Kingdom) and all five of Chapter 1's boards are tabled and
  walked, through the Gulg Gateway and Chapter 1's ending.
- All five of Chapter 2's boards are tabled and walked, through the Seasonless Gateway's Cloud of
  Darkness and the chapter's ending (the chapter is complete).
- ALL of Chapter 3's boards are tabled and walked: its opening board, Frozen Continent, Solitude
  and Treachery, Gateway of Melting Snows, Ryukahn Gateway, Gateway of True Intent and Crescent Lake
  Gateway, through the Kefka finish, the chapter's closing scenes and the chapter-select card.
- Chapter 4 — Guidance of the Moon is tabled only through its first board (kCh4First13Def) and
  Gateway to the Shore (kCh4Shore13Def) up to disc 41's Phantasmal Girl Lv 8 fight. The live walk
  stopped there because the scripted battle harness could not land hits on that ranged manikin on
  Empyreal Paradox — the VS, Opponent Info, prompts and HUD lines all spoke; the fight itself did
  not complete. Every other Chapter 4 board, its Stigma scene from Gateway to the Shore's disc 1,
  the rest of its field and its chapter ending are OPEN.
- Chapter 5 — Entrusted Power was not started; its card was read from the chapter select only.
  Chapters 6, 7 and 8 are tabled and walked; Chapter 8's post-Garland field does not clear and
  Chapters 9-10 remain locked and unwalked. The Epilogue's party-creation screen, opening scene
  and first four boards are tabled and walked; its last four gateways, ending, credits and
  unlocks are unreached (addenda 168-170). The Teleport Stone's Destination list and Teleport?
  Yes/No box are not read (map screen says only "Map. Back. Circle."); the chapter-ending and
  cutscene movies never finish under the headless core (Skip Cutscene is the route).
- Gateway to the Shrine (Chapter 2 field gate, key 254) is named and its panel reads, but no entry
  was found: plain Cross and dashes from eight bearings at 1.2-5 units and walking in all left the
  player outside the arch. It is most likely a later chapter's gate present in the same field map.
  OPEN.
- The 013 fresh-unlock notices are again unobserved (the 100% save has everything unlocked).

### Scenario 000 — An Untold Tale

OPEN. The scenario-select row "An Untold Tale (3 of 4)" reads live; the 100% save has it and
"Confessions of the Creator" unlocked. No field, board, battle, menu or scene inside Scenario 000
has been entered, table-checked or tabled. Nothing of it is claimed.

### Reports

Live-verified for the Report pages that open after a chapter or from a report's story box:

- The page reads "Report N, page P of M", the report title/page line, and the page's aqua term;
  Square highlights the term and reads it, Cross opens the story box (its subtitle, what the story
  is, the question, Yes/No), and Yes plays the story as a story scene with subtitles.
- Where Am I repeats the page, the term or the box.
- Open: a page with two aqua terms (the reader names both; which one Square points at is not
  distinguished), a second report (only report 0 was walked live; the number is the id plus one),
  the story box's title ("012 : Treachery of the Gods", not stored as text in RAM), pressing Yes
  from the box to confirm the story started, and the scenario-select Reports shell (read as a row
  only, not opened).

## System menus

DONE and live-verified unless noted:

- **Title**: Play, Load Game (opens the PSP Load screen; Cross loads, Circle backs out), Extras;
  the title stays quiet under PSP screens and after a load; the boot credits' early title struct
  still reads "Load Game" on a fresh boot.
- **Setup**: the Play Plan/Battle Mode/Story Mode questions, the nickname step and its keyboard
  (Latin keyboard tracked; the L and R keyboard layouts are not tracked), Subtitle Language and the
  Prologus transfer screens; the moogle's tutorial dialogue after setup.
- **Start menu**: all seven rows with help lines, the submenus (Battle Mode, Communications Mode,
  Collection) with their rows and help lines, the greyed PP Catalog row, the Save and Quit box,
  where-am-I; the start menu's notices ("PP Catalog Unlocked!", the others by the same reader) and
  the manual (Start) of those notices.
- **Load / firmware dialogs**: the Load screen ("Load. Cross to load your save..."), the "Story
  Mode Quicksave data was detected..." box, the "Save and return to the title screen?" box, the
  autosave notice, the "There is no data" result on Data Config's transfer screen, and the firmware
  Save list raised from a Stigma autosave. Open: "Load failed", "Saving...", a real transfer of the
  first game's save (DISSIDIA ULUS10437), and the Data Config rows' descriptions.
- **Options**: all 26 rows with values, help lines, greyed rows, the Start defaults box, and the
  Battle Tutorials' picture pages opened from Options (63 picture pages transcribed from the disc;
  no picture bytes are in the repo).
- **Data Management**: the PSP Save and Delete screens, followed from the pad echoes with the
  slot/file knowledge from the host's folder list; the overwrite and delete questions; Save and
  Delete results. Open: exactly how far a held Up/Down moves on the emulator's screens (the reader
  widens to an honest "Not sure which slot is chosen" instead).
- **Data Config**: the eight-row editor and its values; Party Settings (the party list, Player
  Select grid, Job Bonus Settings, the edit menu, delete box, name keyboard); Friend Card Settings
  (rows, values, message keyboard, Export through the PSP save screen); Original Rules (columns,
  slot menu, delete box, rename keyboard) and the rule editor (all five categories, 21 balance
  settings with their scales and defaults box, the two battle toggles; presets read-only). Open:
  the Original Rules item, accessory and Summonstone lists (empty on the measured save, read as
  their category only); the ghost panel's Level, Rank and Behavior on Friend Card Settings; a
  notice with more than one text; the other start-menu notices; Original Rules' "Assign to
  Battles" check on the screen beyond the spoken "assigned".
- **Pause menus**: the field and gateway pause menus, their rows and help lines, the Save and Quit
  boxes, the Retry or Flee menu after a defeat, and the pause's Yes/No boxes. Open: nothing
  outstanding in the pause reader itself.
- **Help Manual** (start menu manual and Customization's manual): topics and pages, including the
  multi-page guides and the item-kind icons. Open: the last unnamed icon of the manual's picture
  line (addendum 127 covers the transcribed ones).

## Customization, Collection, Shop, PP Catalog

- **Customization** (Triangle): banners over the list (new inventory, accomplishments, rewards,
  battle tips, the chocobo chest, LP/gil), the introduction page, the seven-row list with help
  lines and greyed rows, Abilities (first list, short lists, slots for Bravery/HP, abilities-to-
  enable lists, the List of all abilities, Lightning's Paradigm), Equipment (slots, item lists,
  stat changes, sorts), Accessories (slots, item list, descriptions, sorts), Assist's screen
  (assist name, its two Bravery and two HP attacks, info box, help line), Adjust Level (lowering
  only), Summons' first list, Remove All/Default/Optimize Yes-No boxes. Live-verified.
  Open: the deeper Summons screens (its own slots/lists are not read; the reader names the screen
  "This screen isn't read yet"), whether any sort menu exists under Summons, a multi-piece
  Equipment item list (the measured save held one piece per slot; written entries were not drawn),
  the "other" shop category (empty on the measured save), and a player-icon banner's name (not in
  the labels file, so left silent).
- **Shop**: Buy/Sell menu, the five categories by the adapter's own names (pictures have no words),
  rows with prices, held counts, trade materials, stat lines and descriptions, the quantity box
  with total and remaining gil, the equip question, the trade Yes/No box, the item box text from
  the game's message buffer, and where-am-I. Live-verified.
  Open: how many of a trade's materials are held (the "(3)" beside the line), the stats panel's
  before/after, the NEW marks, Triangle's Sort menu, Sell's questions for equipped gear and for
  items that affect CP, a trade for gear, and buying/selling in the empty "other" category.
- **PP Catalog**: all five tabs (Characters, System, Calendar, Icons, Etc), the rows with cost and
  descriptions, locked and not-enough-PP states, bought state, the Yes/No box, the "You can now
  play as X!" unlock page with the character's blurb, the "New items added" banner, and
  where-am-I. Live-verified on the disc.
  Open: the Complete percentage (its value was not found) and the NEW markers; not checked on the
  disc: an item that can be bought again, a bought item on the other tabs, an alternate costume.
- **Collection**: read at the start-menu submenu (its row and the Creation row with help lines);
  the Collection screen itself has not been opened. **Museum** was locked on the measured save and
  is not read. OPEN.

## Battles

DONE and live-verified for a 1-on-1 story fight and a Quick Battle fight:

- Health beeps whose pitch follows the damaged side's health (foe on the right, you on the left),
  health milestones at 75/50/25 percent and nearly gone, BREAK says who was broken, the message
  line across the top (button prompts, ability and status notices, Paradigm hints), pop-up
  banners (EX Revenge, Assist Lock and the like, with "Foe" in front of the foe's), a Bravery, EX
  or Assist Break names who was broken as the banner appears.
- Lightning's Paradigm (yours and the foe's), Cecil's form (Dark Knight/Paladin), Vaan's weapon
  switches, the EX gauge and EX Mode, the Assist gauge, the assist's identity by its model, the
  Assist Lock state and countdown, and Where Am I's full line (HP, Bravery, EX gauge, assist name
  and gauge, Paradigm, weapon, form, Stage Bravery, the battle lines still showing, the tutorial
  page).
- With battle cues on: the centred lock-on beacon (pulse rate by distance) and hit beeps panned by
  side with pitch by health. Where Am I and the Next Ally/Next Enemy query read the foe: distance,
  camera-relative side (ahead/ahead left/left/behind left/behind and the right-hand mirrors), and
  above/below past 5 units.
- The voiced line before a fight, the VS screen (fighters, levels, stage), Opponent Info (stats,
  Equipment/Accessories/Battlegen pages, gear names, stat effect box, Battle BGM), the tutorial's
  picture pages between lessons, Victory/Defeat with the winner's line, the results (items created,
  AP, gil, PP, materials), the level up line and stats-up line, the Next prompt after a fight
  loads, and the Retry/Flee menu after a defeat.

Open or unmeasured in battle:

- The Battlegen chance shown beside a Battlegen item on Opponent Info (the game derives it from
  the item, both levels and an unknown effect, so a computed number could be wrong).
- The panel under Opponent Info's stats ("Shield Equip Level 1 + DEF+3"), built from the gear's
  definition rather than kept as text; the Judgment line (blank in the measured fights); the VS
  screen's assist face (never named there; the fight's own assist part names it).
- A gauge filled in ordinary play rather than by a RAM write: the foe's EX gauge reached 47
  percent before the measured fight ended, so the "gauge full" trigger on the opponent side is
  written and host-tested rather than heard in a natural fight.
- EX Revenge's own state bit (its banner is read), EX Burst's own prompt beyond the battle line,
  an assist with a manikin's look or Aerith (sev120) as an assist (that model has no name line in
  the game's table and stays unnamed), a player listed second with an assist (host-tested only),
  Assist Break / an assist the CPU itself locked (the lock timer itself was verified from a saved
  lock on both sides).
- "Above you"/"below you" was never heard live (the tutorial foe never rose or fell past 5 units;
  host-tested), the Sword/Axe/Spear/Staff/Crossbow weapon switches other than Katana and
  Greatsword, and Cecil's other looks (only "Look: Normal" was used).
- The free camera outside the tutorial (L did not leave the lock) and fights other than the
  tutorial 1-on-1 and Quick Battle 1-on-1 in the cue measurements.

## Other modes

- **Quick Battle (1-on-1)**: DONE and live-verified — Player Select (character grid, looks, sets,
  set cycling, "?" random cell), the "Play as this character?" box with role and description, CPU
  Select and its box, battle setup (Enter Battle, Stage, Strength, Level, Type, Rules with option
  lists and custom rule names), then the VS screen and Opponent Info. Open: the character's level
  in the side panel, looks other than Normal, and the CPU's level shown as "Lv???" in the header.
- **Quick Battle (Party)**: DONE and live-verified — the five saved parties, the slot list, the
  character grid (with random and reset cells), Job Bonus Settings (member list, job grid, job
  effects), CPU Select, the party battle setup (Tournament/Round-Robin, five match rows, each
  match's settings box with its kept stage) and the VS screens. Open: the Triangle menu's Edit
  Party / Change Name / Delete Party boxes (not shown from the party list by any button; those
  belong to Data Config's Party Settings, which is read), whether the setup hints for Swap format,
  Job Settings, Edit Party and View Ruleset are showing, the format descriptions, Round-Robin with
  uneven sides (Square did nothing there), and the CPU's "Lv???" header.
- **Arcade Mode**: its Battle Mode submenu row and help line are read; the mode itself has not
  been opened. OPEN.
- **Labyrinth**: its submenu row is read; it was locked on the measured save and has not been
  opened. OPEN.
- **Online Lobby, Group Battle, Friend Cards, Artifacts, Communications**: the submenu rows and
  help lines are read; none of the screens behind them has been opened. (Friend Card Settings
  under Data Config is read; it is a different screen from the Communications Mode Friend Cards
  entry.) OPEN. Nothing network-dependent can be verified on this host.
- **Museum**: locked on the measured save; not read. OPEN.
- **Creation** (replay data and original quests): its Collection submenu row and help line are
  read; the Creation screen has not been opened. OPEN.

## How to play blind

The adapter speaks automatically as state changes, and answers a few on-demand commands.

Commands (iOS reader group and Android reader group; controller chords in parentheses):

- **Where am I** — reads the current screen: field position, gateways with on-foot routes and
  orbs; the disc you stand on and each neighbour on a gateway board; the highlighted row with its
  place and help in a menu; both sides' HP, Bravery, EX/Assist gauges, Paradigm, weapon, form and
  Stage Bravery in a battle; the scene subtitle or narration; the report page, the shop row, the
  PP Catalog row, the Customization row, the Options row, the Load screen or message box, and so
  on. (Left stick click, or hold L2 and press Cross. Touch: Reader > Where am I.)
- **Guide** — on the field, steps a fixed cycle through the field's own targets: the nearest
  gateways first, then light-orb spawn points, then a talk-prompt NPC, wrapping. Each press
  speaks the target's kind and place, its on-foot route length and first stretch ("Gateway 1 of 2,
  Hidden Darkness Gateway, 77 units on foot: ahead 50 units, then bear right."), or a straight
  compass line when there is no readable mesh. Pins the field beacon to the selection. (Right
  stick click. Touch: Reader > Guide.)
- **Next enemy** and **Next ally** — in a fight, the foe query: "Foe 12 away, ahead left, above
  you." Silent outside a fight. (Hold R2 and press D-pad down / right. Touch: Reader > Next
  enemy / Next ally.)
- **Repeat / previous line** (R2 + Triangle / L2 + D-pad up) walk the announcement queue's spoken
  history; **Stop speech** (R2 + Circle) stops the current line. These work on every game.
- Menus narrate as you move: D-pad and stick move the cursor and the new row speaks; Left/Right
  change a value and the new value speaks; the host forwards those edges automatically. On the
  name keyboard and the firmware save screens the reader echoes each key or slot from the pad.
- Touch controls (on the separate `touch-controls-sandfly` branch, not in main or this release):
  for this game the left movement pad defaults to the analog stick, because the game does not
  walk on the D-pad; use the touch separator to check or change it. On main the on-screen pad is
  not present yet.

Cues (with Battle cue sounds on / game sound on; they are synthesised on the host and never write
to the game):

- **Battle lock-on beacon**: a centred pulse that quickens as the locked foe gets closer. Silence
  means no lock (or a fight that is not live). The foe query is the spoken counterpart.
- **Health hit beeps**: a beep on each hit that lowers a health bar; pitch follows the health left,
  the foe panned right and your own panned left.
- **Field Guide beacon**: the selected gateway, orb or NPC as a tone whose pulse rate carries the
  on-foot distance (straight-line fallback), whose pan carries the bearing relative to your walking
  heading (360 degrees), and whose timbre carries the kind (gateway vs orb/NPC). Silence means no
  target or an untrusted position; the spoken Guide line always has the same information in words.
- **Wall bump** and the ahead warnings ("Wall ahead.", "Cliff ahead.", "Map edge ahead.") as you
  walk into scenery; the thud is on its own cue.
- Speech rules: player-requested lines (Where Am I, Guide, the foe query) interrupt and bypass
  dedup; automatic lines (field, menu, board, battle, story, customization, shop) use their own
  groups so a new line replaces a pending one of the same family rather than queueing a backlog.
  The announcement queue keeps the spoken history for Repeat.

## What was verified, and on what

- Live in PPSSPP on the disc with the built adapter and a real PSP core: every screen, board,
  scene and fight listed as live-verified above (addenda 58-157 of the research log). The board
  tables, the field route/Guide reader, and the story screens were all driven with real pad input
  and checked against screenshots and RAM.
- On the Android emulator (sdk_gphone64_x86_64, API 34, headless, addendum 158): the app's own
  build spoke the start menu and all 26 Options rows, the shifted menu-arena base, the scenario
  select and a chapter card's lead/level, the Epilogue's story scene subtitles, the field Where Am I
  with position, gateway routes and orbs before and after a touch-pad walk, the Guide cycle
  (gateways then orbs), the save-state load, and kept PSP audio alive across HOME and Settings with
  no underrun. That pass found and fixed three device-only failures: the save-state load wait and
  the R3/Guide reachability in the command allowlist (both on main), and the touch movement pad
  defaulting to D-pad (on the separate `touch-controls-sandfly` branch, not main).
- Host-tested on synthetic RAM: `scripts/dissidia012-adapter-test.sh` (3,297 checks at the time of
  writing), with sabotage passes in each addendum; `scripts/adapter-tests.sh`, the test-strength
  gate, the speech audit, the ops-table check and the core-list check.
- NOT proven on hardware: a physical phone; iOS VoiceOver and its speech path; the Android
  TalkBack/SandFly screen-reader path on a real device (the emulator pass ran without a screen
  reader); the audible tone of the lock-on and field beacons (the emulator ran with `-no-audio`);
  the phone's frozen position copy (the emulator's three player position rows all updated, so the
  frozen-render-copy guard is host-tested only); a physical controller's R3 (the emulator pass
  used TAB through the same pad mapping and the on-screen Guide button).

## Where to start next

- Main Scenario 013: Chapter 4 from Gateway to the Shore's disc 41 fight onward (including the
  Stigma scene), then Chapters 5-10 and 013's Epilogue; Gateway to the Shrine's entry.
- Scenario 000 (An Untold Tale): open it and table its boards the way 012 and 013 were tabled.
- Collection, Museum, Creation, Arcade, Labyrinth and the Communications Mode screens: open each
  and map what a blind player needs.
- The scoped open items above (Battlegen chance, PP Catalog Complete percentage, Summons' deeper
  screens, Original Rules' item lists, the fresh 013 unlock notice).
- Device proof on a real phone with TalkBack/SandFly and on iOS, with audio on, for the beacons.
