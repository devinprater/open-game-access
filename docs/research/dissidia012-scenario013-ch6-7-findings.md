# Main Scenario 013 Chapters 6-7: live screen findings log

Task t_d536b062. Walked on the Scenario 013 save (Squall lineage, fixed core) in the
dissidia012 adapter-driven headless PSP run. Every screen below was exercised live: the
adapter's spoken text was captured alongside the game's own content (RAM reads, on-screen
prompts and VS/Opponent Info values, and screenshots where a prompt box had to be verified).
RAM addresses are the live RAM addresses the adapter reads (RAM = 0x08804040 + ELF address).
Ghidra function names come from the D012 project (programs EBOOT.dec, OVL_MENU_APP.ELF,
OVL_BATTLE_APP.ELF, OVL_EXTRA_APP.ELF; queried read-only with D12Who.java). Verdicts:
OK, silent, wrong, stuck. A scoped negative states exactly what was searched and what was not
found.

## Chapter 6: Seeds of Hope (Firion)

### Chapter card (Story Mode, The Final Battle chapter select)
- Observed: "Chapter 6 - Seeds of Hope, 7 of 12. Firion, Lv 100. Difficulty: 3 of 5".
- Adapter: the same line (chapter-card reader, addenda 94/148).
- Verdict: OK.
- Candidate RAM: Story Mode block at *(0x08B41CC0) + 0x4F8 -> object + 0x80; state at +0x2AC,
  highlighted scenario +0x2B4, scenario count +0x2B8, row +0x2C4, chapter list +0x628, count
  +0x30; chapter row table 0x08A93A7A (scenario 1), 0x08A93A32 (scenario 0); progress +0x6E,
  chapter count +0xCD.
- Ghidra: OVL_MENU_APP.ELF FUN_08A8D2BC, FUN_08A8DA6C, FUN_08A91FD4, FUN_08A8CD90 reference the
  chapter row tables 0x08A93A32/0x08A93A7A; the UI holder 0x08B41CC0 is read by FUN_08B43CB0
  and FUN_08B520C8.

### Play box ("Play this story?")
- Observed: "Chapter 6 - Seeds of Hope. Firion, Lv 100. [Bonus Line: Lv 2] Play this story? Yes".
- Adapter: same; Yes is the default cursor.
- Verdict: OK.
- Candidate RAM: same Story Mode block; play-box state at +0xD2 (SM_PLAY), abandon box +0xD7
  (SM_ABANDON), cursor +0x2C4.
- Ghidra: same OVL_MENU_APP.ELF functions as the chapter card.

### Opening captions
- Observed: "After Cloud and Cecil go their own ways, Firion continues on his journey with
  Tidus." / "He may impress Tidus with his strength, but Firion is not without his own
  struggles..."
- Adapter: both captions read.
- Verdict: OK.
- Candidate RAM: story runner TALK_VM 0x08B851A0; track states +0x14 (+0x2C per track, s16
  command index at +0x10); world-map caption commands 0xD9/0xDA with the wait 0xDB between;
  message text from the runner context +0x5BC -> +0x390 {count, table}.
- Ghidra: EBOOT.dec FUN_089170B8 / FUN_089170E0 read the controller holder 0x089D83D8; the
  chapter-row readers above are OVL_MENU_APP.ELF.

### Opening story scene and subtitles
- Observed: the Firion/Tidus wild-rose scene, 15 lines ("What are you doing? It's the wild
  rose..." ... "In times like these, you just gotta let yourself go!").
- Adapter: every subtitle line read as it appeared.
- Verdict: OK.
- Candidate RAM: subtitle object SUB_ROOT 0x08B8575C: count +0x680, shown index +0x67C, keys
  +0x524, text objects +0x394, first sprite +0x5EC, subtitle table +0x66C; show command
  0x088E4580.
- Ghidra: EBOOT.dec 0x088E4580 (subtitle key lookup and store); no separate Ghidra symbol name
  beyond the raw function address in the D012 project (scoped negative: the subtitle command
  is called from the scene script runner, not resolved as a named function in the project).

### Opening narration
- Observed: 5 full-screen narration lines ("Firion, the warrior with mastery over eight kinds of
  weapons―" ... "as each continues to search for his journey's end―").
- Adapter: all 5 read; no duplication.
- Verdict: OK.
- Candidate RAM: story runner TALK_VM 0x08B851A0 +0x14 track states; narration commands
  0xD6/0xD7 on track k, message word at command +8.
- Ghidra: EBOOT.dec FUN_089170B8/FUN_089170E0 (controller holder).

### First board (kCh6First13Def)
- Observed: 18 discs at entry (19 with both late discs); entry disc 12; Stigma of Chaos on 53;
  the disc set swaps disc 42 for disc 40 after the battles; board banner "KP Win within 90
  seconds", "Booster Accessory x5"; entry lines "A goal in life... I've never thought about
  such matters." / "That's no excuse to ponder! You'll find one while fighting."
- Adapter: arrival, neighbours, banner, prompts, chest, Stigma ("Engaging this piece finishes
  the level.") all read; disc 33 assist named; disc 22 emblem.
- Verdict: OK.
- Candidate RAM: board cells 0x08B82A30 (record +8*grid), current grid 0x08B82A24, focus
  0x095CD410, board mode 0x095CD0C0 (object mode at board object +0x40), piece records
  0x08B82C60 (+0x24*slot; u16 +2 live=1/used=3, u16 +4 = 2 live, def pointer +0x20; def s16
  +0x12 type, s16 +0x18 grid, s16 +0x3A desc line, s16 +0x3C name line), disc coords
  0x095CD570 + 0x40*grid, UI holder 0x08B41CC0.
- Ghidra: OVL_BATTLE_APP.ELF FUN_08B41BDC reads 0x08B41CC0; the piece-record table 0x08B82C60
  has no static reference in EBOOT.dec, OVL_MENU_APP.ELF, OVL_EXTRA_APP.ELF or OVL_BATTLE_APP.ELF
  (scoped negative: computed base / indexed access). The scan panel builder cited by the
  adapter is 0x08B408E0; the piece-definition type/grid are read live through the table base.
- Battles/VS/Opponent Info: all four read live (Imitation Liegeman Lv 12 Pandaemonium; False
  Hero Lv 7 Pandaemonium - Top Floor; Imitation Liegeman Lv 7 Pandaemonium; Fleeting Flash Lv 7
  Pandaemonium - Top Floor); results banners, chest 500 gil and Stigma "Level finished." read.
- Scoped negatives: disc 50's chest (tbox02) never opened; disc 30's battle reached only
  through the late disc 40.

### Field (Chapter 6 land of discord and the earlier walkable fields)
- Observed: Where Am I reports position, gateways and orbs; Guide cycles gateways/orbs;
  field dialogue and pause menu read; after the first board the field has Hidden Darkness
  Gateway and Encounters and Treason; after the land-of-discord landing, Gateway of the Great
  Will and Gateway to Departure with "no way on foot".
- Adapter: field position, gateway distances/routes, orbs, dialogue and pause menu all read
  correctly.
- Verdict: OK.
- Candidate RAM: controller holder 0x089D83D8, ctrl state +0x68, player +0x6D0 (+0x30 x, +0x38
  z), gate manager ctrl+0x88, world manager 0x09AEF8D8, field talk runner ctrl+0x744, camera
  0x08BAEA90.
- Ghidra: EBOOT.dec FUN_089170B8 / FUN_089170E0 read the controller 0x089D83D8; FUN_088992B0
  holds the world manager 0x09AEF8D8.
- Note: the land-of-discord island is reached by the game's own quickmove line from the
  boulder at kaname_01 (300.44,338.65): four Circle presses break it, Triangle rides the line
  to the island (319.7,347.2); the walk mesh alone stops 34 units short (addendum 165).

### Teleport Stone map screen (Destination list and Teleport? Yes/No box)
- Observed: Cross on the Teleport Stone at (357.5,361.0) opens the map screen in teleport mode
  (ctrl state 14) with the header "Destination", the rows "Shinryu's Isle" and "Land of
  Discord", a hand cursor on the first row, Down moves it to Land of Discord, Cross opens
  "Teleport?" as a Yes/No box defaulting to No, Left selects Yes, Cross loads Map 07 at
  (-367.5,-270).
- Adapter: says only "Map. Back. Circle." — the Destination rows, the cursor and the
  Teleport? box are NOT read.
- Verdict: SILENT.
- Candidate RAM: with the list up, the word at heap 0x09B1AB20 moved 0 -> 1 on Down and
  0x09B1AB18 held 0x08C15C50 (0 on Map 07's plain map screen); 0x09B1AB14 read 2 in both
  states, so the row storage is unresolved; a full-RAM scan for pointers to 0x09B1AB10 found
  0 hits. Field pak table 7 holds the words: line 0 "Destination", line 2 "Teleport?", line 16
  "Shinryu's Isle", line 17 "Land of Discord".
- Ghidra / scoped negative: 0x09B1AB20 is a runtime heap address; a static-reference query of
  EBOOT.dec, OVL_MENU_APP.ELF, OVL_EXTRA_APP.ELF and OVL_BATTLE_APP.ELF for 0x09B1AB20 found
  none (the map/teleport list builder is not statically identified by this method; the state-14
  map handler and the field pak table 7 reader remain unlocated). Nothing was shipped against
  these addresses. Coverage notes now name this gap.

### Legendary Lake Gateway board (kCh6Lake13Def)
- Observed: 17 discs, entry 32, Stigma 34; panel "Legendary Lake Gateway. KP Chance: BRV Break
  within 60 sec. Rules: Enabled. Skills: Enabled."; pieces Fallacious Wanderer Lv 12 Crystal
  World, Ephemeral Phantom Lv 12 Lunar Subterrane, Ephemeral Summoner Lv 12 Lunar Subterrane,
  Imaginary Soldier Lv 7 Crystal World, ??? = Jecht Lv 14 Lunar Subterrane; chest 5 (500 gil);
  Emblems 14/23; Jecht victory scene (26 lines), "Exited the gateway.", field lines.
- Adapter: all read; the board def prevents the 012 kLegendaryDef collision.
- Verdict: OK.
- Candidate RAM / Ghidra: as the board addresses above (kCh6First13Def entry).
- Scoped negative: none.

### Hidden Darkness Gateway board (kCh6Hidden13Def)
- Observed: 18 discs, entry 23, Stigma 14; panel "Hidden Darkness Gateway. KP Chance: Win within
  90 seconds. Rules: Enabled. Skills: Enabled."; pieces Idle Sky Pirate Lv 12, Transient Witch
  Lv 12, Imitation Despot Lv 12, Delusory Dragoon Lv 7, Imaginary Champion Lv 21; chest 36
  (50 gil); Emblems 13/22/33; assist on 11; Stigma 14 "Level finished.".
- Adapter: all read; def precedes Chapter 5's Hidden Darkness.
- Verdict: OK.
- Scoped negative: the assist on 11 was not engaged (talk prompt not read live; left unnamed).

### Encounters and Treason board (kCh6Enc13Def)
- Observed: 24 discs, entry 53, finish ??? on 31 = Ultimecia Lv 20 World of Darkness; panel
  "Encounters and Treason. KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills:
  Enabled."; pieces Fallacious Tree Lv 11, Phantasmal Girl Lv 18, Phantasmal Girl Lv 11,
  Imitation Despot Lv 18, Ultimecia Lv 20; chest 50; Emblem 33; assists 20.
- Adapter: all read; Ultimecia's victory scene (16 lines), "Exited the gateway.", ending
  captions, landing on the land of discord field at (268,329).
- Verdict: OK.
- Scoped negatives: disc 51's fight was read to VS/OI (Imitation Despot Lv 18) but lost at the
  200-rotation cap in the first pass (no victory screen observed); disc 30's battle piece
  (model enemy04) is isolated and tabled as a generic manikin (identity unmeasured); chest on
  50 not opened; assist on 20 not engaged.

### Gateway of the Great Will board (kCh6GW13Def)
- Observed: 17 discs, entry 40, Stigma 4; panel "Gateway of the Great Will. KP Chance: Win
  within 90 seconds. Rules: Enabled. Skills: Enabled."; Delusory Dragoon Lv 11, Capricious
  Reaper Lv 18, Fallacious Wanderer Lv 18, Counterfeit Youth Lv 18; chest 45 (500 gil);
  Emblem 32; Stigma scene (23 lines, "Level finished.").
- Adapter: all read.
- Verdict: OK.
- Scoped note: manikin loadouts vary between attempts (Bravery/Defense/equipment); HP and CP
  did not vary. Not a defect; recorded in addendum 165.

### The Gateway of Wails board (kCh6Wails13Def)
- Observed: 18 discs, entry 17, finish ??? on 40 = The Emperor Lv 22 Pandaemonium; panel "The
  Gateway of Wails. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled.";
  Fallacious Wanderer Lv 18, Delusory Warlock Lv 18, False Stalwart Lv 18, Delusory Warlock
  Lv 11; chests 2 and 43 (500 gil); Emblem 32; The Emperor victory "Not on the field." then the
  chapter ending.
- Adapter: all read.
- Verdict: OK.
- Scoped negative: disc 10 (model enemy03) is isolated and tabled as a generic manikin (never
  reached; the board guide's False Stalwart Lv 11 on this board is not claimed).

### Chapter 6 ending scene and ending movie
- Observed: the Emperor's victory plays the chapter ending: 35 dialogue/narration lines from
  "This isn't over. Just you wait." through "Powerless beings... Fall into the shadows of
  despair..." and "and begone."; then the screen goes black and the chapter's ending movie runs
  in the game's FFSTJP video module (imports sceMpeg, sceSasCore, sceAtrac3plus).
- Adapter: every scene line and narration line read correctly. After "and begone." the ctrl
  state stays 20; no movie text exists to read.
- Verdict: STUCK (movie never finishes under the headless core).
- Candidate RAM: controller state 0x089D83D8 + 0x68 = 20; framebuffer stays fully black.
- Ghidra / module: FFSTJP embedded module, `ffst_thread` loops on sceDisplayWaitVblankStart with
  the audio mixer running; Core/psp_core.cpp forces HLE for sceMpeg/scePsmf/scePsmfPlayer so all
  25 of FFSTJP's sceMpeg imports resolve (fix landed in addendum 165). The headless software-GPU
  core still produces no picture and the state never leaves 20 over 66,000 frames (~18 min of
  game time). Skip Cutscene (Start, Down, Cross) is the working route past it.
- Scoped negative: whether a SKIPPED ending sets the same clear record as a watched ending is
  NOT verified. Recorded as unresolved, not as "no ending exists".

### Chapter 6 clear and unlock state
- Observed: after Skip Cutscene the game returns to the board at disc 30 (mode 0xa); Cross
  gives "Exited the gateway."; the chapter card reads "Chapter 6 - Seeds of Hope, 7 of 12.
  Firion, Lv 100. Difficulty: 3 of 5"; the game autosaved (DISSIDIA.BIN written). A fresh boot
  loading that save read NO story in progress, and Chapter 7's card opened with the plain play
  box (no "Do you wish to abandon the current story in progress?").
- Adapter: "Gateway cleared. Cross to exit." (BOARD_MODE_EXIT, mode 0xa), then the chapter card
  and save state read correctly.
- Verdict: OK.
- Candidate RAM: board mode 0x095CD0C0 / board object +0x40 = 0x0A; Story Mode progress
  0x08B41CC0 block +0x6E, continue flag +0x73, chapter count +0xCD; save medium
  DISSIDIA.BIN in the memstick SAVEDATA directory.
- Ghidra: OVL_MENU_APP.ELF chapter row readers (above); EBOOT.dec controller holder for the
  board mode transition.

## Chapter 7: Resolve for Seclusion (Squall)

### Chapter card (Story Mode, The Final Battle chapter select)
- Observed: "Chapter 7 - Resolve for Seclusion, 8 of 12. Squall Leonhart, Lv 100. Difficulty:
  3 of 5".
- Adapter: same line.
- Verdict: OK.
- Candidate RAM / Ghidra: as the Chapter 6 chapter card (0x08B41CC0 block, 0x08A93A7A rows;
  OVL_MENU_APP.ELF FUN_08A8D2BC/FUN_08A8DA6C/FUN_08A91FD4/FUN_08A8CD90).

### Abandon box (choosing Chapter 7 while Chapter 6 is in progress)
- Observed: "Do you wish to abandon the current story in progress? Chapter 6 - Seeds of Hope,
  Elven Snowfields. Yes"; Cross on Yes abandons Chapter 6's in-progress story and opens
  Chapter 7's card. Down from "Continue" picks "Return to story selection menu."
- Adapter: box, stage line, Return row and card all read correctly.
- Verdict: OK.
- Candidate RAM: Story Mode block abandon state +0xD7 (SM_ABANDON), stage line from the
  in-progress record +0x20 + 20*scenario (+0x2A stage line, +0x2C chapter); cursor +0x2C4.
- Ghidra: same OVL_MENU_APP.ELF chapter-row readers.

### Play box ("Play this story?")
- Observed: "Chapter 7 - Resolve for Seclusion. Squall Leonhart, Lv 100. [Bonus Line: Lv 2]
  Play this story? Yes".
- Adapter: same.
- Verdict: OK.
- Candidate RAM: Story Mode block +0xD2 (SM_PLAY), cursor +0x2C4.

### Opening captions, story scene and narration
- Observed: captions "Squall walks alone in pursuit of his crystal and his archnemesis." / "In
  the midst of his journey, he rescues Bartz and Zidane at a gateway in his path..."; the
  Squall/Bartz/Zidane scene (15 lines) ending "Promise, okay?" / "(Who said anything about a
  promise?)"; narration 4 lines ("Squall is a noble warrior with the pride of a lion." ...
  "They may be mere strangers accidentally born in the same world.").
- Adapter: all read correctly (subtitles through SUB_ROOT 0x08B8575C; narration through TALK_VM
  0x08B851A0 command 0xD6).
- Verdict: OK.

### First board (kCh7First13Def)
- Observed: 19 discs, entry 20, Stigma 25; banner "KP Win within 90 seconds", "Physical
  Critical Rate Up"; entry line "(This feather... It must be important to Bartz.)"; Capricious
  Thief Lv 12 Crystal World, Transient Witch Lv 6 Crystal World, Transient Lion Lv 6 Order's
  Sanctuary; chest 41 (500 gil); Emblem 21; Stigma 25 "Level finished." and field lines.
- Adapter: all read.
- Verdict: OK.
- Scoped negative: the battle piece on disc 0 (model enemy00) has no neighbour in the disc set
  and was never reached; tabled as a generic manikin (identity unmeasured).

### Chapter 7 field (post-first-board and onward)
- Observed: Where Am I and Guide report position, gateways and orbs; field dialogue read;
  roaming-manikin contact opens the field-roamer battle (ctrl state 5) which the adapter
  already reads (addendum 152 E). Gateways visited in order: Northern Mirage Gateway, Eastern
  Mirage Gateway, The Flowing Spring, Forgotten Trail, Northern Lufenia Gateway, Southern
  Lufenia Gateway.
- Adapter: position, gateways, routes, orbs and dialogue all read correctly.
- Verdict: OK.
- Candidate RAM: controller holder 0x089D83D8 (+0x68 state, +0x6D0 player +0x30/+0x38), gate
  manager ctrl+0x88, world manager 0x09AEF8D8, camera 0x08BAEA90.
- Ghidra: EBOOT.dec FUN_089170B8 / FUN_089170E0 read the controller 0x089D83D8.

### Northern Mirage Gateway board (kCh7North13Def)
- Observed: 23 discs, entry 50, Stigma 6; panel "Northern Mirage Gateway. KP Chance: Win within
  90 seconds. Rules: Enabled. Skills: Enabled."; Ephemeral Summoner Lv 6 Order's Sanctuary,
  Imitation Liegeman Lv 12 The Rift, Fallacious Tree Lv 6 M.S. Prima Vista, Transient Gunner
  Lv 12 M.S. Prima Vista; chest on 43; Emblems 14/52; Stigma scene ("Level finished.") and
  field return.
- Adapter: all read.
- Verdict: OK.
- Scoped negatives: chest on 43 arrived at, not opened this pass (content unmeasured); disc 25
  (model enemy06) isolated and tabled as a generic manikin.

### Eastern Mirage Gateway board (kCh7East13Def)
- Observed: 21 discs, entry 30, finish ??? on 64 = Kuja Lv 17 The Rift; panel "Eastern Mirage
  Gateway. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."; Transient Lion
  Lv 12 Old Chaos Shrine, Imaginary Brawler Lv 12 The Rift, Imaginary Brawler Lv 6 Old Chaos
  Shrine, Fallacious Wanderer Lv 6 Old Chaos Shrine, Capricious Reaper Lv 6 The Rift; Emblems
  24/25; Kuja's victory scene (18 lines: "Knew you were all talk." ... "Ultimecia... Show
  yourself.").
- Adapter: all read; the scene contains a cutscene movie that hangs headless (ctrl state 20,
  board mode 0x96cd100, black framebuffer); Skip Cutscene (Start, Down, Cross) resumes the
  dialogue and the field follows.
- Verdict: OK for the board; STUCK for the embedded cutscene movie (same FFSTJP module as
  Chapter 6's ending movie; candidate RAM 0x089D83D8+0x68=20).
- Scoped negative: the movie's picture is not produced by the headless core (reported
  unresolved, not absent).

### The Flowing Spring board (kCh7Flow13Def)
- Observed: 20 discs, entry 20, Stigma 25; panel "The Flowing Spring. KP Chance: Win within 90
  seconds. Rules: Enabled. Skills: Enabled."; False Stalwart Lv 12 Order's Sanctuary, Transient
  Witch Lv 12 Order's Sanctuary, Fallacious Wanderer Lv 6 Pandaemonium - Top Floor, Idle Sky
  Pirate Lv 6 Pandaemonium - Top Floor; chest 2 (50 gil); Emblem 42; Stigma 25 "Level
  finished.".
- Adapter: all read.
- Verdict: OK.
- Scoped negative: none.

### Forgotten Trail board (new: tabled this pass)
- Observed: 19 discs [3,10,11,12,13,14,15,16,20,22,23,24,31,32,34,40,42,44,52]; entry 11 at
  (-14,-8); no Stigma; finish ??? on 16 at (6,-8) = Warrior of Light Lv 20 Crystal World.
  Arrival line "I have to keep fighting alone."; panel "Forgotten Trail. KP Chance: Win within
  90 seconds. Rules: Enabled. Skills: Enabled."
- Adapter: arrival, panel, chest, emblems, battle outcomes and the boss scene read. The dual
  piece on disc 14 produced a WRONG prompt (see below).
- Verdict: WRONG on disc 14's prompt and arrival clause; OK everywhere else on the board.
- Candidate RAM: board cells 0x08B82A30, grid 0x08B82A24, mode 0x095CD0C0, focus 0x095CD410,
  piece records 0x08B82C60 (+0x24*slot, def +0x20; slot 0 = enemy05 at 0x08B82C60, def
  0x095CE710, type 3, grid 14; slot 1 = gimick03 at 0x08B82C84, def 0x095CE800, type 11, grid
  14), disc coords 0x095CD570 + 0x40*grid.
- Ghidra / scoped negative: adapter LivePiece (Core/dissidia012_adapter.cpp ~line 5454)
  iterates slots and returns the first live piece with type >= 6, so it picks the type-11
  Emblem over the live type-3 battle piece. 0x08B82C60 has no static reference in EBOOT.dec
  or any overlay in the D012 project (computed/indexed base; scoped negative), so the game's
  own prompt-builder function for this list was not resolved by static reference.
- Pieces (live VS and Opponent Info):
  - disc 14: False Hero Lv 13, Planet's Core — HP 1727, CP 344, Bravery 165, Attack 23,
    Defense 26, Luck 16, Cursed Ring 1 of 1, Defense -50%. The game's prompt box read "False
    Hero / Lv 13 / BATTLE STAGE / Planet's Core / Engage Cancel" (screenshot p14.png); the
    adapter spoke "Emblem — One bonus KP is received if KP Chance conditions are met. Engage /
    Cancel" and the arrival line said "Right: Emblem on disc 14". Wrong. Results: "You should
    know this is war.", Hero's Desire x1 created, Received 1 AP, Obtained 234 gil, Received 10
    PP, KP awarded.
  - disc 15: Transient Lion Lv 19, Pandaemonium - Top Floor — HP 2091, CP 351, Bravery 199,
    Attack 55, Defense 30, Luck 19, Rapier 1 of 1. OK. Results: 1 AP, 456 gil, 10 PP, KP.
  - disc 20: Fleeting Flash Lv 13, World of Darkness — HP 1727, CP 344, Bravery 165, Attack
    22, Defense 24, Luck 16, Cursed Ring 1 of 1, Defense -50%. OK. Results: A rank accessory
    created, Flash's Desire x1, Flash's Dream x1, 1 AP, 234 gil, 10 PP.
  - disc 42: Imitation Despot Lv 24, World of Darkness — HP 3598, CP 358, Bravery 302, Attack
    56, Defense 46, Luck 22, Ice Rod 1 of 4. OK. Results: Sealed Darkness x1, 1 AP, 696 gil,
    10 PP, KP.
  - disc 32: Emblem (gimick_01). OK ("Emblem here").
  - disc 52: Treasure Chest — "Obtained 500 gil from chest!" OK.
  - disc 40: enemy01 record (def 0x095CECB0) has no neighbour in the disc set; never reached.
    Scoped negative: identity unmeasured; tabled as a generic manikin.
  - disc 16: ??? — "Engage this piece to find its true form." → Warrior of Light Lv 20,
    Crystal World — HP 3101, CP 353, Bravery 308, Attack 43, Defense 35, Luck 20, Flametongue
    1 of 3. OK. Victory; results Star's Core x1, 1 AP, 500 gil, 10 PP; scene lines ("You are
    strong." ... "Do not forget. None of us are alone." / "(None of us are alone, huh...)"),
    "Exited the gateway.", field lines "She must be nearby... I feel the witch." / "(Zidane,
    Bartz... Hang in there.)"; field returned at (311,-45.1) with Southern Lufenia Gateway and
    Northern Lufenia Gateway.

### Northern Lufenia Gateway board (new: tabled this pass)
- Observed: 14 discs [2,10,12,13,20,21,22,23,31,41,42,51,60,61]; entry 21 at (-14,-4); Stigma
  of Chaos on 10 at (-18,-8); arrival line "I've always had the determination. It's thanks to
  him that I've realized that."; panel "Northern Lufenia Gateway. KP Chance: Win within 90
  seconds. Rules: Enabled. Skills: Enabled."
- Adapter: arrival, prompts, chest, emblems, Stigma "Level finished." read; battle prompts
  silent until tabled (the board was untabled at the time of the walk, so only the arrival
  line spoke on battle discs; VS/OI and results were read).
- Verdict: OK for arrival/VS/OI/results/Stigma; battle-disc prompts were silent (board now
  tabled below, so the piece prompts are supplied by the new def).
- Candidate RAM: as the board addresses above (0x08B82A30, 0x08B82A24, board mode 0x095CD0C0,
  focus 0x095CD410, piece records 0x08B82C60, coords 0x095CD570).
- Pieces (live VS and Opponent Info):
  - disc 2: Phantasmal Harlequin Lv 13, Ultimecia's Castle — HP 1727, CP 362, Bravery 165,
    Attack 24, Defense 23, Luck 16, Cursed Ring 1 of 1, Defense -50%. Results: A rank
    accessory created, Harlequin's Dream x1, 1 AP, 234 gil, 10 PP, KP.
  - disc 13: Fallacious Wanderer Lv 13, Ultimecia's Castle — HP 1727, CP 362, Bravery 165,
    Attack 23, Defense 24, Luck 16, Cursed Ring 1 of 1, Defense -50%. Results: 1 AP, 234 gil,
    10 PP, KP: 2.
  - disc 42: Transient Witch Lv 19, M.S. Prima Vista — HP 2358, CP 351, Bravery 139, Attack
    57, Defense 30, Luck 19, Faerie Rod 1 of 1. Results: Witch's Desire x1, 1 AP, 456 gil, 10
    PP, KP: 3.
  - disc 61: False Hero Lv 19, M.S. Prima Vista — HP 2091, CP 351, Bravery 139, Attack 60,
    Defense 32, Luck 19, Death Sickle 1 of 1. Results: B rank accessory created, Hero's Hopes
    x1, Hero's Desire x1, 1 AP, 456 gil, 10 PP, KP: 4.
  - disc 60: Treasure Chest — "Obtained 50 gil from chest!" OK.
  - discs 12 (gimick_01), 51 (gimick_02): Emblems. OK.
  - disc 10: Stigma of Chaos — "Engaging this piece finishes the level." → "Level finished.";
    field returned at (312.2,-121.2) with Northern Lufenia Gateway 2 behind, Southern Lufenia
    Gateway 118 units on foot, The Flowing Spring 133.

### Southern Lufenia Gateway board (new: tabled this pass)
- Observed: entering the gate at (307.0,-10.8) plays a 33-line Squall/Ultimecia scene before
  the board ("Take up your sword, Squall." ... "I trust I can count on your cooperation.");
  the board has 19 discs [0,1,2,10,11,12,13,15,20,22,24,30,32,33,34,35,36,42,44], entry 42 at
  (-10,4), no Stigma; finish ??? on 30 at (-18,0) = Ultimecia Lv 22 Ultimecia's Castle.
  Arrival line "I have only my own strength to rely on. That's enough."; panel "Southern
  Lufenia Gateway. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."
- Adapter: the pre-board scene read line for line; arrival/panel, chest, emblems, outcomes and
  VS/OI read; battle prompts silent until tabled.
- Verdict: OK for arrival/VS/OI/results/scene; battle-disc prompts silent (now tabled).
- Pieces (live VS and Opponent Info):
  - disc 0: Transient Gunner Lv 19, M.S. Prima Vista — HP 2091, CP 351, Bravery 199, Attack
    57, Defense 29, Luck 19, Gold Sword 1 of 1. Results: KP awarded, Victory.
  - disc 20: Transient Witch Lv 13, M.S. Prima Vista — HP 1727, CP 344, Bravery 165, Attack
    24, Defense 22, Luck 16, Cursed Ring 1 of 1, Defense -50%. Results: B rank accessory
    created, KP awarded, Victory.
  - disc 2: Fallacious Wanderer Lv 13, Ultimecia's Castle — HP 1727, CP 362, Bravery 165,
    Attack 23, Defense 24, Luck 16, Cursed Ring 1 of 1, Defense -50%. Results: A rank
    accessory created, KP awarded, Victory.
  - disc 35: Phantasmal Harlequin Lv 13, Ultimecia's Castle — HP 1727, CP 362, Bravery 165,
    Attack 24, Defense 23, Luck 16, Cursed Ring 1 of 1, Defense -50%. Results: KP awarded,
    Victory.
  - disc 13: Imitation Liegeman Lv 19, M.S. Prima Vista — HP 1, CP 351, Bravery 1041, Attack
    30, Defense 23, Luck 19, Cracked Shield 1 of 3. Results: Liegeman's Desire x1, Liegeman's
    Hopes x1, 1 AP, 456 gil, 10 PP, KP.
  - discs 11 (gimick_03), 12 (gimick_01): Emblems. OK.
  - disc 30: ??? — "Engage this piece to find its true form." → Ultimecia Lv 22, Ultimecia's
    Castle — HP 3475, CP 355, Bravery 325, Attack 51, Defense 34, Luck 21, Mythril Rod 1 of 4.
    A 37-line Squall/Ultimecia/Zidane scene runs before the VS screen ("So you've come—" ...
    "Your ability to mess with time— is coming to an end!"). Victory; results A rank accessory
    created, Time Warp x1, Witch's Desire x1, Witch's Dream x1, 1 AP, 594 gil, 10 PP; ending
    scene and narration ("Someday, you too will know." ... "They hurry under the light. To save
    their comrade's precious life...").
### Chapter 7 ending scene and ending movie
- Observed: Ultimecia's victory plays the results (A rank accessory created, Time Warp x1,
  Witch's Desire x1, Witch's Dream x1, Received 1 AP, Obtained 594 gil, Received 10 PP) and
  then the ending scene and narration: "Someday, you too will know." / "The truth of time
  that can never be reclaimed." / "Squall!" / "Zidane, I owe you one." / "Ah, it's okay..." /
  "Wait a minute! Nothing's okay! We got trouble! Big trouble!" / "(I can't imagine bigger
  trouble than you...)" / "Bartz! Bartz got caught!" / "It was a trap! We gotta go find him!
  Now!" / "Bartz? Alright. Let's go." / "Huh? Really?" / "Gotta give this back to him." /
  "Is that why?" / "And because he's my friend." / "Yeah!" / "That light... You think it's
  pointing towards Bartz?" / "Hang in there..." / "Fighting for his friends― even from a
  distance, even if alone." / "It was his resolve to fight alone that brought him the
  crystal." / "Its brilliance shines the way to his friend in distress." / "They hurry under
  the light. To save their comrade's precious life..." Then the chapter-ending movie runs in
  the FFSTJP video module and hangs the headless core: ctrl state 20, mode 0x96cd880, black
  framebuffer, no input advances it. Skip Cutscene (Start, Down, Cross) shows "Paused.
  Resume" / "Skip Cutscene" and exits the movie.
- Adapter: all scene and narration lines read correctly; the movie has no text channel and
  the stub keeps the same silence as Chapter 6's ending.
- Verdict: STUCK (movie never finishes under the headless core; same FFSTJP module and same
  Core/psp_core.cpp HLE fix as Chapter 6, addendum 165 E).
- Candidate RAM: controller state 0x089D83D8 + 0x68 = 20 during the movie; board mode word
  0x095CD0C0 = 0x96cd880 while the movie runs.
- Ghidra / module: FFSTJP `ffst_thread` loops on sceDisplayWaitVblankStart with the audio
  mixer running; the headless software-GPU core produces no picture. Report as unresolved,
  not as "no ending exists".

### Chapter 7 clear and unlock state
- Observed: Skip Cutscene returned to Chapter 7's card screen (ctrl state 21, board mode 0x8):
  "Chapter 7 - Resolve for Seclusion, 8 of 12. Squall Leonhart, Lv 100. Difficulty: 3 of 5"
  and play box "Chapter 7 - Resolve for Seclusion. Squall Leonhart, Lv 100. [Bonus Line: Lv 2]
  Play this story? Yes". The game autosaved (DISSIDIA.BIN written at 16:16). A FRESH BOOT
  loading that autosave read Story Mode -> The Final Battle opening the twelve-row chapter
  select directly at "Prologue - A Final Hope, 1 of 12. Warrior of Light, Lv 100. Difficulty:
  1 of 5" (no "There is a story in progress. Continue"). The rows read in order: Prologue,
  Chapter 1 Beyond Doubt, Chapter 2 Wisdom or Courage?, Chapter 3 The Chosen Path, Chapter 4
  Guidance of the Moon, Chapter 5 Entrusted Power, Chapter 6 Seeds of Hope, Chapter 7 Resolve
  for Seclusion, Chapter 8 "Trust, 9 of 12. Zidane Tribal, Lv 100. Difficulty: 4 of 5".
  Chapter 8's play box opened plain: "Chapter 8 - Trust. Zidane Tribal, Lv 100. [Bonus Line:
  Lv 2] Play this story? Yes" (no abandon box). Chapter 7 is clear and Chapter 8 is unlocked.
- Adapter: the card, the fresh-boot chapter rows, Chapter 8's card and play box all read
  correctly. Chapter 7's own card after the clear still reads with the yes/no play box; the
  adapter does not distinguish a cleared chapter in the row text (the game shows no extra
  word there either; the clear is proved by the fresh boot's chapter select and autosave).
- Verdict: OK.
- Candidate RAM: controller state 0x089D83D8 + 0x68 = 21 at the card; board mode 0x095CD0C0 = 8;
  Story Mode block 0x08B41CC0 -> +0x4F8 object +0x80 block: SM_PROGRESS +0x6E, SM_CONTINUE
  +0x73, SM_CHAPTERS +0xCD, SM_PLAY +0xD2, SM_ROW +0x2C4; chapter rows 0x08A93A7A; autosave
  DISSIDIA.BIN in the memstick SAVEDATA directory.
- Ghidra: OVL_MENU_APP.ELF FUN_08A8D2BC, FUN_08A8DA6C, FUN_08A91FD4, FUN_08A8CD90 (chapter
  row tables 0x08A93A7A/0x08A93A32); EBOOT.dec controller holder readers.
- Scoped negative: whether a SKIPPED ending (the only route the headless core has) sets the
  same clear record as a watched ending is not verified beyond the observed autosave and
  fresh-boot state; the record was observed to be set on this save.

## Summary of non-OK entries
- Chapter 6 Teleport Stone Destination list and Teleport? box: SILENT. Candidate 0x09B1AB20
  (moved 0->1), 0x09B1AB18 (0x08C15C50), 0x09B1AB14 (2 in both states); row storage
  unresolved, no pointers to 0x09B1AB10; no static Ghidra reference (explicit scoped
  negative). Words exist in field pak table 7 lines 0/2/16/17.
- Chapter 6 ending movie and Chapter 7 ending movie, plus the after-Kuja scene's movie:
  STUCK under the headless core. Candidate controller state 0x089D83D8 + 0x68 = 20; module
  FFSTJP, `ffst_thread` looping on sceDisplayWaitVblankStart; Core/psp_core.cpp forces HLE
  sceMpeg/scePsmf/scePsmfPlayer; picture never produced by the software-GPU core (unresolved).
- Chapter 7 Forgotten Trail disc 14 prompt and arrival clause: WRONG before the table was
  added. Candidate piece records 0x08B82C60 (slot 0 enemy05 def 0x095CE710 type 3 grid 14;
  slot 1 gimick03 def 0x095CE800 type 11 grid 14) and focus cell 0x08B82AA0; adapter
  LivePiece (Core/dissidia012_adapter.cpp ~line 5454) returned the type-11 Emblem because
  it only names types 6 up. Fixed in this pass by tabling kCh7Ft13Def with False Hero Lv 13
  on disc 14 (live prompt box verified "False Hero / Lv 13 / BATTLE STAGE / Planet's Core");
  the residual after the battle is that the table keeps naming the battle while the Emblem
  stays live on the disc (scoped limitation: the board table stores one piece per disc; the
  0x08B82C60 table base has no static Ghidra reference in any project program).
- Board battle-disc prompts on the three newly walked boards were silent during this pass
  because the boards were untabled at walk time; the new kCh7Ft13Def, kCh7Nl13Def and
  kCh7Sl13Def pieces now supply them (host suite 3490 passed, 0 failed).

