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

## 10. Part 2 (2026-12-30): the rail unlock, Island 8 and Gateway of Infernos walked live; the remaining three gateways, ending, credits and unlocks blocked by a field gateway at the map re-entry (scoped negative)

### 10.1 The floating-island rail network (the unlock the part-1 negative missed) — LIVE, verified

The map's field data carries SEVEN quickmove curves, `CUR_grind_01..07`: name records at RAM
`0x095E7A20` (stride 0x2C; words at +0x20 `0x0004<<16 | idx` and +0x24 `0x0008<<16 | idx`), the
4-point polylines at RAM `0x095E7B54` (7 x 4 points, 12 bytes each, float x,y,z). Read from a live
Epilogue field RAM dump (`~/d12s/g4f.ram`). Each curve sits between walkable components:

- `CUR_grind_03`: mainland (-202.5,-154.2) -> (-199.5,-154.4) -> (-195.05,-154.8) island 8
  (curve start on the mainland at **(-207.0,-153.8)**).
- `CUR_grind_04`: island 8 (-168.87,-147.4) -> island 7 (-157.46,-160.0).
- `CUR_grind_05`: island 7 (-161.3,-183.38) -> island 6 (-177.5,-178.44).
- `CUR_grind_06`: island 6 (-182.14,-204.36) -> island 5 (-174.14,-212.41).
- `CUR_grind_07`: island 5 (-165.64,-219.45) -> island 3 (-167.85,-230.61).
- `CUR_grind_01` / `_02`: the west kaname lines from the P_kaname_01/02 crystals to the two small
  west islets (components 2 and 4).

Boarding is the kaname-line gesture: **stand at the curve endpoint on the ground and press
Triangle**. Live: player at (-205.2,-154.3), Triangle -> landed (-191.9,-155.3) on island 8
(13+ units east), field state stayed 2, adapter said nothing about the rail (the field speech there
is only "Wall ahead. / Cliff ahead."; after landing "Talk to Warrior of Light: Cross."). The part-1
negative missed this because the east-coast scan stopped at z=-170 and the endpoint at
(-207,-154) was never tried with Triangle. Guide (R3) still reports the island gateways as
"no way on foot" (its on-foot grid has no rails).

Ghidra scoped negative for this question: project D012 holds EBOOT.dec only (exec blocks
0x08804040-0x089C51DB and 0x089C5770-0x089C60AF). The field logic runs in the runtime-loaded
overlay (FFSTJP; "ffst_thread" at 0x089D8598, "FFSTJP" at 0x089C6234), so the gate tester
FUN_08B43A3C (0x08B43A3C) and the rail/jump code are NOT in the project, and the strings
`kaname`, `jump`, `quickmove`, `grind`, `CUR_`, `Q_grind`, `POS_`, `OBB_` are all absent from
EBOOT.dec (scripts D12Q/D12Q2/D12Q3, reports d12q-report.txt, d12q2-report.txt, d12q3-report.txt).
The rail condition was settled live from the data above instead.

### 10.2 Gateway of Infernos (gate07_09, island 8) — walked live, board untabled

- Field panel: "Gateway of Infernos. KP Chance: BRV Break within 60 sec. Rules: Enabled. Skills: Enabled."
- Pre-gateway scene (adapter-read; Golbez/Cosmos/Chaos): "I finally see... You were tied to Cosmos
  all along." / "Everything I did was to save him...but I'm afraid I was oblivious to your scheme."
  / "Using crystals possessing the power of darkness...to escape ruination..." / "Do you not see,
  Golbez? Would you rather accept the end of the world with despair?" / "No, not despair." /
  "What?" / "This world is formed of shards brought from different realms by the two gods." / "As
  long as Chaos reigns, the shards are fated to sink into endless darkness." / "But if Chaos
  perishes, the shards would be released, returning to where they once were." / "What I seek is
  hope. They have the strength to defeat Chaos!" / "What foolishness. How could the god of
  destruction ever be ruined himself?" / "There are no flaws to my plan. Someday, even the gods
  shall bow down to me!"
- Board "Gateway of Infernos" (live RAM: entry grid 0x08B82A24 = 4; discs 0x08B82A30 + 8*g;
  piece records 0x08B82C60 + 0x24*i): 18 discs [3,4,5,10,11,12,13,14,15,16,21,23,24,32,33,34,35,45],
  finish (step, type 4) on 10, assist (Squall) on 21. Pieces as engaged (VS/OI lines):
  - 11 enemy02 Ephemeral Phantom Lv37, Ultimecia's Castle; HP 2776, CP 373, BRV 354, ATK 71, DEF 67,
    LUK 28, Darksteel Claws 1 of 2. Won (rot 65).
  - 13 enemy01 Capricious Reaper Lv31, Lunar Subterrane; HP 2818, CP 366, BRV 268, ATK 40, DEF 42,
    LUK 25, Cursed Ring 1 of 1 (Defense -50%). Won (rot 5).
  - 15 enemy00 Fallacious Tree Lv42, Pandaemonium; HP 5137, CP 391, BRV 406, ATK 79, DEF 78, LUK 31,
    Faerie Rod 1 of 4. Lost once (Defeat -> Retry), won (rot 194).
  - 32 enemy04 Counterfeit Youth Lv37, World of Darkness; HP 1, CP 386, BRV 6363, ATK 44, DEF 48,
    LUK 28, Soul of the Destroyer 1 of 2 (Initial BRV +2000%). NOT cleared (optional dead-end; two
    attempts lost, Defeat -> Retry returns the same foe).
  - 35 enemy05 Delusory Knight Lv37, Old Chaos Shrine; HP 1, CP 373, BRV 1410, ATK 46, DEF 41,
    LUK 28, Cracked Shield 1 of 3, Paladin (Back to the Wall / Physical Shield). NOT cleared
    (optional branch to chest 45; three Defeat -> Retry attempts).
  - 12 gimick_01, 23 gimick_02, 34 gimick_03: Emblems ("Emblem on disc 12/23/34").
  - 16 tbox01 chest: "Obtained 500 gil from chest!". 45 tbox02 chest behind 35: unreached.
  - Finish disc 10 — Golbez Lv39: pre-battle scene "Brother, why do you do this?" / "In this world
    ruled by chaos, I care only that my wish be fulfilled." / "And what is your wish?" / "The answer
    must be obtained by your own hands..." / "if you seek it!" / "I understand." / "The vow with my
    friends gives me strength!"; VS "Warrior of Light, level 100, versus Golbez, level 39. Stage:
    Lunar Subterrane (Ω)."; OI HP 5791, CP 376, BRV 416, ATK 80, DEF 78, LUK 29, Wizard's Rod 1 of 4.
    Lost once -> Defeat/Retry (foe HP 5791 again) -> won rot 54. Drops: Ghost Rag material, 1 AP,
    1716 gil, 10 PP.
  - Post-battle scene (Cecil/Golbez): "The strength of your vow is impressive indeed." / "Brother...
    Why do this?" / "You've no chance against Chaos's forces..." / "if, at this point, you lose
    the bond with your friends you so cherish." / "You tested me?" / "And your strength was
    impressive." / "You and your comrades should be able to overcome any despair." / "I will be
    waiting for that time to come." / "Where will you—" / "I was summoned by Chaos. That alone is a
    sign of my heart's weakness." / "I've no right to be near you." / "Please wait..." / "Brother!"
    / "Do you not care what I believe?" / "Because I believe in you." / "You can fight and win
    against yourself. I know you can!" / "Cecil..." / "And you and I, we also have a bond between
    us!" / "I swear that I will never lose. So please, when the time comes..." / "Please join me
    and my friends—" / "My brother," / "you are too kind-hearted to be a knight." / "But maybe,
    someday..." / "If the light should smile upon me..."
  - Then the board returns (grid 11; the adapter reads "On disc 11. Left: disc 10, empty. Right:
    Emblem on disc 12. Up: nothing. Down: Squall on disc 21."), then the autosave notice ("This
    game has an autosave function... OK"), the title, and the Story Mode shell.
- Adapter output on this board (FAIL-CLOSED but silent, verdict FAIL until tabled): no board table,
  so every live battle piece reads "empty" in the disc line (e.g. "On disc 33. Left: disc 32,
  empty. Right: Emblem on disc 34. Up: Emblem on disc 23. Down: nothing.") and the engage prompt is
  silent (the adapter repeats the On-disc line). Emblems are still named from the piece type and the
  assist is named after the finish ("Squall on disc 21."). The Stigma/boss prompt is silent too.
  RAM: mode word 0x095CD0C0 (0x19 prompt), prompt focus 0x095CD410, pieces 0x08B82C60, discs
  0x08B82A30. Ghidra: no board-table code in project D012 (see 10.1) — this is a missing adapter
  table entry, not a decompile gap.

### 10.3 After the board: shell, resume and four more field scenes — LIVE

- Shell: title -> Load (the save row reads "Story Mode. Unlock gateways around the world map to
  progress through the story.") -> Story Mode scenario select "The Twelfth Cycle, 1 of 4"; Right ->
  "The Final Battle, 2 of 4"; Cross -> "There is a story in progress. Continue"; Cross ->
  "Continue this story? Epilogue - Conclusion of the Cycle, Land of Discord. Yes"; Cross -> scene
  "It's not only Chaos who waits ahead. Not all of his warriors have been defeated." / "But some we
  have felled...and we are all still here." / "And we have the crystals. And Cosmos... She's with
  us, too." / "Right. We won't let her wishes die in vain!" -> field at (-274.0,-123.0) (near
  POS_gate07_08; the map entry).
- All spoken lines read correctly by the adapter; nothing in this flow says the story or a chapter
  is complete (no completion line exists to read; see 10.5).
- Field scenes triggered while walking (adapter-read, all lines logged):
  - near (-308,-259) (gateway 02): "That bit about the brutal truth? Maybe, Terra, but—" / "We
    can't find all the answers. But we have to keep moving forward." / "I know. I'm fine. I have
    all of you with me." / "I just want to tell Kefka what I'm feeling—and he's in here..."
  - near (-288,-202) (Recurring Tragedy gateway): "—Is it him?" / "Is something wrong, Cloud?" /
    "Inside this gateway...I think it's Sephiroth. You guys can go ahead of me. I have to—" / "You
    may be the only one able to talk to him, but we can still join forces in your fight." / "That's
    right, Cloud. No more fighting alone! We're all in this together."
- Guide (cmd 41) from the re-entry: 11 gateways — The Gateway of Wails, Gateway of Lost Innocence,
  Recurring Tragedy, Inherited Memories, Edge of Discord (no way on foot), Pervasive Sorrow (no way
  on foot), Solitary Salvation (no way on foot), Gateway of Infernos (no way on foot), Gateway of
  Sullen Eyes, Confinement and Flight, plus Gateway of Artificial Life (re-listed; it was absent
  from the 10-gateway list measured in the pre-Infernos save state epi_g2_done.state).

### 10.4 The remaining three gateways, ending, credits and unlocks — NOT REACHED (scoped negative)

What blocks: after the Gateway of Infernos board the story re-enters at the map entry
(-274,-123). From there every on-foot route to the east coast (the rail start at (-207,-154)) or
to the south/west goes through the Gateway of Artificial Life arch at (-312,-259.5), and that
gateway is ACTIVE again in this story state: the player stops at (-310.2,-259.0/-260.0) with "Wall
ahead." in all 16 headings (only east/northeast moves), and the adapter's own Guide route to
Inherited Memories (163 units, "behind right 45 units, then bear right") stalls at the same
coordinates. Cross at the panel re-enters the Artificial Life board (pre-gateway scene "How
wonderful to see you all again." ...; the board was cleared again — its piece prompts are named
correctly by kEpi13ArtDef, e.g. "Capricious Reaper — Lv 24. Battle stage: World of Darkness. KP
chance: BRV Break within 60 seconds. Engage / Cancel" — and its finish (Kefka Lv32, HP 4858) plays
the full Kefka scene and returns to the title again; the gateway stays active after the replay).
Measured routes:
- Ground mesh (0x09AEF8D8, 0x2D faces): the north band (-212..-204, z -96..-106) the player can
  reach from the entry is isolated; the east region starts at z=-144; the south route passes the
  arch; 4-connected BFS from the entry to (-207,-154) is 566 cells and every variant passes
  (-310.5,-258.5) -> (-314.5,-260.5). No jump or rail endpoint lies in the reachable region.
- Control: the same spot is passable in the pre-Infernos savestate epi_g2_done.state (player at
  (-310.0,-259.0), walked west to (-324.4,-266.5)) and in epi_g4_done.state, where the Guide list
  had 10 gateways without Artificial Life. So the block is the re-activated gateway's trigger, not
  geometry.
- Not claimed as fact: why the game re-opens Gateway of Artificial Life after the Infernos board
  (the gate manager record at 0x095D7410 holds one state-5 record that moves from rec 2 (gid 659)
  in the pre-Infernos dump to rec 3 (gid 636) after Infernos; the adapter's gateway list is the
  observable difference). This needs a follow-up (see Open items).
Consequence: Pervasive Sorrow (gate07_10, island 6), Solitary Salvation (gate07_11, island 5) and
Edge of Discord (gate07_12, island 3) — and therefore the Epilogue ending scenes, the credits, the
013 completion state, any Reports unlock and the PP Catalog "Confessions of the Creator" unlock —
were NOT observed. Not claimed.

### 10.5 PP Catalog and post-Epilogue unlocks — what was measured (scoped negative for the unlock)

- Main menu (after the board's title/load): Story Mode, Battle Mode, Communications Mode, PP
  Catalog, Collection, Data Config, Options — all read by the adapter.
- PP Catalog (adapter reads all five tabs, R cycles them): "PP Catalog, Characters, 64358 PP.
  Garland, bought. ...". Tabs: Characters / System / Calendar / Icons / Etc. The System list
  contains "Main Scenario: An Untold Tale [Unlocked], bought. Unlocks option to challenge the
  ultimate foe earlier in Story Mode." among the CPU Level Cap, Preset, Arcade, Stage, Online and
  Ruleset entries. The catalog screen's RAM holds "Main Scenario: An Untold Tale" (UTF-16LE at
  0x096B11DA and 0x096FD7B2) and no "Confessions" string (UTF-16LE and ASCII scan of a full PP
  Catalog RAM dump: 0 hits).
- The game's own names: Main Scenario 000 is "An Untold Tale" in the catalog and "Confessions of
  the Creator" in the guides; it is bought for 2000 PP after Main Scenario 012 or auto-unlocked by
  completing Main Scenario 013. This 100% save already has it bought/unlocked ("[Unlocked],
  bought"), so the 013-completion auto-unlock cannot be newly observed here — scoped negative for
  the unlock notice, the same one recorded for the Twelfth Cycle's ending.
- Reports (Story Mode, 4 of 4) and the Epilogue chapter card's post-clear state were not checked
  after the Epilogue because the Epilogue itself is not finished on this save.

### 10.6 Adapter change this part

Help/coverage text only (Core/dissidia012_adapter.cpp): the "Not read yet" list now names the last
three gateways (Pervasive Sorrow, Solitary Salvation, Edge of Discord), the ending, credits and
post-Epilogue screens, and says the floating-island gateways are reached by the quickmove rails
(Triangle at a rail endpoint) which the Guide still reports as no way on foot; the board summary
adds Gateway of Infernos for its discs, Emblems and boss with its battle pieces not named yet.
No behaviour change; the board table for Gateway of Infernos and the other three is filed as a
follow-up.

### 10.7 Open items for the next run

1. Find why the field re-entry after a final-board finish leaves Gateway of Artificial Life
   active (gateway-cleared flags on a fresh map load; compare the adapter's gateway list and the
   0x095D7410 records across a save/reload). If the gateway can be cleared for the reload, the
   east coast and the rails are reachable again from the entry.
2. Table Gateway of Infernos from section 10.2 (discs, entry 4, finish 10, the boss prompt, the
   five battles incl. the two HP-1 optional pieces, Emblems, chest, Squall assist).
3. Then walk the island chain (CUR_grind_04..07) to Pervasive Sorrow (gate07_10), Solitary
   Salvation (gate07_11) and Edge of Discord (gate07_12), each board, their bosses and scenes, the
   ending, credits, 013 completion, Reports and the catalog.

## 11. Part 3 (2026-12-30): Pervasive Sorrow, Solitary Salvation, Edge of Discord, the ending, credits and post-Epilogue screens — the 013 Epilogue finished live

### 11.1 The "Artificial Life block" was an unfinished board return; every gateway exit lands on its island

- Replaying the Gateway of Infernos board return (epi_g5_done.state, grid 11, cs 20): the board waits for Cross through the post-battle board scene (24 lines), then speaks "Exited the gateway.", then a 4-line field scene, and the player stands on **island 8 at (-183.0,-151.0)**. Not the map entry. The map-entry state with Gateway of Artificial Life re-opened (section 10.3) came from a save loaded before that exit (the autosave/title path taken while stopped at the grid-11 return). The real exit always puts the player on the island of the gateway just finished, so the island chain is walked from there and the Artificial Life arch at (-312,-259.5) never has to be passed again.
- Gate manager (0x095D7410) after each exit: after Infernos, gate07_09 (key 115) spent and Pervasive Sorrow (gate07_10, key 116) carries the 0x0b flag; after Pervasive Sorrow, key 116 spent and Solitary Salvation (gate07_11, key 117) is 0x0b; after Solitary Salvation, key 117 spent and Edge of Discord (gate07_12, key 118) is 0x0b. The Guide reports each next gateway as "no way on foot" (island); the rails are the way.
- Rails walked (Triangle at the endpoint, as in section 10.1): CUR_grind_05 island 7 (-161.3,-183.38) → island 6, landed (-181.4,-178.2); CUR_grind_06 island 6 (-182.14,-204.36) → island 5, landed (-171.6,-212.1); CUR_grind_07 island 5 (-165.64,-219.45) → island 3, landed (-168.5,-234.0). Each landing spoke the next gateway's panel on the way in.

### 11.2 Pervasive Sorrow (island 6, gate07_10, key 116)

- Field panel: "Pervasive Sorrow. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."
- Board: 25 discs [0,2,3,4,10,11,12,14,20,21,23,24,25,26,27,31,35,37,41,42,44,45,47,54,57], entry 54 at (-2,8), finish (type 4 "step") on 0 at (-18,-12) reached from 10, assist on 20 (Cloud on this visit). Pieces: 3 chest (tbox03), 4 party battle (pt01), 14 Emblem (gimick_03), 23 enemy04 Imitation Liegeman Lv37 Crystal World, 41 enemy03 Phantasmal Harlequin Lv44 Planet's Core, 42 chest (tbox01, 500 gil), 45 Emblem (gimick_02), 47 enemy02 False Hero Lv37 Lunar Subterrane (HP 1, "KP awarded!"), 57 chest (tbox02, 500 gil).
- Party battle on 4 (three rounds, party rotates Warrior of Light → Firion → Onion Knight): Transient Witch Lv31 Old Chaos Shrine (HP 2818, Cursed Ring 1/1) → False Stalwart Lv37 (HP 3181, Nodachi 1/2) → Fallacious Tree Lv31 (HP 2818, Cursed Ring).
- Finish: The Emperor Lv45, Pandaemonium, HP 6227, CP 383, Bravery 454, Attack 95, Defense 86, Luck 32, Crown Scepter 1 of 4; scene from "We come to stop you." / "Insects may swarm, but they are insects nonetheless." through "Silence!" "Death, life, even the divine shall come under my rule..." "For the only one suited to rule—is I!"; won at rot 81 first try; rewards "Despot's Desire x1 created!", "Despot's Dream x1 created!", 1 AP, 2250 gil, 10 PP; closing scene ends "From the depths of hell, to this world once more—", "Wait!"; exit to island 6 at (-182,-180) (gate 116 spent, 117 flag 0x0b).

### 11.3 Solitary Salvation (island 5, gate07_11, key 117)

- Field panel: "Solitary Salvation. KP Chance: Win within 90 seconds. Rules: Enabled. Skills: Enabled."
- Board: 39 discs [0,1,2,4,5,6,8,11,12,16,17,18,20,22,23,24,25,26,28,30,31,32,33,34,38,39,40,42,48,50,54,60,61,62,63,64,65,67,68], entry 30 at (-18,0), finish (type 4 "step") on 39 at (18,0) reached from 38, assist on 23 (Zidane on this visit). Pieces: 4 chest tbox02, 6 enemy09 Ephemeral Phantom Lv46 World of Darkness, 12 chest tbox05, 20 chest tbox06, 22 enemy08 Imaginary Champion Lv46 Old Chaos Shrine, 31 chest tbox07, 33 Emblem (gimick_02), 34 party battle (pt01), 40 chest tbox08, 54 chest tbox04, 60 enemy07 Capricious Reaper Lv46 The Rift, 65 Item02 (Phoenix Down, "Recovered from KO!").
- Party battle on 34 (three rounds): first visit Imitation Despot Lv37 Pandaemonium (HP 3144, Six-fluted Pole 1/2) → Imaginary Champion Lv37 The Rift (HP 3181, Claymore 1/2) → Counterfeit Wraith Lv37 Empyreal Paradox (HP 3606, Rod of Wisdom 1/2); the draws differ between visits (second visit: Imitation Despot Lv37 Pandaemonium HP 3606, CP 373, Bravery 251, Attack 69, Defense 65, Luck 28, Ice Rod 1 of 2), so the party foemen are random from the Lv37 manikin pool. "Victory set! Remainder of battles canceled." when the party wins all three.
- Finish: Garland Lv48, Old Chaos Shrine, HP 5730, CP 387, Bravery 674, Attack 93, Defense 88, Luck 34, Coral Sword 1 of 4; abilities "Back to the Wall initialized!", "Physical Shield activated!", "Magic Shield activated!"; scene: "Welcome, brave warriors." / "If Chaos is who you seek, he is up ahead, watching the mayhem unfold." / "Garland..." / "As expected, you live again." … "Then let us begin!" / "We shall entrust our lives into fate's cold embrace..." / "...and revel in a joyous festival of chaos!"
- **HP is persistent across a gateway and across gateways, and leaving a gateway restores it.** With the board cleared and the party battle and enemies fought on the way, the player reached Garland at **466 HP** ("Your HP 466 ... Foe HP 5730") and lost 8 straight retries with the host combat routine (best: foe to 328 HP before dying). Starting the gateway menu with Start → Exit Gateway → Yes ("Exit gateway? *KP gained in gateway will be lost.") spoke "Exited the gateway." and returned to the field at the panel; **re-entering the gateway reset the board** (entry 30, all pieces live again) and the first battle read "Your HP 10299" — the party is restored to full on entering. Walking only 30→34 (party battle) →39 (Garland) at full HP won the party battle and then Garland at rot 18, first try, and the board exit returned to island 5 at (-168,-212) with key 117 spent and Edge of Discord (118) 0x0b.
- So the route to a boss on these boards is: exit the gateway (Start → Exit Gateway → Yes), re-enter (board resets, HP full), walk the shortest path only.

### 11.4 Edge of Discord (island 3, gate07_12, key 118), three floors

- Field panel: "Edge of Discord. KP Chance: Win battle. Rules: Disabled. Skills: Disabled."
- **Floor 1**: 36 discs [1,3,5,7,10,12,13,14,15,16,19,21,23,24,25,27,30,31,32,33,34,35,36,37,38,41,44,45,47,52,53,54,55,56,58,64], entry 54 at (-2,8), Stigma on 14 at (-2,-8) (type 7 "step"; prompt "Stigma of Chaos — Engaging this piece moves to the next floor. Engage / Cancel"). Pieces: 13 enemy02 False Hero Lv41 Old Chaos Shrine (HP 4579, Triton's Dagger 1 of 4), 15 enemy03 Ephemeral Summoner Lv40 Dream's End (HP 4481, Battle Bamboo 1 of 4), 24 chest tbox01 (already opened on this save), 32 enemy00 Imitation Liegeman Lv41 Pandaemonium (HP 4348, Rapier 1 of 4), 36 enemy01 Fleeting Flash Lv39 Orphan's Cradle (HP 4530, Sirius 1 of 4), 45 assist (Terra on this visit). Entering the Stigma loads Floor 2 directly (no scene): the board comes up at entry 64, mode 6, arrival "On disc 64. Left: nothing. Right: nothing. Up: disc 54, empty. Down: nothing."
- **Floor 2**: 45 discs [0,1,2,3,5,6,7,8,10,11,12,14,17,21,23,24,25,26,27,28,30,31,32,33,34,35,37,41,43,44,45,48,50,53,54,55,57,58,60,61,62,64,66,67,68], entry 64 at (-2,12), Stigma on 14 at (-2,-8). Pieces: 7 Item01 Phoenix Down ("Phoenix Down — Revives KO'd allies and restores some HP. Engage / Cancel"; "Recovered from KO!"), 11 Item00 Potion ("Potion — Restores HP and EX Gauge to 100%. Engage / Cancel"; "HP recovered 100%!"), 23 assist, 25 enemy03 Transient Lion Lv43 Ultimecia's Castle (HP 4845, Sun Blade 1 of 4), 26 Emblem gimick_02, 27 enemy05 Capricious Thief Lv43 M.S. Prima Vista (HP 4808, Estoc 1 of 4), 31 enemy04 Imitation Liegeman Lv41 Pandaemonium (HP 4579, Gold Sword 1 of 4), 32 Emblem gimick_01, 33 enemy02 Imaginary Soldier Lv43 Planet's Core (HP 4614, Sexy Cologne 1 of 4), 45 enemy01 Delusory Knight Lv42 Lunar Subterrane (HP 4870, Claymore 1 of 4), 53 enemy00 Delusory Dragoon Lv39 Lunar Subterrane (HP 4421, Scorpion 1 of 4). The Stigma on 14 plays "Grr... What is this...? / Rushing into me... / Every single memory in the world! / The never-ending cycle...of grief / ...infinite...discord...hatred... / ...Graaaaaagh!!!" and loads Floor 3 at entry 54.
- **Floor 3**: 35 discs [1,3,5,7,10,12,13,14,15,16,19,21,23,24,25,27,30,31,32,33,34,35,36,37,38,41,44,47,52,53,54,55,56,58,64], entry 54 at (-2,8); Emblems on 23 (gimick_02), 25 (gimick_04), 34 (gimick_01); Potion (Item00) on 52, Phoenix Down (Item01) on 56, assist on 35 (Terra on this visit); the `???` piece (type 13, boss) on 24 at (-2,-4): prompt "??? — Engage this piece to find its true form. Engage / Cancel", VS "Warrior of Light, level 100, versus Chaos, level 44. Stage: Edge of Madness." — **Chaos Lv44, Edge of Madness, HP 5150, CP 382, Bravery 514, Attack 88, Defense 92, Luck 32, Chaosbringer 1 of 4**.
- The Chaos fight is **three consecutive battles** with no VS card between: round 1 start "Do not atone, just perish!" (party Warrior of Light 10299 HP, won at rot 65 with 8423 HP), then "All will sink into discord..." and round 2 starts at once with the next party member (9096 HP, won at rot 148), then round 3 (2568 HP, Chaos opening with Back to the Wall / Magic Shield / Gambler's Spirit, won at rot 44). Chaos reads 5150 HP at the start of each round. Rewards: "Discord's Dream x1 created!", "Received 1 AP.", "Obtained 2156 gil.", "Received 10 PP.", "A rank accessory created!".

### 11.5 The ending, the credits, and the post-Epilogue screens

- Ending (all read as story-scene lines after the rewards): "Cosmos..." / "Now I know what you left behind." / "Here ends the war of the gods. Destiny's hand cannot be stayed." / "Begone, mortals..." / "The battle has come to an end..." / "Gotta go, huh..." / "Don't worry." / "The crystal knows the rest of the way. Besides—" / "I'm always right here." / "We're not vanishing. We're returning—" / "to where we're supposed to be." / "Perhaps we can go on a mission together again." / "Not interested." / "I think I've learned how to keep going. Thank you—" / "and take care." / "When you're having the most fun, that's when time always flies." / "It's mine to pass on—" / "this strength I've gained from everyone." / "Everyone...thank you!" / "This isn't the end." / "Another dream is waiting to begin." / "May the light forever shine upon us."
- **Credits are a silent screen for the adapter**: after that last line the game plays the ending movie and scrolling credits (screenshot shows "The End" and scrolling names). The subtitle object (0x08B8575C +0x680 count = 22, +0x67C index = 21) stays on the last line, so Where Am I reports "Story scene. May the light forever shine upon us." for the whole credits (73,629 frames observed, still credits). Credits need no input; **Start opens "Paused. Resume / Skip Cutscene"** and Skip Cutscene lands on the Story Mode shell. No credits text is read by the adapter.
- Story Mode shell (cs 21 / ctrl+0x68 = 0x15) scenario select: rows "The Twelfth Cycle, 1 of 4", "The Final Battle, 2 of 4", "An Untold Tale, 3 of 4", **"Reports, 4 of 4"**. Entering the Final Battle list shows twelve chapters, the last "Epilogue - Conclusion of the Cycle, 12 of 12. Warrior of Light, Lv 100. Difficulty: 6 of 6" — still selectable (replay); no cleared marker is read for it.
- Reports: "Report 1, page 1 of 4. World: A. Place: Town on the Hawk's Wing. Inherited Memories -01-". R cycles reports, Left/Right turns pages (page 2 of 4 shows the prose and "Aqua term: Your memories have great meaning. Square to highlight it."), 18 reports are named and readable (1..18; 20 icon slots). The reader reports the report number, page of N, world, place and title.
- PP Catalog after the clear: Characters 117, Etc 41, Icons 93, Calendar 31, System 44; System tab all 44 bought, item 1 and item 44 both "Main Scenario: An Untold Tale [Unlocked], bought" — no new entry or notice from the 013 clear (as scoped in 10.5; the save already had it bought).
- "Save and return to the title screen?" (Circle at the shell, then Yes) wrote the completion save to the memstick's DISSIDIA.BIN (257240 bytes).

### 11.6 Adapter changes this part

- Core/dissidia012_adapter.cpp: 27 new board pieces (Infernos 6, Pervasive Sorrow 5, Solitary Salvation 5, Edge of Discord 11) and the boards kEpi13InfDef (18 discs, entry 4, finish 10), kEpi13PsDef (25 discs, entry 54, finish 0), kEpi13SsDef (39 discs, entry 30, finish 39), kEpi13Ed1Def (36 discs, entry 54, stigma 14), kEpi13Ed2Def (45 discs, entry 64, stigma 14), kEpi13Ed3Def (35 discs, entry 54, stigma 24); kKnownBoards is now 92 (the ten 013 Epilogue boards first). Infernos names from section 10.2. No 012 twin for any of the six (fingerprints differ), so no signature entries were needed.
- Assist discs on these boards are kPieceNone (the assist character is randomly assigned per gateway entry: Squall, Cloud, Zidane, Terra were each seen), so the game's own pak name is spoken live; the earlier forced Squall (Infernos disc 21) and Zidane (Solitary disc 23) entries were removed. Emblems and item discs (Potion, Phoenix Down) are kPieceNone for the same reason (their live names are "Potion — Restores HP and EX Gauge to 100%." and "Phoenix Down — Revives KO'd allies and restores some HP.").
- New piece kPieceEpi13StigmaNext ("Stigma of Chaos — Engaging this piece moves to the next floor") for the floor-move Stigma on Edge of Discord floors 1 and 2; floor 3's finish piece is the existing kPieceUnknown ("??? — Engage this piece to find its true form").
- Core/dissidia012_adapter_test.cpp: six new blocks (Infernos incl. the identity-mismatch generic fallback, Pervasive Sorrow, Solitary Salvation, Edge of Discord floors 1-3) with arrival, neighbour names, every piece prompt, a fought-piece hold-the-table check and kPieceNone assist/emblem/item checks.

### 11.7 Open items

1. The credits screen says nothing new (the last subtitle repeats); optionally announce "Credits" when the subtitle index sits at the last line of the ending for a long stretch. Not done.
2. No cleared marker is exposed for the Epilogue card after the clear; re-entering the card and playing the completed Epilogue from this save were not walked (the save was left in the shell).
3. Solitary Salvation's party battle draws random Lv37 manikins with random gear per visit; the table names the first draw (Imitation Despot, Pandaemonium).
4. The PP Catalog 013 auto-unlock stays unobservable here (already bought as "An Untold Tale [Unlocked]").
5. The map-entry-with-Artificial-Life state from section 10.3 was a save loaded before the board exit; no flag-level cause was found because the normal exit never returns to the map entry. The save/reload path that produced it (which save slot/time) was not re-measured.
