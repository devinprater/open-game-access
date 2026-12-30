# Main Scenario 013 Chapters 8-10: live screen findings log

Task t_233a8a5a. Walked on the Scenario 013 save (Zidane lineage) in the
dissidia012 adapter-driven headless PSP run. Every screen below was exercised live: the
adapter's spoken text was captured alongside the game's own content (RAM reads, VS and
Opponent Info values, prompt boxes and screenshots where a prompt had to be pinned).
RAM addresses are the live RAM addresses the adapter reads (RAM = 0x08804040 + ELF address).
Ghidra function names come from the D012 project (programs EBOOT.dec, OVL_MENU_APP.ELF,
OVL_BATTLE_APP.ELF, OVL_EXTRA_APP.ELF). Verdicts: OK, silent, wrong, stuck. A scoped
negative states exactly what was searched and what was not found.

State of this pass: Chapter 8 was walked from its play box through Gateway to a Micro
Desert, Gateway of Trials (Kefka), Southern Lufenia Gateway (Garland) and the post-Garland
exterior field (Ancient Volcano Ring - Gulg). The chapter did NOT reach its clear state in
this pass: the post-Garland field's next gateway (Gateway of the Great Will) was never
found live (see "Chapter 8 post-Garland exterior" and "Chapter 8 clear and unlock state").
Chapters 9 and 10 therefore remained locked and were not walked; their sections carry
explicit scoped negatives, not invented labels.

## Chapter 8: Trust (Zidane Tribal)

### Chapter card (Story Mode, The Final Battle chapter select)
- Observed (previous pass, addendum 167; this pass's fresh boot read the in-progress state
  instead): "Chapter 8 - Trust, 9 of 12. Zidane Tribal, Lv 100. Difficulty: 4 of 5".
- Adapter: the same line (chapter-card reader, addenda 94/148).
- Verdict: OK.
- Candidate RAM: Story Mode block at *(0x08B41CC0) + 0x4F8 -> object + 0x80; state at +0x2AC,
  highlighted scenario +0x2B4, scenario count +0x2B8, row +0x2C4, chapter list +0x628, count
  +0x30; chapter row table 0x08A93A7A (scenario 1), 0x08A93A32 (scenario 0); progress +0x6E,
  chapter count +0xCD.
- Ghidra: OVL_MENU_APP.ELF FUN_08A8D2BC, FUN_08A8DA6C, FUN_08A91FD4, FUN_08A8CD90 reference
  the chapter row tables 0x08A93A32/0x08A93A7A; the UI holder 0x08B41CC0 is read by
  FUN_08B43CB0 and FUN_08B520C8.

### Play box ("Play this story?")
- Observed: "Chapter 8 - Trust. Zidane Tribal, Lv 100. [Bonus Line: Lv 2] Play this story?
  Yes". Cross on Yes starts the chapter.
- Adapter: the same line (fresh-boot probe ch8_box_fresh.state).
- Verdict: OK.
- Candidate RAM: Story Mode block +0xD2 (SM_PLAY), cursor +0x2C4; ctrl state 0, board mode 0x8.
- Ghidra: same OVL_MENU_APP.ELF functions as the chapter card.

### Opening captions
- Observed: "Zidane had parted and then reunited with Squall, but Bartz was nowhere to be
  seen." / "What exactly happened in Zidane and Bartz's travels is a turbulent story yet to
  be told..."
- Adapter: both captions read.
- Verdict: OK.
- Candidate RAM: story runner TALK_VM 0x08B851A0; track states +0x14 (+0x2C per track, s16
  command index at +0x10); world-map caption commands 0xD9/0xDA with the wait 0xDB between.
- Ghidra: EBOOT.dec FUN_089170B8 / FUN_089170E0 read the controller holder 0x089D83D8.

### Opening story scene and subtitles
- Observed: the Zidane/Bartz race scene, 9 lines: "Hey, Bartz. Wanna have a race?" / "A
  race? Yeah. Whoever finds his crystal first wins. What do you think?" / "So it's a treasure
  hunt. This is gonna be easy." / "Hey, don't forget. You're talking to a professional thief
  here." / "Then I'm going to be just like the thief and steal victory!" / "The treasure...is
  this way!" / "Go, go, go!" / "Is that supposed to be me?"
- Adapter: every subtitle line read as it appeared (cmd0 reported "Story scene. <line>").
- Verdict: OK.
- Candidate RAM: subtitle object SUB_ROOT 0x08B8575C: count +0x680, shown index +0x67C, keys
  +0x524, text objects +0x394, first sprite +0x5EC, subtitle table +0x66C; show command
  0x088E4580.
- Ghidra: EBOOT.dec 0x088E4580 (subtitle key lookup and store); scoped negative as in the
  Chapters 6-7 log: the subtitle command is called from the scene script runner, not resolved
  as a named function in the project.

### Opening narration
- Observed: 2 full-screen narration lines: "Zidane, the roving thief, is in search of his
  crystal." / "After parting ways with Squall, he continues on his exciting adventure with
  his partner, Bartz."
- Adapter: both read; no duplication.
- Verdict: OK.
- Candidate RAM: TALK_VM 0x08B851A0 +0x14; narration commands 0xD6/0xD7 on track k.
- Ghidra: EBOOT.dec FUN_089170B8/FUN_089170E0.

### First board (Gateway to a Micro Desert; untabled in the adapter)
- Observed: 20 discs [0,2,3,4,11,13,20,21,22,23,24,25,30,33,40,41,42,43,44,52], entry 20 at
  (-18,-4). Arrival line "...What's going on? Why am I so uneasy?" then tutorial dialogue:
  "Hey, Zidane! Uh, something wrong?" / "Uh, I was just checking things out. Now, let me show
  you what a real thief can do!" / "Zidane excels at aerial combat, and has many HP attacks
  from which to choose." / "Even in stages with few footholds, you can dash around foes before
  closing in to strike." / "The character in your control has changed. Check equipment in the
  customization menu." Arrival: "On disc 20. Left: nothing. Right: disc 21, empty. Up:
  nothing. Down: disc 30, empty." No board-panel line was spoken (the gateway is entered at
  chapter start).
- Adapter: arrival and neighbour lines read; board and panel never named; the game's own
  Engage prompt boxes for battle pieces (types below 6: enemy07/06/03/05) were NOT spoken
  (BoardPromptLine fell through to the stale "On disc N..." line). Piece pieces named live:
  Emblem (gimick_01) and chests; assist named.
- Verdict: SILENT for the board name/panel and for every battle-piece prompt; OK for arrival,
  neighbors, chests, assist and emblem lines.
- Candidate RAM: board cells 0x08B82A30 (record +8*grid), current grid 0x08B82A24, focus
  0x095CD410, board mode 0x095CD0C0 (object mode at board object +0x40), piece records
  0x08B82C60 (+0x24*slot; u16 +2 live=1/used=3, u16 +4 = 2 live, def pointer +0x20; def s16
  +0x12 type, s16 +0x18 grid, s16 +0x3A desc line, s16 +0x3C name line), disc coords
  0x095CD570 + 0x40*grid, UI holder 0x08B41CC0. Piece definitions found by dump_models:
  0 enemy07 (type 3), 11 asist (type 9), 13 tbox02 (type 6), 22 gimick_01 (type 11),
  23 enemy06 (type 3), 24 enemy03 (type 3), 25 step (type 7), 42 enemy05 (type 3),
  52 tbox03 (type 6).
- Ghidra / scoped negative: OVL_BATTLE_APP.ELF FUN_08B41BDC reads 0x08B41CC0; the piece-record
  table 0x08B82C60 has no static reference in EBOOT.dec, OVL_MENU_APP.ELF, OVL_EXTRA_APP.ELF
  or OVL_BATTLE_APP.ELF (computed base / indexed access; scoped negative); the scan panel
  builder 0x08B408E0 names types 6 and up only.
- Pieces (live VS/OI and results):
  - disc 42: Fallacious Wanderer Lv 12, Lunar Subterrane — HP 1667, CP 361, Bravery 159,
    Attack 22, Defense 15, Luck 16, Cracked Shield 1 of 1. KP awarded, Victory. Results:
    Wanderer's Desire x1 created, 1 AP, 204 gil, 10 PP.
  - disc 23: Idle Sky Pirate Lv 6, Pandaemonium — HP 1303, CP 336, Bravery 124, Attack 15,
    Defense 18, Luck 13, Cursed Ring 1 of 2, Defense -50%. KP awarded, Victory. Results: 1 AP,
    66 gil, 10 PP.
  - disc 24: Capricious Thief Lv 6, Pandaemonium — HP 1303, CP 336, Bravery 124, Attack 14,
    Defense 16, Luck 13, Cursed Ring 1 of 2, Defense -50%. KP awarded, Victory. Results:
    Thief's Desire x1, 1 AP, 66 gil, 10 PP.
  - disc 52 chest (tbox03): "Obtained 500 gil from chest!" OK.
  - disc 13 chest (tbox02): "Obtained 500 gil from chest!" OK.
  - disc 11 assist Bartz: prompt "Bartz — Assist Character. Engage / Cancel"; engage:
    "Don't go stealing a treasure that I find because you're faster than me!"
  - disc 22 (gimick_01): Emblem collected by landing on the disc; no prompt.
  - disc 25 (step, type 7): prompt "Stigma of Chaos — Engaging this piece finishes the
    level. Engage / Cancel"; Cross -> "Level finished." then field dialogue: "I think we've
    combed through this area. What do you say we move on to the next gateway?" / "Yeah, I
    bet the treasures'll be sweeter as we get closer to Chaos's den." / "We can't go barging
    into the den, but we'll go as far as we can."
  - disc 0 (enemy07): isolated in the disc set (no neighbour in [0,2,3,4,...]), never
    reached; tabled as an unnamed generic manikin (identity unmeasured; scoped negative).

### Chapter 8 field (after Gateway to a Micro Desert)
- Observed: field at (127,-289); Where Am I: "On the field. Position 127, -289. Gateways:
  Gateway of Trials, 123 units on foot: behind 69 units, then bear right; Gateway to
  Departure, 215 units on foot: behind 69 units, then bear right. Orbs: 18 units behind left,
  25 units ahead left, 25 units ahead left." Guide cycles both gateways and 7 orbs.
- Adapter: position, gateways, routes, orbs and wall/cliff warnings all read correctly.
- Verdict: OK.
- Candidate RAM: controller holder 0x089D83D8, ctrl state +0x68, player +0x6D0 (+0x30 x, +0x38
  z), gate manager ctrl+0x88, world manager 0x09AEF8D8, field camera 0x08BAEA90. Gate entries:
  k=2 key=97 at (15,-277.5), k=3 key=238 at (-6,-196.5) (world object +0x6C point table, 0x3C
  bytes each, X +0x24, Z +0x2C; anchor names at the point record: POS_gate02_xx etc.).
- Ghidra: EBOOT.dec FUN_089170B8 / FUN_089170E0 read the controller 0x089D83D8; FUN_088992B0
  holds the world manager.
- Scoped negative: Gateway to Departure (key 238) was not entered this pass.

### Gateway of Trials entry scene
- Observed: entering the gateway at (15,-277.5) played the pre-board scene: "Gateway of
  Trials." then 8 lines: "What? All I remember...isn't real?" / "Indeed. Your memory has been
  written over. Because you have been defeated―" / "Hmph. Trying to confuse me by looking
  down on me?" / "If you think I can easily be swayed by your words, you are sorely
  mistaken." / "Just you watch. When the curtain falls, you will see just how superior I am!"
  / "What a pathetic child..." / "But perhaps he can handle the little monkey."
- Adapter: the gateway name and every scene line read correctly; the gateway panel line
  carried only the name "Gateway of Trials." (no KP Chance / Rules / Skills clause spoken on
  this arrival).
- Verdict: OK for the name and scene; panel clause not spoken (wrong/incomplete).
- Candidate RAM: gateway panel words from the field pak (table 7), ctrl state 20 during the
  scene; controller holder 0x089D83D8 +0x68.
- Ghidra: EBOOT.dec FUN_089170B8/FUN_089170E0. Scoped negative: the panel-string builder for
  this gateway was not identified statically.

### Gateway of Trials board (untabled in the adapter)
- Observed: 22 discs [0,1,2,3,4,5,6,7,11,12,13,14,17,22,24,25,26,27,34,35,36,37], entry 35 at
  (2,0). Arrival line "There's something good nearby― I can smell it!" then tutorial dialogue:
  "What? You just figure that out? I knew one was here when we were outside." / "Don't be so
  cocky, Zidane. Whoever finds the treasure first wins, remember?" / "More importantly, that
  red emblem causes our bravery to drop to zero." / "Use your head, Bartz. You can use skills
  or items to boost something besides bravery." Arrival: "On disc 35. Left: disc 34, empty.
  Right: disc 36, empty. Up: disc 25, empty. Down: nothing." No board panel or name spoken.
- Adapter: arrival/neighbour lines, chests, assists and emblems read; the game's Engage
  prompt boxes for battle pieces (types below 6) were SILENT (same fall-through as the first
  board); the finish step (disc 22, type 4) prompt was also SILENT.
- Verdict: SILENT for board name/panel and every battle/story-piece prompt; OK for arrival,
  neighbors, chest, assist, emblems, VS/OI, results and scenes.
- Candidate RAM: as the first board (0x08B82A30, 0x08B82A24, 0x095CD0C0, 0x095CD410,
  0x08B82C60, 0x095CD570). Piece definitions: 0 tbox01, 1 enemy05, 6 enemy03, 7 enemy02,
  11 gimick_03, 14 enemy06, 17 gimick_02, 22 step (type 4), 24 asist, 26 enemy00,
  27 gimick_01.
- Ghidra / scoped negative: as the first board (FUN_08B41BDC reads 0x08B41CC0; 0x08B82C60 has
  no static reference in any project program).
- Pieces (live VS/OI and results):
  - disc 7: Capricious Thief Lv 6, Pandaemonium - Top Floor — HP 1303, CP 336, Bravery 124,
    Attack 14, Defense 16, Luck 13, Cursed Ring 1 of 2, Defense -50%. A rank accessory
    created, Thief's Desire x1, Thief's Dream x1, 1 AP, 66 gil, 10 PP, KP.
  - disc 6: Fallacious Wanderer Lv 12, Pandaemonium - Top Floor — HP 1667, CP 361, Bravery
    159, Attack 22, Defense 15, Luck 16, Cracked Shield 1 of 1. 1 AP, 204 gil, 10 PP, KP.
  - disc 1: Capricious Reaper Lv 12, Order's Sanctuary — HP 1667, CP 343, Bravery 159,
    Attack 21, Defense 15, Luck 16, Cracked Shield 1 of 1. Reaper's Hopes x1, Reaper's
    Desire x1, 1 AP, 204 gil, 10 PP, KP.
  - disc 0 chest (tbox01): "Obtained 500 gil from chest!" OK.
  - disc 14: Delusory Knight Lv 6, Order's Sanctuary — HP 1303, CP 336, Bravery 124,
    Attack 15, Defense 16, Luck 13, Cursed Ring 1 of 2, Defense -50% (form changes: Dark
    Knight, then Paladin). 1 AP, 66 gil, 10 PP, KP.
  - disc 26: Fallacious Wanderer Lv 6, Order's Sanctuary — HP 1303, CP 355, Bravery 124,
    Attack 16, Defense 17, Luck 13, Cursed Ring 1 of 2, Defense -50%. B rank accessory
    created, Wanderer's Desire x1, 1 AP, 66 gil, 10 PP, KP.
  - disc 24 assist Bartz: "What'll we do if the crystals are bigger than us or too small to
    see?"
  - discs 11 (gimick_03), 17 (gimick_02), 27 (gimick_01): Emblems collected by landing.
  - disc 22 (step, type 4): prompt box "Stigma of Chaos — Engaging this piece finishes the
    level. Engage / Cancel" (adapter silent); Cross played the Kefka scene: "What could that
    be?" / "It looks like—" / "a crystal!" / "Wha-? Hey, wait!" / "Huh... Bartz?" / "Where
    did he go? Heeey!" / "How perfectly poetic!" / "The mouse scampers off, but the monkey
    just keeps hanging around!" / "Well, whatever. This should still be interesting, at
    least." / "Hey! Is this your doing? What did you do with Bartz?" / "What's wrong with
    you, you noisy baboon?" / "Too stupid to even get caught in a trap!?" / "Tell me where
    Bartz is... or I'll force it out of you!" Then VS: "Zidane, level 100, versus Kefka,
    level 12. Stage: Kefka's Tower. Cross for next." Opponent Info: "Kefka, level 12. HP
    2277, CP 361, Bravery 198, Attack 32, Defense 26, Luck 16. Equipment: Guard Stick, 1 of
    3. Cross to start." Victory; results Harlequin's Hopes x1, Harlequin's Dream x1, 1 AP,
    204 gil, 10 PP. Scene: "Just give it up already. I wanna know where Bartz is!" / "I'm
    afraid the mouse is..." / "SMACK" / "...dab in the middle of enemy territory." / "Go
    look for him if you want, but you'll just be wasting your time!" / "Bartz..." / "I'm
    coming to find you!" / "You have deliberately broken his spirit. I cannot say I approve
    of your behavior." / "Do you mean Kuja? I merely told him the truth." / "Think of it as
    an inspirational chat. See how he now plots to catch the monkey?" / "I doubt his quarry
    will be so easily snared with cheap tricks..." / "We should be on our way soon... The
    proud lion approaches our blind." / "...I suppose I am equally guilty of partaking in
    these idiot schemes..." "Exited the gateway." Captions: "Zidane decides to head south,
    having sensed his friend Bartz in that direction." / "He remains oblivious to the
    presence of the enemy waiting beyond the gateway..." Field lines: "Dammit... I don't
    think I can make it all the way to the Teleport Stone..." / "I mean, it's halfway around
    the world! It's just so far away..." / "Keep yourself alive, Bartz. I'm coming to get
    you!"

### Chapter 8 field 2 (after Gateway of Trials)
- Observed: field at (326,-140); Where Am I: "On the field. Position 326, -140. Gateway:
  Southern Lufenia Gateway, 136 units on foot: behind 81 units, then bear left. Orbs: 19
  units behind right, 20 units behind right, 21 units behind right." Guide cycles 1 gateway
  and 9 orbs. Gate manager k=0 key=98 at (307.5,-9).
- Adapter: position, gateway, route, orbs read correctly.
- Verdict: OK.
- Candidate RAM / Ghidra: as the first field (0x089D83D8, +0x68, +0x6D0, ctrl+0x88,
  0x09AEF8D8, 0x08BAEA90; FUN_089170B8/FUN_089170E0/FUN_088992B0).

### Southern Lufenia Gateway board (new Chapter 8 board; matched to kCh7Sl13Def)
- Observed: 19 discs [0,1,2,10,11,12,13,15,20,22,24,30,32,33,34,35,36,42,44], entry 42 at
  (-10,4); panel "Southern Lufenia Gateway. KP Chance: BRV Break within 60 sec. Rules:
  Enabled. Skills: Enabled." Arrival line "Dammit! I don't have time to waste searching these
  stupid gateways." / "I can't believe Bartz got caught, and it's all my fault..." / "Just
  you wait, Bartz. I'll save ya in no time." Arrival: "On disc 42, the entry disc. Left:
  nothing. Right: nothing. Up: disc 32, empty. Down: nothing."
- Adapter: the board matched the existing Chapter 7 Southern Lufenia Gateway definition
  (kCh7Sl13Def: the same 19-disc set and entry 42), so the arrival spoke "the entry disc" and
  the panel read live from the game (BRV Break within 60 sec — the correct Chapter 8 rule).
  Every battle-piece prompt on the board (discs 44, 24, 35, 20, 0: enemy09/03/04/05/07, all
  type 3) and the story-step prompt (disc 30, type 4) were SILENT because kCh7Sl13Def's
  piece table has no entry for those discs and LivePiece names only types 6 and up. The
  emblem on 34 (gimick_05) was named live. VS/OI, results and all scenery lines read.
- Verdict: WRONG board identity (Chapter 7 table applied to a Chapter 8 board of identical
  geometry) with SILENT prompts on every battle and story piece; OK for arrival, panel,
  emblems, VS/OI, results and scenes.
- Candidate RAM: as the board addresses above (0x08B82A30, 0x08B82A24, 0x095CD0C0,
  0x095CD410, 0x08B82C60, 0x095CD570). Piece definitions: 0 enemy07, 20 enemy05, 24 enemy03,
  30 step (type 4), 34 gimick_05, 35 enemy04, 44 enemy09, plus Item00 (type 6, grid -1).
- Ghidra / scoped negative: 0x08B82C60 has no static reference in any project program (as
  before). The mis-identification is in the adapter (BoardDef lookup over kKnownBoards,
  Core/dissidia012_adapter.cpp; kCh7Sl13Def has the same disc set/entry); no game function is
  involved — the game's own panel and prompt box are correct on screen.
- Pieces (live VS/OI and results):
  - disc 44: Capricious Thief Lv 9, Ultimecia's Castle — HP 1485, CP 339, Bravery 141,
    Attack 17, Defense 19, Luck 14, Cursed Ring 1 of 2, Defense -50%. Victory; Time Warp x1,
    Thief's Desire x1, Thief's Hopes x1, 1 AP, 126 gil, 10 PP.
  - disc 24: Imitation Despot Lv 9, Pandaemonium — HP 1485, CP 339, Bravery 141, Attack 19,
    Defense 21, Luck 14, Cursed Ring 1 of 2, Defense -50%. Victory; KP awarded, B rank
    accessory created, Despot's Hopes x1, Despot's Desire x1, 1 AP, 126 gil, 10 PP.
  - disc 35: Capricious Reaper Lv 14, Pandaemonium - Top Floor — HP 1788, CP 345, Bravery
    170, Attack 23, Defense 17, Luck 17, Cracked Shield 1 of 1. Victory; 1 AP, 266 gil, 10 PP.
  - disc 20: Transient Lion Lv 14, Pandaemonium - Top Floor — HP 1788, CP 345, Bravery 170,
    Attack 23, Defense 17, Luck 17, Cracked Shield 1 of 1. Victory; 1 AP, 266 gil, 10 PP.
  - disc 0: Fallacious Wanderer Lv 14, Old Chaos Shrine — HP 1788, CP 363, Bravery 170,
    Attack 24, Defense 17, Luck 17, Cracked Shield 1 of 1. Victory; B rank accessory
    created, A rank accessory created, Wanderer's Hopes x1, Wanderer's Desire x1, Wanderer's
    Dream x1, 1 AP, 266 gil, 10 PP.
  - disc 34 (gimick_05): Emblem collected by landing.
  - disc 30 (step, type 4): prompt box in game (adapter silent) then the Garland scene:
    "Come on, Bartz. Where are you?" / "I know that I'm not alone. That's why I can fight by
    myself!" / "Squall?" / "That idiot!" / "I'll prove it to you." / "We may be apart, but we
    still fight together!" / "Trying to take the spotlight, eh, Squall?" / "Zidane!" / "Why
    are you here?" / "What? Do I need a reason to help someone?" / "Why don't you just leave
    this big lummox to me!" / "So you challenge me without hesitation." / "You are quite the
    cocky one." / "Didn't exactly want to fight against a lady." / "And I suggest you worry
    about yourself!" VS: "Zidane, level 100, versus Garland, level 17. Stage: Ultimecia's
    Castle. Cross for next." Opponent Info: "Garland, level 17. HP 2702, CP 349, Bravery
    244, Attack 43, Defense 29, Luck 18. Equipment: Flamberge, 1 of 3. Cross to start."
    Victory; results Obtained Knight Helm, Stalwart's Desire x1, material for: Mithra Tooth,
    material for: Dragoon's Desire, 1 AP, 374 gil, 10 PP. Scene: "That was just what I
    needed— to work out some of the kinks!" / "What's that guy MADE of?" / "Squall!" /
    "Zidane, I owe you one." / "Ah, it's okay..." / "Wait a minute! Nothing's okay! We got
    trouble! Big trouble!" / "Bartz! Bartz got caught!" / "Never thought Bartz would fall for
    a trap." / "It's my fault. We got too caught up in our race." / "Stay sharp. You seem to
    be one of their targets." / "Yeah, maybe. But I'm not losing sight of MY target! I'm
    rescuing Bartz right away." / "He's gotta be at the end of this light..." "Exited the
    gateway." Captions: "The guiding light from the crystal was what Firion followed to the
    land of discord." / "Now together with Squall, Zidane heads for the next destination,
    but it is not the end..." Field lines: "So the light from the crystal really was pointing
    towards the Teleport Stone." / "Yeah...which means Bartz is still in enemy territory―" /
    "Which must mean he's alright! We've got to hurry and rescue him!" "Talk to Squall:
    Cross."

### Chapter 8 post-Garland exterior field (Ancient Volcano Ring - Gulg)
- Observed: field at (253,288), ctrl state 2; Where Am I: "On the field. Position 253, 288.
  Orbs: 28 units behind left, 40 units behind left, 40 units behind left. Talk to Squall:
  Cross." Guide cycles 12 orbs and a person (no gateways). Squall talk (Cross): "You walked
  that long distance and you didn't meet a soul?" / "Yeah! Can you believe it? Not even one
  enemy!" / "...Maybe I'm just not lucky." / "Hm? What'd you say?" / "...Nothing."; second
  talk: "Bartz has all the luck in the world. He won't go down that easily." Crossing into
  open ground triggered the two field manikins:
  - Phantasmal Harlequin Lv 6, Old Chaos Shrine: HP 641, CP 355, Bravery 124, Attack 17,
    Defense 8, Luck 13, Cracked Shield 1 of 2. Victory; B rank accessory created, Star rank
    accessory created, Blackcrystal Sliver x1, Harlequin's Hopes x1, Harlequin's Desire x1,
    1 AP, 66 gil, 10 PP.
  - Imitation Despot Lv 10, Ultimecia's Castle (at POS_gate02_10 (315.1,270.4), Cross):
    HP 1739, CP 341, Bravery 75, Attack 38, Defense 25, Luck 15, Mythril Rod 1 of 2.
    Victory; Time Warp x1, 1 AP, 150 gil, 10 PP. The post-fight Cross at the same spot is
    silent; the manikin is gone.
- Adapter: position, orbs, Guide, Squall talk prompt and name, VS/OI, results and the
  post-victory field return all read correctly.
- Verdict: OK for what was exercised; the field's forward route was not found (below).
- Candidate RAM: controller holder 0x089D83D8 (+0x68 state, +0x6D0 player +0x30/+0x38),
  field camera 0x08BAEA90, talk icon 0x08B833A0 / talk target 0x08B833A4, NPC model at object
  +0x4CC (model p_eht100_w for Squall), world manager 0x09AEF8D8, gate manager ctrl+0x88,
  world points +0x6C (0x3C-byte records, X +0x24, Z +0x2C, name string at +0), pint list
  0x089D83B0 (0x2C-byte records: id +0, set +4, kind +6, X +0x10, Z +0x14; kind 5 = a
  teleport/gate object, model word at +0x1E; the Chapter 6 teleport stone is kind 5, model
  1430 (r_sym600)).
- Ghidra: EBOOT.dec FUN_089170B8 / FUN_089170E0, FUN_088992B0 (as above).
- Scoped negatives (why the chapter did not clear here):
  - Gateways: the gate manager holds 12 entries with key -1 (manikin/NPC spawns at the
    gate02 anchors) and no key >= 0 entry; the adapter's Guide and Where Am I correctly
    report no gateways. The 18 world anchors are POS_gate02_00..10 (11), POS_gate03_00 at
    (292.7,301.0) and (292.5,312.0), POS_jump_gate02_00/05/06 at (213,121)/(331,136)/
    (163,231), POS_kaname_01 (194,165) and POS_kaname_02 (304.8,296.5).
  - The two POS_gate03_00 anchors (the dark monolith on the cliff at (292.7,301) and the point
    at (292.5,312)) did not open a gateway or panel on Cross, Circle, Square or walking onto
    them (ctrl state stayed 2; no speech beyond wall/cliff warnings). The visual at
    (292.7,301) is a dark cracked monolith with orange fissures, no interaction icon.
  - POS_kaname_02 (304.8,296.5): Circle presses did not break a boulder there; Triangle
    opened Customization (ctrl state 11), not a quickmove line.
  - Teleport stone: a scan of the pint list in ch8_field3.ram found 17 kind-5 records; their
    model words are 1431 at (236,184), 1427 at (320,158) and (326,156), 1342 at (212,194);
    NO kind-5 record with the Teleport Stone model 1430 (r_sym600) exists on this map. All
    four kind-5 positions lie outside the walk component reachable from (253,288) (the
    0x2D ground mesh plus the 0x0C/0x0D wall faces splits the map at the cliff at z~221.5;
    reachable component x 239..377, z 233..326). Whether a gateway exists on the far side
    was not observed (scoped negative).
  - The autosave written by the game after the Garland scene (DISSIDIA.BIN, 18:24) still
    reads "There is a story in progress. Continue" and the Continue box: "Continue this
    story? Chapter 8 - Trust, Ancient Volcano Ring - Gulg. Yes" (fresh boot,
    ch9_box_fresh.state). Chapter 8 is therefore NOT cleared on this save.
  - Guide check: public board lists (Suih's GameFAQs 62070 and 1000guias) place, after
    Southern Lufenia Gateway, the boards Gateway of the Great Will then Inherited Memories
    (Kuja Lv 22) for Chapter 8; neither board was reached on this field in this pass.

### Chapter 8 clear and unlock state
- Observed: NOT REACHED. The game autosaved mid-chapter at 18:24; a fresh boot loads into
  Story Mode -> The Final Battle -> "There is a story in progress. Continue" -> Continue box
  "Continue this story? Chapter 8 - Trust, Ancient Volcano Ring - Gulg. Yes". Chapter 9's
  card was not opened (chapter 9 stays locked behind Chapter 8's clear).
- Adapter: the save/continue card, story-in-progress notice and Continue box all read
  correctly.
- Verdict: STUCK (Chapter 8 progression blocked at the post-Garland field; see scoped
  negatives above).
- Candidate RAM: controller state 0x089D83D8 +0x68 = 2 on the field; Story Mode block
  0x08B41CC0 -> +0x4F8 object +0x80: SM_PROGRESS +0x6E, SM_CONTINUE +0x73, SM_CHAPTERS +0xCD,
  SM_PLAY +0xD2, SM_ROW +0x2C4, stage line from the in-progress record +0x20 + 20*scenario
  (+0x2A stage line, +0x2C chapter); autosave DISSIDIA.BIN in
  memstick PSP/SAVEDATA/ULUS10566GameData00/.
- Ghidra: OVL_MENU_APP.ELF chapter row readers (FUN_08A8D2BC, FUN_08A8DA6C, FUN_08A91FD4,
  FUN_08A8CD90); EBOOT.dec controller holder readers.

## Chapter 9: A Treasure Hunt (Bartz Klauser)

NOT REACHED. Chapter 9 remains locked because Chapter 8 did not clear this pass.
- Every listed screen type (chapter card, play box, opening captions/scene/narration, first
  board, field, every gateway board including the treasure-hunt board variants and node
  states, story battles and results, chapter clear/unlock) has NO live entry; no labels are
  invented here (fail closed).
- Scoped negative: the chapter select was only reached this pass at the "There is a story in
  progress. Continue" box for Chapter 8; the twelve-row chapter select and Chapter 9's card
  were not opened on the current save (Chapter 9's row was last read in addendum 167's
  fresh-boot probe only as far as Chapter 8's card). No Chapter 9 RAM address, board
  definition, piece, battle or board variant was observed or measured live.
- Adapter coverage notes still name Chapters 9 and 10 as not read yet.

## Chapter 10: Champions of Her Will (Warrior of Light)

NOT REACHED. Chapter 10 remains locked because Chapter 8 did not clear this pass.
- Every listed screen type has NO live entry; no labels are invented here (fail closed).
- Scoped negative: no Chapter 10 card, board, battle, field or clear state was opened or
  measured live on this save.

## Summary of non-OK entries
- Chapter 8 first board (Gateway to a Micro Desert) and Gateway of Trials board: board names
  and panels SILENT (untabled in the adapter) and every battle-piece / story-step Engage
  prompt SILENT (BoardPromptLine falls through for pieces whose type is below 6 and which are
  not in a board table). Candidate RAM: board cells 0x08B82A30, grid 0x08B82A24, mode
  0x095CD0C0, focus 0x095CD410, piece records 0x08B82C60 (def +0x20, type +0x12, grid +0x18),
  disc coords 0x095CD570, UI holder 0x08B41CC0. Ghidra: OVL_BATTLE_APP.ELF FUN_08B41BDC;
  0x08B82C60 has no static reference in any project program (scoped negative).
- Chapter 8 Southern Lufenia Gateway board: WRONG board identity — geometry matches
  kCh7Sl13Def (19 discs, entry 42), so the Chapter 7 table is applied; battle-piece and
  story-step prompts are SILENT. Panel text is read live and correct ("BRV Break within 60
  sec"), so the mis-identification is in the adapter's BoardDef lookup (Core/dissidia012_adapter.cpp),
  not in the game; the game's own prompt boxes are present on screen.
- Gateway of Trials gateway panel: only the name was spoken on arrival (KP Chance / Rules /
  Skills clause omitted in the captured arrival; the panel builder was not located
  statically, scoped negative).
- Chapter 8 post-Garland exterior field: STUCK — no gateway in the gate manager
  (key >= 0 count 0), POS_gate03_00 anchors unresponsive, POS_kaname_02 boulder not broken by
  Circle, no Teleport Stone record (kind 5 model 1430) in the pint list, kind-5 objects all
  on unreachable terrain. Chapter 8 did not clear; Chapter 9 and Chapter 10 are locked and
  not walked (all their screen types are explicit scoped negatives above).

## Addendum 174 — Chapter 8's post-Garland exit found (the region gate), the Land of Discord map, and the Ryukahn Gateway board walked and cleared (live 2026-12-30)

Earlier passes recorded the Chapter 8 post-Garland field as STUCK: every gate entry had key -1 and no Teleport Stone existed. The exit is not a keyed gateway at all -- it is a REGION GATE, entered by walking into its jump tag.

A. The exit (live, reproduced three times on the same savestate)
- Field: the 18-point pocket at (253,288) (gate manager n=78, points 0x095E61C0, 18 records, POS_gate02_00..10 and POS_gate03_00 at (292.5,312.0)). Every live key is -1.
- Walk onto the POS_gate03_00 anchor at (292.5,312.0), face south (heading 1.54) and push the analog stick south 2-4 units: the arch's jump volume (live OBB_jump_gate03_00 at (292.65,316.44)) fires. ctrl state 2 -> 6 at (293.2,316.5) -> 20 -> 0 -> 1 -> 2, and the party lands at (297.7,324.9) on a NEW map. No panel, no banner, no prompt is spoken by the game or the adapter for this gate.
- The gate record of entry 0: A+4 key -1; u32(A+8) & 4 != 0; s16(A+0x10) = 79 >= 0; B+0x0E = 3 (jump-tag volume index). That is the gate tester FUN_08B43ED4's phase 3 (session 7 decode, addendum 54): a keyless gate is entered by stepping into the B record's jump volume when (A+8)&4 and A+0x10 >= 0. The other three jump-tag gateways on this map (gate02_00/05/06, B+0x0E = 0/1/2) have (A+8)&4 = 0 and stay inert: they are not exits (scoped negative, measured from the same dump).
- Adapter fix: FieldGates now also lists a keyless region gate when key < 0 and (u32(A+8)&4) != 0 and s16(A+0x10) >= 0 and s16(B+0x0E) >= 0; GateName returns false for key < 0 so the gate speaks as an unnamed "Gateway" in Where Am I and in the Guide (existing fallback). Before this fix the blind player had no way to learn the exit existed: Where Am I named position, orbs and the Squall prompt, and no gateway. Host tests added (listed with keyed gateways / alone unnamed / each of the three conditions refused separately / spent skipped): 3609 passed, 0 failed.

B. The map the region gate leads to (live)
- 27-point map: points 0x095E46C0 (27 records; POS_jump_gate points, POS_kaname_01 (300.44,338.65), POS_kaname_02 (301.4,357.9), POS_gate03_00..09 with POS_gate03_08 at (325.4,364.0)); gate manager 0x095D5C20 (n reads 79), with TWO open gateways: key 101 at point 8 = gate03_01 (280.7,327.6) "Ryukahn Gateway" and key 99 at point 15 = gate03_09 (325.4,364.0) "Gateway of the Great Will"; plus the region gate back (entry 1, key -1, (A+8)&4, A+0x10 = 78, B+0x0E = 4, point 7 gate03_00 at (292.5,312)).
- Where Am I from the landing: "On the field. Position 297, 324. Gateways: Ryukahn Gateway, 45 units on foot: behind right 15 units, then bear left; Gateway of the Great Will, 48 units behind, no way on foot. Orbs: 2 units behind right, 6 units behind right, 17 units behind right." After the adapter fix it also lists the region gate back.
- This map is Chapter 6's Land of Discord map (same anchors, same kaname points).

C. Ryukahn Gateway board (live, walked and cleared)
- Panel: "Ryukahn Gateway. KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled." (gate key 101, anchor (280.7,327.6)). Entering: panel at ~2.5 units, Cross -> board (entry disc 42) after the Zidane/Bartz pre-gateway scene.
- Board: 21 discs {2,10,11,12,13,14,15,16,21,23,30,31,32,33,34,35,36,40,42,44,50}; entry 42 at (-10,4); Stigma on 2 at (-10,-12).
- Pieces (model, type, grid): step 7/2; enemy07 3/14 Fleeting Flash Lv 14 Pandaemonium (HP 1, CP 345, Bravery 894, Attack 23, Defense 17, Luck 17; Cracked Shield 1 of 3); tbox01 6/16 chest "Obtained 50 gil from chest!"; enemy06 3/21 Delusory Knight Lv 9 Kefka's Tower (HP 1485, CP 339, Bravery 141, Attack 18, Defense 19, Luck 14; Cursed Ring 1 of 1, Defense -50%); enemy08 3/34 Capricious Thief Lv 9 Ultimecia's Castle (HP 1485, CP 339, Bravery 141, Attack 17, Defense 19, Luck 14; Cursed Ring 1 of 1); asist2 9/36 Squall ("Just give me a call if you're in a bind."); enemy09 3/50 Counterfeit Youth Lv 14 Old Chaos Shrine (HP 1, CP 363, Bravery 894, Attack 21, Defense 17, Luck 17; Cracked Shield 1 of 3).
- Battles won by the bot: disc 14 (round 10, "A rank accessory created! Victory!"), disc 21 (round 15, 1 AP, 126 gil, 10 PP), disc 34 (round 13, Thief's Desire x1, 1 AP, 126 gil, 10 PP, KP 3). Chest 16: 50 gil. Squall assist engaged. Stigma 2: "Level finished." -> field state 2.
- Scoped negative: disc 50's Counterfeit Youth fight was not won: 200 bot rotations ended with its HP reading 1 -> 183 -> 569 (rising) while the bot's fell. The board was finished without it.
- Adapter: new board table kCh8Ryu13Def (before it, the fingerprint matched Chapter 3's 22-disc Ryukahn table -- disc 20 is optional there and disc 30 empty here, entry 42 and Stigma 2 the same -- so Chapter 3's names, Imaginary Brawler / Transient Gunner / Idle Sky Pirate / Counterfeit Wraith, were spoken over this board). Signature: models 14 enemy07, 21 enemy06, 34 enemy08, 50 enemy09, 36 asist2, and disc 30 empty. Prompt text uses the panel's KP chance ("BRV Break within 60 sec"). kKnownBoards 85 -> 86, kBoardPieces 357 -> 362. Host tests added for the board, the empty-grid signature after the pieces are used, and the Chapter 3 fall-through when disc 30 holds a piece.

D. Gateway of the Great Will NOT reached (scoped negative)
- On the 27-point map it is armed (key 99 at (325.4,364.0)) but Guide says "no way on foot": its island is disconnected in the walk mesh, exactly as in Chapter 6 (Addendum 165), where the crossing was the kaname_01 quickmove line.
- The kaname_01 crystal at POS_kaname_01 (300.44,338.65) is a ring of kind-13 structure faces (x 299.1..301.6, z 337.4..339.9, y -3..20.9); its collider stops the player 2.2 units from the centre. On this save the crystal never broke under the inputs tried: Square x8 at the collider facing it (each a state-4 attack; the attack lunges 0.6 forward), Circle x6 (a ~0.9-unit backward dash), Square with the stick held toward the crystal (advances to the collider edge), and Triangle at the collider opens Customization (state 11). The Chapter 6 replay state rides on the first Triangle press at the same spot, so in Chapter 6's save the crystal is already broken and the line is live: the Chapter 8 boulder-break input is still unmeasured.
- Consequently the Gateway of the Great Will board, the post-Gateway scene, the chapter clear, the Inherited Memories board and Chapters 9 and 10 are unwalked; Chapters 9 and 10 remain locked on this save.

E. Tooling note
- Do not savestate during the cs=20 gateway banner: loading such a state resumes to the autosave notice and the title menu, not the board. Savestates taken before the panel or on the loaded board (after the banner resolves) are good.
