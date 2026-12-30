# Main Scenario 013 Epilogue "Conclusion of the Cycle" — live findings (task t_bdf00a4b)

Date: 2026-12-29. Runner: headless PSP core `/home/devin/fp-run`; driver `/home/devin/d12s/drv.py`
(`Drv`, RAM addresses below are live PSP addresses: `RAM = 0x08804040 + ELF address`).
Save: the 100% save (`~/d12s/save-w1`, copied to `save-epi`), Story Mode → The Final Battle (2 of 4)
→ Epilogue card "Epilogue - Conclusion of the Cycle" → Player Select. (The `fp-save-100` folder is
an in-progress Chapter 1 story, not the 100% save — addendum 151/155 lineage.)

Outcome in one paragraph: the party-creation screen, the opening story scene, and the first four
gateways (To a Foreign World, Gateway of Artificial Life, Inherited Memories, Confinement and
Flight) were walked live to their board exits, through every piece, battle, boss, and the
Confinement and Flight ending scene. The last four gateways (Gateway of Infernos, Pervasive
Sorrow, Solitary Salvation, Edge of Discord), the Epilogue ending, its credits and the
post-Epilogue unlock state were NOT reached: they sit on four ground-mesh islands the field
cannot be walked, jumped or railed onto with anything the map's own data exposes (scoped
negative, section 6). Three adapter defects were found and fixed (board table collision with
the 012 Epilogue, board-exit prompt firing on a transient mode 0xa, and the party-creation
screen being silent).

## 1. Player Select — the 013 party-creation screen (live, ctrl state 0x131) — OK (fixed this session)

Observed: the Epilogue opens a five-slot party builder, empty at entry: banner "Please create a
party." / "*Party roster cannot be changed in a gateway." (pak table 10 line 104); the first
slot list then "× : Reset highlighted slot" / "□ : Reset all slots", "SELECT Set" /
"△ Customization"; a 2x6 character grid opens on Cross: tiles 0-9 are the ten heroes
(Warrior of Light, Firion, Onion Knight, Cecil Harvey, Bartz Klauser, Terra Branford, Cloud
Strife, Squall Leonhart, Zidane Tribal, Tidus; Lv 100), tile 10 banner "Cross: One slot random /
Square: All Random", tile 11 "Cross: Reset highlighted slot / Square: Reset all slots".
Assigning a member stores its character id in the slot list; OK at cursor 5 starts the story
("Epilogue - Conclusion of the Cycle. Warrior of Light, Lv 100. [Bonus Line: Lv 23] Play this
story? Yes", state 0x136).

RAM (controller holder 0x089D83D8 → block 0x096C8800): state 0x131 at block+0x2AC; phase word
block+0x3404 (2 = slot list, 3/4 = character grid); cursor block+0x3A78 (0..4 slots, 5 OK);
mode/mirror block+0x3A80 / +0x3A98 (5 after a member is set, 4 on the empty screen and while the
grid is open — the phase word is what distinguishes the two 0x131 screens); pick slot
block+0x3AA0; party list block+0x3A4C (5 pairs id/job, id 0 = empty); grid cursor
block+0x434C row (0/1), block+0x4348 column + 2 (0..5).

Adapter before: silent on the whole screen (the 012 roster-order gate requires ids 1..32 and
mode 5; the empty screen has ids 0 and mode 4). Adapter after: speaks the create help (table 10
line 104), the five slots ("1st empty"…), OK, the slot row, grid rows ("Choosing 2nd: Firion,
Lv 100"), the two utility tiles in the game's own banner words, and re-reads the party on assign
(re)move. Tested in the host suite (see section 8). Verdict OK after the fix.

## 2. Opening story scene (live, ctrl state 21, mode 0x96CD100, board loaded behind the scene) — OK

All 33 lines read in order by the adapter, including the narrator ("Each of the ten warriors…"),
the Cosmos/Chaos confrontation, and the closing lines up to "We're not gonna let them have
their way."; then the board arrives at disc 30 ("On disc 30. Left: nothing. Right: disc 31,
empty. Up: nothing. Down: nothing."). No silent gaps, no repeats. Verdict OK.

## 3. Board 1 — To a Foreign World (013) — OK (board tabled 2026-12-29)

18 discs: 4, 24, 26, 30, 31, 32, 33, 34, 35, 36, 37, 38, 43, 46, 52, 53, 55, 64; entry disc 30 at
(-18,0); Stigma on 38 at (14,0). Pieces: 24 tbox03 chest ("Treasure Chest — Contains helpful
items. Engage / Cancel"); 26 asist Cloud ("Cloud — Assist Character. Engage / Cancel" — a talk
piece that re-prompts forever and blocks its disc); 32 gimick_03 Emblem ("On disc 32. Emblem
here."); 33 enemy00 — Fallacious Tree Lv 18, World of Darkness (Ω), HP 2030, Cursed Ring
Defense -50%; 46 enemy05 — Counterfeit Wraith Lv 23, Empyreal Paradox (Ω), HP 2613, Healing Rod
1 of 2 ("My apologies, I must hurry."; generated Wraith's Desire/Hopes/Dream x1); 55 enemy04 —
not engaged (kPieceNone in the table); disc 34's piece is absent at idle and appears partway
through the board (tabled `late`); Stigma 38 → Exdeath Lv 26 (The Rift): full pre-battle scene,
Opponent Info (HP 4481, CP 375, Bravery 361, Wizard's Rod 1/4, Earring 1/8 Magic Damage +7%,
Assist Bartz, Battlegen Tree's Desire 1/4 LUK +1), battle beaten, drops, 1 AP, 644 gil, 10 PP.
Exit: field gateway prompt "Gateway of Artificial Life. KP Chance: BRV Break within 60 sec.
Rules: Enabled. Skills: Enabled." at gate07_02 (-312,-259.5).
Verdict OK; the adapter's prompt wording on this board is built from the live versus lines and
the panel KP chance (see section 8 note).

## 4. Board 2 — Gateway of Artificial Life (013) — WRONG before this fix, OK now

Field gateway panel read live in full: "Gateway of Artificial Life. KP Chance: BRV Break within
60 sec. Rules: Enabled. Skills: Enabled."; arrival dialogue (Kefka "How wonderful to see you all
again." … "Let's go. Together with the light.") and four board-talk lines read.
20 discs (same set/entry/stigma as the 012 Epilogue's board): entry 30, Stigma 36 at (6,0).
Pieces: 33 gimick_04 Emblem; 34 enemy09 — Capricious Reaper Lv 24, World of Darkness (HP 2394,
Cursed Ring), round two Transient Witch Lv 24, Lunar Subterrane ("Victory set! Remainder of
battles canceled."); 35 tbox05 chest ("Obtained 500 gil from chest!"); 44 asist Kain ("Kain —
Assist Character. Engage / Cancel", blocks its disc); 52 tbox02 chest (500 gil); 53 enemy08 —
Transient Witch Lv 28, World of Darkness (HP 2758, Main Gauche 1/2), round two Phantasmal
Harlequin Lv 28, Dream's End (Power Armlet, 924 gil); Stigma 36 → Kefka Lv 32 (Kefka's Tower):
pre-battle scene, battle beaten, post-battle scene (Golbez/Garland), "Exited the gateway.",
field talk, "Talk to Firion: Cross."
Defect: the 012 Epilogue tables share this board's disc fingerprint, so the adapter spoke
012 prompts on it ("Fleeting Flash on disc 43", the 012 party prompt on the chest disc 35,
kPieceArtWitch18 etc.). Fixed by kEpi13ArtDef (piece-model signature, section 8); live after:
disc 34 "Capricious Reaper — Lv 24. Battle stage: World of Darkness. KP chance: BRV Break
within 60 seconds. Engage / Cancel", disc 53 "Transient Witch — Lv 28…", disc 35 "Treasure
Chest — Contains helpful items. Engage / Cancel".
Note: at disc 35 the live prompt buffer showed a party prompt ("Counterfeit Wraith and False
Stalwart and Imitation Despot — Lv 18 and Lv 18 and Lv 24 … BRV Break within 60") while the
piece is a chest that gave 500 gil (piece model tbox05); recorded as an observed game quirk.

## 5. Board 3 — Inherited Memories (013) and Board 4 — Confinement and Flight (013) — OK now

Inherited Memories (013): 20 discs (same fingerprint as the 012 board), entry 43 at (-6,4),
Stigma 0 at (-18,-12). Pieces: 0 step Stigma; 1 pt1 party battle — Phantasmal Harlequin Lv 24,
Crystal World (HP 2394, Cursed Ring, 696 gil), round two Imitation Despot Lv 24, Pandaemonium
(Star's Core, Demon Soul, 696 gil); 2 gimick_07 Emblem; 13 enemy00 — Ephemeral Summoner Lv 28,
The Rift (HP 1, Bravery 1260, 924 gil); 25 tbox01 chest (500 gil); 34 gimick_01 Emblem;
35 enemy07 — Counterfeit Wraith Lv 38, Ultimecia's Castle (HP 4360, Six-fluted Pole 1/4, 1634
gil, Cypress Pole material); 36 Item02 — Phoenix Down ("Revives KO'd allies and restores some
HP." → "Recovered from KO!"); 44 asist Kain (blocks its disc). Stigma 0 → Kuja Lv 33 (Crystal
World): pre-battle scene, battle beaten, post-battle scene ("…Off with you." / "We're going
back…to the same place."), "Gateway cleared. Cross to exit.", then the chapter-ending scene
("The long conflict between the gods is finally over." … "You are wrong on one point, Jecht.
You are not Chaos's pawn." / "...What?"), "Exited the gateway.", field talk
("You know, we can disappear at any time." …).
Wrong speech before the fix: 012's kInheritedDef prompts ("Phantasmal Harlequin — Lv 13. Battle
stage: Pandaemonium…" at disc 13, "Idle Sky Pirate and Phantasmal Harlequin and Delusory
Dragoon…" at disc 35) while the actual battles were Ephemeral Summoner Lv 28 and Counterfeit
Wraith Lv 38. Live after kEpi13InhDef: "Counterfeit Wraith — Lv 38. Battle stage: Ultimecia's
Castle. KP chance: Win within 90 seconds. Engage / Cancel", "Ephemeral Summoner — Lv 28.
Battle stage: The Rift…", "Stigma of Chaos…", "Phantasmal Harlequin — Lv 24. Battle stage:
Crystal World…".

Confinement and Flight (013): field panel "Confinement and Flight. KP Chance: Win within 90
seconds. Rules: Enabled. Skills: Enabled." at gate07_07 (-222,-193.5); 17 discs, entry 30,
Stigma 35 at (2,0). Pieces: 2 Item00 revive ("Recovered from KO!"); 12 pt1 — Counterfeit Wraith
Lv 31, Planet's Core (lost once on 34, beat 34 after Retry — a defeat/Retry screen was
exercised: Retry restarts the battle with full HP, foe HP 1); 14 asist; 22 gimick_01 Emblem;
24 tbox03 chest 500 gil; 32 enemy00 — Phantasmal Girl Lv 37, Kefka's Tower; 34 enemy01 —
Fallacious Wanderer Lv 37, Old Chaos Shrine (HP 1); 42 gimick_02 Emblem; 52 enemy02 —
Delusory Warlock Lv 41, Kefka's Tower (HP 4542, Obelisk 1/4); 62 tbox01 chest 500 gil;
Stigma 35 → Jecht Lv 38: pre-battle scene ("That man is not the Jecht we know." / "Jecht! I'm
right here!"), battle beaten, post-battle scene (Tidus/Jecht), then a board scene ("I think
our time… is running short."), "Exited the gateway.", field scene, cs=2.
Verdict OK. (Board not previously tabled; def kEpi13ConfDef added.)

## 6. The last four gateways, the ending, credits and unlocks — NOT REACHED (scoped negative)

What the game's own data says remains: the gate manager (ctrl+0x88, 0x095D7410) holds eight
open gateways after Confinement and Flight — keys 115-118 at point indices 9-12 (the main
path: Gateway of Infernos, Pervasive Sorrow, Solitary Salvation, Edge of Discord, each at
(-180.889,-150.49), (-182.811,-182.071), (-166.444,-213.077), (-168.1,-237.237)) and keys
119-122 at points 3,4,5,1 (the blue optional ones: Recurring Tragedy, Lost Innocence, The
Gateway of Wails, Gateway of Sullen Eyes). The 4 main-path gateway points sit on FOUR separate
0x2D ground-face components east of the mainland (component sizes 201 and 79 cells for points
9 and 12; nearest mainland cells 23.7, 10.7, 22.3 and 12.4 units away across water).

What was searched for a way across, all measured live or from the RAM dump (g4f.ram):
- Where Am I / Guide: the four island gateways are listed by the Guide but as "no way on
  foot"; the field mesh has no ground faces in the gap (non-ground faces there are kinds 13
  and 12 only, no bridge).
- Walking: at every nearest approach ((-193.5,-186), (-193.9,-268), (-193.3,-187.8)) the
  character is stopped by "Wall ahead." / "Cliff ahead."; walking off the edge does not drop
  or jump across; a 12-unit mesh route the BFS reported from (-200.9,-271.1) to (-187.4,-267.9)
  is blocked in-game at (-193.8,-268.8).
- Jump line: the map's only jump pair is POS_jump_gate07_06 (-199.5, 4.2, -270.7) and
  OBB_jump_gate07_06 (-187.39, 0.59, -267.89) (0x095E7744 / 0x095E7780, mes at 0x095E77E0).
  Cross at the POS end dashes along the ledge (cs stays 2); Triangle opens Customization
  (state 11) at every point on a 5-unit ring around it and at the exact anchor; the OBB end
  cannot be stood on. No ride started, position never moved across the gap.
- Boulders: the map's only crystal objects are P_kaname_01 (-341.47, 0.24, -271.45) and
  P_kaname_02 (-341.44, 1.76, -219.86) (instances 0x092270C0 / 0x092273C0; records reference
  each other). At both crystals: 30+ Circle presses (normal and with the stick held toward the
  crystal) at 8 headings in 45° steps, and 3 dash-attacks per heading, moved the party only by
  the attack step, never broke a crystal, and frame-differencing the 3D view before/after each
  heading showed animation only (mean diff 8-17, big-pixel fraction 2-10%, never a vanishing
  boulder). Triangle beside either crystal opens Customization (state 11). The crystals'
  instance records did not change on hits. So the quickmove rail that the guide says is made by
  breaking a boulder on this map ("go up the red quickmoves along the floating islands",
  "the last three gateways are up along the floating islands") could not be created.
- Teleport Stone: none. The map's kind-5 pint records use models 1435 (0x59B, the moogles:
  (-232,-174) talks "I realized it was scarier to be by myself, so I came from across the
  river of lava, kupo..."; also (-284,-146), (-262,-175)) and 1427 (0x593, (-210,-102)); the
  Teleport Stone is model 1430 (r_sym600) and is absent (same measurement as addendum 168 for
  Chapter 8's map).
- Interactive-prompt scan: walking the east coast from (-215,-170) to (-190,-266) found only
  field-talk prompt pointers at 0x08B833A0 (Cecil, Warrior of Light manikins; "If what Chaos's
  warriors speak is true—that our conflict is an infinite cycle..."), never a rail or jump
  prompt.
- The red-arc "quickmove" seen on screen from Confinement and Flight's archway is the
  kaname_01↔kaname_02 line on the western side (both anchors are inside the mainland walk
  component; the walk from (-340,-272) to (-340,-221) succeeds on foot via (-300,-240)).
- Consequence: Gateway of Infernos, Pervasive Sorrow, Solitary Salvation, Edge of Discord
  (guide bosses Golbez Lv 39, The Emperor Lv 45, Garland Lv 48, Chaos Lv 44 over three
  floors) were not entered; therefore the Epilogue ending, the ending scenes, the credits,
  the 013 completion state, any Reports unlock and the PP Catalog "Confessions of the Creator"
  unlock were NOT observed. Not claimed. The adapter's help text now states this gap.

## 7. Field and Guide behavior on the Epilogue map (live) — OK with the scoped negative

Where Am I lists at most three gateways (nearest reachable first), so the four island gateways
only appear in the R3 Guide list (eight gateways, the four islands marked "no way on foot").
Wall/Cliff warnings fire correctly at the gaps. Field talk, moogles, manikins, light orbs all
read. No wrong speech found on the field.

## 8. Adapter changes this session (commit on main)

1. Board-exit prompt: engaging a battle piece passes the board mode word (0x095CD0C0) through
   0x20 → 0xc → 0x8 → 0xa (one frame) → 0x2 on the 013 Epilogue boards, so
   "Gateway cleared. Cross to exit." was spoken at every battle engage (observed on b3 at
   discs 1, 13 and 35). Now the exit prompt requires mode 0xa to hold for BOARD_EXIT_STABLE
   (12) frames; the real exit waits for Cross and holds. Host test updated (waits, transient,
   once).
2. Player-creation screen (state 0x131, phase 0x3404): whole-screen line, slot rows, grid
   rows, utility tiles, party re-read on assign (section 1). Host tests added.
3. 013 Epilogue board tables: kEpi13ForDef, kEpi13ArtDef, kEpi13InhDef, kEpi13ConfDef added to
   kKnownBoards BEFORE the 012 Epilogue defs (78 → 82 boards); Artificial Life and Inherited
   Memories identified by piece-model signatures (enemy09/enemy08; enemy07/gimick_01) so the
   012 tables no longer misname them. Live-verified on the four saved boards (section 3-5).
   Note: the prompt wording for these four boards is composed from the live "versus" lines
   (name, level, stage) and the live gateway panel KP chance, not read from a screen prompt;
   the piece rows follow the same format as every other 013 board.
4. Help text updated: 82 boards; "Not read yet" now names the Epilogue's last four gateways,
   its ending, credits and post-Epilogue unlock screens.

## 9. Open items for the next run

- Find how the 013 Epilogue map unlocks the floating-island gateways: the likely mechanism is
  a boulder/quickmove the 100% save has in a state the crystal prop does not reflect, or a
  quickmove line spawned by a story flag after Confinement and Flight. Worth checking the
  Ghidra D012 functions that read POS_kaname_*/OBB_jump_* and the map's gateway/jump flags on
  a fresh (non-100%) Epilogue save.
- Then walk Gateway of Infernos → Pervasive Sorrow → Solitary Salvation → Edge of Discord
  (three floors), the Chaos Lv 44 battles, the ending scenes, the credits, and record the
  post-Epilogue unlock wording (013 completion, Reports, PP Catalog "Confessions of the
  Creator") and the scenario screen count.
