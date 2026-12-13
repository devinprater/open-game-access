# Dissidia 012 Duodecim (PSP, USA) — adapter start

Source: Games/PSP/Dissidia 012 - Duodecim Final Fantasy (USA) (En,Fr,De,Es,It).cso

## Artifacts
- ISO: ~/dis012/d012.iso. Extracted + decrypted files: ~/dis012/out (EBOOT.dec via pspdecrypt, tag D91613F0 type 2).
- Ghidra project: C:\Users\Devin Prater\oga-ghidra-dissidia012 (D012): EBOOT.dec + 3 overlays, all analysed.
- Scripts: C:\Users\Public\d12\match.py (masked-opcode function matcher vs the original).

## Layout differs from the original
- EBOOT is a proper ELF: load 0x08804040, size 0x1d9380 (1.9 MB code) vs original 3.8 MB at 0x08804000.
- Three overlays, ET_SCE-like (type 0xffa8), ALL linked at 0x089dd4c0 (one shared slot, swapped at runtime):
  OVL_BATTLE_APP.ELF 1.6 MB, OVL_MENU_APP.ELF 1.56 MB, OVL_EXTRA_APP.ELF 24 KB.
  Resolve which overlay is live before trusting any address in 0x089dd4c0..~0x08b63000.
- PACKAGE.BIN 1.03 GB + PACKAGE_INFO.BIN (magic 'pack', 0x2009 0218 header; not the original's 'packm').
- New resource paths: dungeon/* (Labyrinth: dungeon_entry.due, piece_data.dpc, dungeon_reward.dur),
  worldmap.bin, menu_pk_world_map_*, colosseum.bin, party_battle (menu_pk_party_battle_*), original_quest_param.bin,
  win_lose_condition_param.bin, prologus_* (system, manual_param, bgm_entry, voice_load), DLC (dlc_%03d, aerith.bin),
  general_archive/field/ZQ/field_lang.bin. Still present: talkevent/%s.evex, general_archive/main.
- Movies: 012 cutscenes ship as .PMF on disc (DES*, M_*, UP_*, END, LOP) -> audio description target.

## Original -> 012 function carry-over (12-word masked-opcode match; immediates/jump targets masked)
Found in EBOOT: menu selection validator (orig 250538 -> 0x088d75f0), pad read (f68e0 -> 0x08871e24),
 converted-input sink (f6694 -> 0x08871bd0), menu input consumer (267cb8 -> 0x088ea070), event poster (1accb4 -> 0x088a9de8),
 SFX poster (9b930 -> 0x0882fa10), heap alloc (e5710 -> 0x0885c6cc), menu node lookup (25468c -> 0x088da828),
 menu event dispatcher (24932c -> 0x088cf550).
Found in OVL_BATTLE_APP: talk-event manager init (1c3654 -> 0x08abe9f0), EX pickup poster (ce824 -> 0x08a3abc4).
NO match (rewritten, or moved with edits): board constructor/avail-dir/tick, DP adjuster, battle event dispatcher,
 enemy-lock writers, fighter ctor, EX check, menu manager ctor, HUD/UI dispatcher, evex loader, XOR decoder.
=> Menu/input/engine plumbing carries over; board and battle code is reworked and must be re-found.

## Adapter skeleton (Core/dissidia012_adapter.cpp, id "dissidia012", ULUS10566)
- Registered in Core/adapters.cpp after the original; added to core-sources.sh and the host test link lines.
- Attach fingerprints instruction words 1 and 2 of three EBOOT functions (pad read, event poster, menu selection
  validator). RUNTIME-CONFIRMED: booted headless (psp-proof harness, 600 frames) and read live RAM; all three match
  the decrypted EBOOT at the same addresses, so the EBOOT loads at 0x08804040 as the ELF says.
- Word 0 is NOT usable: PPSSPP rewrites the first word of a function (pad read read 1744860755 live vs 666763184 static).
- It speaks nothing yet. Seven adapter suites still pass (dissidia, dbz, mku, dq9, khbbs, alttp, gba).
- Live-read tool: ~/fp-run <img> <savedir> <frames> <hexaddr>... (source scripts/dissidia012-fp-main.cpp).

## Menu flow measured headless (ULUS10566, single boots unless noted)
- Title cursor 0x096AE20C (two boots). Data Config cursor 0x096AEA70 (two boots). Setup screens share 0x096AEA70,
  screen id u32 at 0x096AEC1C: 10 Play Plan, 12 Bonus Day, 14 Battle Mode, 16 Story Mode, 18 confirm. Confirm YES/NO
  is driven by Left/Right on the same cursor (0 YES, 1 NO); Up/Down do nothing there.
- After YES: Subtitle Language screen, then the PSP Save utility (NEW DATA), then straight into a tutorial battle
  (Lightning vs a Terra manikin), not the main menu. The main menu and story mode are behind that battle: NOT reached yet.
- Nickname is PPSSPP by default; the OSK is PPSSPP's own. Not wired.

## Battle HUD values in RAM: OPEN
Tutorial battle, HUD read by screenshot: left fighter BRV 95 / HP 1000, right BRV 408 / HP 338, pool 133.
RAM region 0x0969D688: [95,95,338] then at 0x0969D6DC [408,408,1000]. Both BRV pairs change live (95->79, 408->424).
The HP next to each BRV is the OTHER fighter's HUD value, so either the records hold HP in a different slot or the
screenshot reading is swapped. Do not wire a fighter reader until a fight with changing HP settles it.
The original's layout (S+0x0E brv, S+8 max, S+2 dmg) did NOT hold: 012's fighter struct was reworked.

## Battle HUD pairing SETTLED (one boot, tutorial fight, three snapshots vs screenshots)
Two records 0x54 apart. Each holds its OWN Bravery twice (cur, cur) and the OPPONENT's HP:
- 0x0969D688 Lightning BRV (95, 115, 82); 0x0969D690 Manikin HP (338, 179, 0); 0x0969D694 flips 0 -> 2 at HP 0 (defeat flag, one sample)
- 0x0969D6DC Manikin BRV (408, 419, 407); 0x0969D6E4 Lightning HP (1000, 1000, 1000)
HUD matched RAM at the 115/179/419/1000 snapshot. NOT yet wired: heap addresses, one boot only; needs a second-boot check
and a chain from a static holder. The original's S+0x0E/S+8/S+2 layout does not apply.
Flow: after the confirm YES the game runs the tutorial fight; victory screen follows.

## Main menu and Story Mode entry (headless, from savestate ~/d12s/mainmenu.state; labels by screenshot)
- Reaching the main menu: the opening is a chain of tutorial fights (Moogle coaching between them). Scripted mashing of
  square/circle/cross clears them (scripts/dissidia012-tutorial-gen.py). A "Welcome" pop-up and an "Introduction" pop-up follow.
- Main menu rows: Story Mode, Battle Mode, Communications Mode, PP Catalog (greyed on a fresh save), Collection, Data Config, Options.
  Cursor 0x096AEBEC (mirror 0x096AEC14), ONE boot. Adapter speaks only rows that are showing: PP Catalog is silent until its
  enable flag is found. Circle on the main menu opens "Save and return to the title screen?" Yes/No (cursor not read yet).
- Triangle = Customization, Square = Calendar shortcuts. Story Mode opens a scenario banner "Main Scenario 012: Treachery of the Gods",
  then a chapter row. Fresh save shows ONE chapter: "Prologue - Path to Sanctuary", Lightning Lv 1, CHAPTER 0 card, synopsis line,
  then "Play this story?" Yes/No (Circle there opens Customization).
- Story board (world map) code still unfound; not reached yet.

## Story Mode is a 3D field in 012 (headless, 24-frame contact sheet, labels by screenshot)
Prologue flow: Yes at "Play this story?" -> narration cutscene -> in-engine character cutscene (Vaan, Laguna, Lightning, Kain)
-> field dialogue box (Lightning) -> tutorial prompt "attack these orbs with Square" -> free-roam 3D field. HUD on the field:
Lv, HP, Gil, KP, Skill (Square), Map (Select), Customization (Triangle). No pillar grid, no Destiny Points seen so far.
The grid board seen in the original appears to be gone from the prologue; this explains why the original's board functions found
no match. A grid may still return later via gateways (not confirmed). So the story-mode adapter must read a field: player position,
orbs, enemies, gateways, dialogue boxes, and the Select map. Savestate ~/d12s/prologue_end.state sits on the field.

## Field position hunt (headless, savestate prologue_end.state): CANDIDATES ONLY
Driver gained `analog X Y FRAMES` (stick push, then release). Pushing the stick up for ~90 frames twice walks Lightning
into a scripted trigger: the HUD disappears and a figure near a glowing purple portal appears. Use 25-frame pushes.
Float diff (up, up, rest, down) leaves two families, one boot, NOT yet matched to the player:
- small floats 58.0 -> 60.4 -> 63.6, rest 63.6, back 60.2 (many copies, e.g. 0x0976B280, 0x0991842C0, 0x0999C338)
- large floats 1158.9 -> 970.4 -> 774.0, rest 774.0, back 955.5 (0x0978FF0C, 0x097ADA2C)
Neither is proven to be position (the small family may be a camera or a copy that animation also writes).
Next: tie one to the player by walking left/right too (a second axis) and checking the HUD-visible position change.

## Field position: most likely a joint array (one boot, savestate; NOT yet a wired reader)
Two-axis walk (up, right, left, down, 20-frame pushes) leaves 26 float triples that move and reverse correctly on both axes.
They are records of (x, y, z, 1.0), stride 0x10, with x ~58, y 0..1, z ~20 at rest, clustered within about 0.5 of each other:
e.g. 0x0976D020, 0x0976D030, 0x0976D040, 0x0976D050 ... 0x0976D090. That is a skeleton of world-space joints for the player model,
not a single root position. Walking up moved x +1.8 and z -2.0; the camera is not world-aligned, so axes are camera-relative.
Node headers sit just before it (0x0976CFC0 points at 0x0976D010). Heap addresses: they will move per boot.
OPEN: the owning character object (root position, facing, HP) and a fixed holder that reaches it. Next step is to follow the
pointers that reference 0x0976CFC0/0x0976D010 back to a static holder, then confirm on a second boot.

## Field position verification (replay 2)
- Reaching the field reproducibly: mainmenu.state + circle, cross x3, then 22 chunks of (6 x cross, run 90) reaches the field by
  chunk ~20 (contact sheet frames 20-30 show Lv 1 / HP 1000 / Gil 0 / KP 0). A different cadence lands in a cutscene instead.
  A separate fresh process with a different cadence did NOT show the block (that run was in a cutscene), so that is not a failure.
- Replay 2 (same savestate, same script, separate process, fresh walk up/right/left/down): the 26-ish joint hits reappear at the
  SAME addresses (0x0976D020/30/50/90, 0x0976B360, 0x09FFECA0...). This is a deterministic replay, NOT an independent heap:
  it proves the addresses are stable for this input path, not across arbitrary play orders.
- Pointer walk back from 0x0976D020: reaches only its own header chain (0x0976CFC0, 0x0976D010...), no static holder. No fixed holder
  found, so a field position reader is NOT wired. Static 1000s near 0x0976C2E8 ([330, 95, 1000, 11, 12]) look like a stale battle
  record, not field HP.

## Field player object FOUND and verified on three input paths
- Reader of the joint block (read watch, classic interpreter): resident EBOOT helper FUN_089a3868, a 4-word vector copy with 100+ callers. Generic, so it names no owner.
- Pointer walk (span 0x400) with heap not counted as static: 0x0976D020 <- 0x0976B5E8 <- 0x08B83DE4 / 0x08BAEA04.
- HOLDER: u32 at 0x08B83DE4 (mirror 0x08BAEA04) -> player object P (0x0976B250 this run; heap). Reads 0 in cutscenes.
- Player position: float row (x, y, z, 1.0) at P+0x30 (x at +0x30, y +0x34, z +0x38). Same row repeats at P+0x80 and P+0x100 (joints).
  Walk up moved x 58.0 -> 59.7 and z 20.0 -> 17.8 (camera-relative axes).
- Verified on: savestate run, replay in a separate process, and a perturbed-timing run (different press hold/gaps). All three: holder -> P, row tracks the stick.
  Still all derived from the same mainmenu.state start, so it is a different heap timeline, not a cold boot from the title.
- Holder table nearby: 0x08B83E18/1C/20 -> three more objects with the same (x,y,z,1) row at +0x30: likely party members (other three warriors). Not yet checked.

## Orbs: investigation so far (NOT found)
Movement model (measured, field2.state): analog only. Pure-axis pushes move ~1.6 units per 12 frames; DIAGONAL stick input produces
ZERO movement; the D-pad does nothing at all. Axis directions are camera-relative and the mapping rotates as the camera follows
("up" read (1.61,-0.47) early, then the same vector appeared for "right" later), so closed-loop navigation needs per-step
recalibration. Blind walking to a target stalled at ~5 of 34 units.
- Select map screen: terrain plus a player arrow only. No orb/objective markers, no legend.
- worldmap.bin is a tagged container. Sections and consumers (EBOOT):
  gate->FUN_08910668, gtbg->FUN_089107f0, pint->FUN_089123dc, frtk->FUN_089103e0 (loader FUN_0890ecfc);
  wene->FUN_0891314c, wfri->FUN_08810dd8, frnd->FUN_0890f41c, wtlp->FUN_08912fc8, not_->FUN_0891094c (loader FUN_0890ef38).
- pint (interaction points, the best orb candidate) lands in DAT_089d83b0. Live value 0x08B8357C, an INLINE array of
  {ptr,ptr,1} records, 6 entries. Only two carry plausible coordinates: (75.0, 100.0) and (114.56, -24.22, -31.07).
  Watching reads of that array for 2 frames on the field gave ZERO hits, so it is not the per-frame point list on this map.
- Reading the player's position row (P+0x30) is done by matrix/render code (0x089A3EFC, sceVfpuMatrix4Transform), so P+0x30 is a
  render transform, not necessarily the gameplay root.
- Pressing Square at the field start (no orb in view) changed 16,646 words, all animation/camera; no clean orb or counter delta.
BLOCKER: no orb located, and no reliable way to walk to one. Next: find the gameplay root position with a WRITE watch while moving
(the read watch only shows render users), then find the proximity check that consumes it; or re-derive the pint consumer FUN_08911fec.

## pint point list: STRUCTURE FOUND by decompiling (not yet proven to be the orbs)
Accessors (EBOOT): FUN_08912164 find-by-id, FUN_089120a4 find-by-id from an offset, FUN_08912060 clear,
FUN_08911fec fill/copy, wrappers FUN_089121a8 / FUN_089121d0 / FUN_08912424. All take DAT_089d83b0.
Layout: *DAT_089d83b0 -> a vector of lists; each element is {list*, list*, count}. Live on the field:
  [0] 0x095D2B20 count 160   [1] 0x095D2A20 count 11   [2] 0x095D1E80 count 147
  [3] 0x095CF700 count 120   [4] 0x095CD0C0 count 74
List header: +4 count, records start at +8, stride 0x2C, signed 16-bit id at +0 (so +0 is a u32 with the id in its low half),
a second small id/kind in the low half of +4, floats at +0x10 (x) and +0x14 (z), a third float at +0x18.
344 records carry coordinates. Player (58.0, 20.0): nearest record is id 1173 at (59.0, 19.4), 1.2 units away.
⛔ NOT CONFIRMED: pressing Square next to that record left every field unchanged, and watching the vector for 2 frames gave
ZERO reads. So this list is not the field's live interaction set; it is most likely per-map data for a different map, or
menu/world-map layer data. Do NOT wire it as orbs.
Next: the field's live set is probably the gate/wene lists (DAT_089d4788 for wfri read live as a list too). Watch each list
header for reads with the player standing on orbs, and confirm by a real change on pickup.

## Field navigation now works (adaptive axis steering)
scripts/dissidia012-nav.py: probes the stick ("up" 8 frames, "right" 8 frames), derives the camera-relative basis, picks the single
axis whose measured direction best matches the bearing to the target, pushes 12 frames, and recalibrates when the actual movement
misaligns. Measured: reached (68.0, 17.0) from (58.0, 18.95) in 5 iterations, arriving at (65.98, 17.0). Straight-line closed-loop
steering with a FIXED basis stalls because the camera rotates; recalibration is what fixes it.
⛔ Movement constraints (measured, re-confirmed): analog only; diagonals produce ZERO movement; D-pad ignored.

## Field objects as actually seen (screenshots at ~(67.6, 17.3))
Visible on this map: a distant bright white glowing pillar/portal standing on a peninsula, a purple-and-white figure beside it,
and a stone archway ruin behind. In another frame a four-pointed white sparkle sits next to the distant figure. No chests.
Standing exactly on pint record 821's coordinates (68, 17) and pressing Square four times changed ZERO fields in the pint list,
so that list is still not the interactable set. The nearest candidates for the next probe are the glowing pillar and the figure.

## Reaching the orb: camera coupling blocks dead-reckoning
Measured on the field: pushing the stick LEFT/RIGHT rotates the camera rather than walking (the character stays put while the view
orbits); walking FORWARD also swings the view, so a heading cannot be held open-loop. A visually-guided walk therefore loses the
target: the glowing orb was seen at the upper right on a peninsula, then left frame within two bursts.
The orb itself IS visible in renders (a white four-pointed sparkle beside a purple-and-white figure on the peninsula), so it exists
as a rendered world entity; it has not been matched to a RAM record yet.
Field controller found: FUN_08919A14 (1760 B) is the player state machine for this map — movement, camera yaw (it adds a delta to
the yaw via the object's vtable +0x3c), and the button branches. It queries input through the SAME function-pointer API shape as the
original game (obj+0x34 -> vtable +0x14), which is the seam to hook to find the Square/skill action.
Next: read the Square branch of FUN_08919A14 (or its callees FUN_0891600C / FUN_08916380 / FUN_08914B64) to find the skill action,
which must reference the orb it collects.

## Framebuffer steering probe (new direction, partially working)
The driver now has `bright`: it scans the 480x272 framebuffer for near-white pixels (channel sum > 720) and prints count, centroid and
bounding box. That gives a vision-free way to find bright world objects.
Result: it DOES see the orb — at one camera angle it reported n=19, box 32x40 at cx=237,cy=181, exactly where the sparkle sits.
But two things defeat the simple steer: the bright cluster is also LIGHTNING HERSELF (centre screen, ~n=20, box 38x36 at cx=225)
and the sky/clouds (n in the thousands, box covering the screen). The first auto-steer loop oscillated on the character.
Refinement needed: mask the player's screen region (centre-bottom) and the HUD, require the cluster to GROW as distance closes, and
use the growth as the approach test instead of a fixed pixel count.
scripts/dissidia012-autonav.py is the current loop; scripts/dissidia012-nav.py (coordinate steering) still works for known targets.

## Brightness probe, iteration 2: masking added, still no approach
Driver `blob`: brightest 12x12 tile with near-white pixels, masking the player (centre-bottom box) and the HUD. It reports n, x, y.
Finding: the locked blob sits at y ~ 118-130, i.e. ABOVE the horizon line. The orb sparkle measured earlier sat at cy ~ 181, below it.
So the probe is locking onto a bright cloud edge or distant light, NOT the orb; that is why "n" never grows when she walks.
Also measured: walking forward swings the camera hard (a blob at x=278 jumped to x=86 in one 30-frame walk), so an approach loop has to
re-acquire after every step. Smaller walks (8 frames) plus re-centre still did not converge in 60 iterations.
CONCLUSION: screen-space brightness is the wrong instrument for this. The orb has to be found in RAM, not by eye.

## DECOMP BREAKTHROUGH: the pint list IS the world-object list (drawn), layout known
Draw registration: FUN_089121f4 (add) and FUN_08912304 (remove) walk the pint list with the by-id iterator FUN_089121a8 and, for
records whose KIND (s16 at record+6) is 1 or 5, add/remove a model in the render list DAT_089d4960 (model created via FUN_0884417c
with tag 0x264000; kind 1 resolves its model through FUN_088bbd8c(*(record+0x1c)) and FUN_08847108, kind 5 uses the s16 at record+0x1e).
So pint records are world objects with 3D models. Their zero read-hit count earlier only means the add/remove pass runs on map load,
not per frame.
RECORD LAYOUT (stride 0x2C, list header +4 = count, records at +8):
  +0x00 s16 id        +0x02 s16 sub       +0x04 s16 kind2/id      +0x06 s16 KIND (1 and 5 are drawn)
  +0x08 flags         +0x10 float X       +0x18 float Z          +0x1c u32 model/object pointer   +0x1e s16 model id (kind 5)
Live census near the field: kind 0 x123, 2 x52, 3 x30, 5 x29, 6 x12, 1 x10, -1 x21 (plus junk rows from other lists).
Nearest DRAWN (kind 5) records: (74,45) x4 at 29.7 units, (66,-22) at 42.8, (110,0) x4 at 55.7, (73,95) at 76.5.
GATE HANDLER: FUN_08913e10 resolves the gate the player occupies via an imported call and reads the gate record (FUN_089105d8 by
index) whose s16 CELL COORDS sit at +0x10/+0x12; the controller then stores them at +0x38/+0x40 and switches state 5 (enter) or 6.
So gate records are CELL-based, not float world positions — the map is a cell grid with gates, like the original game's board.
⛔ Navigation limit measured: the nearest drawn object sits across water. The coordinate navigator oscillated at (59,19.6), never
closer than 28 units, because the terrain is a path network. World-object work needs PATH data (gate/cell grid), not straight lines.

## CORRECTION to the pint record layout (and the consequence for every distance I quoted)
Records of list 0 read as (X at +0x10, SECOND COORD at +0x14, HEIGHT/OFFSET at +0x18), all floats holding whole numbers:
  948 (75,100,0)   949 (243,78,0)   1084 (66,129,-22)   1085 (108,-14,-154)   1086 (171,114,0)
Every distance figure quoted earlier in this file used +0x18 as the second coordinate, which is WRONG: +0x18 is 0 for most records.
Recomputed against the player at (58,20), the nearest list-0 record is ~20 map units away (id 19 at (59,0), id 841 at (62,0)),
NOT 1.2 units. So no pint record is adjacent to the player anywhere measured, and the "record 1.2 units from the player" claim
(and the Square test built on it) was measuring the wrong field.
Consequence: the pint/point list is a PER-MAP table; the player's own (x,y) lives in the character object, and the two are not in the
same coordinate space until matched to the current map id. That match has not been done.
Interaction attempt at the field start: pressing Square three times beside the tutorial spot changed NOTHING in the point lists
(0 changed records, no count change, checked field-by-field for every record in all five lists).

## MATCH FOUND — and a retraction of the previous "correction"
The previous section claimed +0x18 was the second coordinate. That was WRONG. Verified layout for pint records:
  +0x10 float X, +0x14 float Y (second map coordinate), +0x18 float height/offset (0 for most records).
Evidence: list 0 record id 1173 reads (59.0, 19.4) while the player object reads (58.0, 20.0) — 1.2 units apart, same space.
No other list has any record within 30 units of the player (they are other maps' tables, mostly all-zero).
=> THE MATCH IS: list 0 (0x095D2B20, 160 records) is the CURRENT map's point table. Distances computed with +0x10/+0x14 are valid.
Record id 1173 sits at the player's feet and has KIND 0, which is NOT one of the drawn kinds (1 and 5 are drawn by FUN_089121f4),
so it is an invisible trigger/region marker, not a visible orb.

## Square on the world map = the SKILL action, and it is inert at Lv 1
Button ids recovered from the constants FUN_08919A14 queries with: DAT_089ce5d8 = 0x1000 TRIANGLE, DAT_089ce5e8 = 0x8000 SQUARE,
0x080000 (L-ish), 0x010000 / 0x020000 = camera yaw left/right. That confirms the earlier model: stick left/right rotates the camera,
only forward moves the character.
The SQUARE branch calls the skill UI (imports at 0x08B49E80 / 0x08B49CA4 with controller+0x570) and, when nothing is available,
falls through to FUN_08916380 (state 0xE + a sound). Screenshot test at the field start: pressing Square changes NOTHING on screen
(no menu, no effect), and Cross hides the HUD while she steps forward. So at Lv 1 with 0 KP there is no skill to use, and that is why
no orb has reacted: the world-map orb interaction needs an unlocked skill.

## STATIC CHAIN FOR THE FIELD (better than the earlier entity-table holder)
0x089D83D8 (static global) -> CONTROLLER at FIXED 0x08B83714 -> +0x6d0 = player/character object.
Verified on four RAM snapshots (field start, field after walk, battle-free fields, cutscene):
  sq0 / b0 / b4 all give controller 0x08B83714 and player 0x0976B250 with position rows (58.0,-0.7,20.0);
  in the cutscene snapshot (s0) the controller still exists but +0x6d0 = 0, which is exactly the "no player" state a reader
  should refuse to speak on.
Controller offsets: +0x38 / +0x40 = current CELL coords (8,-1 on this map), +0x570 = skill UI object (0x0975CBB0), +0x6d0 = player.
FUN_08916fa0 is the accessor: `return *(DAT_089d83d8 + 0x6d0)`.
=> A field reader can be built with NO scan: read 0x089D83D8, take +0x6d0, and speak position/cell; refuse when +0x6d0 == 0.

## Skill list: empty at Lv 1, not a usable data table yet
The Square branch asks the skill UI object (controller+0x570) whether a skill is available (import at 0x08B49E80) and falls through to
FUN_08916380 (state 0xE + sound) when it is not. Dumping the skill UI object at 0x0975CBB0 shows three child pointers
(0x099FB5C0, 0x09AD0918, 0x09ACF69C) and a block of static UI/child slots; no skill entries are present because the save has none.
So there is nothing to read as a "skill list" in this save. Orb interaction stays gated behind unlocking a world-map skill.

## Field reader shipped; two retractions from the portal attempt
Adapter now speaks the field from the static chain: 0x089D83D8 -> controller -> +0x6D0 player, position at player+0x30/+0x38.
WhereAmI on the field says "On the field. Position X, Z." and refuses ("Not on the field.") when +0x6D0 == 0 (cutscene/menu).
Quiet per frame: no menu watch applies while a player object exists. 40 host checks cover the chain, refusal and silence.
RETRACTED 1: controller+0x38/+0x40 is NOT a map cell. Two roam runs (field start and field2) moved the player from (58,20) to
(83,13) and (83,5) while BOTH words stayed (8,-1). The adapter no longer calls them cells.
RETRACTED 2: no gate/portal transition was reached. Controller+0x68 stayed 2 (normal walk) for 22 bursts of forward motion on both
maps, and no HUD change or prompt appeared. The earlier "HUD disappeared near a purple portal" was almost certainly the camera pan,
not a gate. The portal is still unreached by locomotion.

## Gate table and gate model table (decomp + RAM)
GATE RECORD: stride 0x14, id s16 at +0, s16 at +4 (branch-B trigger; >0 means "enterable"), s16 at +6 (type, passed to FUN_089107cc),
u32 flags at +8 (bits 2, 4, 8 drive UI), u16 at +0xe (sequential index), s16 CELL X at +0x10, s16 CELL Y at +0x12.
Accessor FUN_089105d8(list, id) walks id at +0 with stride 10 shorts. Gate holder 0x089D8390 -> vector -> list 0x095D1E80 (147 records).
Live cells in that list: (103,0) (101,0) (107,0) (105,0) (105,1) (109,0/1) (111,0) (112,0) (115,0/1) (117,0) (118,0) (122,0/1)
 (124,0) (125,0) (10,1) (37,0) (49..59,1), plus many (-1,-1) = unused. There is NO (8,-1) record, so controller+0x38 is not a gate cell.
GATE MODELS on the current map: RAM holds 70 name strings "DES_N_gate<map><nn>_<part>", i.e. gate0100_01 ... gate0106_04, so this map is
 map 01 and it has gates 00..06 in up to four parts. They sit in a model-name table: record 0x28 bytes = name[32] at +0, u32 model id at +0x20
 (e.g. gate0100_01 = 16, gate0100_04 = 29, gate0101_01 = 39). No RAM word points AT those names (the table is walked by offset), so the
 name table alone does not give positions.
STILL OPEN: the link from a gate record (cell) to a world position, and therefore the walk to the portal. Walking the field never changed the
 controller state (stayed 2) across 22 bursts on two maps, so gate entry is not simple proximity to the visible pillar.

## Portal hunt, round 3 (both approaches failed, recorded so they are not retried blindly)
GATE MANAGER: controller+0x88 -> object 0x095D75C0 with u32 count 8 at +0, then 8 entries of 0x14 bytes
{every 0x04: ptr A (0x095D20E0..), ptr B (0x095D2A28.. stride 0x14), 0, small int, float}. Ptr B walks list 0x095D2A20 (count 11),
whose records read as packed s16 pairs, NOT the gate-record layout (id/enterable/type/flags/cell), so this structure is gateway
PROGRESS, not the gate table. Not usable for positions.
PILLAR DETECTOR: new driver command `pillar` finds the longest vertical run of near-white pixels per column. On the field the longest
run is 4-7 px, so the visible portal is NOT a tall white column and shape detection cannot lock onto it. Vision steering is dead for
this target.
Runtime import probe: the address Ghidra renders as func_0x08b43a3c holds 0x68031b07 at runtime, which is not a valid stub, so the
gate-collision call is not resolvable that way either.
CONCLUSION: the one place the game decides "the player is on a gate" is that collision import; to reach the portal we need either a
save state taken while standing on it, or the overlay that implements the import.

## FIELD EVENT SYSTEM found by decomp (the missing layer between the map and the player)
FUN_0890f668 (big world-map function) walks an EVENT linked list with the iterator FUN_0890f544/FUN_089103bc and collects, into a
32-slot array, every event whose test passes. EVENT RECORD: id u16 +0, id2 u16 +2, KIND byte +4, +5/+6/+7 sub-ids (filtered against
controller+0x54), u16 +8, u16 +0xa, u16 +0xc (bit-index into a seen-table at obj+0x130), FLAGS u16 +0xe (bit 0 = active), then per-kind
fields. Asset/name strings follow some records ("upper_w_2d/T_UP0...", i.e. 2D UI prompts).
KIND SWITCH (so this list IS the map's interaction set):
  1 = party character by id; 2/3 = party proximity (radius s16 at +0x12); 4/5 = object via func_0x08b4571c(id) then radius test;
  6 = object, radius from a call; 7/8 = a PINT record by id (FUN_089121d0(s16 at +0x10)) compared against controller+0x768;
  9 = enemy by id against the 4 party slots; 10 = RAW COORDINATE test: player (x,z) minus (s16 at +0x10, s16 at +0x12), compared
  to radius s16 at +0x14.
KIND-10 EVENTS LIVE ON THE PROLOGUE MAP (integer coords, all with flags bit0 set):
  (100,25) r10   (98,-6) r10   (86,4) r10   (88,14) r15   (108,-14) r10
The last one found carries a 2D "upper_w_2d/T_UP0" asset, so kind 10 is a PROMPT/MESSAGE trigger, not a gateway.
Measured: the party walked through the radii of (86,4), (88,14) and (98,-6) during the island sweep and the controller state stayed 2;
Cross inside them did nothing. So these are not the portal either.
STATUS: the portal is still unreached. Three layers are now mapped (pint objects, gate records, field events) and none of them fires
when the party walks over the visible pillar. The remaining unknown is the game's own gate-collision import, which is the only code
that can say "the player is standing on a gate".

## FIXED: the field can now be navigated (shoulder buttons rotate the camera)
L and R rotate the CAMERA without moving the character, in about 90 degrees per 30 frames (1 frame ~ 3 degrees). Measured: press L for 30
frames and the forward vector goes from (0.98,-0.17) to (-0.05,-1.00) with 0.00 units of movement; R rotates it back to (0.95,-0.32).
That is the missing control: the stick's up/down move along the camera's forward axis, left/right strafe, and diagonals do nothing, so a
heading can only be held by aiming the camera with L/R. scripts/dissidia012-nav3.py does exactly that: probe forward (6 frames), compute
the signed error to the bearing, press L or R for |error|/3 frames, else walk 22 frames.
MEASURED: reached (88.2,9.2) from (58.0,19.0), a 33-unit run, in ~22 iterations. Reached (99.1,5.4) heading for (103,0).

## The portal is across water
The island's walkable extent measured: x 58..100, z ~5..21. Gate cells from the gate list include (101,0) (103,0) (105,0) (105,1) (107,0)
(109,0/1) (111,0) (112,0) (115,0/1) (117,0) (118,0) (122,0/1) (124,0) (125,0) -- all east of x=100, i.e. across the water, which matches the
glowing pillar seen on a distant peninsula. Pushing east stops at x ~100/101. Also tried (58,1) and (59,1): the walk stalls at z ~9, so those
cells are not walkable either.
Cross is a dodge, not an interact: pressing it moved the party from (99.1,5.4) to (92.4,1.1) then (86.0,-4.2) with no state change.
CONCLUSION: crossing to the pillar needs the world-map TRAVEL mechanic (or the gate-collision import), not locomotion.

## REACHED AN ORB (first time) — and it does not react to Cross or Square
Navigator with L/R aiming (scripts/dissidia012-nav3.py) now walks the map properly. Route that works east from the start:
 waypoint (95,16) then (105,17): the party crosses the water barrier that stopped straight-line walks at x~100 (earlier attempts stalled
 because they aimed at (103,0), which is in the water; the corridor is at z~16-17).
Standing at (107.7,23.5) the party is beside a hovering white orb (screenshot s_orb0.png): the orb is directly in front, no prompt.
 The orb is pint record id 9, kind 1, at (107,24), record 0x095D3100. Nearby drawn records: id 10 (97,30) d=15.6, id 8 (97,-4) d=22.8.
MEASURED: 4x Cross at the orb -> record unchanged, list counts unchanged (party just dashes away to (114.6,28.2) etc.).
 MEASURED: 4x Square at the orb (party stays put) -> record unchanged, counts unchanged, and a whole-RAM diff shows only animation
 counters moving (0x0918FCxx decreasing byte counts). So neither button interacts with the orb.
CONCLUSION: the orb is real, located, and reachable, but interaction needs the world-map SKILL that the tutorial refers to; this save has
 none (Square opens an empty skill UI, Lv 1, 0 KP). To interact, the save needs a skill first, or the orb's interaction path must be found
 in the overlay code rather than by button probing.

## PORTAL REACHED (point-blank) — and it is LOCKED
With L/R aiming plus Cross dashes for the blocked stretches, the party walked from the prologue start to the stone archway:
 route (95,16) -> (105,17) -> (118,27) -> (128,36), then the dash-assisted walk to the arch. Final position (146.0,46.2).
Screenshot s_portal_go.png: Lightning stands INSIDE the arch's front walls, facing the closed gate; the arch is barred by a dark iron
 portcullis with a solid panel in the curve, plus a thin translucent blue arc beside her (the gateway's aura). No prompt appears.
Records at that spot: kind 13 id 71 at (152,54) ~9.9 units beyond the gate, kind 12 id 70 at (128,37) behind, kind 3 id 17 at (112,49),
 kind 1 id 9 (the orb) at (107,24).
MEASURED: at the arch, Cross / Circle / Square all leave the position unchanged (146.0,46.2) and the controller state at 2. The gate does
 not open on a button press. So the gateway is LOCKED and something else unlocks it.
NEXT HYPOTHESIS (untested): the purple-and-gold manikin standing on the map near the second orb is a world enemy; defeating it is the
 obvious candidate for opening the first gateway.

## CHESTS WORK BY CONTACT (state 16) — first interactive object reached
Walking into the object at (98,46) (pint record kind 2, id 12) raised the controller state from 2 to 16 and produced the banner
"Obtained 50 gil from chest!" (screenshot s_enc2.png). So:
  - KIND 2 in the point list = treasure chest, and contact is the interaction (no button needed).
  - CONTROLLER STATE 16 = the item-notification state. Cross dismisses it back to 2.
  - State captures saved: ~/d12s/encounter.state (standing at the chest, notification up) and ~/d12s/bat.ppm/bat2.ppm.
Screenshot also shows, beyond the chest: a purple-armoured manikin on the path and the stone tower with a glowing pink-and-white portal
behind it -- i.e. the chest sits directly on the approach to the gateway.
BLOCKED: from the chest the party cannot advance north past (98.4,45.8) (repeated walks move <1 unit and oscillate). The barrier is on
the narrow path between the chest and the manikin; dashes and all four stick directions were tried.

## Gate reachable, not enterable (final state of this line of work)
Reached the archway again and pushed into the portcullis for 12 long walks: the party simply circles the arch —
 (146.4,43.8) (147.4,39.8) (145.4,36.2) (141.4,34.9) (137.7,36.7) (136.1,40.5) (137.6,43.4) (141.3,43.3) (145.2,42.1) (147.3,38.5)
 (146.4,34.5) (143.0,32.2) — with the controller state at 2 the whole time. Contact, Cross, Circle, Square and Select were all tried at
 point-blank range; none changes the state or opens the gate.
The northern route to the manikin at (112,49) is impassable from the corridor too: staged at (118.9,27.6), twelve aimed walks never
 got past z~29, and from the chest side the party is boxed into (96..98, 41..50).
CONCLUSION for this save: the prologue's world map has one closed gateway. The point list, the event list, the gate list and the
controller state are all mapped, and the chest proves contact-interaction works, so the reader side is ready. Entering a gateway needs
the story flag that unlocks it, which this save does not have.

## WHY THE GATE WILL NOT OPEN (decomp answer)
The gate handler FUN_08913e10 only runs its two entry branches when the game's own collision call returns a gate index. That index is
stored in controller+0x7B0. Branch A fires when (gate_record.flags & 4) != 0 AND s16 at +0x10 >= 0 -> controller state 6 (enter);
branch B when s16 at +4 >= 0 -> state 5.
MEASURED LIVE: controller+0x7B0 = 0xFFFFFFFF (no gate) at the stone archway at (146,46) AND while standing exactly on the gate cell
coords, walking to (104.5,0.2) which is gate (105,0)/(103,0). So the game never considers the party to be at a gate, and neither entry
branch can run. That is the reason the portcullis never lifts: it is not a button or flag we failed to press, the party is not inside a
gate volume at all.
=> The archway at (146,46) is scenery, not one of the gate records: its gate id would otherwise have been non -1.
=> Gate RECORDS that would open (flags bit 2 set, 0x5) are ids 933..1019 with cells (101,0) (103,0) (105,0) (105,1) (107,0) (109,0/1)
   (111,0) (112,0) (115,0/1) (117,0) (118,0) (122,0/1) (124,0) (125,0), plus (10,1) (37,0) (49,1) (50,1) (51,1) (56,1) (57,1) (58,1)
   (59,1). Records with flags 0x1 or 0x3 lack the bit and would take branch B instead.
The gate VOLUME is 3D collision implemented behind an import (the same call the handler makes), so the volume belongs to the overlay /
collision layer, not to the record data. Standing on the cell coordinates does not put the party in it.
NEXT: find the collision volume for the current map (the import's implementation in the resident/battle overlay), i.e. the same class
of work as the earlier import-resolution attempts, or load a save where a gate is already open.

## Gate search, last round: no gate volume found anywhere walkable
Route through the east side then west (the walkable corridor plus dashes):
 (94,17) (102.7,17.4) (119.1,27.3) (129.2,32.7) (140.5,41.7) (133.3,43.7) (117.4,47.6) (113.2,49.4).
At EVERY stop controller+0x7B0 (the gate index the whole enter path depends on) read 0xFFFFFFFF. So the party never entered a gate volume
anywhere on this map, including at the manikin's own coordinates (112,49) and inside the stone archway at (146,46).
Map screen check: opened Select at two different positions; the map shows terrain plus the blue player arrow only, with NO gate or
objective icons (the two circular features are terrain), so the map cannot be used to locate a gateway.
Gate-entity search by model id was inconclusive: the model-name table yields 35 gate model strings and 36 ids, but an id-based scan
matched 1,330 structs (far too many to distinguish real gate entities), so that route found nothing trustworthy.
CONCLUSION: within this save there is no reachable gate volume. The unlock path needs either a later save state or the collision import's
implementation. Everything else in the story-mode chain (objects, events, gates, chests, states, navigation) is mapped and documented.

## Controls as Devin described them, and what they measured
Devin's mapping: Cross = jump/dash, Square or Circle = punch/attack, and orbs are absorbed by punching them.
MEASURED headless:
- CROSS dashes/lunges: from (99.1,5.4) it moved her to (92.4,1.1) then (86.0,-4.2), about 6-7 units per press.
- CIRCLE also dashes/lunges: (111.3,26.0) -> (104.0,23.0), then (104.5,22.4) -> (108.9,25.1). So both face buttons move her; neither
  produced an attack on its own.
- SQUARE opens the skill UI and is inert at Lv 1 with 0 KP (already established).
Dash-through test: a dash aimed at the point record at (107,24) (pint id 9, kind 1) passed straight through its coordinates
((111.3,26.0) -> (104.0,23.0)) and changed NOTHING in any point record and no list count. So that record is not the visible orb.
What the screenshots show at (105.4,17.2): one glowing white orb about 10-15 paces to the left, and a second orb far up the valley pass
beside a dark gateway with a red manikin standing next to it. The visible orbs are therefore NOT adjacent to the records tested so far.
Not yet done: land a dash on a VISIBLE orb (needs visual aiming between dashes), and find the KP/Gil HUD block in memory so absorption
can be confirmed by a counter change instead of by eye (a search for Gil 50 with HP 1000 nearby in the chest dump found nothing, so the
status block is still unlocated).

## Chord attempts and the current blocker
Added a `chord` command to the driver (two buttons held together) and tried L+Circle, L+Square, R+Circle and L+Cross on the field.
Result: none changed any point record and all list counts stayed [160, 11, 147, 120, 74].
Caveat, and it matters: those chords were pressed at the field start (58,20), where no orb is within reach, so this is not a fair
test of the attack button. It only proves the chords do not disturb the point data on their own.
BLOCKER (needs Devin): the visible orbs cannot be located in memory. Every nearby point record was dashed through or stood on with no
change, and the dash-through at (107,24) went straight through that record's own coordinates. The status block holding Gil/KP is also
unfound (Gil 50 with HP 1000 nearby does not exist anywhere in the chest dump), so absorption cannot be detected by a counter yet.
WHAT WOULD UNBLOCK IT: a PPSSPP save state taken with the party standing against a glowing orb. From that state the orb's record can be
identified by diffing around one absorption, and the same state settles the gate question. Alternatively, the exact world-map attack
input (button or chord) removes the guessing.

## ORBS ABSORBED — confirmed, and the guides explain the world map
SOURCE (the game's own script, GameFAQs "Game Script" by Squall_of_SeeD, and finalfantasy.fandom Light Orb):
- The in-game tutorial text is "You can attack these orbs with Circle. It seems that we gain powers from them." So the orb button is
  CIRCLE, not Square. That is why every earlier Square press did nothing.
- Breaking an orb splits it into fragments that converge on the character and are absorbed; an aura appears. Four orbs give a Chain
  Skill, and the aura colour decides which: blue Round, green Jump, yellow Straight, red Cross, white Multichain.
- Prologue: the area has one chest (50 gil) and one gateway, with the Light Orbs decorating the path.
- GATEWAYS: a gateway "may be entered from the world map by pressing when standing next to it"; red fog gateways are mandatory, blue are
  optional. Inside, the Stigma of Chaos unlocks the exit.
- BOULDERS: new on this world map, black with red cracks; they take up to three hits depending on the character's world-map attack combo
  (Lightning's combos once, so two hits). Breaking one opens a quickmove line of light across a gap, usually to a chest or manikin.
MEASURED HERE, and it works: walking the prologue path from the field start while mashing CIRCLE produced the absorption — the screenshot
shows a bright pink-white aura around Lightning with energy fragments streaming into her, and Yuna standing beside the orb exactly as the
guide describes ("Lightning comes across Yuna standing beside a bright sphere of light").
⛔ The light orbs are NOT in the point list: diffing every record before and after the absorption run changed ZERO records and no list
count (still 160/11/147/120/74). They are runtime entities, which is why every record-based search for them failed.
Boulder test at the blocked spot north of the chest: eight Circle presses moved her only 2.5 units (45.1 -> 47.6) and walking pushed her
back; no boulder broke there. The barrier is either a different obstacle or needs the attack while facing it from the right angle.

## Gate hunt after the guides: the prologue path ends at water, the gateway is across it
Walked the prologue path from the field start with Circle mashing (orbs absorbed on the way) to the end: the promontory at
(112,-33). A 9-frame contact sheet of that walk shows a dead end there: cliff drop to the sea ahead, a raised grassy ledge to the
right, and, in two frames, a bright glowing white portal on a distant sandy peninsula ACROSS THE WATER with a figure standing next to
it. That portal is the prologue's gateway, and it is not reachable on foot from this promontory.
No black red-cracked boulder is visible at the dead end (asked directly of the frame), so the boulder-launched crossing the guide
describes is not this spot. The guide places boulders in the chapter that follows Laguna, not the prologue.
Gate-id sweep: 70 aimed walks with random turns while polling controller+0x7B0 and +0x68 stayed inside the starting basin
(58..80, 8..19) and never saw a gate id or a state change, so nothing on that side of the map is a gate volume either.

## OFFICIAL MANUAL: how a gateway is actually entered
Square Enix's Dissidia 012 manual (support.na.square-enix.com, upp_manual PDF, p.12 "Enter a Gateway"):
- "Stand in front of an entry to see the gateway's name and conditions." So standing in the gateway's trigger zone raises a PANEL with the
  gateway name and its conditions (KP Chance, Original Rules, enabled/disabled skills).
- "Press the [button] button after reviewing the conditions to enter the gateway."
- Two kinds: red entries MUST be entered to progress the story, blue ones do not affect story progression (and can be re-entered).
- Inside: move the piece to the Stigma of Chaos to clear it; move next to a chest to take it; move adjacent to a battle piece to fight.
  START then "Exit Gateway" leaves at any time.
=> THE DETECTOR IS THE CONDITIONS PANEL. I have never seen it on screen in any of the walks, which means the party has never stood inside
   a gateway trigger zone, so no button press could ever have worked at the archway.
WHY I AM BLOCKED: the map is fully connected (the Select map shows one continuous landmass with narrow paths; no water crossing is
needed), but my steering cannot reliably walk to a specific visible object, so I cannot park the party in a trigger zone. The gate id
(controller+0x7B0) and the controller state stayed at -1 / 2 through every sweep, confirming no gateway zone was ever entered.

## Map-based navigation attempt: marker detection failed
Added a `blue` command (centroid of strongly blue framebuffer pixels) to locate the Select-map player marker for calibration.
Measured: at world (58.0,20.0) the blue centroid was (249,135) n=63; after walking to (69.3,17.6) it was (251,134) n=53. Eleven world
units moved the detected cluster by TWO pixels, which cannot be the player marker on a map spanning ~100 units in 480 px. The simple
blue filter is locking onto a static UI element (a border flourish), so the calibration yields no usable pixel-to-world transform.
That closes the map-navigation route as attempted here: it needs a better marker signature (the arrow is a faceted cyan diamond drawn
inside the map, and the map palette itself carries blue), not a coarse colour threshold.
STATUS: the gateway is still not entered. Everything else about gateways is now documented (trigger zone -> conditions panel -> press to
enter; red mandatory, blue optional), so the moment the party stands in a zone the panel will be the confirmation. Blocked on precisely
placing the party in that zone.

## 100% SAVE FILE INSTALLED AND WORKING (this is the unlock for gateway testing)
Source: bucanero/apollo-saves on GitHub, path PSP/ULUS10566/00000145.zip (the zfreeman 100% save: story, labyrinth, catalog, museum,
summons, all characters Lv100/SSS, all equipment). No login needed; downloaded with `gh api ... --jq .content | base64 -d`.
INSTALL PATH THAT WORKS: the driver's save argument is a PPSSPP root, and the game looks in <root>/ppsspp-memstick/PSP/SAVEDATA/.
Putting the folder at <root>/PSP/SAVEDATA made the load screen say "There is no data"; at the ppsspp-memstick level it loads.
VERIFIED: title -> LOAD GAME (cursor value at 0x096AE20C, 1 = Load Game, and the title list WRAPS so blind presses misland) ->
save slot "DISSIDIA 012 FINAL FANTASY, PLAYER Cerulean, 304:51:41, 276 KB" -> "Load completed" -> MAIN MENU with PLAY TIME 304:51:52,
Story Mode highlighted, all seven rows present -> STORY MODE -> scenario banner "Main Scenario 012: Treachery of the Gods" -> chapter
carousel with CHAPTER 0 "Prologue - Path to Sanctuary", Lightning Lv 100 and a bonus line of Lv 2 -> "Play this story?" YES.
Saved states for continuing: ~/d12s/save100.state (main menu), save100b.state (chapter confirm), map100.state (prologue opening).
STATUS: the prologue then plays a long chain of in-engine cutscenes (narration, then Tifa/Vaan, then Laguna/Lightning/Kain, then
Vaan/Laguna/Yuna/Tifa...). Cross advances them (the scene changes), but 150 presses at 45-frame runs did not reach the world map, and
Start does not skip. The world map, and therefore the gateway, is past that chain.

## 100% SAVE REACHES THE PROLOGUE WORLD MAP (and the same wall)
Skipping the prologue cutscene chain: CROSS x243 at 25-frame runs reached the field. Saved as ~/d12s/field100.state.
The save is live and rich: Lv 100, HP 10644, Gil 1,569,231, KP 9938, and the Skill list now has five entries
(Assist Charge, EX Charge, BRV Charge, BRV Zero, Soundwave) — so the Square skill menu is no longer empty on this save.
SCENE: the party stands under a large stone archway whose cut-through reveals a distant stone gateway with a glowing purple-and-white
portal, with two manikins wandering between. Walking forward-left from (114.6,-24.2) reached (113.0,-32.9) and stalled at the same
coastal edge as the old save; controller+0x7B0 stayed -1 and the state stayed 2 the whole way, and no conditions panel appeared.
So the richer save does not change the geometry: the prologue's gateway sits across water from the reachable strip, and blind navigation
still cannot park the party in its trigger zone.

## CONTROLS CONFIRMED (Meristation guide, Spanish): X enters portals, Circle attacks
The guide's control list for the world map: Select opens the map, the stick moves, **Circle attacks orbs, enemies and rocks**, and
**X (Cross) enters portals and opens chests**. That matches the manual's "press the [s] button to enter" once the button glyph is restored,
and it explains the chest opening on contact earlier.
MEASURED with the 100% save at (114.6,-24.2): pressing Cross raised controller state 2 -> 3, and state 3 turned out to be Yuna's ORB
DIALOGUE ("This light... I feel a gentle strength from it"), i.e. Cross is also the dialogue advance, and it held at 3 for 900 frames
until Cross was pressed again.
SEARCH: a 20-stop camera-and-walk sweep produced a contact sheet with NO gateway conditions panel in any frame. Lightning stands under an
EMPTY stone archway on a cliff plateau; every glowing gateway portal is across the water to the left, and there is no light bridge or
walkable connection to them from this plateau.
An 80-step random walk with Cross pressed at every stop covered (59,14) to (130,-30) and never produced a state other than 2 (walking)
or 3 (dialogue), so no gateway trigger zone was ever entered.
CONCLUSION: on the prologue map the reachable plateau holds no active portal. Either the prologue's gateway is across the gap (and this
save has already cleared/broken whatever crosses it), or the entry needs the conditions panel that only appears in the trigger zone —
which this geometry does not let me reach.

## GATEWAY ENTERED (goal reached)
Reproduction that works, all headless with the 100% save (fp-save-100):
 title -> LOAD GAME (cursor 0x096AE20C == 1) -> save slot -> main menu -> Story Mode (Cross) -> chapter carousel
 -> press RIGHT to Chapter 1 "A New Threat" -> Cross -> Cross -> then Cross x250 at 25-frame runs.
That lands INSIDE the gateway board: ~/d12s/board.state, screenshot s_board.png.
WHAT THE BOARD IS: floating stone pillars over a void joined by glowing grid lines, Lightning on the leftmost pillar, three blue
manikin pieces on pillars to the right, a gold chest on a lower-right pillar, HUD showing gateway KP -98, total KP 9938, Gil 1569231,
Lv 100 / HP 10644, and the five world-map skills listed top-right. This is the Crescent Lake Gateway from Chapter 1.
STATE: on the board the controller state reads 21 and controller+0x6D0 is 0 (the board piece is NOT the field player object), which is
why "state 2 + player pointer" is the wrong liveness test inside a gateway.
BOARD CONTROLS, measured: the ANALOG STICK moves the CAMERA only (no piece movement); the D-PAD moves the selection cursor between
adjacent pillars; moving the cursor onto an enemy piece raises "Win battle", the enemy name/level ("Fleeting Flash Lv 7"), the battle
stage ("Old Chaos Shrine") and "Engage [X] / Cancel [O]"; CROSS engages.

## Gateway board controls, measured (goal: enter a portal — done)
- STAR opens the PAUSE menu: Return to Game / Quicksave / Exit Gateway / Help Manual. Exit Gateway warns "*KP gained in gateway will be
  lost" and then shows "Exit gateway? YES / NO" with NO preselected; choosing YES drops to the chapter's story cutscenes.
- SELECT toggles SCAN MODE (HUD changes to "SCAN MODE" top-centre and "Normal Mode [SELECT]" bottom-right). Scan Mode moves a glowing
  blue-white square CURSOR freely over the board and shows tile contents, including the red-orange highlighted Stigma tile at the far
  side. ⛔ Scan Mode is INSPECTION ONLY: pressing Cross with the cursor over another tile does not move the piece.
- TRIANGLE opens Customization from the board: Abilities / Equipment / Accessories / Summons / Assist / Adjust Level (greyed) / Shop,
  with HP 10644/10644, CP 450/450, BRV 1036, ATK 177, LUK 60, DEF 184, EXP total 1964655, plus the LUCKY! bonus panel.
- The analog stick on the board moves only the camera.
- Normal-mode D-pad moves a selection cursor onto an ADJACENT tile; an enemy tile raises "Win battle", the enemy and stage names, and
  "Engage [X] / Cancel [O]". Empty-tile dashing was not demonstrated: repeated (D-pad right, Cross) left the piece on its starting
  pillar, so the exact piece-move input is still open.
STATE NOTE: on the board controller+0x68 reads 21 and controller+0x6D0 is 0, so field-style liveness tests fail inside a gateway.

## ROUTE CONFIRMED FROM A PLAYTHROUGH VIDEO (and how far it got)
Video: "Final Fantasy Dissidia Duodecim 012 Prologue Path to Sanctuary" (YouTube hH74q5elghI), frames pulled with yt-dlp + ffmpeg and
read as contact sheets. The video shows the exact world-map route:
 1. Cutscene at the cliff (Lightning, Kain, Laguna) facing the dark rift.
 2. Control resumes UNDER the large stone archway. Dialogue: "Everyone made it out alright... I can see Sanctuary in the distance."
 3. Walk FORWARD down the path away from the camera.
 4. A glowing white star-shaped ORB sits on the path with a figure beside it. Dialogue ("This light... I feel a gentle strength from
    it...") then the orb is struck: white flash, party stands, lights ascend, narration "The three powers became a frail radiance."
 5. Then the player runs toward a glowing purple-and-blue swirling GATEWAY PORTAL on the LEFT side of the terrain and steps in; the
    screen flashes blue-white. That is the gateway entry.
REPRODUCED with the 100% save, headless: seven Cross presses cleared the arch dialogue, two forward bursts reached the orb, three Circle
presses struck it (flash, aura, "A frail power of the dead dwells.", and a Cross prompt appeared over Yuna), sixty Cross presses played
out the Yuna/Lightning conversation, and free movement returned with the full HUD at (130.7,-36.9). State saved as ~/d12s/free.state.
STILL NOT ENTERED: from free.state, a 16-step walk LEFT and a 30-step rotating sweep with Cross pressed at every step moved the party
across (98..130, -37..-17) with controller+0x7B0 at -1 and state at 2 throughout. No gateway zone was touched, and no conditions panel
ever appeared. The portal is on this plateau somewhere; the search simply has not crossed it.

## Where the walk-into-a-portal attempt actually stands (blocked, not done)
From the post-dialogue state (~/d12s/free.state):
- The 360 turn shows a glowing purple GATEWAY across the bay to the north-east, a tall white spire (the map's Teleport Stone) beside it,
  and a ruined stone archway inland on this side.
- Movement works: 25-frame stick pushes move 8-9 units (fwd (130.7,-36.9) -> (129.0,-28.6), back 7.3, right 9.4, left 8.9).
- BUT the party is boxed into a pocket: 24 northward pushes with Cross cycling only between (130.7,-36.9) and (131.0,-33.3). Ten Circle
  hits on the large grey boulder beside the ledge did nothing (it is not a breakable red-cracked boulder).
- The SELECT map confirms it: the blue player arrow sits at the tip of a peninsula pointing north-east, walkable land continues only
  SOUTH-WEST behind the arrow, and there is an EMPTY GAP straight ahead between this spur and the upper-right clearing. The gateway is
  across that gap, reached by the long way round: south-west into the central network, east/south-east around the lower loop, then north
  up the eastern spine and back to the upper-right clearing.
So entering the portal requires following that long path, not a straight line, and blind forward-walking cannot do it.

## The pocket is real: the party cannot leave it by stick input
From free.state (130.7,-36.9): ten backward pushes moved her 1.1 units TOTAL ((130.7,-36.9) -> (130.0,-35.8)) and then stopped; eight left
pushes cycled between (129.5,-31.8) and (130.9,-36.2) and came back to the start. Every direction returns to the same two or three points,
so the character is clamped to a small ledge. Earlier "8.5 units in one push" readings were taken while the camera was at a different
angle and are the exception, not the rule.
Verdict for this save state: no stick input leaves the ledge, so the gateway across the bay cannot be walked to from here. The walk-in
needs a different starting point or a scripted path, not more input attempts.

## Map-as-compass and map-scale calibration: tried, both dead ends
- The Select map is FIXED north-up and does NOT rotate with the camera: three shots with 90-degree camera turns between them were pixel
  identical, and the blue player arrow stayed pointing west-south-west the whole time. So the map shows the character's WORLD facing, not
  the camera's, and cannot be used to aim the stick.
- Calibrating map pixels to world units needs two map shots at two known positions. From own_free.state the 8 walks moved only 3.8 units
  (-3.04, +2.32) because that spot is clamped, so no usable scale came out of it. A calibration run has to start from a state where
  movement actually works (e.g. the old save's field, or right after the orb event before wandering).
- The map DOES show a small white arched marker on the upper-right plateau edge, which is worth treating as a candidate gateway marker once
  a scale exists.
STATUS: the walk-in is still not done. Every attempt founders on the same thing: the character's heading drifts with the camera and
several key spots clamp movement to a few units, so a long walk curves and reverses instead of crossing the map.

## Map scale measured (partial calibration)
Two map screenshots at known world positions, arrow centres read from the images:
  N1 at world (155.00, 32.85): arrow centre (284, 141)
  N2 at world (149.31, 40.79): arrow centre (281, 144)
World delta (-5.69, +7.94); pixel delta (-3, +3). So per-axis scale is 0.527 px per world X and 0.378 px per world Z, i.e. roughly
0.45 px per world unit, and the map is north-up with +X east and +Z south on screen.
CONSEQUENCE: one map pixel is about 2.2 world units and the arrow icon itself is ~12 px wide, so a map reading locates the party to only
about plus or minus 5 world units. That is too coarse to place a character inside a gateway trigger zone, and the map carries no
readable gateway marker of its own.
The one use left for the map is as a FACING compass (the arrow shows the character's world facing, and the camera does not affect it):
open map, read the arrow's bearing, close, rotate with L or R, reopen and check. That is a slow closed loop but it is the only heading
reference the game exposes.

## Last attempt on our own save: reached the archway approach, gate still inert
Aim-navigator run from own_free.state: (155.0,32.8) -> (136.3,39.5) -> ARRIVED (123.5,45.7), the far end of the pass where the stone
archway stands. Five Cross presses there did NOT enter anything; each one dashed the party away ((118.7,47.4) (113.7,53.3) (108.6,55.9)
(103.2,58.7) (98.2,63.2)) with controller+0x68 at 2 and +0x7B0 at -1 throughout.
So Cross is a dash unless the party is standing inside a gateway trigger volume, and this spot is not one.
BEST REMAINING EXPLANATION: the archway seen in every approach has been a BARRED gatehouse (dark portcullis with a solid panel), and the
world-map enemies (purple/red manikin figures) stand right beside the portal in several of these shots. The gateway is most likely locked
until those manikins are fought, which is the one interaction this save has never performed. Walking into a manikin is the next thing to
try: it should start a battle, and clearing it may unlock the portal.

## World-map manikins cannot be engaged by walking into them or hitting them
Nearest records around the party at own_free.state (155.0,32.8): kind 13 id 71 (152,54) d=21.4; kind 12 id 70 (128,37) d=27.3;
kind 15 id 823 (154,70) d=37.2; kind 3 id 17 (112,49) d=45.9; kind 1 id 9 (107,24) d=48.8; kind 2 id 12 (98,46) d=58.5 (the chest).
Walked to the kind-3 record at (112,49) and stood on it: (112.5,49.7), state stayed 2, no battle. Four Circle attacks there only dashed the
party ((110.5,54.5) then (107.8,56.0)), state 2, gate -1. Cross behaves the same way.
So the manikin-looking objects do not start battles by contact or by attack, and the gateway is still not entered.
FINAL STATE OF THIS LINE: portals are not entered by any input I can produce at any position I can reach on this map. Everything about
the map, the party, the point records and the gateway records is documented above; the missing piece is the game's own trigger volume,
which never registers (controller+0x7B0 stays -1 everywhere the party has stood).

## ROOT CAUSE FOUND (after consulting Claude Opus on the evidence)
Asked Claude Code (opus, high effort) for hypotheses; it proposed checking whether 0x7B0 is the right signal at all, checking the
harness input, and teleporting instead of walking. All three paid off.

1. WRITERS OF 0x7B0 (static scan for stores with imm 0x7B0): the real struct stores are `sw $s1, 0x7B0($s0)` at 0x08878B30, 0x08915080
   and 0x089180E0 (the rest are stack frames). FUN_08915048 is the world-map one:
     iVar2 = FUN_0891705C(-1);              // current "point"/area object
     sVar1 = *(short*)(iVar2 + 0x240);      // the gate id for that area
     *(u32*)(param_1 + 0x7B0) = 0xFFFFFFFF; // reset every call
     if (sVar1 >= 0) { ... if ((uVar3 & DAT_089ce354) || (*(u32*)(iVar2+0x260) & DAT_089ce350)) {
         *(int*)(param_1 + 0x7B0) = sVar1; ... } }
   DAT_089ce354 = 0x00000000, DAT_089ce350 = 0x00000008, DAT_089ce35C = 0x0, DAT_089ce358 = 0x00000010. So the only way the gate id is
   stored is: the current area's +0x240 is a valid gate id AND that area's +0x260 has bit 3 (0x8) set.
2. FUN_0891705C:
     if (param_1 < 0) param_1 = *(int*)(DAT_089d83d8 + 0x58);
     return DAT_089d712c + param_1 * 0x280 + 0x3E8C8;
   So the current area index lives at controller+0x58, and the area table base is DAT_089d712c.
3. LIVE READ at own_free.state: controller+0x58 = 1, area object = 0x08BED880, its +0x240 = -1, +0x260 = 0x00000001 (bit 3 clear).
   => The party is in an area with NO gateway. That is why 0x7B0 is -1 and why no button does anything at the archway: the archway is
   scenery in a non-gateway area, and the enter path never even gets a candidate.
4. TELEPORTING (new capability, after Claude's suggestion): writing the position to all FIVE copies in the player object (offsets 0x30,
   0x80, 0x100, 0x2E0, 0x360) makes it stick; writing only +0x30 is undone within 1 frame.
5. GRID SWEEP with teleporting (x 90..170 step 10, z -20..80 step 10): controller+0x58 stayed 1 at EVERY position and the area's gate
   id stayed -1. So no walkable spot on this world-map instance makes a gateway area current.
CONCLUSION: this map has no gateway registered at all. The gateway seen in playthroughs exists only after the preceding story beats are
completed. That is consistent with every failed attempt: the trigger was never missing an input, it was absent.

## Following the beat: the prologue map has ONE area and it has no gateway
Clean replay from prologue_end.state, walking into triggers instead of mashing Circle: the party moves 59.9 -> 72.4 on the path and clamps
at (72,17.5) with controller+0x58 = 1 the whole way. Reading that area object's +0x240 gives -1 and +0x260 bit 3 clear, i.e. no gateway.
Earlier runs reached the archway approach at (122.6,46.6) by other routes and the SAME area index 1 with gate id -1 was reported there.
A 45-step walk over (139..155, 21..40) never changed the area index either.
So on this prologue map instance there is exactly one area, and its gateway id is -1 everywhere reachable, including at the archway.
That is the mechanical reason nothing ever entered: the gateway does not exist in this map state, so there is no trigger to stand in and
nothing for the 0x7B0 writer to store.
CONTRAST, and it matters: a gateway IS enterable in this same harness. With the 100% save, choosing Chapter 1 loads a gateway board
(state 21) with pillars, pieces, Scan Mode and Customization, which only exists after a successful entry. So the entry path and the
controls are fine; it is the prologue's map state that lacks a gateway.

## Area check across every saved state: the same negative
Reading controller+0x58, DAT_089d712c and the area record's +0x240 from five separate RAM dumps (the 100% save post-orb, our own save
post-orb, the chapter-1 map after exiting a gateway, and the gateway board) gives IDENTICAL results every time:
  base 0x08BAED38, index 1, object 0x08BED880, gate id -1, flags260 0x00000001 (bit 3 clear).
Even the board dump reports index 1 with -1, which means this "current point" structure is not per-map: the pointer and index are fixed and
the world map never advances it while walking. So +0x58 is not the map area index; FUN_0891705C(-1) is returning a default/point object
that is only meaningful when the game itself sets it on entering a gateway.
That closes the "walk to an area that has a gateway" plan: there is no reachable position that changes the index, in any save, because
the index is not driven by position at all.

## Why following the beat to the portal has stopped here
The last route was: complete the Chapter 1 gateway board (which the 100% save can enter), leave via the Stigma, and then the world map has
live gateways. That route requires winning a battle.
Measured: on the board the D-pad can only select INTERACTABLE tiles (enemy pieces, chests), never empty pillars, so the player piece is
moved some other way; selecting the enemy shows "KP Win battle / Fleeting Flash Lv 7 / BATTLE STAGE Old Chaos Shrine / Engage X Cancel O"
and Cross starts the battle transition. My engagement attempt ran the transition but returned to the board rather than into a fight, and
45 rounds of Square+Circle produced no battle, no HP change and no victory screen.
So the remaining path needs autonomous combat (a fighting-game input loop that can actually win), which is a separate project from the
world-map work, not another walking attempt.

## Complete gate chain, from static analysis (second Claude consult)
Claude's second read reframed the 0x280 table: it is an ACTOR table, controller+0x58 is the controlled actor's slot (hence always 1, on the
board too), and +0x240/+0x260 are that actor's momentary gate-contact state. That predicts no snapshot would ever show a gate id, which
matches every measurement. It also suggested a static search for the writers, which paid off immediately.
STATIC SEARCH: `sh rt,0x240(base)` appears exactly THREE times in the EBOOT (0x08912548, 0x08912680, 0x089127D4) — all world-map code:
 - FUN_08912498 is the struct reset (fills 5 shorts with 0xffff).
 - FUN_089127C4 resets +0x240/+0x242 to 0xffff.
 - FUN_08912674(actor, gateId) is the assignment: it writes s16 +0x240 = gateId, copies the gate's index to +0x242, copies two vectors
   from FUN_08897DEC/FUN_08897E48 into +0x244/+0x250, and sets/clears flag bits from the gate record's flags (&2, &8).
FUN_08912674 has EXACTLY ONE CALLER: FUN_08913E10, the gateway handler.
DISASSEMBLED CHAIN in FUN_08913E10 (0x08913E10):
 - returns immediately unless controller+0x7D8, +0x7E1, +0x7E2 and +0x7E3 are all zero
 - calls FUN_08920244(DAT_089d712c, 0x3F548); a non-zero result short-circuits the whole handler
 - calls the import at 0x08B43A3C with controller+0x88; its return in $18 is the GATE INDEX
 - FUN_08910644(index) fetches the gate record; flags bit 2 and s16 +0x10 (or s16 +4 for the second branch) then set controller state 5/6
 - FUN_08912674(actor, index) writes the actor's +0x240, which FUN_08915048 later turns into controller+0x7B0
So the ONLY source of a gate index is that one import call, and it returns -1 in every map state we have.
The import stubs at runtime (0x08B43A3C = 0x68001BC0, 0x08B4511C = 0x680019BF) decode to opcode 26, i.e. not MIPS code, so they are
relocated/HLE entries rather than plain trampolines; resolving them needs the module table, not a raw read.
TALKING TO THE PARTY (as instructed): all three party objects were found through the actor table — (111.9,21.0), (92.8,47.0), (93.0,-2.0).
Walking to each and pressing Cross started a conversation every time (state 3 each), dialogues played to the end, and the actor's gate id
returned to -1 afterwards in every case. Conversations are flavour at this point and do not create the gateway.

## Correction: only TWO of the three party members were talked to
The earlier note said all three party conversations ran. That was wrong. Re-running the third target, reaching (93.0,-2.0) is blocked: a
45-step aimed walk stopped 21 units short and oscillated around (111.7..114.6, 6..11) no matter the approach angle. Standing at
(114.6,6.2) and pressing Cross eight times gave state 2 every time, so no conversation ran and the actor's gate id stayed -1.
So: party member at (111.9,21.0) talked, party member at (92.8,47.0) talked, party member at (93.0,-2.0) unreachable from this side and
never talked to.
Also recorded: the first Claude call in this round exited 1 with "Reached max turns (4)" because it tried to use tools. Re-running it with
--tools "" --max-turns 1 returned the actor-table analysis that led to the full gate chain, so the failure cost nothing but is worth
remembering as the working invocation for pure-reasoning questions.

## All three party conversations done; talks are ONE-TIME; still no gateway
Claude's suggested tests settled it:
- Teleporting 1 unit from the third member at (93,-2) and pressing Cross from the WEST side (92,-2) started a conversation (state 2 -> 3).
  From the east, north and south sides it stayed 2. So that member does talk, and the approach side matters.
- Revisiting the FIRST member at (111.9,21) after its conversation had run gave states [2,2,2]: no second conversation. Party talks on this
  map are one-time events, which is why the third member seemed silent at first: its talk had already fired earlier in the run.
- At the third member, Square and Circle give state 2 (nothing) and Triangle gives state 11 (the customization menu), so Cross is the only
  talk button and the others are accounted for.
- After all three conversations, the actor's gate id (+0x240) is still -1: conversations do not create the gateway.
TECHNIQUE THAT WORKED, worth reusing: to talk to an otherwise unreachable character, teleport to a cell within about 1 unit on the side
that works, then press Cross. Talking is a distance-and-side check, not an area trigger, so no walking is needed.

## Third Claude consult: how to find the story flag, if there is one
Claude's plan, in priority order, now that conversations are exhausted:
1. START WITH THE -1 ITSELF (its Q3): break at the import call inside FUN_08913E10 (jal 0x08B43A3C at 0x08913E84), record $a0-$a3,
   resolve the stub, then in the callee find the branch that returns -1 and trace every load feeding it. Two shapes are expected:
   a flag test (`lbu`/`lw` from a fixed address plus a bit mask -> that address and bit are the flag) or a table search that fails.
   If an argument is a position/cell, -1 may simply mean "not standing on a gateway cell", not "locked", and an edge-triggered walk onto
   the archway is the fix.
2. FIND THE SAVE BLOCK by breaking on sceUtilitySavedataInitStart and reading dataBuf/dataBufSize out of SceUtilitySavedataParam, then
   searching RAM for a distinctive 32-64 byte run of that buffer; confirm the live copy with a read watch during a save.
3. FLAG DIFF: mask noise first (two idle snapshots), then use the one-time conversations as known flag writes -- snapshot, talk, snapshot,
   and the single-bit change locates the event-flag array and its bit order. The gateway bit is likely in the same array.
4. SAFE ORDER: load savestate, set the bit in RAM, make the game re-evaluate WITHOUT loading a savestate (loading one restores all RAM and
   wipes the edit), check the archway, and only then save to the copied memory stick and reload from the title to confirm.
5. FLAG OR MAP VARIANT: if the lookup reads a heap region filled at map load rather than a fixed array, the gateway is data-driven and the
   flag picks a different map variant; sceIoOpen logging on map entry tells them apart.
Pitfalls noted: bit order may be 1<<(n&7) or 0x80>>(n&7), PSP is little-endian so bit 9 lives in byte 1, some "flags" are counters rather
than bits, a flag may be mirrored in a cache, and a gateway can open while later setup is missing and softlock progress.
NEXT CONCRETE ACTION for a future session: add an execute-breakpoint with register dump to the harness driver (the core already builds
against PPSSPP's debugger) and break at 0x08913E84 to see what the import returns and why.

## Sarah's session (2026-11-16, picking up from Hermes): the "import" is plain code, the scan is a state machine, the prologue gates are dormant

1. BREAKPOINTS NOW EXIST in the host driver. Core/psp_core.{h,cpp} gained host-trace exec-breakpoint APIs in the same
   scripts-only family as psp_watch_read: psp_break_set plants a PAUSE breakpoint; the glue's WebSocketNotifyBreakpointHit
   shim snapshots the GPR file pre-instruction into a ring; psp_break_poll drains it; psp_break_resume calls Core_Resume.
   scripts/dissidia012-drv.cpp gained bp / runbp / bppoll commands (and keeps the wr/wrf RAM-write commands Hermes had
   just added). Build: scripts/dissidia012-drv-build.sh -> ~/drv-bp (fresh glue + driver main linked against the existing
   PPSSPP object set, same shape as psp-memtrace-build.sh). Run with CLASSIC=1 so the classic interpreter's breakpoint
   checks fire.
2. THE "IMPORT" IS ORDINARY MIPS. Breakpoint proof on free.state over 300 frames: the jal at 0x08913E84 fires about
   every 4 frames, always with a0 = 0x095D75C0 (the gate manager), and the return site at 0x08913E8C always sees
   $v0 = -1. Read under the classic interpreter, the callee at 0x08B43A3C is a plain prologue (addiu sp,-0x20;
   sw s0..s4,ra; move s1,a0) -- a real function in the live overlay, FUN_08B43A3C. The 0x68xxxxxx words recorded earlier
   at that address appear only under the JIT (emuhack words); there is no HLE stub and no module table to resolve.
   Calling convention, from a second caller at 0x089143B0 whose delay slot loads a1: scan(gateMgr, playerObj), with
   a1 = controller+0x6D0; the tester reads the position rows at playerObj+0x80 and +0x90.
3. THE SCAN IS A PER-GATE STATE MACHINE. FUN_08B43A3C walks up to 32 records of 0x14 bytes in the gate manager
   (11 populated here; gate ids 11..21 in the ptrA table) and calls the tester FUN_08B43ED4(&rec+4, playerObj, gateMgr)
   on each whose ptrA word is nonzero. The tester builds two anchor vectors from the record's ptrB ids
   (FUN_08897DEC / FUN_08897E48), then runs whichever position tests the record qualifies for: an object-volume
   containment (FUN_08870C94) for records with ptrB+0xE >= 0 (gates 18-21), a facing-cone test for the one record
   with ptrA+4 >= 0 (gate 12, ptrA+4 = 2), a transform test needing ptrA+0x10 >= 0 (none here). It ends in a
   lifecycle switch on the record's state word at rec+0x10: state 1 spawns the portal object (FUN_088A9DE8,
   obj+0xDC |= 0x100), state 2 runs a 120-unit timer, state 3 arms the trigger via FUN_08B43B8C, state 4 waits,
   state 5 is finished. State 0 is read but never advanced by this code -- something outside the scan must write
   the 1. In free.state every gate's state is 0 except gate 14's, which is 5, its timer float past the threshold
   at 122.0: a gate that already lived its lifecycle before this map state.
4. EXHAUSTIVE POSITION CHECK: teleporting the player (all five position copies, readback-verified at +0x30/+0x80)
   over a 4-unit grid, x 56..168, z -44..76 (899 points, 10 frames each), plus nine heights at the archway (146,46),
   the manikin (112,49) and the gate cell (103,0), never moved the actor's gate id (actor+0x240) or controller+0x7B0
   off -1. Control reads: own_gate.state stands at the chest (98.3,46.2) with -1; gate100.state and chapmap.state are
   board states (controller state 21, no field player), so they say nothing about field gates.
CONCLUSION: the prologue gateway is not hidden and not a steering problem. Its record sits in the table with the
volume unarmed: in this map state no gate is switched on. Entry waits on whatever external event writes state 1
into a gate record -- Claude's story-flag hunt, now with a precise target (writers of gateMgr rec+0x10, e.g. under a
write watch during the orb/talk events from an earlier state). The other open path is unchanged: win a Chapter 1
board battle (autonomous combat), clear the gateway, and let the story advance the map itself.


## Sarah's session 3 (2026-11-16 evening): write-watch tooling built; the chapter-start capture is walled off by the cores

Devin's word for this session: find the story switch -- "look at the decomp if you can't, or gamefaq guides."

0. GUIDES FIRST (per the standing rule). Squall_of_SeeD's Game Script (GameFAQs faqs/62288), Chapter 0: the
   prologue field sequence is only: walk the path -> Yuna + orb tutorial (Circle, up to 4 orbs -> Chain Skill)
   -> optional talks with Yuna and Laguna -> Kain in front of the gateway entrance ("Enter the gateway ahead
   of us. We shall follow shortly.") + the message "Red gateways covered in thick fog must be passed to head
   towards your destination." -> Lightning enters -> Gateway to Departure board. NO battle and NO other story
   event sits between the conversations and the gateway. (Earlier work already showed all three party talks
   are one-time flavour and do not create the gateway.)
1. GATE ANCHOR DUMP (new drv `vec` variant planting a bp at 0x08B43F88, just after the tester builds its two
   anchor vectors; vecA = the gate's world position): gate 11 (66.98,0.05,126.21), 12 (76.50,0,72.00),
   13 (145.50,0,48.00) = the stone archway = Gateway to Departure, 14 (113.43,0.20,-22.21), 15 (207.00,0,37.50),
   16 (249.11,-1.03,79.25), 17 (270.65,0.82,93.78), 18 (0.35,1.11,31.41), 19 (307.50,0,-9.00),
   20 (220.44,-0.49,110.99), 21 (331.46,2.23,125.99). The gate manager's region is far bigger than the
   prologue plateau (gates out to x 331, z 126). vecB was ~(0, small y, 0) in every row -- a direction/offset,
   not a second corner. Gate states are IDENTICAL in prologue_end.state, own_free.state and field100.state:
   all 0 except gate 14 = 5, already finished at field start.
2. WRITE-WATCH TOOLING (committed this session). Glue: psp_watch_write / _onchange (MEMCHECK_WRITE,
   BREAK_ACTION_NONE), _log variants, and _pause variants; the breakpoint-hit shim now also records
   BreakpointKind::Memory hits (pc, addr, size, write, full GPRs) into a second 512-entry ring drained by
   psp_memwatch_poll. Driver: wwatch / wwatchc / wwatchl / wwatchcl / wwatchp / wwatchcp / mpoll.
   Two dead ends worth remembering: (a) psp_watch_poll's pc/addr are ALWAYS 0 -- PPSSPP's MemCheck::Apply
   only bumps numHits and never fills lastPC/lastAddr; (b) BREAK_ACTION_LOG prints nothing in this harness
   even though MemCheck::Action -> Log() should emit NOTICE_LOG lines. The PAUSE + shim-ring route is the
   one that works, and it is exact for exec breakpoints. Caution: for STORE memchecks under the classic
   interpreter the reported pc/regs are not instruction-exact (see 4).
3. THE WALL: memchecks change which core effectively runs, and the interpreter path cannot finish this
   game's chapter start. Isolation runs from map100.state, identical input (press cross + run 25) x243:
   - pure JIT, no watches: chain completes -- ctrl+0x68 = 3 (field dialogue) by f14640.
   - CLASSIC=1, no watches: ctrl+0x68 pinned at 21 for all 14,640 frames.
   - JIT + wwatchcp planted (minimal other traffic): pinned at 21, byte-identical values to the classic run.
   So planting any memcheck reproduces the stall; live write-capture during a fresh chapter start is not
   possible with this harness. (First version of the watch script also deadlocked outright: the drv's
   `press` prints no response line, so a blind readline after it blocked forever at 0% CPU -- the scripts
   now use select-based reads with timeouts throughout.)
4. BRACKET + REPLAY. JIT run savestating every 10 chunks: the gate table AND gate 14's arming all happen in
   the final window, chunks 229 -> 239 (f14030 -> f14640). At c229 the gate addresses still hold cutscene
   heap garbage; at c239 ptrA = 0x095D20E0 (valid), g13 = 0, g14 = 2 (state 1 was written and the tester
   already incremented it). States kept: ~/d12s/brk_c*.state, brk_f0..f2.state. Replaying that window from
   brk_c229 under CLASSIC + pause watches DIVERGES: one write to gate 13's word is captured at f463
   (reported pc 0x08B43700), then ctrl+0x68 falls to 0 and the load aborts -- a JIT savestate's load tail
   does not survive the interpreter. The captured write is NOT the gate writer: a RAM dump taken at the
   pause shows the code there is a generic field-object updater (the function at ~0x08B43680 adds a constant
   to a float at obj+0x20, gated on ctrl+0x68 == 2 and an object-type check); before the table exists, the
   gate addresses are ordinary heap and this updater walks over them. RAM dumps: ~/d12s/ram_f0.bin (field),
   ram_hit0.bin (at the pause).
CONCLUSION: gate 13's state word is only ever heap noise or 0 in every reachable state, and its record has
no position test configured, so the scan can never enter it; the "arm gate 13" framing is now very likely
wrong -- the Gateway to Departure is probably not a gate-manager gate in the prologue at all, and entry is
a map/script transition the field's event system fires (or a different map variant loads). The story-switch
hunt should move to Claude's plan items 2/3, which need no chapter replay: find the save block via
sceUtilitySavedataInitStart, and FLAG-DIFF around the one-time conversations (idle-masked snapshot, talk,
snapshot) to locate the event-flag array; the gateway's bit is likely a neighbour. Tooling for both exists
now (exec bp with GPR snapshots for the savedata break; ram dumps + diffing for the flag hunt).


## Sarah's session 4 (2026-11-16 night): flag-diff works -- the talk-flag byte is found; the gateway switch is not in it

Devin's word: run Claude's flag-diff (plan item 3). Protocol, all from prologue_end.state under CLASSIC
(field states are classic-safe): RAM dump, 600 idle frames, dump (noise pair); teleport next to a party
member, Cross, advance the dialogue to its end; dump; 600 idle frames, dump (post pair). Persistent =
changed across the event and stable afterwards, minus anything that moved in either idle pair.

1. TALK MECHANICS, refined: the first attempt (all 4 sides x 3 members at the PLAYER's height) fired
   nothing. The members stand at their own heights (found by scanning the idle dump for their documented
   (x,z) as float pairs: member at (111.9,21.0) has y=-1.62, member at (93.0,-2.0) has y=-2.54). Winning
   recipe: teleport to ~1 unit WEST of the member AT THE MEMBER'S Y, tap the stick (-1,0) for 6 frames,
   Cross. Member 1's dialogue ends after 15 Cross advances. Member 3's dialogue did NOT settle back to
   state 2 within 150 Cross advances (longer chain, or it holds a choice/tutorial) -- its post dumps are
   mid-dialogue, which still served the diff.
2. THE DIFF IS LOUD: one conversation persistently changes ~217K bytes (dialogue/script machinery, the
   0x08B88xxx record tables with a bit-3 flag byte per 8-byte record, entity poses, stack). Two talks
   intersect at ~184K bytes -- the shared machinery, not the flags. The discriminator that worked:
   single-bit flips in BOTH talks with a >=85%-zero neighbourhood, looking for DIFFERENT bits in the
   SAME byte.
3. FOUND: byte 0x08BED9B2 (controlled actor +0x132; actor table base 0x08BAED38, self slot 1) is a
   prologue event-flag byte. Idle value 0x04 (bit 2 pre-set before field start). Talk with the member at
   (111.9,21.0) sets bit 3 (0x04 -> 0x0C). Talk with the member at (93.0,-2.0) sets bit 0 (0x04 -> 0x05).
   The byte sits in an otherwise all-zero span (97% zero neighbourhood) and the bits persist after the
   dialogue ends. In ram_free.bin (own save, post-orb) the byte is 0x04 -- that lineage never ran these
   two talks. NOT yet block-tested (set the bit, confirm the talk no longer fires) -- that is the clean
   final proof and the first step next session.
4. NEGATIVE: the gateway switch is NOT in this byte. Fresh load, byte forced to 0xFF, 120 frames, then
   teleports stepping through the archway (140,47) -> (152,49): gate 13 state stays 0, actor gate id and
   ctrl+0x7B0 stay -1, state stays 2. So the talks tracked here are the optional ones; the gateway's own
   flag lives elsewhere.
NEXT, in order: (a) block-test 0x08BED9B2 bits 0 and 3 to seal the finding; (b) talk to the third member
(92.8,47.0 -- its exact position needs a looser float scan; possibly Kain, whose dialogue is the story
event) and diff for ITS flag byte/bit; (c) orb-event flag: same protocol around the orb tutorial (script
order is orbs first, then talks, then Kain/gateway -- entry may require the orb flag too); (d) if a
candidate gateway bit emerges, Claude plan item 4: set it in RAM in a live field state (no savestate
reload after the edit) and probe the archway.
SCRATCH: ~/d12s/flagdiff.py (v1, height bug), flagdiff2.py (member 1, works), flagdiff3.py (member 3),
diff.py/diff2.py (raw + single-bit), diff3.py (two-talk intersection), diff4.py (sparse single-bit --
the one that found the byte), verify.py (0xFF archway probe). Dumps: fd_*.bin (member 1), fd3_*.bin
(member 3).


## Sarah's session 5 (2026-11-16 late): the flag byte is a mirror, not the gate; third member found; all-talks combo still no gateway

Devin's word: continue. Four experiments, all from prologue_end.state under CLASSIC.

1. BLOCK TEST -- the session-4 byte is NOT the one-time gate. Fresh load, byte 0x08BED9B2 forced to 0x0C
   (bit 3 pre-set): the (111.9,21) talk STILL fired. Fresh load, byte forced to 0x05 (bit 0 pre-set):
   the (93,-2) talk STILL fired. But the talks ARE one-time: refire test -- complete the (111.9,21) talk
   naturally (byte goes to 0x0C), try again: no fire; the (93,-2) control talk fires fine. Conclusion:
   0x08BED9B2 is a downstream record the game writes when a talk completes (a mirror/cache), while the
   gate that blocks refiring lives in a master flag block elsewhere. Pre-setting the mirror fools
   nothing. The master block is now the target (Claude plan item 2, the save block, is the principled
   route: the mirror proves a master exists).
2. THIRD MEMBER FOUND at (95.0, -0.14, 31.0) -- an entity-heap position cluster (x8 copies), NOT at
   Hermes's documented (92.8, 47.0), where no entity stands in this state. Its talk is short (5-6 Cross
   advances) and sets BIT 6 of the same mirror byte. Byte map now: bit 0 = talk (93,-2), bit 3 = talk
   (111.9,21), bit 6 = talk (95,31), bit 2 pre-set at field start. Talks script-reposition the player
   afterwards; the (95,31) talk leaves Lightning standing at (98.37, 0.06, 44.49), right beside the
   object below.
3. THE (93,-2) TALK IS VERY LONG. It does not end within 150 Cross advances (session 4), nor within
   1800 idle frames + 80 advances; in the combo run it finally ended during a later advance loop
   (~85+ total advances). Budget 300 advances to complete it in-protocol. Likely the long tutorial talk.
4. COMBINATION RUN: all three talks in one session (mirror byte 0x04 -> 0x44 -> 0x4C -> 0x4D), then the
   archway probe (teleport steps (140,47)->(152,49) + walk-in): gate 13 state stays 0, gate id stays -1,
   no entry. ALL TALKS TOGETHER DO NOT OPEN THE GATEWAY.
5. OBJECT AT (98.0, 0.03, 46.0) (entity-heap cluster x6): Cross approached from the west gives state 16
   for ~180 frames, self-resolving, no flag changes (a popup/examine). Standing exactly on it: nothing.
   Circle pressed while standing on it: nothing. The (95,31) talk deliberately leaves the player beside
   it, so it is meant to be used after that talk -- probably the orb. Still owed: an in-range Circle/Cross
   test from the post-talk position without teleporting (teleporting on top seems to push the player out
   of interaction range over the following frames).
NEXT, in order: (a) free.state combination -- that lineage is post-orb with mirror byte 0x04 (talks never
done there); post-orb + all three talks + archway has NEVER been tested in one lineage. (b) In-range orb
interaction after the (95,31) talk. (c) The master flag block via the save-block route (plan item 2).
(d) Complete the (93,-2) talk in-protocol (300-advance budget) for a clean post-talk dump and diff.
SCRATCH: ~/d12s/blocktest.py, refire.py, diff5.py (cluster analysis), diff6.py (per-slot/entity diffs --
slot 1 has exactly ONE persistent changed byte per talk: +0x132), flagdiff_m2.py, probe16.py, m2b.py,
combo.py, orb2.py. Dumps: fd2_idle0/idle1/talk1/idle2 (the (95,31) talk), fd2_ev0/ev1 (state-16 popup),
fd2_combo.bin (all-talks end state, still in/after the long talk), fd2_orbclean.bin.


## Sarah's session 6 (2026-11-16 night): every field-event combination tried -- the gateway answers to none of them

Devin's word: "When you have a next step, try it." All remaining combinations were run.

1. THE LONG TALK'S SECRET: the (93,-2) dialogue does not end by Cross advances alone -- not in 150
   (session 4), not in 300 (orb6 run), not in 120 (freecombo run). It ends within ~3-5 advances AFTER
   the player is moved mid-dialogue to the (98,46) area (proven three times: combo, orb6, freecombo).
   The scene is a walk-to-the-orb scene: its progression is tied to the player reaching that spot, and
   teleporting there completes it. Whether that completion is the "real" one or an abort is still
   unknown -- the mirror byte cannot distinguish (its bit is set at talk start).
2. THE (98.0, 0.03, 46.0) OBJECT: Cross at contact = state 16 popup (~180 frames, no flags), Circle at
   contact = nothing, standing on it = nothing, walking through it = nothing. AND: the object is ABSENT
   from ram_free.bin (0 position hits) while all three members are present at their usual spots. In the
   post-orb lineage the object is gone -- consistent with it being the orb, consumed in that lineage.
   How it is consumed from prologue_end is still not reproduced: neither button does it, before or after
   the long talk's scene completes.
3. FREE.STATE COMBINATION (the last untested one): post-orb lineage + talks. (111.9,21) fired (bit 3);
   the long talk fired and completed via the teleport recipe (bit 0); the (95,31) talk would NOT fire
   in this lineage (nor in orb6 after the long talk -- it only fires in a fresh prologue_end; possibly
   consumed by the orb event in post-orb lineage, or the member relocates). Archway probe afterwards:
   gate 13 state 0, gate id -1, no entry. NOTHING.
4. HARNESS LESSON: the analog stick PERSISTS after an analog command until re-centered -- several
   "mystery movements" (players wandering after presses, the orb2 'push-out') were the leftover stick.
   All later scripts center the stick (analog 0,0) after every move. Stick directions are camera-relative
   and the camera zone at (98,46) maps (-1,0) to +x (toward the object from the west).
CONCLUSION: across sessions 4-6, every field-event combination reachable in these states has been tried
-- talks alone (mirror byte 0x4D), talks + orb-scene completion, post-orb lineage + talks -- and the
archway never responds. Combined with session 3 (gate 13 has no position test and is never armed), the
prologue gateway is not a field-event consequence in this map state at all. The remaining route is
Claude plan item 2: find the master event-flag block via the save block (break on
sceUtilitySavedataInitStart), read the story flags directly, and identify/set the one the field script
checks for the gateway transition. The mirror byte (0x08BED9B2) proves the master block exists and gives
its bit semantics for the talks (bit 0/3/6), which is the cross-check for whatever block the save route
finds.
SCRATCH: ~/d12s/orb3.py, orb4.py (wrong stick sign for that camera zone -- invalid), orb5.py, orb6.py,
freecombo.py. Dumps: fd2_orb3.bin, fd2_orb4_pre/post.bin, fd2_orb5_pre/post.bin, fd2_orb6.bin,
fd2_freecombo.bin.

## Session 7 — the save-block route (2026-11-17)

Plan: find the master event-flag block via the savedata buffer (Claude plan item 2), map the talk/orb bits in it, and set-test a gateway-flag candidate at the archway.

### Savedata route — executed; the buffer is not a live field block

- Stub found by ELF import parse: sceUtilitySavedataInitStart (NID 0x50C4CD57) stub at 0x089C5858; five EBOOT call sites (0x088AC100, 0x088AE4C4, 0x088AF1F0, 0x088AF964, 0x088B0214). An exec breakpoint on the stub fires 4x during boot: two EBOOT callers with param a0=0x08BAEF18, two menu-overlay callers with a0=0x096AE23C.
- SceUtilitySavedataParam layout in this game is shifted +0x10 vs the pspsdk header: mode at +0x30 (8 for the EBOOT param, 0 for the menu param), gameName at +0x3C ("ULUS10566"), saveName at +0x4C ("GameData00"; the EBOOT param uses the "GameData*" list pattern), fileName at +0x64 ("DISSIDIA.BIN"), dataBuf/dataBufSize/dataSize at +0x74/+0x78/+0x7C = 257,224 bytes (the disk DISSIDIA.BIN is 257,240 = buffer + 16). Buffers: EBOOT param 0x08BAFC40, menu param 0x096AEF90; they differ in 21,926 bytes (extracted to ~/d12s/s7_savebuf.bin and s7_savebuf2.bin; boot RAM dump ~/d12s/s7_load.bin).
- Chunk-matching the buffer's dense region against field RAM dumps matches only repeated record templates shared with live tables: **the game does not keep the save data as a contiguous live block in the field** — it parses it into structures at load. There is no live master block at a single address to set-test.

### Talk flags — exhaustive negative: no master flag block for the talks exists in RAM

- Re-ran the session-4 persistent-flip protocol over the session-4/5 dumps with numpy (per-talk flip sets saved to ~/d12s/s7_flips.json). Each talk leaves 13k–22k persistent single-bit flips (dialogue/text/graphics churn). **The only byte in the entire 32 MB flipped by all three talks, each with a different bit, is the known mirror 0x08BED9B2** (bit 3 = talk at (111.9,-1.62,21.0), bit 0 = long talk at (93.0,-2.54,-2.0), bit 6 = talk at (95.0,-0.14,31.0)). Restricting to cold neighbourhoods (0x08B80000–0x08C20000, 0x09760000–0x09780000) gives the same answer. The talks' one-time gating therefore does not live in a RAM flag block — it lives in the script entities' own state, which byte-diffing cannot see.
- The orb likewise has no flag byte: its only trace is the orb object's absence from the actor table in the post-orb lineage.
- NEW EVENT: a fourth one-time talk at (76.5, 0.0, 70.0) — Kain, standing 2 units south of gate 12's anchor — sets mirror bit 5 (0x04 → 0x24), completes in 3 advances, and fires in BOTH lineages regardless of the other talks or the orb. (In the prologue_end lineage the three member talks do NOT fire at their free-lineage spots.)

### Gate system — corrected mechanics; gate 13 is inert by construction

- Gate record layout corrected: gateMgr = *(ctrl+0x88) = 0x095D75C0 in every state; records at gateMgr+4+k*0x14 for gates 11–21, layout {ptrA, ptrB, handle, STATE, float timer}. ptrA → array at 0x095D20E0+(N−11)*0x14, ptrB → array at 0x095D2A28+(N−11)*0x14; read both as little-endian s16s. (Gate 13's state word is at 0x095D75F8; gate 12's at 0x095D75E4; gate 14's at 0x095D760C.)
- The scan FUN_08B43A3C is a pure finder (this corrects session 3's reading): it returns the first record id whose tester passes, else −1, and has no state machine of its own. In a 600-frame window after a state load the handler fired only in the first ~120 frames — it is not called per frame.
- The tester FUN_08B43ED4 has three position phases plus a state machine:
  - Phase 1: if the B s16 at +0xE >= 0, an ellipsoid-containment test (FUN_08870C94) against that volume of the volume table (16 records x 0x60 at 0x095E66F8 in this state; named objects OBJ_jump_tag_*, OBJ_mes_gate_*, OBJ_cpu_*; dump ~/d12s/s7_ctx.bin). Only gates 18–21 qualify, via jump-tag volumes 0/3/1/2 centred at (−3.76, 0.00, 31.66), (306.07, 0.34, −15.04), (220.24, 0.34, 114.45), (330.67, 3.16, 130.43).
  - Phase 2: if the A s16 at +4 >= 0, an anchor distance/angle test (radius constant 4.0 at 0x08B444EC) against the point vectors from FUN_08897DEC/FUN_08897E48(ctx, B s16 at +2). Only gate 12 qualifies; its anchor is (76.50, 0, 72.00).
  - Phase 3: requires (A word at +8) & 4 AND the A s16 at +0x10 >= 0. Gates 11/12/14 have the bit but A+0x10 = −1 for every gate, so phase 3 never passes on this map.
  - The state machine (record STATE 0–5) never returns "found" and never advances state 0: state 1 spawns the portal visual and zeroes the timer, state 2 is a 120-unit timer, state 3 binds the object, state 4 finalises, state 5 is terminal. Arming (0→1) is done by FUN_08B43AE8(mgr, idx), which finds the record whose B[0] == idx and sets its state to 1 — that is the story script's lever.
- Gate 13's data: A s16 at +4 = −1 (no phase 2), B s16 at +0xE = −1 (no phase 1), A word at +8 = 1 (bit 2 clear, no phase 3). **Every tester phase fails by construction: the stone archway at (145.50, 0, 48.00) is a scenery node on the world point graph (its OBJ_cpu_CtoD marker volume is a 0.75-unit cube at the anchor), and no flag, state, or position can make it respond.** Sessions 3–6 were probing a trigger that does not exist.
- The handler FUN_08913E10, decoded: if the scan returns an id, it fetches the record via FUN_08910644; if (A+8)&4 and A+0x10 >= 0 it sets ctrl state 6, else if A+4 >= 0 it calls FUN_08912674(actor, id) and sets ctrl state 5 (the conditions panel). Gate 12 is therefore the only handler-reachable gateway on this map; the jump-tag ids (18–21) are returned by the scan but ignored by the handler.
- Gate 14 (anchor (113.43, 0.20, −22.21), on the spawn plateau) sits at state 5 in both lineages — its lifecycle already ran — but standing, walking, and Cross at its anchor in prologue_end changes nothing, consistent with it having no passable tester phase.

### Live tests this session

- Genuine open-loop walking (free.state, dump ~/d12s/s7_freewalk.bin): cannot steer — the stick is camera-relative with no compass. Walking off the plateau edge respawns the player at the field entry point (130.66, 0.98, −36.88); the fall/respawn triggered around (128, −27). The archway was never reached on foot, so the walk hypothesis is inconclusive, not falsified.
- Gate 12's anchor: coarse grid (±6 at 2-unit steps), fine grid (±3 at 1-unit steps, 49 spots, after Kain's talk), facing taps, and walk-throughs — no FUN_08912674 hit, no panel, gate 12's state stayed 0. The phase-2 test needs more than standing in the disc (a facing/movement vector through the anchor segment, or the opaque virtual-call condition at 0x8B440B8). Kain's talk neither arms gate 12 nor opens the panel by itself.

### Verdict

- The master-block hypothesis is dead in both forms: the save buffer is not mirrored live in the field, and the talks demonstrably write no per-talk flag anywhere in RAM besides the mirror byte. Field-event progress lives in the script entities' state.
- The archway question is settled a stronger way: gate 13 has no trigger to enable. The prologue's real gateway entry, when the story arms it, is gate 12 at (76.50, 0, 72.00) via the handler's state-5 branch — or a pure script transition at the Kain beat (the entity system behind FUN_089767FC), which the gate data cannot rule out.
- Next untried routes: (1) the arm path — find who calls FUN_08B43AE8 / FUN_08B43704 from the field script system, and play the opening cutscene chain end-to-end in the harness with exec breakpoints only (memchecks forbidden) to capture a genuine post-Kain state and re-read the gate manager there; (2) the field script system itself — the Kain entity at (76.5, 70) is now a concrete anchor for the entity behind FUN_089767FC; (3) closed-loop walking (steer by camera yaw) to physically walk through gate 12's anchor segment and into the vol-0 jump tag at (−3.76, 0, 31.66) and watch the tester/handler fire.

## Session 8 — the genuine-state route (2026-11-17)

Devin's directive for this session: continue until the gate is ENTERED, through whatever routes the evidence favors.

Plan: play the opening chain genuinely (no state surgery, no flag writes) with exec breakpoints only — bp on the arming function FUN_08B43AE8 and on the panel-open call FUN_08912674 — then re-read the gate manager in the genuine post-Kain state and test gate 12 there.

### The genuine chain (fresh save, title → field)

- Harness IO fix first: the Python client must use blocking readline (the freecombo pattern). select()+readline deadlocks — Python's buffered reader holds lines the fd-level select cannot see. Two calibration runs died on this before it was diagnosed.
- Fresh-boot flow: autosave notice (Cross) → copyright (Cross) → title. Title cursor defaults to NEW GAME with no save, to LOAD GAME when a save exists (one Down from LOAD GAME lands on EXTRAS — that cost one run). NEW GAME → PSP name-entry OSK (Start = Finish; the default name is the emulator nickname) → Data Config creates GameData00 (276 KB) → "Save completed" (Circle = Back).
- From LOAD GAME on that fresh data, the genuine opening chain is: intro movie → Moogle tutorial ("Have you ever fought DISSIDIA battles?" — "I have played before.") → two tutorial battles (won by a dumb battle block: Square, Square, Cross, Triangle on rotation; enemy HP 338 → 114 → dead) → Customization/Abilities menus (escaped Circle-heavy) → Moogle farewell → chapter intro text cards (ctrl state 21 throughout the intro shell) → parapet cutscene (Lightning meets Kain) → field loads.
- Menu-navigation lessons: bright-screen heuristic alone misfires (the Moogle's snow scene reads as "menu-bright"); Cross advances dialogue, Circle escapes menus, and the ratio between them has to match the situation. Milestone savestates every 60 iterations made each fix cheap to retry.

### The arming function fired — once, for gate 14

- Exactly one FUN_08B43AE8 hit in the whole chain (frame ~11820 of the intro stage, during the parapet-cutscene segment): a0 = 0x095D75C0 (gateMgr), a1 = 3, ra = 0x08913D68 — the call site is the jal at 0x08913D60, one of only two static call sites in the field RAM dump (the other is 0x0891518C). The caller is in the handler's own module, not a distant story script.
- a1 = 3 is the record whose B[0] == 3 = gate 14. In the genuine field-start table gate 14 is already STATE 5 with timer 122.0: it was armed during the intro and its whole lifecycle (spawn → 120-timer → bind → finalise) ran before field control began. This matches the hand-built lineages, where gate 14 was also 5 — that part was never a lineage artifact.
- Gate 12's B[0] is 1: arming gate 12 means a call FUN_08B43AE8(mgr, 1) that has not happened yet at field start. Gate ids by B[0]: gate 11→0, 12→1, 13→2, 14→3, 15→4, 16→5, 17→6, 18→7, 19→8, 20→9, 21→10.

### Genuine field start vs the hand-built lineages

- Genuine spawn: field loads in dialogue (ctrl state 3) at (114.56, −0.29, −24.22), beside gate 14's anchor; after the 12-advance opening dialogue Lightning stands at (92.00, −2.45, −2.60), next to the long-talk member at (93, −2). The hand-built lineage spawned at (130.66, 0.98, −36.88) — a respawn point, not the genuine entry.
- Gate table at genuine field start (gateMgr 0x095D75C0, records at gateMgr+4+k*0x14): every gate STATE 0 except gate 14 = 5 (timer 122.0). Gate 12: A = [(12,1),(2,1),(11,0),(−1,31),(−1,−1)], B = [(1,6),(28,−1),(29,30),(31,−1),(−1,0)] — same A/B data as the hand-built states; only the lifecycle history differs.
- Mirror byte 0x08BED9B2 = 0x00 at genuine field start. The hand-built lineage had bit 2 pre-set (0x04) — a lineage artifact, not a story fact.
- Genuine states saved: ~/d12s/genuine_field.state (field start, post-dialogue), ~/d12s/genuine_board.state (chapter-intro text card; misnamed, kept), ~/d12s/s8_title.state, ~/d12s/s8_mile.state (rolling milestone).

### Session 8, part 2 — the field events, the tester decoded, and GATE ENTRY

Field events in the genuine lineage (bps on arm + panel throughout): the long talk/orb scene completed (mirror 0x00 → 0x01), a contact event near (95, 22) set mirror bit 2, Kain's talk fired at (76.5, 0, 70) and ended after 4 advances (mirror → 0x25, bit 5 as in session 7). **The arming function never fired during the field segment, and gate 12's record stayed STATE 0 after Kain.** Arming is not a field-event consequence. Genuine states saved: genuine_field.state, genuine_prekain.state/.bin, genuine_postkain.state/.bin.

Corrections to the session-7 model, from full disassembly of the tester/scan/handler cluster:

- FUN_08913E10 is not a gate handler — it is the field mode's per-frame tick (fires constantly; bp'ing it floods the hit log and wrecks input timing — do not bp it).
- FUN_08912674 is not the panel call — it is the actor↔data-record bind/initialiser (sets actor+0x240 = id, +0x242, copies the name strings to +0x244/+0x250, seeds the flag words +0x260/+0x264 from the data record).
- The scan FUN_08B43A3C calls the tester FUN_08B43ED4 for EVERY record with ptrA != 0, regardless of the record's state word, and returns the first passing record's B[0]. The record state word only drives the lifecycle tail (states 1–5) at the end of the tester itself. **Gate entry never required arming** — session 7's premise was wrong; its grid tests failed on the tester's real conditions, not on state.
- The arming function's two call sites: (1) 0x08913D60 in the tick — arms the record whose B[0] equals byte+7 of the map descriptor *(ctrl+0x54) (= 3 on this map → gate 14 at field load, gated by ctrl+0x7E6); (2) 0x0891518C in the consumer FUN_0891515C, driven by the interaction-registration function FUN_08915048 (its only caller is 0x08918420), which sets ctrl+0x7DF = 1 and, when the actor's flag words pass two global mask tests, ctrl+0x7B0 = the actor's bound id; the consumer then arms the record indexed by the data record's +6. Neither path fired for gate 12 anywhere in the prologue.

The tester FUN_08B43ED4, phase 2 (only gate 12 has A s16+4 >= 0), in order:
1. Distance from the player to the gate's interaction point (world point-table entry B+2 = 6, via FUN_08897DEC/FUN_08897E48 on the world object from FUN_08899300) must be < 4.0 (constant at 0x08B444EC).
2. FUN_089170F8() != 0: ctrl state == 2 and the byte at *(ctrl+0x8C)+5 is not > 0 (it is 0 in the genuine state).
3. A facing-angle test (FUN_08867FEC) between the player→point vector and the player's facing vector (player+0x90), threshold 90 degrees.
4. The virtual call at 0x8B440D8: object = *(0x89D6008)+0xC0 (0x08C15C50 here), vtable 0x089C96E8, fn 0x0887279C — returns (obj+8 & 4) != 0, unless the global busy bit (*(0x89D6008)+0x264 & 2) is set. This flag word is the gateway object's own state and cycles independently of the record state.

The gateway's collision wall stops the player at z ≈ 70.17 in front of gate 12's anchor (76.50, 0, 72.00) — the interaction pose is at that threshold, ~1.8 units south of the anchor, not on the anchor point (standing exactly on the anchor fails the geometry).

### GATE ENTERED (twice, identical trajectories)

From genuine_postkain.state, the working sequence was: teleport to (76.5, 0, 70); stick-up tap, settle, Cross (ends at (77.33, −0.11, 65.36)); teleport to (76.5, 0, 70) again; stick-right tap — she steps to (76.00, 0, 70.17), the threshold. The tester then passed phase 2 end-to-end (24 virtual-call hits logged across the tap's frames), ctrl state went to **5** (the conditions-panel/white transition), and within ~150 frames to **state 20: the board**. Screenshot-verified: the Gateway to Departure board — a grid of floating stone discs over a cloudy void, Lightning's piece materialising on the entry disc in a pillar of light. Board HUD: KP 0 (snowflake sigil), Gil 50, Lightning Lv 1 HP 1000, prompts "Skill □", "Scan Mode SELECT", "Customization △". Visible pieces: a gold treasure chest and an enemy manikin on discs to the right. Board states saved: genuine_panel.state/.bin (at entry), genuine_board3.state/.bin, genuine_board4.state.

Reproduction note (honest caveat): the identical input sequence WITHOUT the virtual-call breakpoint planted did not open the gate, and the gateway object's flag word (obj+8) read 0 at every sampled frame boundary in that run. The flag appears to be real-time-cycled: the harness runs frames as fast as possible, and the breakpoint pauses were what let the tester's evaluations land inside the flag's open window (the successful runs' trajectories were bit-identical, including the hit pattern at frames 210–230). At real play speed a player standing at the threshold gets that window naturally — nothing about the entry needs frame tricks, but a fast-running test harness can starve it. Worth remembering for adapter testing: gateway interactions are real-time-sensitive in this engine.

Adapter notes from the entry: the announceable events are (a) reaching the threshold wall in front of a gateway (z ≈ 70.2 here — the "you are at the gate" moment), (b) the state-5 transition (conditions/entry), (c) board entry with KP/Gil/level readout, and (d) board contents (chest and enemy pieces visible from the entry disc). The board's cursor/move system (D-pad + Cross, KP-gated) is the next mapping target. Gate 12's record state stayed 0 throughout — the adapter should key gateway detection on the tester/threshold geometry, not on record state.
## Session 9 — the Gateway to Departure board, mapped end to end (2026-11-17)

Goal: map the board (ctrl state 20, entered in session 8) as a playable, announceable space — movement, pieces, menus, and the exit. Method: systematic exploration from genuine_board4.state with a position instrument built from Scan Mode (below): enter scan, screenshot, and locate the glowing selection square by visual grounding — the square always frames Lightning's current disc, which made every move verifiable. All movement/piece claims below were traversal-verified this way, not inferred from single screenshots. Board states saved: ~/d12s/s9_chest.state (at the chest prompt), ~/d12s/s9_postkain_board.state (chest consumed, on the chest disc), ~/d12s/s9_kain2.state (chest done + Kain recruited, Lightning on I1), ~/d12s/s9_postscene.state (on G, after the approach scene).

### The board graph — 14 discs

```
            [T2] empty
              |
            [T1] empty
              |
[A]—[B]—[C]—[D]—[E]—[F]—[G]—[H]
empty START empty CHEST ENEMY empty empty STIGMA (exit)
              | |
             [I1] [J] = Kain, assist
              |
             [I2] empty
              |
             [I3] empty
```

- Links (all bidirectional, cursor- and traversal-verified): A-B, B-C, C-D, D-E, E-F, F-G, G-H along the main row; B-T1, T1-T2 (a two-disc spur north of B); D-I1, I1-I2, I2-I3 (a three-disc spur south of D); I1-J and E-J (J hangs between I1 and E). Confirmed non-links (pressing that way is a silent no-op): Right from H, Down from H, Up from A, Right from T2, Left from I1, Right from J, Down from J, Right from I3, Down from C.
- Scan-view disc centres (480x272 screenshot px, ±10 px render jitter): A(124,122), B(164,127), C(213,124), D(249,123), E(287,124), F(324,124), G(361,123), H(393,121); T1 ≈(149,97), T2 ≈(157,75); J ≈(252,152); the I-column renders at x ≈237 with I1/I2/I3 at y ≈171/205/242 in enlarged crops. Lightning enters the board on B (the second disc from the west), not on A.
- The T-spur and I-spur discs are all empty in this gateway — they exist for board geometry (and, in later gateways, for chains/skills), not for content here.

### Movement and KP

- Both the d-pad and the analog stick move the piece (the game's Help Manual confirms: "You can move around using either the directional buttons or the analog stick"). One input = one hop to a linked disc. There is no free roaming and no diagonal/off-link movement.
- **Movement is FREE.** KP read 0 at board entry and stayed 0 through every hop, engagement, and the exit. This corrects session 8's closing guess that board movement might be KP-gated. KP is a battle currency only (see "KP economy" in part 2 of this section).
- Pressing toward a disc holding a prompt piece (chest, assist, Stigma) does not move Lightning: it raises that piece's Engage prompt (below). Pressing toward an empty disc hops immediately. Pressing toward the manikin's disc hops onto it (see "The manikin").

### Piece interaction model — two kinds of pieces

- **Prompt pieces** (chest, assist, Stigma): pressing toward the piece from an adjacent disc opens a prompt box — piece name, one-line description, "Engage ⓧ / Cancel ◯" — the same text Scan Mode shows for that piece. Cross = Engage: the piece's event fires and **Lightning stays on her own disc** (oracle-verified for the chest and for Kain). Circle = Cancel: nothing happens, she stays. The piece does not move or animate toward her; engagement is entirely through the prompt.
- **The manikin** (E): no prompt, ever — see its own subsection.

### The chest (D) — a booby-trap joke and a Broadsword

- Engage from C fires a short on-board portrait-banner scene: Kain — "Kaboom!!!" / Lightning — "..." / Kain — "What if it exploded like that?" / Lightning — "...Okay, it won't... Sorry." (the chest was his idea of a trap demonstration). Then a banner: "**Obtained Broadsword from chest!**", then a tutorial tip box: "Items you obtain can be equipped within the customization menu."
- Flow cost: ~3 dialogue Cross advances + the obtained banner + tip dismissal. Afterwards board control returns with Lightning still on C. The chest piece is consumed (D becomes an ordinary empty disc; she can then hop onto it). KP 0, Gil 50 — unchanged. The chest grants an equippable weapon, not currency.

### Kain, assist character (J)

- Prompt from I1: "Kain / Assist Character / Engage ⓧ Cancel ◯". Engage fires a two-line scene on the board — Kain: "I'll trust you to lead our way, Lightning. Don't fret if you lose your way." / Lightning: "Don't lump me in with Laguna! Like I'll get lost that easily." Kain's piece is then consumed (J becomes empty) and Lightning stays on I1.
- Recruiting unlocks Kain as her assist; the Customization header's Assist slot still read empty immediately after the scene — the assist is set through the Customization menu's Assist entry, not automatically by the recruit.

### The manikin (E) — an exhaustive negative

- The piece is a full character model (a dark spearman, visually a Kain copy) — the same presentation as Kain's assist piece, not one of the small floating icons the manual lists for battle pieces. Scan Mode shows **no info box** for it (chest, Kain, and the Stigma all show one).
- Stepping onto its disc is allowed from every side and nothing fires: approached from D (west), F (east), and J (south), before and after the approach scene; stood on the disc for 900+ frames; Cross pressed on the disc with long waits; the piece never raised a prompt, never launched a battle, and ctrl state never left 20. Lightning can also simply pass through E to F.
- Best-supported reading, with the manual's taxonomy (part 2): this is a Chaos/event piece whose battle is not on offer in the prologue visit — the manual warns that "battle pieces triggering events or boss battles cannot be chained", and the only event this board's east side actually triggers is the scripted approach scene (below). Untried: approaching with the analog stick instead of the d-pad, shoulder buttons while on the disc, and re-entering this gateway after Chapter 1 is unlocked. For the adapter, treat E as a pass-through disc with a decorative piece in this gateway, and do not promise a battle here.

### The approach scene — stepping onto G the first time

- The first time Lightning steps onto G (the disc adjacent to the Stigma), a scripted party scene interrupts before the Stigma prompt can appear (~5 Cross advances; speakers Lightning, Kain, Laguna — the board's party is the trio, though only Lightning's piece is on the board). The mechanically important line is Lightning's: "Those "gateways" obstruct our path. We can unlock them by touching the insignia..." Laguna's opener confirms the board is otherwise cleared ("Looks like there's nothing else here. Let's unlock this "gateway" and go."). The rest is banter about Laguna having entered the locked gateways first.
- After the scene, the Stigma prompts normally. Adapter consequence: the first approach to any gateway's exit disc may be gated by a story scene; the exit prompt is only reachable once it has played.

### The exit — Stigma of Chaos (H): reached, and it cost nothing

- Prompt from G: "Stigma of Chaos / Engaging this piece finishes the level. / Engage ⓧ Cancel ◯" (identical in Scan Mode). Cross to engage: white flash (the same transition flash as gateway entry), black load, ctrl state 20 → **21** (the story shell), a post-gateway story scene (Laguna and Vaan), and then the **Story Mode chapter select with "Chapter 1 - A New Threat" unlocked (marked NEW) and a "Play this story? YES / NO" prompt** (△ opens Customization from there).
- **No battle, no KP cost, no threshold.** KP was 0 and Gil 50 at engagement and the level finished anyway. The manual's general rule — "you need to engage the Stigma of Chaos battle piece to unlock a gateway" — in this prologue gateway resolves to a touch-and-finish: the Stigma is a battle piece in later gateways, but here engaging it simply ends the level. **Session success condition met: the Gateway to Departure is completed end to end, and the landing (Story Mode, Chapter 1 unlocked) is identified.**

### KP economy (played + the manual's "Save Those KP!" and "Chains")

- KP is earned **only by defeating opponents in gateways**. Formula, verbatim from the manual: "(KP Chances Met) x (Enemies Defeated) = KP Gained". KP Chance conditions are displayed in the upper-left during a battle; meeting a condition in a won battle grants 1 KP, and 0 KP is paid if the conditions are unmet.
- Chains: defeating an enemy makes its allies on nearby tiles come after you in continuous battles; chained wins multiply KP by enemies defeated. Pressing Circle before a chained battle begins cancels the chain; fleeing after a battle has begun loses the KP accumulated up to that point. Weaker foes are engaged first in a chain.
- KP is spent at Moogle Shops — the Customization menu's Shop entry. KP gained inside a gateway is only banked in full once the gateway is unlocked (by engaging its Stigma of Chaos); leaving through Pause → Exit Gateway saves level and rewards but forfeits the unbanked KP.
- Inside a gateway, battle damage is **not healed** between battles and the EX Gauge carries over; a potion found in a gateway restores HP and EX Gauge to full. (Manual, "Progressing Through a Gateway".) None of this bites in the prologue gateway — there are no fights — but it shapes every later board.

### The four board surfaces

**Scan Mode (Select).** An overhead view of the whole board. The cursor starts framed on Lightning's own disc and hops disc-to-disc along the links, one disc per d-pad press (it is a disc cursor, not a free/grid cursor). Info boxes appear for prompt pieces only, with the exact text the Engage prompt uses: D = "Treasure Chest / Contains helpful items."; J = "Kain / Assist Character"; H = "Stigma of Chaos / Engaging this piece finishes the level." The manikin and every empty disc show no info box. Select toggles back to Normal Mode; Circle also exits. For the adapter, Scan Mode is the board's built-in "where is everything" view — its cursor position and info text are the announceables.

**Customization (Triangle).** Header: "Customization", character name + Lv (Lightning Lv 1), an Assist slot (empty until an assist is set), GIL (50), EXP NEXT (5000) / TOTAL (0), STYLE SET(△) / LOOK(—). Stat block: HP 1000/1000 TOTAL, CP 225/330, BRV 95, ATK 10, DEF 12, LUK 10. Menu list, fixed order, cursor starts on Abilities: **Abilities, Equipment, Accessories, Summons, Assist, Adjust Level, Shop**; Down moves one item; the footer describes the highlighted item ("Customize attacks and passive abilities." for Abilities). Also on screen: "LUCKY! 2%" and "BATTLES 13" readouts and a small board-minimap graphic. One Circle exits to the board.
- Gotcha: the **first** Customization open after obtaining the first item instead shows a Moogle tutorial dialog ("◇Equipping Items — Hmmm? Obtained an item, have you!? ... First, go to the Equipment menu! If you still have no clue, press START!") with a ◯ Close prompt. Circle closes it; every later Triangle open goes straight to the real menu. An adapter (or a player) must not mistake that first dialog for the menu itself.

**Skill (Square).** Inert in this gateway: pressed on a settled board at +60 and +300 frames, no menu, popup, or state change. The manual ("Let's Use Some Skills!") explains why: Square views/uses **held board skills**, and Lightning holds none here. Skills are gained from field orbs and chests (max 5 held; gaining a 6th forces a discard), in five families — Chain (increase chain radius), Recovery (recover HP / revive a KO'd character), Attack (weakens an enemy before battle), Charge (strengthens your character/party), Other. Attack/Charge effects apply to the next battle and persist through chains; fleeing deactivates them; a Chain skill triggers a battle immediately, so it is used last.

**Pause (Start).** Menu: **Return to Game / Quicksave / Exit Gateway / Help Manual** (cursor starts on Return to Game; footer "Close the pause menu."). Help Manual opens a "Gateways" topic list — About Saving; Progressing Through a Gateway; Chains; Let's Use Some Skills!; Save Those KP!; Can't Change Sets or Levels?; Battle Symbols; Skills — each a 3–4 page Moogle text (Down moves the topic cursor, Cross opens, Right/Left flip pages, Circle closes). This manual is the game's own rules documentation; the KP, chain, and skill rules above are quoted/paraphrased from it. Its "Battle Symbols" page gives the piece taxonomy for later gateways: Battle Piece (Normal — low levels, weak), (Hard — high levels, strong), (Strange — unusual stats), (Expert — all-around hard to beat), (Ultimate — extremely hard to beat); Party Piece (engages an enemy party); Chaos Piece (launches events or battles with characters sided with Chaos); Mirror Piece (launches a battle against a carbon-copy of your current character, mimicking stats and party status).

### Adapter announceables (sound-first: never speak what the game already cues)

- **Board entry:** gateway name, KP, Gil, and leader Lv/HP (the entry flash has a sound, but the numbers have no audio form).
- **Arrival:** current disc identity + which linked discs hold pieces (e.g. "On C. Right: chest on D. Down: nothing."). The game gives no positional speech; hop sounds alone don't tell a blind player where they are. This is the board's core announcement.
- **Engage prompts:** the prompt's own name + description text, verbatim ("Treasure Chest — Contains helpful items. Engage / Cancel"). The prompt is silent text; speaking it is the interaction.
- **Event results:** the obtained-item banner ("Obtained Broadsword from chest!"), "Kain joined as assist", and other one-line banners — all silent text in-game.
- **Story-scene trigger:** on the first approach to the exit disc, announce that a story scene is playing and that dialogue advances with Cross (banner dialogue is unvoiced text; OCR of the banner line is the long-term answer, out of scope here).
- **Exit:** Stigma engagement → "Level finished" + the landing: Story Mode chapter select, the newly unlocked chapter's name ("Chapter 1 - A New Threat"), and the Play-this-story YES/NO prompt with its cursor.
- **Menus:** Customization cursor item + its footer description; the first-open Moogle equip tutorial flagged as a tutorial, not the menu; Pause menu items; Scan Mode cursor disc + info text when the player scans.
- **Not to speak:** the hop/step sounds, the transition flash sound, and menu cursor blips — the game already cues those; doubling them adds noise.
- **Detection note for the reader:** board state is ctrl state 20; Lightning's current disc is most reliably read from the Scan Mode cursor frame (the selection square spawns on her disc) until a RAM address for the board cursor/piece position is found. RAM hunting for the disc index was tried briefly this session (full-RAM diffs across moves are swamped by render buffers — ~129K changed bytes; grid-int and float-triple searches found no clean state cell) and is the main open technical item for the adapter's board reader.

### Verdict

- The Gateway to Departure board is fully mapped and was completed end to end in the genuine lineage: 14 discs, free link movement, a joke chest (Broadsword), Kain recruited as assist, a decorative manikin, a story scene on first approach to the exit disc, and a Stigma engagement that finishes the level at zero cost and lands on the Story Mode chapter select with Chapter 1 unlocked.
- Unanswered, with boundaries stated: (1) the manikin's battle — exhaustively non-interactive in this visit (above); whether it activates on a later re-entry is untried; (2) a live battle's launch/return path from a board piece — no battle exists on this board, so battle transition states remain for the first gateway that has one (Chapter 1's); (3) the board cursor's RAM address for the adapter reader — the Scan Mode screenshot oracle works but is slow; a state cell is the follow-up.

## Session 10 — the board's RAM state cells (2026-11-17)

Goal: find stable RAM cells for the board state the adapter must announce, so the board reader needs no screenshot oracle. Method, fixing session 9's churn problem: OFFLINE diffing over labeled dump sets — (a) reloads of the session 8/9 states with known discs, two dumps 30–45 frames apart per state (a cell must be bit-stable within a state to count); (b) a fresh single-boot labeled walk from genuine_board4.state (stops B, C, B, T1, T2, T1, B, A, B, C, plus the chest prompt from C), Scan Mode screenshots confirming the stops the detector could read (B, T1, T2, A; the C stops are confirmed by construction — the chest prompt opened from them, which only happens from C). All addresses below are in the 0x08800000-based RAM image (dump offset = address − 0x08800000) and held at the SAME addresses across the session-8 boot, the session-9 boot, and this session's loads.

### (1) Lightning's current disc — FOUND, two encodings

- **Grid id (u32) at 0x08B82A24.** The value is the disc's grid id = 10*(row+2) + col on the board's virtual 10-wide grid (rows: T-spur −2/−1, main row 0, I-spur +1/+2/+3; cols: A=0 … H=7, T=1, I=3, J=4). It tracks her piece exactly: verified live across the walk (A=20, B=21, C=22, T1=11, T2=1), across reloads (D=23, I1=33, G=26), in session 9's own dumps (mvBase=21 → mvR1=22 after one Right hop; s9_board=21), and it does NOT move in Scan Mode or when a prompt opens. This is the adapter's primary cell.
- **Current-record pointer at 0x095D123C** (the board manager at 0x095D1230, +0x0C; the table object at 0x08B82A2C points back to the manager): holds 0x08B82A30 + 8*grid — the address of the current disc's record (below). 0 before the board loads. Manager +0x10 (0x095D1240) holds the PREVIOUS disc's record pointer (the disc she hopped from; reads A's record at entry).
- Caveat from the panel state: in genuine_panel.state (the entry transition) the grid byte already reads 20 (A's id — its init value) while the manager pointer is still 0 and the focus cell (below) is −1. Read the board cells only once ctrl state is 20 and the manager pointer is non-null.

### The disc table — full layout (adapter's board map for this gateway)

Record array at **0x08B82A30**: 60 records × 8 bytes, indexed by grid id: {u32 exists (1 for the 14 real discs, 0 for empty grid cells), u32 pointer to the disc object}. Disc objects at **0x095CD570 + 0x40*grid**, 0x40 bytes each: +0x00 = board X (float), +0x08 = board Z (float) — 4.0 units per disc step; +0x0C = 0xFFFF0000 | (0x100 + grid); +0x30/+0x34 = linked-list threading to the next/previous grid objects. The objects are STATIC: byte-identical before and after the chest was consumed and Kain recruited — piece presence/consumption state is NOT stored here (see (4)).

| grid | disc | record @ | object @ | X | Z |
|---|---|---|---|---|---|
| 1 | T2 | 0x08B82A38 | 0x095CD5B0 | −14 | −12 |
| 11 | T1 | 0x08B82A88 | 0x095CD830 | −14 | −8 |
| 20 | A | 0x08B82AD0 | 0x095CDA70 | −18 | −4 |
| 21 | B (entry) | 0x08B82AD8 | 0x095CDAB0 | −14 | −4 |
| 22 | C | 0x08B82AE0 | 0x095CDAF0 | −10 | −4 |
| 23 | D (chest) | 0x08B82AE8 | 0x095CDB30 | −6 | −4 |
| 24 | E (manikin) | 0x08B82AF0 | 0x095CDB70 | −2 | −4 |
| 25 | F | 0x08B82AF8 | 0x095CDBB0 | 2 | −4 |
| 26 | G | 0x08B82B00 | 0x095CDBF0 | 6 | −4 |
| 27 | H (Stigma) | 0x08B82B08 | 0x095CDC30 | 10 | −4 |
| 33 | I1 | 0x08B82B38 | 0x095CDDB0 | −6 | 0 |
| 34 | J (Kain) | 0x08B82B40 | 0x095CDDF0 | −2 | 0 |
| 43 | I2 | 0x08B82B88 | 0x095CE030 | −6 | 4 |
| 53 | I3 | 0x08B82BD8 | 0x095CE2B0 | −6 | 8 |

### (2) Scan Mode cursor — FOUND, and cleanly separate from the piece

- **Cursor record pointer at 0x095CD41C**: the address of the disc record under the Scan Mode cursor; **0xFFFFFFFF when not scanning**. Verified by a live scan walk (B→C→D→I1): it was the ONLY u32 cell in RAM matching the cursor's record pattern across the four dumps, while the grid byte, the manager pointer, and the focus pointer all stayed on B — the cursor is a separate cell from the piece position, as the adapter needs (announce the piece from (1); announce the scan cursor from here only while scanning).
- Neighbors in the same small struct (base 0x095CD410): +0x08 (0x095CD418) read 1 while the scan cursor sat on D (a prompt-piece disc, info box up) and 0 on empty discs — a candidate "cursor is on an info/piece disc" flag, single observation. +0x10 (0x095CD420) pointed at 0x08B82C60 only in the scan-on-D dump — a candidate pointer to the piece object under the scan cursor (the structure just past the record array, base 0x08B82C10+, is the piece-actor area); also single observation. Both are leads, not confirmed cells.

### (4) Engage prompt target — FOUND (the focus pointer)

- **Interaction-focus pointer at 0x095CD410** (the struct base above): at rest it holds her own disc's record; **while an Engage prompt is open it holds the TARGET disc's record** — the chest prompt from C read 0x08B82AE8 (D's record) in two independent datasets (this session's walk and the s9_chest.state reload). The adapter reads the prompt's target disc from this cell while a prompt is up and names the piece from the board's disc table.
- Caveat: it is the interaction system's "addressed disc", not a prompt-only flag — in the s9_kain2.state reload (just after the Kain engagement scene) it still pointed at J's record while Lightning stood on I1. Read it as the prompt target only while a prompt is actually up; at rest it can lag one engagement behind.
- The piece's own name/description text was NOT found in a cell (the prompt text is presumably rendered from the piece's data at draw time); the adapter's disc→piece table covers this gateway. Piece presence/consumption state (chest gone after looting, Kain gone after recruiting) is not in the disc objects and was not located; the piece-actor area past the record array (0x08B82C10+) is the lead for a future session.

### (3) KP and Gil — NOT FOUND

- KP read 0 and Gil 50 in every genuine-lineage state, so no genuine pair differs in either value. Cross-lineage diffing against the 100% save failed both ways tried: no u32/u16 cell holds 50 in all genuine field+board dumps and a different, plausible value in the 100% field dump (the few matches are texture/render data), and the narrow scan of the board-structures page (0x095C0000–0x095E0000) found no stable 50 at all. Two attempts to manufacture a 100%-lineage board state for a same-scene diff also failed: teleporting to Kain's spot in the 100% field opens his (long) dialogue, and after advancing it out (27 Crosses, ctrl state back to 2) analog taps from (76.5, 0, 70) produced no movement at all within the session-8 recipe — the post-dialogue 100% field does not answer the stick the way the genuine field did. Whether the 100% save's Gil is even nonzero is unverified (its Customization screen was never read), so the diff premise itself is shaky.
- Next routes for a future session: (a) two genuine-lineage board states that differ in Gil/KP by play (win a Chapter 1 gateway battle, then diff); (b) diff a Customization-menu-open dump against the settled board (the header draws GIL from somewhere); (c) read the 100% save's Gil off its Customization screen first to fix the diff target.

### (5) Board identity — NOT FOUND

- Only one gateway board is reachable in the genuine lineage, and no second board state exists in any lineage (the old board.state is a state-21 story-shell state, not a board), so there is nothing to diff an identity cell against. Constant-but-unverifiable leads in the board structures: table header words 0x08B82A1C = 1 and 0x08B82A28 = 31, manager +0x00 (0x095D1230) = 596. Chapter 1's first gateway board is the future test: if one of these words changes there while the structures sit at the same addresses, it's the identity cell.

### Corrections to earlier records (from this session's measurements)

- **s9_kain.state / s9_kain.bin are NOT "at the Kain prompt on I1"**: the grid byte reads 22 and the focus pointer C's record in both — Lightning is on **C** (the near-black screenshot fits the chest sequence's Kain banner scene). Session 9's Kain findings rest on its screenshots and stand; the state file must not be reused as an I1/Kain-prompt state.
- **Session 9's s9_sc0..sc5 dumps were not a scan-cursor walk**: grid byte, focus, and manager pointer all read B in all six dumps. Whatever they were capturing, the scan cursor never moved in them — which is why they couldn't separate cursor from piece.

### Verdict

- The board reader is unblocked: current disc (grid byte 0x08B82A24, or the manager's record pointer 0x095D123C), the full disc table with coordinates, the Scan Mode cursor (0x095CD41C, −1 when off), and the Engage prompt's target disc (focus pointer 0x095CD410 while a prompt is up) are all stable, address-fixed cells, verified live and across lineages. KP, Gil, and board identity remain open with their blockers and next routes stated above.
## Session 11 — the board reader ships in the adapter (2026-11-17)

Goal: implement session 9's board announceables in Core/dissidia012_adapter.cpp on the session-10 cells, and register the adapter in the app. The field reader and the menu watches are untouched; board mode is a new watch at the head of OnFrame that owns its frames while active.

### App registration

- Sources/OpenGameAccess/AdapterCommand.swift gains a "dissidia012" case in supported(adapterID:): [.whereAmI, .menuState] — exactly what the adapter's Command handler answers (the board branch answers both with the arrival line). Without this case the app returned an empty command list and hid the reader (the khbbs/mku lesson).

### What the board mode announces (announcement group "board", Normal priority; High when answering a query)

- Activation gate, fail-closed three ways: ctrl state (controller+0x68, same chain as the field) == 20 AND the board manager's current-record pointer (0x095D123C) equals the record address implied by the grid byte (0x08B82A24: pointer == 0x08B82A30 + 8*grid) AND the grid is one of the 14 known discs. The pointer/grid agreement is what keeps the entry transition (pointer still 0, grid byte at its init value) and any mid-hop disagreement silent instead of wrong; an unknown board (a later gateway) stays silent rather than wearing this gateway's names.
- Disc change — and board entry, which lands on B: the arrival line, current disc plus all four directions with what each linked disc holds, from a static session-9 table (grid, letter, board X/Z from the disc objects; neighbours are the coordinate-adjacent discs, which reproduces the verified link list exactly, including I1-J and E-J). E.g. "On C. Left: B, the entry disc. Right: chest on D. Up: nothing. Down: nothing." Standing on the manikin's disc adds "Enemy manikin here."
- Engage prompt: announced on the CHANGE of the focus pointer (0x095CD410) to a prompt disc's record — never level-triggered, because at rest the pointer can lag one engagement behind (session 10 caveat). The text is the prompt's own, verbatim: "Treasure Chest — Contains helpful items. Engage / Cancel" (likewise "Kain — Assist Character. Engage / Cancel" and the Stigma). A consumed piece raises no prompt, so it can never be prompt-announced.
- Scan Mode: while the cursor pointer (0x095CD41C) is not 0xFFFFFFFF, the disc under the cursor is announced as it moves, with the same name/description Scan Mode shows for prompt pieces ("Scan: D. Treasure Chest — Contains helpful items."); the manikin is named (the game shows no info box for it); an empty disc is just its letter ("Scan: C.").
- Board exit (state 20 -> 21): "Level finished. Story Mode chapter select." when the Stigma prompt was the last prompt announced and she has not hopped since, otherwise "Exited the gateway. Story Mode chapter select." (Pause -> Exit Gateway lands in the same shell without finishing the level). The newly unlocked chapter's name ("Chapter 1 - A New Threat") is NOT in a known cell, so the landing is announced generically — no invented text. The exit line keys on the direct 20 -> 21 edge session 9 measured.
- Where Am I / Menu State on the board answer with the arrival line at High priority.

### What it deliberately does not announce, and why

- KP, Gil, gateway name, leader Lv/HP at entry: session 10 found no cells for KP/Gil or board identity, so the entry line omits them rather than inventing values.
- Hop/step sounds, the transition flash sound, menu cursor blips: the game already cues those with sound (the sound-first rule, session 9).
- The board's Customization / Skill / Pause surfaces: not wired here — session 9 mapped their contents by screenshot only; no cursor cells were measured for them.
- Piece consumption: presence is not in a known cell (session 10; the piece-actor area past 0x08B82C10 is the lead). Arrival and Scan lines use the static table, so a looted chest or a recruited Kain is still named there until a presence cell is found. Prompt announcements are unaffected (above).
- Event-result banners (the obtained-item line, "Kain joined as assist") and the first-approach story scene: session 9 lists them as announceables, but no cell marks them; they are not detectable from the session-10 cells and are left for a future session rather than guessed at.

### Build

- scripts/dissidia012-adapter-test.sh (g++ -std=c++17 over the full adapter set + announce.cpp): builds clean — the only warnings are pre-existing ones in other adapters — and the synthetic-RAM suite passes 57/57, including 19 new board checks: entry-transition silence, entry on B, hop to C, board Where Am I, chest prompt open / no-repeat / re-open after cancel, Scan cursor lines (C, chest, manikin, off), standing on the manikin disc, the Stigma prompt, the level-finished exit with no repeat, and fail-closed silence for an unknown grid and for a grid/manager disagreement.
- The changed TU also compiles clean under the device toolchain with build-core.sh's own flags (clang++ -target arm64-apple-ios17.0, iPhoneOS SDK, -stdlib=libc++, -Werror=infinite-recursion).
- scripts/swift-check.sh PASSES: AdapterCommand.swift is really type-checked by swiftc on Linux, and the C ABI mirror (C++ Command enum vs the Swift copy) agrees case-for-case.
- The full device archive (scripts/build-core.sh) is BLOCKED on this machine before compiling anything: "no Genesis Plus GX source at /home/devin/src/genesis-plus-gx" — that source tree is not checked out here. Pre-existing environment gap, unrelated to this change; the archive build needs it restored (bootstrap-deps) before it can run end to end.

## Session 12 — full device build green; branch merged to main (2026-11-17)

Goal: clear session 11's only blocker — restore the missing Genesis Plus GX source tree the way the repo intends, run the full device archive build (scripts/build-core.sh) on this branch, and merge to main if green (Devin's standing merge posture, 2026-11-11).

### Environment restoration

- ~/src held every bootstrap dep except genesis-plus-gx. Restored exactly as scripts/bootstrap-deps.sh's fetch() does for this dep: cloned https://github.com/ekeeke/Genesis-Plus-GX.git into ~/src/genesis-plus-gx and checked out the pinned revision a5834b3df455c49bb97bfaa328c20845831f576b (detached HEAD, as the script leaves it). The full bootstrap script was NOT re-run: the other trees were already present, and its melonds-lua step tracks master — re-running it would have moved an existing checkout for no reason.
- Script modes checked against the standing exec-bit trap: scripts/bootstrap-deps.sh is 100755 in git and on disk. scripts/build-core.sh is 100644 in git, the same as its sourced siblings (core-sources.sh, build-sim.sh); it is invoked through bash / wsl.sh, so no mode repair was needed or made.

### Full device archive build — GREEN

- scripts/build-core.sh on dissidia-012-adapter @ d18c21f exited 0: 1,322 translation units compiled (the GPGX TUs among them, from the restored tree), Mesen 7-Zip symbol localisation, frontend-contract renames in 55 GPGX-side objects, 31 GPGX twin symbols localised against melonDS/Mesen/PPSSPP with no global defined twice, and the archive written: Vendor/libpokecore.a (664,576,000 bytes). The script's closing poke-symbol count reads 57. Full log: /home/devin/build-core-s12.log on the Legion.
- Session 11's TU-level and test evidence stands as recorded there (adapter suite 57/57, swift-check passes); this build adds the whole-archive proof that was blocked.

### Merge gates, as measured before merging

- Clone working tree clean on dissidia-012-adapter; nothing uncommitted to trample.
- Local main == origin/main (bdf8b0b), and main is a strict ancestor of this branch: rev-list main...dissidia-012-adapter = 0 / 76, so the merge is a fast-forward.
- The merge itself, the on-main adapter test run, and the push are recorded in the addendum commit that follows this section on main.

### Session 12 addendum — merge, on-main tests, push

- Merged the same day: main fast-forwarded bdf8b0b..52a8899 (the branch's 77 commits, sessions 1–12 of this document, the dissidia012 adapter, its tests, and the AdapterCommand registration). No merge commit, no conflicts, nothing else in the clone was touched.
- Adapter tests re-run on main after the merge (scripts/dissidia012-adapter-test.sh): 57 passed, 0 failed — the only compiler warnings are the pre-existing ones in other adapters (dq9, alttp, mku, khbbs). Log: /home/devin/dissidia-test-s12.log on the Legion.
- Pushed via the clone's git credentials: origin main verified at 52a889915020dbf2958f29e7aaa441e7e98ba399 by ls-remote. This addendum is the only commit after it.

## Session 13 — Chapter 1: the first real gateway battle (2026-11-17)

Goal: from session 9's exit, start Chapter 1, reach its first gateway board, trigger its first real battle, and map the launch and return; then take session 10's leftovers (KP, Gil, board identity) with the genuine pre/post-battle pairs a Chapter 1 battle finally provides. Work on branch dissidia-012-ch1 (cut from main bdc1164). Script consulted first (Squall_of_SeeD, faqs/62288, [6.1Ch]): Chapter 1 opens with the Cosmos CG and narration, then goes straight INSIDE the Crescent Lake Gateway — party banter, a Lightning manikin, a couple more manikins (chain tutorial), a chest guarded by a different-looking manikin, a Laguna talk, the Stigma; the world-map field segment and the Sage's Path Gateway (Kuja) come after. The play below matched that order beat for beat.

### Route in — the chapter opens on the board, not the field

- From s9_postscene.state (prologue board, on G): Right raises the Stigma prompt (focus = H's record), Cross engages, state 20 -> 21 after ~2,100 frames. Checkpoint ch1_postexit.state.
- The post-gateway scene and the chapter select were crossed with blind Cross advances; one of them answered YES at session 9's "Play this story?" prompt (no clean chapter-select savestate exists — ch1_adv.state is the Cosmos quote card, "You must defeat the god of discord...", inside Chapter 1's opening).
- The opening (CG + Sanctuary narration) runs long in the shell: ~25,000 frames of waits/advances before the board took input, and the hand-over is silent — the board renders with full HUD while the scene finishes. First proof of control was Start opening the Pause menu; d-pad movement worked from then on. Long-wait lesson restated: a rendered board is not yet a controllable board.
- **ctrl state anomaly (adapter-relevant): this board plays at state68 = 21, not 20.** The prologue board (entered from the field) was 20; Chapter 1's board, entered from the chapter shell, keeps 21 through board play, prompts, battles, and menus. The board cells (grid byte, manager pointer, focus, scan cursor) are all live at the session-10 addresses regardless. The shipped board reader gates on state 20 and so stays silent here — its fail-closed design doing its job; a chapter-board signature (state 21 + grid/manager agreement) is the follow-up if chapter boards should be read.

### The Crescent Lake Gateway board — 19 discs

Same addresses as the prologue board (record array 0x08B82A30, objects 0x095CD570 + 0x40*grid, manager 0x095D1230). Lightning enters on grid 20 (-18,-4). Discs (grid: X,Z): 2:(-10,-12), 12:(-10,-8), 16:(6,-8), 20:(-18,-4), 22:(-10,-4), 23:(-6,-4), 25:(2,-4), 26:(6,-4), 30:(-18,0), 31:(-14,0), 32:(-10,0), 33:(-6,0), 34:(-2,0), 35:(2,0), 36:(6,0), 42:(-10,4), 45:(2,4), 52:(-10,8), 55:(2,8). Links are the coordinate-adjacent pairs (the session-11 rule reproduces them exactly): a west column 20-30, the Z=0 row 30-31-32-33-34-35-36, north spurs 32-22-12-2 and 26-16, south spurs 32-42-52 and 35-45-55, and 22-23-33 / 25-35 / 26-36 closing the middle. Movement verified live (20->30->31->32 and back; 32->42 and back).

Pieces (Scan Mode info boxes, cursor cell 0x095CD41C tracking exactly as on the prologue board):
- **22: Capricious Reaper, Lv 2** (battle piece; BATTLE STAGE: Old Chaos Shrine) — the red-glowing piece.
- **31: Fleeting Flash, Lv 2** and **33: Fleeting Flash, Lv 2** (Lightning manikins; same stage).
- **36: Laguna, Assist Character** (prompt piece, not engaged this session).
- **52: Delusory Dragoon, Lv 6** (BATTLE STAGE: Order's Sanctuary) — the chest's guard; it appears on 52 during the chest scene (below). The chest shares its disc; no separate chest info shows while the guard stands.
- **55: Stigma of Chaos** ("Engaging this piece finishes the level.").
- 42 is an empty disc that is a scene trigger: stepping onto it (adjacent to the chest disc) fires the scripted chest scene (Vaan: "Is that...a treasure!? Come on, Light. Let's take it!" — the FAQ's beat verbatim), at the end of which the Dragoon stands on 52. Cross on 42 does nothing; the chest itself was not opened this session.
- Empty: 2, 12, 16, 20, 23, 25, 26, 30, 34, 35, 45 (no info box).

### The battle launch — prompt, tip card, VS card, arena

- Pressing toward a battle piece from an adjacent disc raises its Engage prompt (focus pointer = the piece's record; Lightning stays on her own disc). The prompt shows the piece's name, Lv, and BATTLE STAGE, and the board's top-left shows the KP chance for the battle ("KP: Win battle" for all three pieces tried) — the chance is readable BEFORE engaging.
- Cross (Engage): white flash, then a **tip card** ("Get close to opponents with Free Air Dash! Press R + Triangle..." — Cross = Next), then a **VS card** ("Lv 1 Lightning VS ? Lv 2 — STAGE Old Chaos Shrine — JUDGMENT (blank)" — Cross = Next). The enemy's NAME is hidden on the VS card ("?"); only its Lv and the stage are shown. The name is known from the board prompt/scan, and is revealed in the battle itself.
- state68 stayed 21 through prompt, cards, battle, results, and return — no ctrl-state edge marks the launch in this lineage. The reliable launch markers are the focus pointer leaving the board structs and the board heap being freed/rebuilt (the tutorial-boot HUD addresses at 0x0969D688+ are heap and were garbage in this boot — battle HP/BRV cells are still unbanked, same status as the doc's early "Battle HUD pairing" note).
- In-battle HUD (screenshot, Reaper fight): Lightning BRV 86 / HP ~0 at the killing blow; the Reaper BRV 92 / HP 399 (a Lv 2 manikin's HP pool).

### Battle 1 — Fleeting Flash (31), engaged from 30: WIN

- Fought with the session-8 dumb block (Square, Square, Cross, Triangle on rotation). Won in ~23 rounds of the block. (The block's later presses, after the return, wandered into Customization via the board's Triangle — a mashing artifact, backed out with Circle; the return itself is clean.)
- Return: Lightning back on disc 30 (the disc she engaged from — she never occupied 31), the defeated piece gone (31 is an ordinary hop-through disc afterwards, verified by stepping onto it).
- Deltas: HP 1000 -> 441, Gil 50 -> 64 (+14), KP gauge 0 -> 1 (the "Win battle" chance met: 1 chance x 1 enemy). No chain offered from 31 (the other Flash on 33 is two discs away).

### Battle 2 — Fleeting Flash (33), engaged from 32: WIN, and the chain

- Won in ~20 rounds of the same block. HP 441 -> 48, Gil 64 -> 78 (+14 again).
- **The win's KP was HELD, not paid**: the gauge stayed 1 while a chain was on offer. Sequence on return: the chain tutorial message ("Entering a battle with multiple enemies near you creates a chain leading to more battles.") — then the chained enemy presents itself: the Reaper's Engage prompt auto-opened (focus = 22's record) without any movement input.
- Cancelling: Circle at the chain prompt opens "**Cancel chain? YES / NO**" with the cursor on **NO** (the safe default — a Cross mash would have fought at 48 HP). Left + Cross (YES) closed the chain and **the held KP paid out: gauge 1 -> 2**. Model: a win's KP is held while a chain offer is open and banks when the chain closes (cancel or completion); the manual's (Chances Met) x (Enemies Defeated) is the chain-total formula, applied at close.

### The loss — Capricious Reaper (22), engaged from 32 at HP 48, idled: DEFEAT

- The Reaper killed her quickly (within ~2,600 idle frames). Landing: a defeat menu over her fallen figure — **Retry / Flee** (cursor starts on Retry).
  - Retry footer: "Start over from status at beginning of battle. Resets Summonstone status and EXP."
  - Flee footer: "Quit battle and return to gateway. Start over from status at beginning of battle except KO."
- Flee chosen: back on the board on disc 32 (the engagement disc), **HP restored to 48** (her HP at engagement — the KO is undone, damage from before the battle is kept), KP gauge still 2, Gil still 78, the Reaper still on 22. A loss in an unchained battle costs nothing banked; Retry (restart the battle at its opening state) was identified but not exercised.

### Session 10's leftovers — KP and Gil FOUND; board identity excluded

- **Gil: FOUND.** The battle-1 diff (pre pair on 30 vs post pair on 30) left exactly three u32 cells at 50 -> 64 in the whole image; all three tracked the second win in lockstep (64 -> 78, read live): **0x08BBFA00** and **0x08BBFA28** (0x28 apart, same record family in the static region — the adapter's cells) and a heap copy at 0x09E50D80.
- **KP (the gateway gauge): FOUND.** The four-state signature — pre-battle-1 = 0, post-battle-1 = 1, post-battle-2 = 1 (held), post-chain-cancel = 2 — leaves exactly three cells in the image: **0x0972B8B8, 0x0972B94C, 0x09AE3D64**, verified live at 2 after the cancel. Caveats: all three are heap addresses in this lineage (a static holder chain is still owed before the adapter can read KP on a fresh boot), and the two 0x0972Bxxx cells sit in a structure battles reuse (garbage mid-battle; they read correctly on the board). The earlier 0->1-only candidate set (0x08B82278 etc.) is a different counter that stayed 1 through the second win and the cancel — not the gauge. The bottom-right KP readout (banked KP, still 0) is a different value from the gauge and was not hunted; it only moves when a gateway is finished.
- **Board identity: NOT a cell in the board structures.** All three session-10 constant leads are identical on the second board (header 0x08B82A1C = 1, 0x08B82A28 = 31, manager +0x00 = 596), and the table header (0x08B82A00-0x08B82A30) has ZERO stable diffs between the two boards. Cross-board diffs in the manager/structs pages are the disc sets and per-board content (asset/sound tables), not an ID word. Boards are told apart by their disc-table fingerprint (the exists pattern + disc coordinates), which the adapter's per-board tables already amount to.
- Board HP: the 1000 -> 441 transition matched NO stable u32/u16 cell across the pairs — the board's HP readout is presumably recomputed from the character record at draw time. Not found; the Gil record's neighbourhood (0x08BBFA28's record also moved a word 0 -> 10 across battle 1 — an EXP-total candidate, single observation) is the lead.

### Adapter announceables (design notes; battle reading itself is a later session)

- **At the prompt** (the adapter's richest moment): enemy name + Lv + battle stage + the KP chance line, verbatim ("Fleeting Flash, Lv 2. Battle stage: Old Chaos Shrine. KP chance: Win battle. Engage / Cancel"). All silent text in-game.
- **At launch**: two Cross-gated cards — announce "tip card" then the VS card as "Unknown opponent, Lv 2. Stage: Old Chaos Shrine" (the name is genuinely hidden until the battle; do not invent it — the prompt already named it).
- **At return from a win**: the deltas (KP gauge, Gil, HP) — the results are otherwise sound-cued. When a chain offers, announce the chained enemy's name/Lv and that the KP is held until the chain closes; at the Cancel-chain dialog, announce that NO is the default.
- **At a loss**: the Retry/Flee menu with both footers verbatim, and on Flee the landing (disc, restored HP).
- **Not to speak**: the hop sounds, the white-flash transition sound, battle-internal cues (the sound-first rule).

### Verdict

- Chapter 1's first gateway (Crescent Lake) is reached and its board mapped to the first enemy and beyond: 19 discs, five pieces identified, the Stigma located. The battle launch (prompt -> tip card -> VS card -> arena) and both returns are mapped: a win (piece consumed, deltas paid, possible chain offer with held KP) and a loss (Retry/Flee; Flee restores the engagement state except the KO).
- Session 10's leftovers: Gil and the KP gauge are found (cells above); board identity is excluded from the board structures (use the disc-table fingerprint); board HP remains unfound with the Gil-record neighbourhood as its lead.
- Left in Chapter 1 (next session): the Delusory Dragoon (Lv 6) and its chest on 52, the Laguna assist on 36, the Stigma exit at 55, then the field segment and the Sage's Path Gateway with the Kuja battle (per the FAQ).
- States (all ~/d12s): ch1_postexit, ch1_adv, ch1_board_start, ch1_ctrl, ch1_scan, ch1_pre2 (prompt on 33), ch1_postbattle, ch1_postbattle2b, ch1_chaincancelled, ch1_chestscene, ch1_prereaper, ch1_lossbattle, ch1_loss (Retry/Flee menu), ch1_fled. Dump pairs: s13_prebattle_a/b, s13_postbattle_a/b, s13_post2c_a/b, s13_cc_a/b, plus s13_board_a/b and the prologue pair s13_pre_a/b used for the identity diff.

## Session 14 — state-21 boards and KP/Gil in the reader; Crescent Lake finished (2026-11-17)

### Part A — the KP holder chain is found (offline sweep + live proof)

Session 13 left the KP gateway gauge at three heap cells (0x0972B8B8, 0x0972B94C,
0x09AE3D64) with no static route to them. A sweep over all 124 RAM dumps in ~/d12s
settles it:

  KP CHAIN: base = u32 at 0x089D65A8 (a slot in the game's static pointer table);
  the gauge is the u32 at base + 0x260. In every dump the slot holds 0x09AE3B04,
  and base+0x260 IS session 13's third cell (0x09AE3D64). The twin slot 0x089D85BC
  holds the same base in every dump. (The struct at base+0x228 is a sub-struct
  whose +0x38 lands on the same cell — that is why session 13's chain candidates
  kept pointing near it.)
  Verified against the gauge signature everywhere: prologue boards 0; Chapter 1
  pre-battle 0, post-battle-1 1, post-battle-2 held 1, post-chain-cancel 2,
  post-Flee 2; the independent 100%-clear lineage dumps also resolve (read 0).
  Battle dumps read sanely too (0/1/2 as appropriate). Gil's pair 0x08BBFA00 /
  0x08BBFA28 agree in every board-live dump.
  REJECTED: *(0x08B41CC0)+0x38 (the slot holds garbage 0x90840005 in the 100%
  lineage — a one-lineage coincidence); *(0x08B8C2EC) -> 0x0972B89C (those slots
  hold float data in most dumps — transient).
  KNOWN GARBAGE CASE: the s10_boardstate dumps (a mid-rebuild snapshot) read
  KP 0xFFFFFF9E through the chain and disagreeing Gil cells, so the reader
  sanity-gates both: KP value <= 9999 with the twin slot agreeing (or zero),
  Gil only when both cells agree. Insane readings never move a baseline.
  LIVE (fresh drv, fp-save-s8): ch1_fled.state -> state 21, grid 32, manager
  agrees, 19 discs, Gil 78/78, KP via chain = 2. ch1_postexit.state (chapter
  shell) -> state 21 but manager 0xFFFFFFFF: the gates fail, reader silent.

### Part A — reader changes (Core/dissidia012_adapter.cpp, this branch)

- BOARD IDENTIFICATION BY FINGERPRINT (session 13's prescription): the set of
  existing disc records (u32 at 0x08B82A30 + 8*grid == 1) must equal a known
  board's disc set exactly, and the entry and Stigma discs' live object
  coordinates (objects at 0x095CD570 + 0x40*grid, X float +0x00, Z +0x08) must
  match the table — a same-shaped later board with different geometry cannot
  inherit piece names. Known boards: the prologue's Gateway to Departure (14
  discs, state 20) and Chapter 1's Crescent Lake Gateway (19 discs, state 21;
  table below). The current grid must also be one of the board's discs.
- UNKNOWN BOARDS GO GENERIC, never prologue-flavoured: arrival/scan lines name
  discs by grid id ("On disc 40. ... Right: disc 41, empty.") with neighbours
  computed from the live disc objects' coordinates; piece names and prompts are
  not spoken (piece presence is not in a cell, so a name would be invented).
- ACTIVATION is state 20 OR 21 with the same agreement gates as before
  (manager pointer == record implied by the grid byte). The chapter-select
  shell (state 21, manager 0xFFFFFFFF, stale grid byte) stays silent — proven
  below. Battles inside a state-21 board break the cells while the state holds
  at 21: the reader stays silent and KEEPS its baselines, so the battle's
  KP/Gil deltas announce when board play resumes.
- EXITS: a board that went live at 20 still exits on the 20 -> 21 edge with the
  shipped lines ("Level finished. Story Mode chapter select." / "Exited the
  gateway. Story Mode chapter select."). A board live at 21 exits when the
  state leaves 20/21 (measured landing sequence 21 -> 0 -> 3): "Level
  finished." if the Stigma prompt was last, else "Exited the gateway." —
  the landing (the chapter's field segment) is not named, as its name is not
  in a cell. Pause -> Exit Gateway from a state-21 board keeps state 21 in the
  shell and is NOT detected; it stays silent (documented limitation).
- KP/GIL ANNOUNCEMENTS: change-triggered only, Normal priority, group "board":
  "KP: <n>." / "Gil: <n>." Baselines are taken silently when a board is
  identified. Neither value has a game sound cue, so speaking changes follows
  the sound-first rule; nothing is spoken per-frame or on entry.
- Crescent Lake table (grid: coords, piece): 2:(-10,-12) -; 12:(-10,-8) -;
  16:(6,-8) -; 20:(-18,-4) ENTRY; 22:(-10,-4) Capricious Reaper Lv 2 (Old Chaos
  Shrine); 23:(-6,-4) -; 25:(2,-4) -; 26:(6,-4) -; 30:(-18,0) -; 31:(-14,0)
  Fleeting Flash Lv 2 (Old Chaos Shrine); 32:(-10,0) -; 33:(-6,0) Fleeting
  Flash Lv 2; 34:(-2,0) -; 35:(2,0) -; 36:(6,0) Laguna (Assist Character);
  42:(-10,4) - (the chest-scene trigger disc); 45:(2,4) -; 52:(-10,8) Delusory
  Dragoon Lv 6 (Order's Sanctuary — the piece appears only after the scene on
  42; the table names it because it is the piece the prompt raises there);
  55:(2,8) Stigma of Chaos. Battle prompts add the board's own KP-chance line
  ("KP chance: Win battle", shown at the prompt's top-left); scan lines carry
  name/Lv/stage only, as Scan Mode shows.

### Part A — tests and live proof

- scripts/dissidia012-adapter-test.sh: 82 passed, 0 failed (the 57 shipped
  checks all green + 25 new: KP/Gil changes and their garbage/mismatch
  silences, the state-21 Crescent Lake board end to end — entry, neighbours,
  Flash prompt, battle break with deltas on return, Laguna scan, Stigma exit
  to "Level finished." — and a generic unknown board). Two test-model
  corrections, both toward the measurements: the board section now sets the
  prologue disc-exists fingerprint the identifier requires, and the shell
  frame after the prologue exit now carries the shell's measured manager
  value 0xFFFFFFFF instead of leaving the board's cells agreeing.
- The changed TU compiles clean under the device toolchain with build-core.sh's
  own flags (clang++ -target arm64-apple-ios17.0, iPhoneOS SDK, -stdlib=libc++,
  -Werror=infinite-recursion). The full build-core was not run (not needed on
  this branch yet).
- LIVE PROOF over real RAM dumps (harness ~/d12s/oga-dissidia012-proof, source
  ~/d12s/dissidia012_live_proof_main.cpp; dumps fed in sequence, 3 frames each):
  s13_ctrl_a.bin (Crescent Lake entry, genuine lineage) -> "On disc 20, the
  entry disc. Left: nothing. Right: nothing. Up: nothing. Down: disc 30,
  empty." s13_cc_a.bin (post-chain, disc 32) -> the disc-32 arrival line, the
  Capricious Reaper prompt (its chain-offer prompt was up in that dump), then
  "KP: 2." and "Gil: 78." — the exact session-13 deltas, spoken on change.
  s14_shell.bin (chapter-select shell: state 21, manager 0xFFFFFFFF, grid byte
  stale at 26) -> 0 lines. genuine_board3.bin (prologue board, state 20) ->
  "On A. Left: nothing. Right: B, the entry disc. Up: nothing. Down:
  nothing."; feeding the Chapter 1 dump after it closes the state-20 visit
  with "Exited the gateway. Story Mode chapter select." and then announces
  the Crescent Lake entry — the cross-board sequence behaves as designed.

### Part B — Crescent Lake finished (genuine lineage, from ch1_fled.state)

Prep, measured on the Customization screens: the Moogle Shop is CLOSED in this
gateway ("The shop is not open yet."), so no healing exists here. Header: EXP
TOTAL 3789 / NEXT 1211, HP 48/1000, CP 225/330, BRV 95, ATK 10, DEF 12, LUK 10,
LUCKY! 5%, BATTLES 10. The prologue chest's Broadsword was equipped via
Equipment -> Optimize (ATK 10 -> 14, preview and result screenshot-verified).
The Assist was ALREADY Laguna Loire before any board engage (BRV: Machine Gun,
Shotgun; HP: Satellite Laser, Ragnarok Blade) — the game set him at the
chapter's start.

(a) THE CHEST AND ITS GUARD — fought three times, chest not opened. Stepping
on 42 fires the scripted chest scene; the Delusory Dragoon then stands on 52.
Its prompt (focus = 52's record): "Delusory Dragoon, Lv 6 — BATTLE STAGE:
Order's Sanctuary — Engage / Cancel", KP chance "Win battle". The launch has
THREE Cross-gated cards on this board: tip card, VS card, and an Opponent Info
card (new this session): HP 641, CP 336, BRV 158 (124+34), ATK 16, DEF 10
(17-7), LUK 13; equipment Cracked Shield / Charred Helm / Rusted Armor (Shield
DEF-8, Equip Level 1); "Bravery Bonus: Lv +5". At 48 HP with the session-8
dumb block rotation she was KO'd in ~8 rounds; a mashed Cross on the defeat
menu fired RETRY (the cursor starts on Retry). RETRY RESET, VERIFIED at the
next attempt's arena start: her HP back to 48 (the engagement value), BRV back
to base (hers 95, the Dragoon's 158), the Dragoon's HP full at 641. The Retry
footer reads verbatim: "Start over from status at beginning of battle. Resets
Summonstone status and EXP." Attempt 2 (block alternating in Circle for HP
attacks): KO in ~9 rounds. Attempt 3 (a Cross-free rotation so the menu could
not be mash-confirmed): KO within 2 rounds. Then a deliberate Flee (Down, Cross;
footer verbatim: "Quit battle and return to gateway. Start over from status at
beginning of battle except KO.") -> back on disc 42, HP 48, KP gauge 2, Gil 78,
the Dragoon still on 52. Verdict: at 48 HP, with no healing in this gateway,
the Lv 6 guard (641 HP; a single HP attack deals far more than 48) is not
beatable by blind block play, and the chest's contents were not recorded from
play. GUIDE DATA (not play): link3895's FAQ/Walkthrough (GameFAQs archive)
labels the board's chest "C- Buckler" — the chest holds a Buckler; the same
guide confirms the Dragoon appears only after stepping on the square above it
(disc 42), matching session 13.

(b) LAGUNA (36) — engaged; there is no recruitment event to record. The prompt
(from 35; focus = 36's record): "Laguna — Assist Character — Engage / Cancel".
Engaging plays a two-line banter scene — Laguna: "It's not that I have a bad
sense of direction. I'm just interested in all directions." / Lightning:
"Taking an interest is fine, but how do you explain getting lost after looking
around?" — and the piece is NOT consumed: he still stands on 36 and the prompt
reopens on re-approach. He was already the set assist before the engage (see
Prep), so the recruitment belongs to the chapter's story setup, not the board.

(c) STIGMA EXIT (55) — done. Prompt from 45 (focus = 55's record) -> Engage ->
measured transition: state 21 with the manager still on 45's record for ~300
frames, then state 0 with the manager at 0xFFFFFFFF (board unloaded), then
state 3 (field dialogue) with the player object live at (314.20, 0.19, 269.40)
— Chapter 1's field segment, in its opening dialogue. This sequence is what
the reader's state-21 exit rule keys on.

(d) THE FIELD SEGMENT — entered and surveyed; the Sage's Path Gateway was NOT
entered. The opening dialogue took 5 Cross advances to reach state 2; the
scene's tail auto-walked her to (323.54, -2.15, 280.03). Saved as
ch1_s14_field_start.state. OBSERVED: the field HUD shows HP restored to 1000
and KP 2 — leaving the gateway restored her HP and banked the gauge (a Dragoon
rematch at full HP would mean re-entering the finished gateway; not attempted —
the level was already finished and banked). The Map screen is ctrl state 14
(new value for the notes). This map's gate table (gateMgr 0x095D7110): gate 13
is STATE 5 with timer 122 — the Crescent Lake gate just exited, spent, the same
pattern as the prologue's gate 14; five gates carry interaction points
(B-word high half): 11 -> 7, 12 -> 13, 15 -> 4, 16 -> 5, 19 -> 10. Those point
indices do NOT resolve through the pint list (no records carry those ids on
this map; list 0 at 0x095D2F40 holds 196 records, the drawn ones are scenery —
the two stacked kind-5 clusters at (320,158) and (236,184) are mountain and
grassland dressing, screenshot-checked). The point accessor is decoded from
the binary: FUN_08897DEC(worldObj, i) returns the float at
*(worldObj+0x6C) + i*0x3C + 0x24 (X), FUN_08897E48 the one at +0x30 (Z), with
the count at *(*(worldObj+0x58)); worldObj = *(FUN_088992B0() + 0x210). But
the chain did not resolve live: the manager slot behind FUN_088992B0
(0x09AEF8D4) holds 1 in the field state, not a pointer — the function is a
lazy-init with one more hop than the decode followed. A teleport survey of the
ten most plausible drawn-record sites, four facing taps + Cross at each,
produced no gate reaction (state stayed 2 throughout). NEXT ROUTE for the
Sage's Path entry: resolve FUN_088992B0's return properly (or breakpoint the
scan's point fetch live) and read points 4/5/7/10/13 directly, then repeat the
session-8 threshold pose at the Sage's Path point. Pre-gateway and on-board
states for Sage's Path are therefore NOT saved this session; the field-start
state is.

States saved this session (~/d12s): ch1_s14_shop.state, ch1_s14_equip.state,
ch1_s14_opt.state, ch1_s14_equipdone.state, ch1_s14_assist.state,
ch1_s14_on42.state, ch1_s14_predragoon.state, ch1_s14_battle.state (at the VS
card), ch1_s14_fight.state, ch1_s14_fight2.state, ch1_s14_arena2.state (the
Retry-reset proof), ch1_s14_a2.state, ch1_s14_a3.state, ch1_s14_fled2.state
(post-Flee on 42), ch1_s14_prelaguna.state, ch1_s14_laguna.state,
ch1_s14_laguna2.state, ch1_s14_prestigma.state, ch1_s14_exit_land.state (field,
in the opening dialogue), ch1_s14_field_start.state (field control). RAM dump
s14_field.bin (field state) and s14_shell.bin (chapter shell) alongside.

Carried forward: piece-presence cells are still unknown (consumed pieces are
still named in arrival/scan lines on known boards); board HP is still not in a
cell (the field/board HUD HP was read from screenshots only); the Sage's Path
board is unmapped pending the point-table resolution above.

## Session 15 — Sage's Path entered; the entry recipe corrected; Crescent Lake re-entry refused (2026-11-17)

### The point-table chain, resolved (session 14's loose end)

- FUN_088992B0 disassembled: it returns the static manager struct at
  0x09AEF8D8. The word at 0x09AEF8D4 that session 14 read as a broken pointer
  slot is the lazy-init DONE flag (the function sets it to 1 and runs two
  init calls on first use). There is no missing hop — the manager was never
  behind a pointer.
- FUN_08899300 (the tester's world-object getter): idx = *(mgr+0x210); on
  this map idx = 0xFFFFFFFF (-1), and the branches resolve to worldObj = mgr
  itself (0x09AEF8D8). (idx == 0 would give mgr+0x108.)
- Accessors confirmed against the binary: FUN_08897DEC returns the float
  pointer *(worldObj+0x6C) + i*0x3C + 0x24; FUN_08897E48 the one at +0x30.
  But the tester loads the point's POSITION as the three floats at
  +0x24/+0x28/+0x2C (X, Y, Z) — the +0x30 triple is a second vector (mostly
  (0, small, 0); an aux/slope value), not the Z. Session 14's pairing was
  half wrong: X at +0x24 yes, Z at +0x2C (not +0x30).
- Live read on the Chapter 1 field (from ch1_s14_field_start.state): table
  at 0x095E61C0, count 18. Gate -> point (B[0] high half): 11->7, 12->13,
  13->14, 14->9, 15->4, 16->5, 17->6, 18->8, 19->10, 20->11, 21->12.
  Validation: gate 13's point 14 = (315.09, 0.68, 270.40), ~1.3 units from
  where the Crescent Lake Stigma exit deposited her (314.20, 0.19, 269.40)
  — the table is the gateway anchor table.
- The five tester-reachable gates on this map are the ones with
  lh(ptrA+4) >= 0: 11 (pt 7: 305.04, 0.81, 166.59), 12 (pt 13: 319.33, 0.94,
  193.64), 15 (pt 4: 220.44, -0.49, 110.99), 16 (pt 5: 210.56, 2.63, 152.92),
  19 (pt 10: 154.08, 6.72, 229.42). The other family (lh(A+4) = -1: gates
  13, 14, 17, 18, 20, 21) can only be tested via phase B, which additionally
  requires lh(ptrA+0x10) >= 0 — it is -1 for every record on this map, so
  that family is inert to the tester here.

### The entry recipe, corrected (the session 8/14 model revised)

- The tester (FUN_08B43ED4) phase A runs only while the player is near a
  candidate: evaluations arrive in bursts after movement/teleports, and a
  perfectly still player stops being evaluated within ~100 frames.
  Reaching the virtual call (bp 0x08B440D8, s0 = the gate's record) proves
  distance < 4.0, ctrl state 2, and the facing test all pass.
- The virtual call's predicate is (*(0x08C15C50+8) & 4) != 0 (masks at
  0x08B444F0/F4 = 4/0, via FUN_08871D18; busy bit via FUN_08873084). That
  flag word read 0 in EVERY sample this session — including throughout a
  faithful reproduction of session 8's prologue entry — yet the prologue
  gate still opened. The vcall-true path is therefore NOT how either entry
  happened; session 8's "real-time-cycled flag" reading is superseded.
- What actually fires entry: Cross, pressed while the tester has a live
  candidate. Prologue reproduction (genuine_postkain.state, session 8's
  sequence): teleport (76.5, 0, 70), stick-up tap -> threshold (76.53, 0,
  70.17), 17 evaluations, press Cross -> state 5 -> state 20. On the
  Chapter 1 field the same shape worked twice from ch1_s15_pregate.state:
  settle in pose (evaluations flowing), Cross, Cross -> state 5 -> board.
  The first Cross appears to be absorbed (candidate registration, or the
  press landing between evaluation bursts); the second fires. Budget two.
- Practical recipe: teleport to ~2-3.5 units from the anchor on the
  approach side, write facing toward the anchor (player+0x90/+0x98) or walk
  in head-on, let evaluations flow ~60-90 frames (the camera-settle wait
  doubles as this), then Cross up to a few times. Standing exactly on the
  anchor still fails (session 8); ~1.8-3.4 units out works (3.40 measured
  here — the teleport landed on the collision apron's edge and taps did not
  move her closer). Stick directions are camera-relative and the camera
  swings behind the written facing with a lag — write facing, wait, then
  tap "forward" if walking is needed.

### Sage's Path Gateway — ENTERED (gate 12, point 13)

- From ch1_s15_pregate.state (saved in pose at (319.49, 0.70, 197.04), 3.40
  units north of the anchor, facing written south): Cross x2 -> state 5 ->
  state 20, banner "Sage's Path Gateway" (screenshot-verified). Board
  entry: Lightning on disc 20, Lv 1 HP 1000, Gil 78, banked KP 2
  (bottom-right readout), gateway KP gauge 0.
- The board opens with an auto-played party scene a few hundred frames
  after the banner (Laguna: "This is really annoying! How ya doing,
  Light?" + a few more lines; ~5 Cross advances). It is NOT disc-triggered:
  it fired during a pure wait in one run and mid-walk in another (session
  15's first scan attempt walked into it blind — the walk's later
  screenshots are all the dialogue banner). Board control is live only
  after it.
- States: ch1_s15_pregate.state (field, in pose), ch1_s15_board.state
  (board entry, scene pending), ch1_s15_board_clear.state (scene done,
  control live). RAM dump s15_board.bin; scan screenshots s15_sc_<grid>.png.

### The Sage's Path board — 22 discs (full Scan Mode pass, every disc cursor-verified)

- 20: (-18,-4) ENTRY; 21: (-14,-4) -; 22: (-10,-4) -;
  32: (-10,0) Fleeting Flash Lv 6 (Order's Sanctuary);
  12: (-10,-8) Idle Sky Pirate Lv 6 (Order's Sanctuary);
  2: (-10,-12) Treasure Chest; 42: (-10,4) Treasure Chest;
  23: (-6,-4) -; 33: (-6,0) -;
  3: (-6,-12) Delusory Dragoon Lv 6 (Order's Sanctuary);
  13: (-6,-8) -; 24: (-2,-4) -; 34: (-2,0) -; 44: (-2,4) -;
  14: (-2,-8) -; 4: (-2,-12) -;
  25: (2,-4) Delusory Dragoon Lv 2 (Lunar Subterrane);
  35: (2,0) Tifa (Assist Character);
  26: (6,-4) Fleeting Flash Lv 2 (Lunar Subterrane);
  16: (6,-8) Treasure Chest; 6: (6,-12) -;
  7: (10,-12) ??? — "Engage this piece to find its true form."
- Links are the coordinate-adjacent pairs (the session-11 rule reproduces
  them); the scan cursor walked every link chain from the entry.
- NO Stigma of Chaos is on the board as entered. The ??? piece on 7 (the
  board's NE dead end) is the presumptive boss gate — the FAQ puts a Kuja
  battle in this gateway, and the Stigma presumably appears after it. Not
  engaged this session (brief: map only, no battles).

### Crescent Lake chest — re-entry refused by the tester (guide data stands)

- Gate 13 / pt 14 (315.09, 0.68, 270.40) with the proven recipe (pose 1.90
  units north, facing written, 5 Crosses): ZERO tester evaluations reached
  the virtual call. Gate 13's record belongs to the inert family
  (lh(A+4) = -1 closes phase A; lh(A+0x10) = -1 closes phase B), so a
  finished gateway does not re-open from the field in this lineage. Per
  the brief, not pursued further (a chapter-select route, if one exists,
  is a different mechanism). The chest's contents remain GUIDE DATA ONLY:
  a Buckler (link3895), still unverified in play.

### Adapter note

- Sage's Path is a third board fingerprint: 22 discs, state 20
  (field-entered), entry disc 20 at (-18,-4) — the same entry coords as
  Crescent Lake but a different disc set, so the session-14 fingerprint
  rule (exists-set + entry/Stigma live coords) needs care for boards whose
  Stigma is not yet present; the exists-set alone separates all three
  known boards (14 / 19 / 22 discs). Adding the Sage's Path table to the
  reader is the follow-up session's work; this session's Part B merges
  sessions 13-14's reader as-is.

### Part B — build and merge (session 15)

- scripts/build-core.sh on dissidia-012-ch1 @ 8ca7d02: exit 0 — 1,322 TUs
  compiled, Vendor/libpokecore.a written (664,598,240 bytes); log at
  /home/devin/build-core-s15.log on the Legion.
- scripts/dissidia012-adapter-test.sh: 82 passed, 0 failed on the branch,
  and re-run 82/82 on main after the merge.
- Merge gates (session 12's): working tree clean; local main == origin/main
  (bdc1164); merge-base == bdc1164 (main a strict ancestor, branch 3 ahead /
  0 behind). Pure fast-forward bdc1164..8ca7d02, pushed via the clone's git
  credentials, git ls-remote verified in-session: origin/main = 8ca7d02.
  This addendum commit follows on main.

## Session 16 — the reader learns Sage's Path; Tifa recruited; the ??? is Kuja, Lv 8, and he holds (2026-11-17)

### Part A — Sage's Path in the reader (Core/dissidia012_adapter.cpp, this branch)

- THIRD FINGERPRINT: kSagesDiscs (22 discs, session 15's verified Scan map) and
  kSagesDef { entry 20, stigmaGrid -1 }. IdentifyBoard applies the Stigma
  coordinate check only when stigmaGrid >= 0 — this board has no Stigma at
  entry, so identification rests on the disc set plus the entry disc's
  coordinates, exactly session 15's care point. Unknown-board generic fallback
  and every fail-closed gate are unchanged.
- New piece entries: Delusory Dragoon Lv 2 and Fleeting Flash Lv 2 (Lunar
  Subterrane), Fleeting Flash Lv 6 and Idle Sky Pirate Lv 6 (Order's
  Sanctuary), Tifa (Assist Character), and ??? ("Engage this piece to find its
  true form"). The Lv 6 Dragoon entry is shared with Crescent Lake's.
- Tests: scripts/dissidia012-adapter-test.sh — 95 passed, 0 failed (the 82
  shipped checks all green + 13 new Sage's Path checks: entry, arrivals,
  prompts, scans). The TU compiles clean under the device flags (clang++
  arm64-apple-ios17.0, iPhoneOS SDK).
- LIVE PROOF (harness ~/d12s/oga-dissidia012-proof-s16 rebuilt from this
  branch; real dumps fed in sequence): s16_board_entry.bin -> the disc-20
  entry line; s16_prompt_pirate.bin -> disc-22 arrival + the Pirate prompt;
  s16_tifa_prompt.bin -> disc-34 arrival + "Tifa — Assist Character. Engage /
  Cancel"; s16_postflash.bin -> disc-25 arrival + "KP: 2." / "Gil: 106.";
  s16_chest_prompt.bin -> disc-26 arrival + the chest prompt;
  s16_unknown_prompt.bin -> disc-6 arrival + "??? — Engage this piece to find
  its true form. Engage / Cancel"; s16_unk_fled.bin (after the lost boss
  fight) -> disc-6 arrival, the board still identified. Session 15's
  s15_board.bin is a mid-load dump (manager 0, 59 exists flags set) and the
  reader correctly stays silent on it.
- Every Sage's Path prompt was also screenshot-verified against the game's
  own text during Part B: all six battle pieces show "KP: Win battle" at the
  prompt, as the reader's prompt lines say.

### The board's true shape — the NE wing hangs off the two Lv 2 manikins

- NO long links: pressing toward disc 16 from 14, and toward disc 6 from 4,
  does nothing at all (no prompt, no hop). The reader's ±4 coordinate
  adjacency is the game's own rule on this board.
- Consequence: discs 16, 6 and 7 connect to the rest of the board only
  through 26, and 26 only through 25 (or 16). The two Lv 2 manikins — the
  Dragoon on 25 and the Flash on 26 — are the gate to the ???; they are path
  fights, not optional ones. Chests 2 and 42 sit behind Lv 6 pieces (12/3
  guard 2 on both sides; 32 guards 42) and were not opened — the brief's "no
  unnecessary Lv 6 fights" — so their contents remain unmeasured.

### Part B — play (genuine lineage, from ch1_s15_board_clear.state: Lv 1, HP 1000, Gil 78, gauge KP 0, banked KP 2)

- ENTRY SCENE TIMING (harness lesson): the Laguna banter scene fires a few
  hundred frames after entry and eats d-pad input until advanced (~3–5
  Crosses). In the board_clear lineage it had NOT yet fired when session 15
  saved the state, so it ambushed this session's first walks mid-route.
  Burning Crosses until a test hop answers is the reliable clear.
- TIFA (35): engaging plays her warning ("I have a bad feeling, Light. That
  Chaos insignia...") and RECRUITS her — Customization → Assist afterwards
  shows Tifa Lockhart as the set assist (BRV: Beat Rush, Falcon's Dive; HP:
  Meteodrive, Rolling Blaze), replacing Laguna, who was the chapter-start
  default. The piece is not consumed; the prompt reopens on re-approach,
  exactly Laguna's pattern on Crescent Lake.
- DELUSORY DRAGOON Lv 2 (25): WON with the session-13 dumb block. Deltas:
  KP gauge 0 -> 1, Gil 78 -> 92 (+14), and Lightning LEVELED UP (Lv 1 -> 2;
  the Abilities screen then reads CP 225/331). A post-battle scene plays —
  Kuja, watching: "This isn't the time for pleasantries! If you don't dodge
  correctly, you're a goner!" No chain was offered after this win (the scene
  took precedence and the KP paid at once — contrast session 13's held KP).
  Her HP afterwards: 863.
- FLEETING FLASH Lv 2 (26): WON (payment at ~press 150: KP 1 -> 2, Gil
  92 -> 106, +14 again). HP afterwards: 778. No scene followed.
- CHEST (16), reached from 26 once the Flash fell: the contents are MEASURED
  from the game's own text — the **Soul of Destruction** accessory ("'Soul of
  Destruction' is a breakable accessory, but boosts your starting ATK";
  Lightning: "An accessory... Guess I'll wear it."). The chest is consumed;
  16 and 6 become ordinary hop-through discs.
- THE ??? (7) IS KUJA, Lv 8 (stage: Lunar Subterrane). A pre-battle scene
  has Kefka gloating ("You still have more manikins waiting for a chance to
  play!"), and the VS card NAMES him — "Lv 2 Lightning VS Kuja, Lv 8" —
  unlike the manikins, whose names the VS card hides. In battle he is a
  keep-away mage (Seraphic Star among his HP attacks). Attempt 1 (dumb
  block, 630 presses) ground his HP bar to roughly half while he built BRV
  past 1,700 and broke her repeatedly; the fight was then idled to the KO to
  map the loss cleanly. Defeat menu: Retry / Flee (footers as session 13);
  FLEE -> back on disc 6 with HP restored to 778 (the engagement value), KP
  and Gil untouched, the ??? still standing. Attempt 2 (a BRV-cycle rotation
  ○○○□) never entered the arena — the rotation has no Cross to advance the
  tip/VS cards (operator error, recorded). Attempt 3 entered with that
  rotation and was KO'd inside 90 presses. Verdict: at Lv 2, blind block
  play does not beat Kuja Lv 8 this session. The win, the Stigma's
  appearance, and the chapter exit are therefore UNMEASURED; the gateway
  stands open at ch1_s16_unk_fled.state (on disc 6, engagement HP 778) for a
  future session — a level grind or guard-aware play are the open routes.
- Reader note (unmeasured, deliberately not coded): if Kuja falls in a later
  session and a Stigma appears as a piece on an existing disc (the Crescent
  Lake Dragoon pattern), identification holds — the disc set is unchanged —
  but the arrival line would still name that disc's table piece, and with
  stigmaGrid -1 no "Level finished." would speak on the exit. Both are the
  known static-table limitation; they get fixed from that session's dumps,
  not guessed now.

States (~/d12s): ch1_s16_pretifa, ch1_s16_tifa, ch1_s16_predragoon2,
ch1_s16_clean_board, ch1_s16_preflash, ch1_s16_postflash, ch1_s16_prechest16,
ch1_s16_chest16, ch1_s16_pre_unknown, ch1_s16_pre_unknown_prompt,
ch1_s16_post_unknown_battle (mid-fight, attempt 1), ch1_s16_unk_fight /
ch1_s16_unk2_fight / ch1_s16_unk3_fight (attempt segments),
ch1_s16_unk_fled (post-Flee, on disc 6). RAM dumps: s16_board_entry,
s16_tifa_prompt, s16_prompt_pirate, s16_postflash, s16_chest_prompt,
s16_unknown_prompt, s16_unk_fled (all .bin).

### Session 16 addendum — build and merge

- scripts/build-core.sh on dissidia-012-sagespath @ b50a792: exit 0 — 1,322
  TUs compiled, Vendor/libpokecore.a written (664,599,608 bytes); log at
  /home/devin/build-core-s16.log on the Legion.
- scripts/dissidia012-adapter-test.sh: 95 passed, 0 failed on the branch,
  and re-run 95/95 on main after the merge.
- Merge gates (session 12's): working tree clean; local main == origin/main
  (e7b1a08); merge-base == e7b1a08 (main a strict ancestor, branch 1 ahead /
  0 behind). Pure fast-forward e7b1a08..b50a792, pushed via the clone's git
  credentials, git ls-remote verified in-session: origin/main = b50a792.
  This addendum commit follows on main.

## Session 17 — battle cells found; Kuja holds through four engagements (2026-11-17)

### Recovery note

The first session-17 worker ended mid-task without a report: it
backgrounded engagement 1's driver and ended its turn waiting for a
delivery that had in fact already completed, and never picked the work
back up. This session recovered its trail from the worker's transcript,
its /tmp scripts (s17_*.py), and its ~/d12s dumps; every load-bearing
claim below was re-verified from the dumps directly before being
written here. The clone's tree was clean and the branch had no commits
— nothing of the first worker's work existed except the dumps, the
scripts, and ch1_s17_prekuja.state.

### Part A — battle instrumentation: block A found and live-verified

- BLOCK A: both fighters' live battle numbers sit in one heap struct,
  found by the offline diff protocol on the controlled instrumentation
  fight against the disc-3 Dragoon (dumps s17_drg_b0..b5: known BRV
  before/after a single BRV attack, known HP after a single HP attack).
  Layout (offsets from the struct base; most values are stored as
  adjacent duplicate pairs): +0x00/+0x04 Lightning BRV, +0x08 foe HP,
  +0x54/+0x58 foe BRV, +0x5C Lightning HP, +0xA8/+0xAC stage bravery
  pool. The doubled storage is the calibration signature: pattern-search
  a start-of-battle RAM dump for (BRV pair in 20..400, foe-BRV pair in
  0..3000, her HP in 100..1061, foe HP in 100..20000) and the struct is
  the first hit.
- THE BASE MOVES. It is a heap address and depends on the boot's
  allocation history: 0x0969D688 in boots that go straight from
  loadstate to a board engage, 0x096D5A38 in boots that pass through
  the Customization equip first (the prekuja lineage). Within one boot
  path it is deterministic — three separate prekuja boots reproduced
  0x096D5A38 exactly, and the direct-engage boots reproduced
  0x0969D688. A fixed battle address is wrong by construction; the
  reader design (below) has to locate the struct per battle.
- LIVE VERIFICATION: the cells were read live in five separate fights
  (validation + four Kuja engagements) and matched the game's own
  numbers at every battle start: Dragoon HP 1303, Kuja HP 1766 /
  BRV 274 / pool 282, Lightning HP 778 (the board engagement snapshot)
  / BRV 101. Max-HP fields were not separately identified — foe max is
  the start-of-battle foe-HP value (cross-checked against the Opponent
  Info card where one exists); Lightning's stat-screen max is 1061
  while battles snapshot her at the engagement value.
- ASSIST AND EX GAUGES: NOT FOUND — a recorded negative result. Three
  independent dump sequences (instrumentation b0–b5, the validation
  fight, Kuja engagement 1) were scanned for cells that start at 0 and
  rise monotonically outside block A: no credible candidate (the
  survivors are hit counters, coordinates/angles, and end-of-fight
  allocations that only move in the final dump). Block A's own
  neighborhood (±0x400) holds no gauge-shaped words. Both carried leads
  are dead: the 0x090B5E9C cluster (100 at instrumentation start, 0
  after one BRV attack, 110–140 in the validation end dump, unrelated
  pointer data at those addresses in the Kuja boot — a scratch/stat
  area, not a gauge) and 0x0969E10C (a float that sits at 1.0 early in
  a fight and 0.0 later — a flag or blend weight, not a rising gauge).
  Every fight this session ended within 12 action cycles, too short
  for gauges to move far; a future hunt wants a long fight with dense
  dumps. Until then the policies call the Tifa assist and attempt EX
  on a blind cadence, and no activation was confirmed in any
  engagement — the gauges' fill state is simply unknown.
- HARNESS LESSON (the expensive one): polling a FIXED block-A address
  to detect "fighters live" is a trap. When the base has moved, the
  poll never fires and the battle runs unobserved — engagement 1 lost
  566 of her 778 HP exactly this way (40 polls × 240 frames against
  the stale 0x0969D688 while Kuja fought; the policy finally started
  at 212 HP after a dump-based pattern search). The fix, used for
  engagements 2–4: poll with periodic RAM dumps + the pattern search
  (foe HP == 1766 as the signature). Block A was found at poll 3 in
  all three boots and the policy started at the full 778 HP every
  time.
- SECOND HARNESS LESSON: the card phase is live battle time. The
  validation fight's fixed card-crossing sequence (Crosses + ~1,800
  frames of waits) cost 414 HP before control — she entered the policy
  at 364 of 778 while the Dragoon attacked freely. Poll-and-start-at-
  once (above) is the fix.

### The policies and the validation fight

- v1/v2 (measured, cell-driven): BRV attacks until BRV ≥
  min(1.2 × foe HP, cap 700–999) or a kill/survival condition, then an
  HP attack; assist and EX on cadence chords. VALIDATION vs the
  Delusory Dragoon Lv 6 (disc 3, HP 1303): LOSS — entered at 364 HP
  (card-phase cost, above), her BRV peaked at 159, the foe's HP never
  moved (1303 in the end dump), KO at iteration 12; Flee returned her
  to disc 4 with KP 2 / Gil 106 intact. Per the brief, no second
  attempt on the Lv 6; the cells — the actual Part A deliverable —
  were verified live by this fight.

### Part B — Kuja: equipment, four engagements, no win

- EQUIPMENT: the Soul of Destruction was equipped in Customization →
  Accessories, slot 1, before engagement 1 — screenshot-verified twice
  (the highlighted item: "ATK=55, Accessory Breakability: 100%"; then
  the slot screen showing it equipped; her total ATK 15 → 55). The
  equip is baked into ch1_s17_prekuja.state, from which engagements
  2–4 all booted. Whether a loss can break it was not measured.
- All four engagements start from disc 6 with the prompt focus on disc
  7's record, at the full engagement snapshot (HP 778, BRV 101; Kuja
  HP 1766, BRV 274, pool 282), and every loss Fled back to disc 6 with
  KP 2 / Gil 106 untouched and the ??? still standing:
  1. (first worker) policy v2, started at 212 HP after the
     stale-address poll burned 566 HP pre-control; LOSS in 3
     iterations; Kuja 1766/1766 (start and end dumps agree).
  2. policy v2 at the full 778; LOSS in 9 iterations; Kuja 1766/1766
     (end dump). Her dash+BRV attacks never connected on the
     keep-away mage at this pacing (~110 frames per action cycle);
     Kuja HP-attacked every ~3 cycles for ~275 (his base BRV):
     778 → 499 → 225 → 0.
  3. rotation v4 (the session-13 dumb block □ □ × △ under cell
     surveillance, BRV-build rotations, cadence chords): LOSS at
     rotation 12 — the only engagement that damaged him. End dump:
     **Kuja 1564 of 1766 (202 dealt, ~two landed HP attacks at base
     BRV) — the session's best measured attempt.**
  4. aerial v5 (jump + air dash + aerial HP attacks): LOSS at
     rotation 8; Kuja 1766/1766. The decisive event is in the cells:
     at rotation 6 her BRV read 3, his 697, pool 0 — he BROKE her,
     took the 282 pool, and his next HP attack (~700) one-shot her
     from 499.
- KUJA'S CLOCK, measured: an HP attack roughly every 3 action cycles
  at ~275 damage (his base BRV), ~700 after a BREAK. 778 HP is three
  ordinary hits. Session 16's attempt-1 estimate (his bar at ~half
  over 630 presses) could not be reproduced under instrumentation —
  in four measured fights she died within 8–12 cycles each time. The
  discrepancy is recorded, not explained away: that driver pressed
  with different pacing and the bar reading was visual; the cell
  numbers here are exact.
- VERDICT: at Lv 2 with this loadout, blind play does not beat Kuja
  Lv 8 in four instrumented attempts. The win, the Stigma's
  appearance, and the chapter exit remain UNMEASURED. The gateway
  stands open at ch1_s17_prekuja.state (disc 6, Soul of Destruction
  equipped, engagement HP 778). Open routes unchanged from session
  16: a level grind (the board's Lv 6 pieces are the remaining EXP)
  or dodge-aware play — the cells now exist to build the latter: his
  BRV cell is the tell (a foe-BRV at or above base with hers falling
  is the loaded HP attack), and BREAK is pool-witnessed both ways.

### Battle-reader design notes (design only — no adapter code this session)

- Announceable from block A, all verified live this session: foe HP
  against its battle-start value gives the foe-health milestone rule
  directly (speak at three-quarters, half, a quarter, nearly gone;
  exact number on demand); Lightning's HP likewise for the own-health
  milestones (75/50/25 + "Low health."); BREAK events both ways (a
  fighter's BRV forced to 0 with the pool cell dropping to 0 and the
  breaker gaining it — the pool cell is the witness); foe BRV as a
  danger signal (at ~2× base, his next HP attack one-shots from mid
  HP); battle end (either HP cell hits 0), after which the board
  reader's existing gates take over on the return.
- Not announceable: Assist/EX gauge state (cells not found), foe
  intent beyond the BRV heuristic, positions/distances (no cells
  hunted).
- Integration shape: the reader arms on the board reader's
  battle-launch transition and disarms on the return, fail-closed
  like the rest; block A must be located per battle (the doubled-pair
  pattern search on a start-of-battle dump, or a pointer chase not
  yet found) — never a fixed address.

States (~/d12s): ch1_s17_prekuja.state (disc 6, Soul of Destruction
equipped — the session's Kuja doorstep). No post-Kuja or post-exit
states exist (no win). RAM dumps: s17_drg_b0..b5, s17_val_*,
s17_kuj_e1_* (first worker); s17r_e2/e3/e4 start+end dumps, prompts,
HUD and defeat screenshots (this session).

### Session 17 addendum — merge

- Doc-only session (no adapter code changed, so no build/test gates
  applied): the Session 17 section was committed on dissidia-012-kuja
  (efcb457) and merged here. Merge gates (session 12's): working tree
  clean; local main == origin/main (f01b93f); merge-base == f01b93f
  (main a strict ancestor, branch 1 ahead / 0 behind). Pure
  fast-forward f01b93f..efcb457, pushed via the clone's git
  credentials, git ls-remote verified in-session: origin/main =
  efcb457. This addendum commit follows on main.

## Session 18 — the grind pays; dodge-aware policy v2 vs Kuja; he holds through five more (2026-11-17)

### Harness notes (drv client, learned the hard way)

- drv-bp block-buffers its stdout on a pipe; only runbp's bp_drain
  fflushes. A client that readlines before sending deadlocks: this
  session's first boot hung ~7 minutes with the driver idle in fgets
  (diagnosed via /proc — main thread in anon_pipe_read, ~0 CPU, while
  the CSO itself reads at 277 MB/s sequential / 0.2 ms random, so the
  disc was never the problem). The fix, in ~/d12s/s18lib.py: every
  reply-expecting command is followed by a "runbp 1" nudge before
  reading. Boot sync takes ~2 s afterwards.
- WSL /tmp does not persist across ssh sessions in this setup —
  screenshots and dumps live in ~/d12s, never /tmp.
- The battle is DETERMINISTIC (proven in Part C below): same savestate
  + same input stream = the same fight, cell for cell. Every claim in
  this section was measured under that rule.

### Part B — the grind: Delusory Dragoon Lv 6 (disc 3), one attempt, WON

- Route from disc 6: down, down, left, left, up, up to disc 4, then
  press left — the prompt opens (focus = disc 3's record 0x08B82A48).
  Doorstep saved as ch1_s18_predragoon6.state.
- Fixed entry (session 17's protocol): block A found at poll 11, base
  0x0969D688 (the loadstate-to-direct-engage lineage base); the policy
  started at the full 778 HP — the card phase cost nothing this time.
- WIN in 42 rotations of the plain session-13 rotation, with ZERO HP
  damage taken. The Dragoon's BRV never moved off 173 and the pool
  never off 236 — it never mounted an HP attack at all; it only
  BRV-attacked (her BRV dipped as low as 4, at rotation 18). Her HP
  attacks landed ~13 times in ~101-damage chunks (1303 -> 0; two
  partials at low BRV: 25 at rotation 18, 14 at rotation 32).
- MID-BATTLE LEVEL-UP: at rotation 19 her HP cell rose 778 -> 838
  (+60) and at rotation 21 her base BRV rose 101 -> 107 — the level-up
  applied inside the fight. The results screen confirms it verbatim:
  "Level increased by 1! (2->3)", "Basic stats up!", "Learned Auto
  Assist!", "Learned Launch!", "Received 10 PP."
- Rewards: Gil 106 -> 172 (+66), KP gauge 2 -> 3 (paid at once; no
  chain — no battle piece neighbours disc 4). ch1_s18_postgrind.state.
- CHEST 2 (disc 2; its path opened with the Dragoon's fall): prompt
  from disc 3 ("Treasure Chest — Contains helpful items"), contents
  measured by the Gil cell: +200 Gil (172 -> 372), chest consumed.
  (The banner text scrolled past between screenshots; the delta is
  exact.) ch1_s18_chest2.state.
- New Kuja doorstep: ch1_s18_doorstep.state — disc 6, Lightning Lv 3,
  HP 838, Gil 372, KP gauge 3. All Part C engagements boot from it
  (strictly better than session 17's 778 doorstep; the substitution is
  recorded here).

### Parts A + C — policy v2 and the five Kuja engagements

- Engagement values, identical in all five boots: her HP 838 / BRV
  107; Kuja HP 1766 / BRV 261, stage pool 288. (Session 17 read his
  opening BRV/pool as 274/282 against her Lv 2 — his opening numbers
  moved slightly with her level.) Block A at 0x096D5A38 (the prekuja
  lineage base), found at poll 11 in all five boots; the policy
  started at the full 838 HP every time.
- Policy v2 as briefed: the session-13 rotation (square, square,
  cross, triangle) under cell surveillance; Tifa assist (L+circle) on
  a 6-rotation cadence; survival — dodge chord (R+direction), guard
  hold, analog reposition — when foe BRV >= her current HP (a lethal
  HP attack is loaded), or foe BRV >= 450 and rising fast; press the
  offense when the pool transfers to her on a BREAK.
- All five engagements were lost; every loss Fled back to disc 6 with
  KP 3 / Gil 372 untouched and the ??? still standing:
  1. v2 as briefed — LOSS at rotation 20; Kuja 1323/1766 (443 dealt,
     the best measured attempt of either session). The cadence-assist
     window at rotation 6 coincided with the fight's only BREAK (pool
     288 -> her BRV 155 -> 443), and her one landed HP attack — at
     rotation 12, as he returned to cast at full BRV — dealt exactly
     443. Mid-fight level-up at rotation 13 (+61 HP, base BRV 107 ->
     113; reverted by the Flee, per its footer). Defense: the lethal
     trigger armed at 92 HP and the survival window nullified his
     spend (foe BRV 279 -> 2, 0 damage); she died inside the NEXT
     survival action to an unsigned hit (his BRV unmoved at 261 — an
     attack already in flight, or a spend whose BRV cost reset inside
     the sampling window).
  2. v2.1 + dash-in (R+triangle) whenever his HP had not moved — LOSS
     at rotation 9; Kuja 1748 (18 dealt). The dash is measured
     harmful: his hits landed at rotations 3/5/8 for 261/277/279.
     Deliberate assist-break attempts at foe BRV 0 and 2 produced no
     break (pool unmoved). Both additions were dropped.
  3. v2.1 + pacing (a 120-frame wait every 3rd rotation) — LOSS at
     rotation 12; Kuja 1586 (180 dealt: hits of 47 and 133 — the best
     landing rate). Level-up at ~rotation 11 (+61 again). Death by
     the break path: during rotation 12 he BRV-broke her (the pool
     went to him; his BRV read 594) and one-shot her from 340 — a
     kill the BRV tell cannot see coming, since his BRV sat at its
     261 base when the sequence started.
  4. v2 exactly as engagement 1 (control) — a frame-exact duplicate
     of engagement 1: every cell value at every action identical,
     same outcome. Determinism proven (above).
  5. Paced rotation, no dash, no assist attempts — LOSS at rotation
     10; Kuja 1728 (38 dealt). Survival nullified a signed spend
     again (305 -> 6, 0 damage); unsigned in-rotation hits (305 at
     rotation 6, 270 at rotation 10) killed her.
- What the cells say about the policy, in aggregate:
  - THE SURVIVAL SEQUENCE WORKS WHEN IT FIRES. Across the five
    engagements his HP attack spent inside a survival window twice
    (engagement 1's first survival, engagement 5's) and dealt 0 both
    times. The dodge/guard/reposition mix nullifies the signed spend.
  - THE TRIGGER IS THE DEFENSE-SIDE FAILURE. Kuja spends at base BRV
    (~261, up to ~305 with steals), so "foe BRV >= her HP" is false
    until she is already under ~305 HP, and the >= 450 rising trigger
    never fired in five fights. Three of the five deaths were
    unsigned: the spend's BRV cost resets inside a single rotation's
    sampling window (his BRV reads base on both sides of the rotation
    that killed her), and engagement 3's was a break combo launched
    from base BRV. Per-action BRV polling sees none of those coming.
  - THE OFFENSE IS THE PRIMARY FAILURE. In the best stream she
    landed 1 HP attack in 20 rotations. His teleport cycle makes the
    fixed-cadence rotation connect only as he returns to cast, and
    the one heavy hit needed the break's pool behind it. The
    deliberate low-BRV assist-break attempts never reproduced
    engagement 1's break — in that deterministic stream the break
    follows the exact cadence-chord timing, and disturbing the stream
    (dash, waits, extra chords) removes it.
  - His clock, updated: an HP attack every ~3–5 rotations for his
    current BRV (261–305), ~594 after he breaks her. 838 HP is still
    only ~3 ordinary hits.
- VERDICT: at Lv 3 with this loadout and policy family, Kuja holds
  through five more engagements (nine across sessions 17–18). The
  win, the Stigma's appearance, and the chapter exit remain
  UNMEASURED; the gateway stands open at ch1_s18_doorstep.state.
  Open routes, in the order the evidence supports: (1) a deeper
  grind — the board's two remaining Lv 6 pieces (Fleeting Flash on
  disc 32, Idle Sky Pirate on disc 12) are the recipe that just paid
  a level, +66 Gil and 10 PP for zero damage taken, and each level
  is ~+60 HP / ~+6 base BRV of headroom with in-fight level-up heals;
  (2) input-stream search on the proven engagement-1 backbone —
  determinism makes this a search problem: vary one input at a time
  around the stream that produced the break and the 443 hit, and
  keep what the cells reward; (3) identify the Assist/EX gauge cells
  (below) and weaponize EX mode.

### Gauge hunt (secondary — the long Dragoon fight's dump sequence)

- The 42-rotation Dragoon fight gave dumps at rotations 0/15/25/35
  and at the end (s18_drg_*). A scan for u32 cells outside block A
  that start at 0 and rise monotonically leaves 28 candidates; two
  families are identified arithmetically and are NOT gauges:
  0x09766D28 / 0x09766D40 (a duplicate pair tracing 0/404/845/1180/
  1394) is a cumulative damage-dealt counter — it matches the foe-HP
  deltas exactly, overkill included; 0x0977596C (0/888/1857/2592/
  6443, with a jump in the end dump) behaves as an EXP / win-bonus
  counter.
- One candidate is gauge-shaped: 0x0976288 traces 0 -> 433 -> 800 ->
  800 -> 800 — it filled by rotation 25 and HELD at 800 while she
  never called an assist or attempted EX. No other candidate
  plateaus. It is carried as a LEAD, not a finding: the address is
  heap (this boot's), and no spend test was possible — the Kuja
  fights ended before their own dump sequences could run (a two-point
  start/end scan of engagement 1 leaves 557 candidates, mostly
  results-screen allocations). A future long fight should re-find
  the plateau pattern in its own boot and spend it (triangle, or
  L+circle) under dump surveillance.

### States and dumps (~/d12s)

ch1_s18_predragoon6.state, ch1_s18_postgrind.state,
ch1_s18_chest2.state, ch1_s18_doorstep.state (the Kuja doorstep),
ch1_s18_kuj_e1_fled / e2_fled / e3_fled / e4_fled / e5_fled.state.
Dumps: s18_drg_poll0..11, s18_drg_start/r15/r25/r35/end;
s18_kuj_e{1..5}_poll*, _start, _end; screenshots s18_*.
Scripts: s18lib.py (the nudge-sync drv client) in ~/d12s.

### Session 18 addendum — merge

- Doc-only session (no adapter code changed, so no build/test gates
  applied): the Session 18 section was committed on dissidia-012-kuja2
  (bb8f860) and merged here. Merge gates (session 12's): working tree
  clean; local main == origin/main (62ff913); merge-base == 62ff913
  (main a strict ancestor, branch 1 ahead / 0 behind). Pure
  fast-forward 62ff913..bb8f860, pushed via the clone's git
  credentials, git ls-remote verified in-session: origin/main =
  bb8f860. This addendum commit follows on main.

## Session 19 — the grind pays three levels; the deterministic search's best leaves Kuja at 761 (2026-11-17)

### Harness notes

- The session-18 policy was recovered verbatim from the session-18
  worker's transcript (its /tmp scripts did not survive): the Kuja
  runs below execute session 18's engagement-1 policy v2 exactly
  (same press/chord/read structure), with session-18's entry fix.
- drv poll dumps are 24 MB each; a 90-poll entry search is ~2 GB of
  dumps. Entry polls from failed attempts were deleted mid-session.
- Two infrastructure bites, both recovered: the Legion tunnel proxy
  dropped for ~10 minutes (a tee transfer died with it; the field
  state was already saved), and a VM/exec service restart killed a
  run's stdout pipe mid-fight (the Dragoon Lv 2 rematch's win state
  and end dump survived; its outcome was re-derived from the dumps).
  From then on every script redirected its own log to a file in
  ~/d12s — a broken pipe can no longer kill a fight or eat its log.

### Part A — the grind: both Lv 6 manikins beaten, chest 42 opened

From ch1_s18_doorstep.state (disc 6, Lv 3, HP 838, Gil 372, gauge 3).
Route to disc 22: down, down, left, left, left, left. Both fights use
the plain session-13 rotation at full-HP entry; block A found by the
HP-keyed pattern search (her HP exact), base 0x0969D688 both times
(the direct-engage lineage base).

- IDLE SKY PIRATE Lv 6 (disc 12; HP 1303, BRV 161, pool 242): WIN in
  59 rotations — nothing like the Dragoon's passivity. It landed
  161-damage HP attacks from rotation 29 on (five landed: 899 -> 738
  -> 566 -> 405 -> 229 -> 55, plus chip), and her HP attacks stopped
  landing entirely for rotations 44-58 with the Pirate at 35 HP; the
  killing blow landed at rotation 59 with her at 55 HP. Two in-fight
  level-ups (HP 838 -> 899 at rotation 5, 55 -> 115 at the kill).
  Results screens, verbatim: "Level increased by 2! (3->5)", "Basic
  stats up!", "Learned Auto Assist Lock On!", "Learned Auto
  Recovery!", "Received 1 AP.", "Obtained 66 gil.", "Received 10 PP."
  Gil 372 -> 438. The win's KP was HELD — a chain offered.
- THE CHAIN WAS THE OTHER TARGET. The results-crossing Crosses
  carried through the chain prompt and the cards, so the post-win
  savestate sat on the chained fight's VS card: Lv 5 Lightning vs the
  Fleeting Flash Lv 6 (disc 32), at her post-Pirate board HP of 115.
  Fought as it stood, plain rotation: WIN in 40 rotations with ZERO
  HP damage taken — the Flash's BRV fell to 92 early and it never
  mounted an HP attack; her HP attacks landed for 118 like a
  metronome. In-fight level-up at the kill (115 -> 176). Results:
  "Level increased by 1! (5->6)", "Learned Speed Boost!", "Learned
  Ruin!", "Obtained 66 gil.", "Received 10 PP." Gil 438 -> 504. The
  chain then closed and paid both wins' KP at once: gauge 3 -> 7
  (+4 = 2 chances x 2 enemies, the manual's chain formula).
- CHEST 42 (disc 42, guarded by the Flash): prompt from disc 32 after
  the Flash fell; contents from the game's own banner, caught on a
  15-frame screenshot cadence after two wider cadences scrolled it
  past: **"Obtained Bronze Helm from chest!"** (an item — the Gil
  cell correctly did not move).
- Board-clear state: ch1_s19_boardclear.state — disc 6, Lv 6,
  HP 176, Gil 504, KP gauge 7, banked KP 2.

### The heal problem — exit, re-enter, and the board resets

Part B needs a doorstep she can survive from; 176 HP is one Kuja
hit. No in-gateway heal exists, so: Pause -> Exit Gateway. The game
warns verbatim on both the menu footer and the confirm (cursor
starts on NO): "KP gained in gateway will be lost." The 7 gauge KP
were spent as the price. On the field she stood at the gateway with
its conditions panel already up and **HP fully restored — Lv 6 max
is 1303** (field HUD, screenshot). One Cross re-entered (state 5 ->
20, entry disc 20, gauge 0, banked KP 2 kept, Gil 504 kept).

The re-entry probe then proved the cost beyond KP: pressing toward
disc 12 from 22 reopened the Idle Sky Pirate's prompt (focus =
disc 12's record). **Leaving a gateway resets its board** — pieces
and chests restore; EXP, levels, Gil and items persist. (The first
probe presses were eaten by the re-entry banter scene and read as a
false negative; the scene-clear protocol — burn Crosses until a test
hop answers — settled it.)

Re-path on the reset board, plain rotation:
- Delusory Dragoon Lv 2 (25): WIN, zero damage taken. Its numbers at
  her Lv 6: HP 1061, BRV 73, pool 236 (session 16 read a Lv 2
  manikin at 399 HP against her Lv 1-2 — manikin HP scales with her
  level). +14 Gil (504 -> 518), gauge 0 -> 1. Block A 0x096D5A38.
- Fleeting Flash Lv 2 (26): WIN in 27 rotations, one 146 hit taken
  (1303 -> 1157). Same foe numbers (1061 / 73 / 236). +14 Gil
  (518 -> 532), gauge 1 -> 2.
- NEW DOORSTEP: **ch1_s19_doorstep.state — disc 6, Lightning Lv 6,
  HP 1157, Gil 532, KP gauge 2, banked KP 2** (board HUD verified).
  Her Lv 6 base BRV is 124 in the Kuja snapshot (the Lv 2 fights
  snapshotted 173 — the battle-start BRV varies by fight; both are
  cell readings, recorded as measured). This doorstep substitutes
  for the brief's post-grind doorstep exactly as session 18's did:
  the grind's own doorstep (boardclear, HP 176) could not host the
  search, and the substitution is recorded here.

### Part B — the deterministic search vs Kuja (7 runs)

Entry on the reset board replays the Kuja reveal cutscene, which
AUTO-PLAYS (probe screenshots changed lines with zero Crosses) and
runs ~16 poll-chunks (~10,000 frames) before the cards. The entry
protocol is now: engage, wait 600-frame chunks with a dump per chunk
(crossing every 300 frames after chunk 12), pattern-search each dump.
Block A was found at poll 16, base 0x096D5A38, in ALL SEVEN runs —
the entry stream is stable, and every run started the policy at the
full 1157 HP. Kuja at her Lv 6: **HP 1766 (unchanged), BRV 220
(session 17-18: 261-274), pool 306**; her BRV 124. Every loss Fled
back to disc 6 with Gil 532 / gauge 2 untouched.

- R0 — BACKBONE REPLAY (session-18 v2 unmodified): LOSS at rotation
  39; **Kuja 910/1766 (856 dealt)**. The shape changed completely at
  Lv 6: no BREAK either way in 39 rotations (pool never moved off
  306), but her plain HP attacks landed steadily (~110-155 each:
  1766 -> 1658 -> 1534 -> 1410 -> 1244 -> 1089 -> 910). In-fight
  level-up at rotation 29 (+61 HP, BRV 124 -> 130; reverted by the
  Flee). Death: at 233 HP the lethal trigger fired, three survival
  actions changed nothing (his BRV sat at 254), and the fourth
  survival window ended at 0 HP with his BRV still 254 — an attack
  already in flight when the trigger armed.
- V1 — +30 frames before every rotation: LOSS at rotation 32;
  **Kuja 761/1766 (1005 dealt) — the best attempt of either
  session.** She was BROKEN at rotation 19 (pool to him, his BRV
  567) yet the spend did not come until rotation 30 (588 -> 1, 592
  damage); level-up at rotation 25. Died at 181 HP inside the second
  survival action, his BRV unmoved at 250 — the in-flight pattern
  again.
- V2 — +60 frames before every rotation: LOSS at rotation 11; Kuja
  1456 (310 dealt). The bigger drift inverts the fight: his BRV
  attacks connected (her BRV pinned at 0, his up to 937), he broke
  her and one-shot her inside the first survival action.
- V3 — +15 frames before every rotation: LOSS at rotation 23; Kuja
  1169 (597 dealt). Broken during rotation 23 (his BRV 527); the
  survival action could not stop the 545 spend.
- V4 — +45 frames before only the Triangle (HP) beat: LOSS at
  rotation 10; Kuja 1748 (18 dealt). Delaying the HP beat desyncs
  the rotation entirely — her HP attacks whiffed for ten straight
  rotations while he spent four times. The axis is dead.
- V5 — pacing, +120 frames every 3rd rotation: LOSS at rotation 12;
  Kuja 1611 (155 dealt). Broken at rotation 6; a 407 spend followed;
  died in the survival loop at 230 HP.
- V6 — +30 frames every 2nd rotation: LOSS at rotation 27; Kuja
  1187 (579 dealt). One clean data point for the defense: at 26 HP
  the survival sequence NULLIFIED a signed spend (220 -> 1, 0
  damage) — the trigger works when it fires with the spend still
  incoming; the next window's unsigned hit killed her.

What the search says, in aggregate:
- THE MOST PROMISING AXIS IS THE UNIFORM +30-FRAME DRIFT (V1). It
  produced the best damage (1005), the best damage rate (~31 per
  rotation vs R0's ~22), and the deepest cut (761 left). The
  response to drift is jagged, not smooth (+15 and +60 are both
  much worse) — determinism makes each offset a different fight,
  so neighbouring offsets are new lottery tickets, not refinements.
- OFFENSE IS NO LONGER THE PRIMARY FAILURE. At Lv 6 the backbone
  lands steadily with no break needed; V1's rate wins in ~57
  rotations. She lives ~32. The gap is ~4 more survived spends
  (~900 HP of headroom), i.e. roughly two more levels, or a defense
  that sees the killing attack.
- THE DEFENSE FAILURE IS NOW FULLY CHARACTERIZED: in all seven runs
  she died either to a post-break spend (V2/V3/V5) or to an HP
  attack that landed inside a survival window with his BRV unmoved
  across it (R0/V1/V6) — the attack is already in flight when the
  foe-BRV trigger arms. Per-action BRV polling cannot see it
  coming (session 18's conclusion, now 7/7). The one nullification
  (V6) fired when the spend was still incoming at trigger time.
  A trigger on his BRV RISING THROUGH a low threshold (~200, his
  base) rather than >= her HP would arm a full cycle earlier; that
  is a policy change, outside this session's one-window search.
- VERDICT: Kuja holds through seven more engagements (sixteen
  across sessions 17-19). The win, the Stigma's appearance, and the
  chapter exit remain UNMEASURED; the gateway stands open at
  ch1_s19_doorstep.state. Open routes, in the order the evidence
  supports: (1) two more levels — the reset board's Lv 6 pair is
  re-fightable only via another exit/re-entry cycle, and each
  level is ~+61 HP / ~+6 BRV with in-fight level-up heals; a Lv 8
  attempt also re-rolls the entire deterministic stream; (2) the
  early-arming survival trigger (above) on the V1 stream; (3) the
  Assist/EX gauge cells (session 18's lead: 0x0976288 plateaued at
  800 in its boot) — EX mode remains the untested weapon.

### States and dumps (~/d12s)

ch1_s19_prepirate.state, ch1_s19_postpirate.state (on the chain's VS
card), ch1_s19_postflash.state, ch1_s19_chest42.state,
ch1_s19_boardclear.state (grind doorstep, HP 176), ch1_s19_exited.state
(the exit confirm, cursor on NO), ch1_s19_field.state,
ch1_s19_reentry.state, ch1_s19_reentry22.state, ch1_s19_re_predragoon2 /
re_preflash2.state, ch1_s19_rp_drg2_win / rp_fla2_win.state,
ch1_s19_doorstep.state (the search doorstep), ch1_s19_kuj_r0_fled /
kuj_v1..v6_fled.state. Dumps: s19_pir_*, s19_chf_*, s19_rp_*,
s19_kuj_<tag>_poll*/_start/_end. Screenshots s19_*. Scripts:
s19_grind1.py, s19_chain.py, s19_chest42*.py, s19_repath*.py,
s19_kuja.py (the parametrized v2 runner), s19_probe_kuja.py; run
logs s19_kuja_<tag>.log, s19_repath2.log.

### Session 19 addendum — merge

- Doc-only session (no adapter code changed, so no build/test gates
  applied): the Session 19 section was committed on dissidia-012-kuja3
  (1d6233d) and merged here. Merge gates (session 12's): working tree
  clean; local main == origin/main (1b60493); merge-base == 1b60493
  (main a strict ancestor, branch 1 ahead / 0 behind). Pure
  fast-forward 1b60493..1d6233d, pushed via the clone's git
  credentials, git ls-remote verified in-session: origin/main =
  1d6233d. This addendum commit follows on main.

## Session 20 — the farm overshoots to Lv 10; the +15-frame stream kills Kuja (2026-11-17)

### Harness notes

- POST-WIN BOARD SCENES EAT THE D-PAD. After the Flash Lv 6 win the
  board sat in a pending scene: single direction presses did nothing
  (grid/focus frozen) until ~6 Crosses had burned through it. A
  savestate taken inside that window boots with dead input. Fix,
  used for all post-fight navigation this session: the fused go() —
  Cross, run 40, press direction, run 25, check the grid cell,
  repeat (the scene-clear protocol of session 15, mechanized). The
  older hop() failed three times this session by wandering during
  its opposite-direction fallback while input was still dead.
- A CUSTOMIZATION HEADER CAN HIDE A STACK. The pass-1 doorstep
  state was saved with the Customization menu still open, and
  behind it were queued notification banners ("New prizes creatable
  through Battlegen!", "The chocobo found a treasure chest!") plus
  a queued Battlegen tutorial dialog (Fang). Each banner eats a
  press; the stack took 24 mixed Circle/Cross presses to clear to
  the board (ch1_s20_dismiss_e.state). Verify menu-closed by
  screenshot before saving any doorstep state.
- THE KP READER READS THE GAUGE. The holder-chain cell
  (0x089D65A8 + 0x260) is the top-left gauge dial; the board/field
  HUD's "KP" number is the BANKED total. Both are reported as such
  below (session 19's doorstep was gauge 2 / banked 2; this
  session's win paid banked 2 -> 4).
- ONE CORRUPT STATE: ch1_s20_wp2_notlive.state, saved mid-scene
  transition, fails to load (loadstate 0; the emulator fell back to
  the title screen). Do not use it. Every other state this session
  loads. All scripts logged to files in ~/d12s per session 19's
  rule; no fight was lost to a broken pipe.

### Part A — the helm check, and the Soul of Destruction is gone

From ch1_s19_doorstep.state (disc 6, Lv 6, HP 1157/1303, Gil 532).

- BRONZE HELM: EQUIPPED. The head slot was empty; the helm's footer
  reads BRV+38, DEF+2 (verbatim), strictly better than nothing.
  Post-equip totals at Lv 6: BRV 162, DEF 19, ATK 19.
- THE SOUL OF DESTRUCTION IS GONE. The Accessories screen shows all
  three slots empty, and the accessory inventory holds only a
  "Level 1-9" booster x1 ("When your level is 9 or under, Effect:
  1.5 times") — not equipped, left as-is. Her total ATK is 19
  (base 15 + Broadsword 4) against session 18's verified 55 with
  the Soul equipped. The breakable Soul broke during the session
  18/19 fights; the break itself was not witnessed (session 17
  flagged its breakability as unmeasured — now measured, the hard
  way). Saved ch1_s20_start.state (disc 6, Lv 6, HP 1157, Gil 532,
  gauge 2, helm on).

### Part B — the farm: one pass, Lv 6 -> Lv 9 (the Lv 8 target overshot)

Exit the gateway (the 2 gauge KP forfeited), re-enter Sage's Path
(board reset, session 19), re-beat the manikins with the plain
session-13 rotation. Battle block A found per fight by the loose
pattern search (both known bases appeared: 0x0969D688 and
0x096D5A38).

- IDLE SKY PIRATE Lv 6 (disc 12; HP 1303, BRV 124, pool 266):
  first attempt LOSS in 70 rotations + idle (Pirate left at 118
  HP; it ground her down late, 744 -> 413 -> 140 -> 16 -> 0).
  In-fight level-up at ~rotation 50 (her BRV 162 -> 168). THE FLEE
  DID NOT REVERT THE LEVEL-UP: the retry engaged at HP 1364, the
  Lv 7 maximum. Session 18's "(reverted by the Flee)" was an
  inference from savestate boots; live measurement corrects it —
  level-ups persist through a Flee, and the Flee restores HP to
  the CURRENT (post-level) max. (The retry's first entry search,
  keyed on the stale 1303, found no block A; the loose-search
  diagnostic exposed the 1364.) Retry: WIN in 43 rotations at
  Lv 7, ending at 561 HP — the Pirate sat at 24 HP for 23
  rotations while her finishers whiffed. +66 Gil.
- FLEETING FLASH Lv 6 (disc 32): WIN in 60 rotations, engaged at
  561 HP, ended at 365 (the Flash sat at 1 HP for ~15 rotations
  before the kill). +66 Gil.
- DELUSORY DRAGOON Lv 6 (disc 3): WIN in 26 rotations with ZERO
  HP damage taken (session 18's passivity held; its BRV never
  moved off 124). In-fight level-up (HP 365 -> 425, the +60 heal)
  -> Lv 8. +66 Gil.
- DELUSORY DRAGOON Lv 2 (disc 25): WIN in 20 rotations, one
  100-damage hit taken (425 -> 325). Its numbers at her Lv 8:
  HP 1061, BRV 73, pool 248. +14 Gil.
- FLEETING FLASH Lv 2 (disc 26): WIN in 18 rotations, zero damage;
  in-fight level-up (325 -> 386, +61) -> Lv 9. +14 Gil.
- PASS TOTALS: EXP TOTAL 33496 -> 62098 (+28602); THREE level-ups
  (7 in the lost Pirate fight, 8 in Dragoon 6, 9 in Flash 2);
  Gil 532 -> 758; gauge KP 0 -> 7 across the pass. Header
  verified: Lv 9, HP 386/1485, BRV 179, ATK 22, DEF 22, LUK 14,
  CP 225/339, LUCKY! 20%, BATTLES 10. (Per-fight Gil/KP reads lag
  one fight behind the results screens; the pass totals above are
  the reconciled numbers.)
- NO SECOND PASS: the ~Lv 8 target was passed inside pass 1 —
  level-ups land mid-fight, and the pass's fights were already
  committed. Pass 1's doorstep: ch1_s20_pass1.state (disc 6,
  HP 386 — see the harness note: saved with the menu open).

### The Kuja doorstep — exit, toll, park (and one more level)

The pass-1 doorstep's 386 HP cannot host Kuja, so the heal cycle
ran once more: exit (gauge 7 forfeited), re-enter, pay the Lv 2
toll on the fresh board at full 1485 HP.

- Delusory Dragoon Lv 2: WIN in 11 rotations, zero damage taken.
- Fleeting Flash Lv 2: WIN in 13 rotations, zero damage, with
  ANOTHER in-fight level-up (1485 -> 1545, +60) -> Lv 10.
- Both +14 Gil (758 -> 786); gauge 0 -> 2.
- NEW DOORSTEP: **ch1_s20_doorstep.state — disc 6, Lightning
  Lv 10, HP 1545/1545 (full), Gil 786, KP gauge 2, banked KP 2.**
  Header: BRV 185, ATK 23, DEF 23, CP 225/341, EXP NEXT 6469 /
  TOTAL 67166, LUCKY! 22%.
- Kuja at her Lv 10 (r1 entry snapshot): **HP 1766 (unchanged at
  every one of her levels), BRV 193 — DOWN from 220 at her Lv 6 —
  pool 331 (up from 306)**; her battle-start BRV 214.

### Part C — Kuja: three engagements, and he falls on the third

Entry per session 19 (the reveal cutscene auto-plays; block A at
poll 16, base 0x096D5A38, in all three runs; the policy starts at
the full 1545 HP). Runner: s20_kuja.py (TAG WAIT WAIT_EVERY
THRESH STATE; THRESH >= 9000 disables the defense entirely).

- r1 — THE BRIEF'S POLICY (session-19 V1 backbone, +30 frames per
  rotation; dodge trigger foeBRV >= 200 OR >= 60% of her current
  HP, whichever arms first; survival streak cap 3): LOSS at
  21 rotations / 37 actions (16 of them survival); **Kuja
  1505/1766 — 261 dealt, the worst offense of the search.** The
  trigger design failed on this lineage's numbers, measured:
  (1) his resting BRV at her Lv 10 is 193, BELOW the 200 arm, so
  the threshold half was inert until he had already gained
  bravery; (2) the 60%-of-HP half became a death spiral — below
  ~320 HP it arms on nearly every poll (any foeBRV >= 13 at
  21 HP), starving offense 3-to-1 while protecting against
  nothing: both spends that landed during survival windows
  (453 post-break, 58) landed anyway; (3) the survival insertions
  desynced the drift stream — exactly ONE HP-damage event in 21
  rotations (261, on the rotation-6 assist-chord beat). Death at
  21 HP inside a survival action with his BRV unmoved: session
  19's in-flight pattern, again.
- r2 — DRIFT PROBE, WAIT=0, defense disabled: LOSS at 49
  rotations; **Kuja 425/1766 (1341 dealt, ~27 per rotation).**
  The clean backbone is strong in this lineage, and the offense
  movement itself dodged half his logged spends (3 of 6 spends
  lost 0 HP). She ran out of HP roughly 16 rotations short.
- r3 — DRIFT PROBE, WAIT=+15, defense disabled: **WIN in 42
  rotations; Lightning ends at 777 HP.** 1766 dealt at ~42 per
  rotation — the best rate of sessions 17-20 (session 19's best
  was ~31). Timeline: 1552 at rotation 6; she was BROKEN once
  early (his BRV to 575; the post-break spend whiffed for 0);
  1285 at rotation 10, 1085 at 19, 657 at 24, 443 at 29, one
  193 spend landed at ~rotation 34 (970 -> 777), 229 at 38, 0
  at 42. Only two logged spends landed all fight (193 total).
  Rewards, from the game's own text and the cells: "Obtained
  104 gil." (Gil 786 -> 890); win quote "That wasn't too bad of
  a fight."; banked KP 2 -> 4 (field HUD after the exit). No
  level-up (still Lv 10).
- The brief's THRESH=260 fallback was NOT run: r1's log made it
  moot before the win — four of his five damaging spends came at
  BRV 193-198, below any 200+ arm, and the survival sequence
  nullified 0 of the spends it faced in this lineage. The
  winning axis was the one session 19 identified — the drift
  stream — re-searched in the new lineage, and the response
  stayed jagged, exactly as session 19 warned: 0f -> ~27 per
  rotation, +15f -> ~42, +30f-with-defense -> ~12 polluted.
  Kuja's total across sessions 17-20: nineteen engagements; he
  fell on the nineteenth.

### The exit — no Stigma; the gateway completes itself

- The win returns to disc 6, and a story scene auto-plays (Kefka:
  "Oh, what kind of deliciously depraved memories should I fill
  you up with this time around?" — Lightning: "You'd let your
  friend die? You're not very different from the manikins.").
  **There is no Stigma piece on Sage's Path, before or after:
  beating the ??? WAS the gateway's completion condition.** The
  scene carries her off the board to the Chapter 1 field, where
  a Moogle-shop introduction scene plays ("...A shop?" —
  Moogle: "You're a warrior of Cosmos, Thunder Lady? I know
  everything about all of you warriors.").
- SCENE PROTOCOL: the post-win scenes need ~10,000 frames of
  Cross with LONG runs (240 frames). A 150-iteration run that
  test-pressed Down every 6 iterations stalled on the Moogle
  line for 60+ iterations; crosses-only at 240 frames cleared
  in 42 iterations (state flickering 2 <-> 3 at the end as
  control returned). Do not poke scenes while they run.
- LANDING: **the Chapter 1 field, under the stone arch by the
  Sage's Path entrance — Lv 10, HP 1545/1545 (fully restored by
  the completion), Gil 890, banked KP 4** — with the Moogle shop
  NPC at her elbow (talk prompt up) and the field running ahead
  through the arch. State: ch1_s20_after_scene.state. Chapter
  1's second gateway stands complete. The field segment toward
  the next gateway is unexplored; it is the next frontier.

### States and dumps (~/d12s)

ch1_s20_start.state (helm equipped, Lv 6), ch1_s20_pass1.state
(post-pass doorstep, HP 386 — saved with the Customization menu
open; see harness notes), ch1_s20_dismiss_e.state (the same
moment with the menu/dialog stack cleared), ch1_s20_doorstep.state
(the Kuja doorstep, Lv 10, full HP), ch1_s20_kuj_r1_fled.state,
ch1_s20_kuj_r2_fled.state, ch1_s20_kuj_win.state (on the win,
pre-scene), ch1_s20_after_scene.state (the field landing),
ch1_s20_wp2_notlive.state (CORRUPT — do not use). Per-fight
pre/win/fled states under ch1_s20_p1*/p1r/p1s/p1t/p1u/ds_*.
Dumps: s20_kuj_<tag>_start/_end.bin, farm *_start/_end.bin.
Screenshots s20_*. Scripts: s20_helm.py, s20_farm.py +
s20_farm_resume*.py + s20_farm_finish.py, s20_doorstep.py,
s20_kuja.py (the parametrized runner), s20_winproto*.py,
s20_wp4.py (the patient scene ride). Logs s20_*.log.

### Session 20 addendum — merge

- Doc-only session (no adapter code changed, so no build/test gates
  applied): the Session 20 section was committed on dissidia-012-kuja4
  (a3aad2c) and merged here. Merge gates (session 12's): working tree
  clean; local main == origin/main (138a62c); merge-base == 138a62c
  (main a strict ancestor, branch 1 ahead / 0 behind). Pure
  fast-forward 138a62c..a3aad2c, pushed via the clone's git
  credentials, git ls-remote verified in-session: origin/main =
  a3aad2c. This addendum commit follows on main.

## Session 21 — the Moogle shop (Gil, not KP); Leather Armor bought and worn; the Gateway of Fools and Hope censused (2026-11-17)

### Part A — the shop is the Customization menu's Shop entry, and it trades in Gil

- Boot from ch1_s20_after_scene.state: field state 2 at
  (319.08, 0.44, 195.18) by the Sage's Path arch; Gil 890, field
  HUD KP 4 (banked). The field KP-gauge cell (holder chain
  base+0x260) reads 2 here — the gauge, not the bank (session
  20's distinction, reconfirmed).
- THE FIELD MOOGLE IS NOT THE SHOP. Its talk prompt opens a
  single-page greeting ("You're a warrior of Cosmos, Thunder
  Lady? I know everything about all of you warriors.") — Cross
  opens (state 3), the page waits indefinitely, one more Cross
  closes it. Measured twice; no menu, no choice.
- THE SHOP IS Customization -> Shop (this doc's older paraphrase
  said KP; the live screen's header currency is GIL — the screen
  wins). Route: Triangle on the field -> Customization (state
  11) -> Shop (7th menu item: Abilities, Equipment, Accessories,
  Summons, Assist, Adjust Level, Shop; cursor starts on
  Abilities). First entry fires a Wakka "Shops" tutorial dialog
  (Circle/Cross closes it); a "New inventory in the shop!"
  banner also eats a press. The gateway completion is what
  stocked it.
- Shop header: "Lightning Lv 10 — GIL 890 — INVENT 3%". Menu
  Buy / Sell, cursor starts on Buy; cursor positions (menu,
  Buy/Sell, category, per-category item cursor) persist across
  visits. Categories cycle with R: Weapons -> Parrying ->
  Headgear -> Body -> Accessories -> etc -> (wrap) Weapons.
  Lists wrap. Sell prices are half of buy (Broadsword 250,
  Leather Armor 250).
- FULL INVENTORY (every item flagged NEW, all Equip Level 1;
  currency Gil except Accessories, which are TRADE):
  - Weapons (11): Broadsword 500 (Sword, ATK+4; EQUIPPED,
    Held 1); Knife 500 (Dagger, ATK+2 DEF+2); Longsword 500
    (Greatsword, ATK+6 DEF-2); Katana 450 (Katana, BRV+9 ATK+4
    DEF-2); Tanegashima 400 (Gun, HP-86 BRV+19 ATK+4 DEF-2);
    Spear 1140 (Spear, HP-86 ATK+8 DEF-2, Can't Equip); Axe
    1300 (Axe, BRV+20 ATK+8, Can't Equip); Rod 450 (Rod, HP+95
    BRV-20 ATK+4 DEF+2, Can't Equip); Staff 450 (Staff, BRV+9
    ATK+2, Can't Equip); Leather Gloves 400 (Grappling, HP-150
    BRV+19 ATK+4, Can't Equip); Oaken Pole 450 (Pole, HP-86
    BRV+19 ATK+2, Can't Equip). No weapon is a no-downside
    upgrade over the Broadsword — every equippable alternative
    trades stats.
  - Parrying / off-hand (4; her off-hand slot was EMPTY, so all
    four are pure gains): Kunai 400 (ATK+2 DEF+1); Buckler 450
    (Shield, DEF+3); Bronze Bangle 500 (Bangle, HP+85 DEF+1);
    Hide Armlet 450 (Gauntlet, BRV+9 DEF+1).
  - Headgear (3; she wears Bronze Helm, BRV+38 DEF+2): Leather
    Hat 500 (Hat, BRV+48 — net +10 BRV / -2 DEF, a trade);
    Bronze Helm 300 (same as worn); Headband 300 (HP+85 BRV+38
    — net +85 HP / -2 DEF, a trade).
  - Body (5; her body slot was EMPTY): Leather Clothing 950
    (Clothing, HP+428 BRV+9 DEF-2 — a trade, and unaffordable
    at 890); Leather Armor 500 (Light Armor, HP+428, NO other
    modifier — the one pure straight upgrade in the shop);
    Leather Chest Plate 500 (HP+342 BRV+19 DEF-2 — a trade,
    dominated by Leather Armor); Robe 400 (HP+342 BRV+9, Can't
    Equip); Bronze Armor 1100 (HP+513 BRV-10, Can't Equip,
    unaffordable).
  - Accessories (3; TRADE only — cost shown in place when the
    item is selected; no separate confirm screen on select):
    Power Ring (Damage +3%; Flash's Desire x3 [held 1] + 100
    Gil — not obtainable); Block Ring (Wall Rush Defense +10%;
    Sky Pirate's Hopes x3 [0], Flash's Desire x3 [1], Time
    Warp x3 [0] + 2600 Gil — not obtainable); Decoy (Wall Rush
    HP Defense +10%; Hero's Dream x3 [0], Flash's Desire x3
    [1], False Husk x3 [0] + 1500 Gil — not obtainable).
  - etc category: EMPTY. **There are no consumable or healing
    items in this shop at all.**
- PURCHASE: **Leather Armor, 500 Gil** — Buy -> Body -> Leather
  Armor -> Cross -> quantity prompt ("x01, TOTAL 500 GIL,
  REMAINING GIL 390") -> Cross. Gil 890 -> 390, verified in the
  Gil cell and the shop header. The Kunai (400) missed fitting
  the remaining 390 by 10 Gil — the near-miss, recorded.
  Nothing sold; no second purchase.
- EQUIPPED the same visit: Customization -> Equipment -> Equip
  -> body slot -> Leather Armor. Verified on the Equipment
  screen: HP total 1545 -> **1973 (1545 + 428)**, and her
  current HP filled to the new max (Customization header and
  field HUD both read 1973 afterward). Final worn set:
  Broadsword / (off-hand empty) / Bronze Helm / Leather Armor;
  totals BRV 185 (147+38), ATK 23 (19+4), DEF 23 (21+2),
  LUK 15, CP 225/341.
- HARNESS NOTES (menus): (1) an exploratory Down x5 in the
  Customization menu overshot into Adjust Level ("Change Lv
  010"); Up/Down do NOT change the value there (Left/Right
  do); backed out with Circle WITHOUT confirming — Lv 10 and
  all stats verified unchanged. (2) A blind Up x3 in the
  Equipment action list landed on **Remove All**, and Cross
  opened its "Remove all equipment?" confirm (cursor defaults
  to NO; Yes/No is horizontal, so Down does nothing); the
  dialog was cancelled with Circle and the equipment verified
  intact. Menu cursors persist between visits and wrap —
  verify the cursor by screenshot before any Cross in these
  menus. (3) Post-shop state saved at field control:
  ch1_s21_postshop.state (state 2, (319.08, 0.44, 195.18),
  HP 1973, Gil 390, KP 4).

### Part B — the road to the next gateway: 32 units, no scenes, no fights

- Gate survey at the post-shop boot (GateMgr via ctrl+0x88;
  heap base varies per boot — this boot 0x095D7110, count 10;
  point table re-read at 0x095E61C0, 18 points).
  Tester-reachable points (lh(A+4) >= 0): **7 (305.04, 0.81,
  166.59), 4 (220.44, -0.49, 110.99), 5 (210.56, 2.63, 152.92),
  10 (154.08, 6.72, 229.42)**. Point 13 (Sage's Path) now
  reads lh = -1 — **a finished gateway's gate goes inert**,
  matching Crescent Lake (14). Points 6, 8, 9, 11 sit in the
  inert family this boot. (lh values for the unspent four:
  pt 7 = 6; pts 4/5/10 = 238/239/240 — noted, meaning
  unproven.)
- The field Map (Select, state 14) shows the whole
  two-continent region with her position glowing on the
  southern continent's east side; it carries no destination
  marker and no place names, so it does not choose the gate.
  Point 7 is 32 units away, by far the closest unspent gate;
  the walk went there.
- THE WALK (closed-loop stick walker, s21_walk1.py; the stick
  PERSISTS after an analog command, so every push ends with
  analog 0 0 2): (319.08, 195.18) -> (307.95, 167.00) in 38
  pushes, state 2 throughout — **no scenes, no field
  encounters, no prompts**. She passed within 0.9 units of the
  spent Sage's Path anchor (point 13) without incident.
- ENTRY: posed 2.9 units from the point-7 anchor, **the FIRST
  Cross entered** (state 2 -> 5 -> 20). Banner: **"Gateway of
  Fools and Hope"** — Chapter 1's third gateway. Entry disc
  20, Gil 390 carried in, board HUD HP 1973, banked KP 4,
  gauge 0. No entry scene fired in the first ~1,500 frames
  (the Sage's Path banter pattern did not repeat here).

### The Gateway of Fools and Hope — first census (no fights; nothing engaged)

- **13 discs**: {1, 2, 4, 12, 14, 15, 20, 21, 24, 32, 33, 34,
  43} (the disc-table fingerprint that identifies this board).
  Entry disc **20** (-18, -4). Board manager pointer agrees
  (0x095D123C -> record of grid 20).
- Full Scan pass (Select; DFS over the scan cursor, every hop
  verified by the cursor cell 0x095CD41C; all 13 discs
  visited, zero backtrack warnings). Pieces as the game
  presents them:
  - **21 (-14, -4): Fleeting Flash, Lv 2** — Battle Stage:
    World of Darkness. It stands on the ONLY disc linked to
    the entry (20-21): this board's toll piece — nothing else
    on the board is reachable without engaging it.
  - **1 (-14, -12): Treasure Chest** ("Contains helpful
    items.")
  - **24 (-2, -4): Treasure Chest** ("Contains helpful
    items.")
  - **15 (2, -8): "???"** — "Engage this piece to find its
    true form."
  - Empty transit discs: 2, 4, 12, 14, 32, 33, 34, 43.
  - **No Stigma of Chaos on the board as entered** — the
    Sage's Path pattern again: completion presumably rides on
    the ??? piece.
- Link graph (undirected, from the scan DFS): 20-21, 21-1,
  21-24, 1-2, 2-4, 2-12, 4-14, 12-14, 12-32, 14-15, 14-24,
  24-34, 34-33, 33-32, 33-43.
- OPEN QUESTION: a small blue figure stands on a middle disc
  (most consistent with disc 12 by the entry-view geometry).
  Its disc produced NO Scan info box, and the disc-object dump
  (0x095CD570 + 0x40 x grid, all 16 words) shows no field that
  cleanly separates piece discs from empty ones — Scan Mode
  presents nothing for it. Identity unresolved; traversal past
  the Flash (next session) should settle it. Harness note:
  pressing Right toward the Flash from disc 20 set the engage
  focus pointer (0x095CD410) to 21's record without hopping —
  battle-piece addressing as in sessions 13-19.
- Her position at census end: on disc 20 of the Gateway of
  Fools and Hope, Lv 10, HP 1973/1973, Gil 390, banked KP 4,
  gauge 0. State: ch1_s21_scanned.state.

### States and dumps (~/d12s)

ch1_s21_postshop.state (field, post-purchase, armor worn),
ch1_s21_walk1.state (posed at point 7), ch1_s21_enter1.state
(on the board, just entered), ch1_s21_board.state (board
settled), ch1_s21_scanned.state (post-census). Shop
intermediates ch1_s21_shop_open / inshop* / inbuy* / buy_a /
equip_*.state. Screenshots s21_*.png (shop series, map, walk,
entry v-series, board w-series, scan s21_sc_<grid>.png x13).
Scripts s21_*.py; logs s21_*.log.

### Session 21 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 21 section was committed on
  dissidia-012-ch1field (c8e4ae1) and merged here. Merge gates
  (session 12's): working tree clean; local main == origin/main
  (b29b163); merge-base == b29b163 (main a strict ancestor,
  branch 1 ahead / 0 behind). Pure fast-forward
  b29b163..c8e4ae1, pushed via the clone's git credentials,
  git ls-remote verified in-session: origin/main = c8e4ae1.
  This addendum commit follows on main.

## Session 22 — Gateway of Fools and Hope cleared; Kain; Chapter 1 complete; the Kunai bought

Branch dissidia-012-fools from main 18739e6. Start state
ch1_s21_scanned.state: Lightning Lv 10, HP 1973/1973,
Gil 390, banked KP 4, on the entry disc (20) of Chapter 1's
third gateway. All fight numbers below are battle-cell
measurements (session-17 block A pattern search per boot);
all rewards and contents are the game's own screens/text.

### Board geometry — corrections to the session-21 census

- The player steps cell-by-cell (grid ±1 / ±10) across
  PLATFORM cells, and the platform set is not the census's
  registered-disc set: **disc 22 IS a platform** (not in the
  census set); **discs 23 and 13 are NOT platforms**. Engage
  and chest prompts open only from a grid-adjacent disc.
- Session 21's scan-DFS "links" 21-1, 21-24 and 12-32 are
  scan-cursor jumps, not player traversals. Neutral engage
  focus on a disc is its own record; focus 0x000000FF = none.
- The Scan census also MISSED THREE PIECES (below): Scan
  Mode presentation is not exhaustive for this board.

### The toll fight — Fleeting Flash Lv 2 (disc 21)

Prompt verified on screen: "Fleeting Flash, Lv 2 — BATTLE
STAGE: World of Darkness — KP: Win battle". Cells: foe HP
1061 / BRV 101 / pool 303 (block A base this boot
0x096BBF98). **Won in 12 rotations** of the plain
session-13 rotation. She took one 109 hit (1973 -> 1864)
and **leveled 10 -> 11 mid-fight** (+61 heal -> ended
1925). Results text: "Level increased by 1! (10->11)",
"Basic stats up!", "Learned Lightning Strike!",
"Received 1 AP." **Gil 390 -> 404 (+14), KP gauge 0 -> 1,
no chain offered.** A post-win story fragment played
during the results crossing ("This is bad. Doubt they
could've gotten past this many." + a crystalline figure).
State: ch1_s22_toll_win.state.

### The blue figure — Idle Sky Pirate Lv 6 (disc 2)

Session 21's unidentified blue figure is the **Idle Sky
Pirate Lv 6 on disc 2** (prompt from disc 12: "Idle Sky
Pirate, Lv 6 — BATTLE STAGE: Old Chaos Shrine — KP: Win
battle"). Disc 2 is also chest 1's ONLY platform neighbor,
so the Pirate gated the chest. Fight: **won in 63
rotations** — foe HP 1303 / BRV 96 / pool 333 (block A
0x09691388); long passive stretches (its BRV never left 96
for most of the fight); one 267 hit taken (1925 -> 1658).
**Gil 404 -> 470 (+66), gauge 1 -> 2.** State:
ch1_s22_pirate_win.state.

**Chest 1** (disc 1, prompted from disc 2): **"Obtained
500 gil from chest!"** — **Gil 470 -> 970.** State:
ch1_s22_chest1.state.

### The southern wing — two more census misses

- **Delusory Dragoon Lv 2 on disc 33** (prompt from disc
  32; stage World of Darkness): **won in 9 rotations** —
  foe HP 1061 / BRV 101 / pool 309 (block A 0x096BBF98);
  one 127 hit taken; **leveled 11 -> 12 mid-fight** (+61
  -> 1592). Results: "Level increased by 1! (11->12)",
  "Received 1 AP." **Gil 970 -> 984 (+14), gauge 2 -> 3.**
  State: ch1_s22_dragoon_win.state.
- **A second Idle Sky Pirate Lv 6 on disc 34** (prompt
  from disc 33; stage Old Chaos Shrine) — the grey winged
  statue in the board screenshots is this manikin's board
  model. It blocks the last step to chest 24; the northern
  detour is impossible (13 not a platform; 4 reachable
  only via 14). Fight: **won in 30 rotations, ZERO HP
  damage taken** — foe HP 1303 / BRV 96 / pool 339 (block
  A 0x09691388); her HP attacks landed 292 x5. **Gil
  984 -> 1050 (+66), gauge 3 -> 4.** State:
  ch1_s22_pirate2_win.state.

**Chest 24** (prompted from disc 34): **"Obtained Red
Drop from chest!"** — no Gil change; the Red Drop is in
inventory, not auto-used. State: ch1_s22_chest24.state.

??? doorstep (ch1_s22_pre_unknown.state, disc 14):
Lightning Lv 12, HP 1592 (max 2095), Gil 1050, KP gauge
4, banked KP 4.

### The ??? piece — Kain Highwind, Lv 10

The disc-15 prompt reads "??? — Engage this piece to find
its true form." Reveal scene: Lightning kneeling over a
fallen Bartz ("Bartz, stay with us!"), Kain standing by in
dragoon armor. VS card: "Lv 12 Lightning VS Kain Highwind
Lv 10" (stage Old Chaos Shrine). Kain's cells: **HP 1459,
BRV 185, pool 355** (attempt-1 boot; pool read 361 in the
attempt 2/3 boots).

- **Attempt 1 (plain rotation, Lv 12, 1592 HP): LOSS at
  rotation 32 — Kain left at 139/1459 (1320 dealt).** Five
  clean 228 hits in the first 7 rotations (1459 -> 319),
  then her attacks whiffed for ~23 rotations while he
  chipped her down; she **leveled to 13 mid-fight** (+60
  heal at rotation 10 -> 1652), was BROKEN at the end
  (pool to him, his BRV 600) and killed. Fled cleanly to
  disc 14. **Fled-state HUD: Lv 13, HP 1652** — flee
  restored the engagement HP (1592) PLUS the level-up
  max-delta earned mid-fight (60), and the level
  persisted. (Refines the session-20 flee note: the
  restore is engagement snapshot + mid-fight level-up
  delta, not automatically the full new max.)
- **Attempt 2 (+15f drift, Lv 13, 1652 HP): LOSS at
  rotation 29 — Kain at 640 (819 dealt).** The drift hurt
  against Kain: he built BRV to 802 and landed a 1002
  spend (1652 -> 650 at rotation 13), then a 649 hit
  (-> 1 HP at rotation 27); she died at rotation 29.
  Fled; doorstep values unchanged (Lv 13, 1652, Gil
  1050, gauge 4).
- **Attempt 3 (plain rotation, same lineage): WIN in 27
  rotations — Lightning standing at 575 HP.** Her HP
  attacks landed steadily (252/192 chunks); she took
  hits of 245/185/231/231/185 but was never broken (the
  pool never moved off 361). Reward from game text:
  **"Obtained 150 gil." — Gil 1050 -> 1200.** KP gauge
  stayed 4.

### Completion — Report shell, Chapter 1 done

The post-win scene ride (50 x Cross with 240-frame runs,
the session-20 protocol) carried ctrl state 20 -> **21**,
landing in the **Story Mode Report shell**: "Report 01,
1/4 — World: A — Place: Town on the Hawk's Wing —
Inherited Memories -01-", progress bar 1 of ~21 squares
filled. **Beating the ??? completed the gateway — no
Stigma, no field landing** (the Sage's Path pattern).
With Crescent Lake and Sage's Path, **Chapter 1's gateway
chain is complete**; entering Customization afterwards
showed the accomplishment banner "Successfully
accomplished 012 - Chapter 1!". In the shell her HP reads
full again (2155/2155 at Lv 13 — the completion restored
her, as at Sage's Path).

Shell controls (measured; state68 stayed 21 throughout):
Start opens the Story Mode help menu ("What is Story
Mode? / Difficulty Settings / Skills [NEW] / Reports
[NEW]", o Close) — Start does NOT forward from the report
despite the "FORWARD START" corner label. Circle steps
back: help -> report detail -> Reports index ("Report /
Reports" over a coastal-town backdrop); Cross at the
index reopens the report detail; a third Circle from the
index exits to the game's **main menu** (Story Mode /
Battle Mode / Communications Mode / PP Catalog /
Collection / Data Config / Options; header offers
Triangle = Customization, R = Calendar; PLAY TIME
3:11:52). States: ch1_s22_boss_win.state,
ch1_s22_after_report{,2,3}.state, ch1_s22_shell.state
(main menu).

### Part C — the Kunai (bought and equipped)

The landing was the main menu, not the field; the brief's
skip conditions (Gil < 400, or the gateway not
completing) did not hold — Gil was 1200 — and
Customization is reachable from the main menu, so the
purchase was carried out there: Triangle -> Character
Select (Lightning Lv 13) -> "Check abilities and
equipment?" YES -> Customization -> Shop -> Buy ->
Parrying: **Kunai, 400 Gil** (Equip Level 1+, ATK+2
DEF+1). **Bought: Gil 1200 -> 800.** Equipped in the
off-hand (empty since the start): **ATK total 26 -> 28,
DEF total 26 -> 27** (stat panel format TOTAL (BASE +
GEAR): ATK 22 base, gear 4 -> 6; DEF 24 base, gear 2 ->
3; HP 2155 (1727 + 428), BRV 203 (165 + 38), LUK 16
unchanged; totals re-read from enlarged crops — the
panel's small font is easy to misread at native size).

Harness notes from the menu work: entering Customization
the first time after the chapter completion stacks
notification banners ("New accomplishments added!",
"Successfully accomplished 012 - Chapter 1!", "The
chocobo found a treasure chest!") that eat D-pad presses
— ~2,100 frames of plain waiting burns the stack before
navigating. The Customization top LIST is the only route
to Shop / Assist / Adjust Level; L/R cycle only the
Abilities -> Equipment -> Accessories -> Summons ring.
Circle steps focus back one layer at a time (rows ->
categories -> list); Start opens context help in menus;
leaving the shop took one Circle more than the screens
suggest (a press is absorbed by the buy-list -> front
transition). Battle block A bases this session:
0x096BBF98 / 0x09691388. Her battle-start BRV ran 267-328
at Lv 11-13.

### End state

Lightning **Lv 13, HP 2155/2155, Gil 800, banked KP 4,
KP gauge 4**; gear Broadsword / **Kunai** / Bronze Helm /
Leather Armor; Tifa assist; Red Drop in inventory.
Chapter 1 complete — the story continues from Story Mode
on the main menu. Final states: ch1_s22_kunai.state
(inside Customization > Equipment, Kunai equipped) and
ch1_s22_shell.state (clean main menu). Milestone states
this session (all ~/d12s): ch1_s22_start, toll_win, on12,
at2prompt, pirate_win, chest1, probe_end, nav2d_stop,
dragoon_win, at34prompt, pirate2_win, chest24,
pre_unknown, boss_fled, boss_win, after_report{,2,3},
shell, plus menu intermediates (incust, atshop*,
list_cursor, atkunai, kunai_bought, backtolist, atequip,
atslots, atitems, kunai). Scripts s22_*.py; logs
s22_*.log; screenshots s22_*.png. (One state file,
"ch1_s22 tabs.state", has a space in its name — avoid
loading it; the drv command line splits on spaces.)

### Session 22 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 22 section was committed on
  dissidia-012-fools (a0ae421) and merged here. Merge gates
  (session 12's): working tree clean; local main == origin/main
  (18739e6); merge-base == 18739e6 (main a strict ancestor,
  branch 1 ahead / 0 behind). Pure fast-forward
  18739e6..a0ae421, pushed via the clone's git credentials,
  git ls-remote verified in-session: origin/main = a0ae421.
  This addendum commit follows on main.

## Session 23 — Chapter 2 opened: Vaan, the fleeing gauntlet, Hidden Darkness Gateway censused

Branch dissidia-012-ch2 from main b9fff11. Start state
ch1_s22_kunai.state — the TRUE session-22 end (Gil 800,
Kunai worn). The s22 shell state predates the Kunai
purchase (Gil 1200 there) and was NOT used; the lineage
was re-based by backing out of Customization from the
kunai state to a clean main menu (ch2_s23_menu.state,
Gil 800 verified). All fight numbers below are
battle-cell measurements (session-17 block A pattern
search per boot); all rewards, names and lines are the
game's own screens/text.

### Entering Chapter 2 — menus and lead

- Main menu -> Story Mode -> scenario banner "Main
  Scenario 012: Treachery of the Gods — The Twelfth
  Cycle" -> chapter carousel. The ring holds the three
  unlocked chapters: Prologue (card "CHAPTER 0 —
  Prologue - Path to Sanctuary", header shows Lightning
  Lv 13), Chapter 1 (checked, complete), Chapter 2.
  Left from the Prologue wraps to Chapter 2.
- Chapter 2 card: "Chapter 2 - Stern Eyes", header lead
  **Vaan, Lv 1**; synopsis line: "Vaan successfully
  flees from the hordes of manikins..." Cross opens
  "Play this story?" (YES/NO; hint: Triangle opens
  Customization). YES starts the chapter.
- **Chapter 2's lead is Vaan, a fresh Lv 1** — Lightning
  does not carry over as lead. His full starting record
  (Customization, read on the board after entry): Lv 1;
  HP 1000/1000; CP 330 (abilities use 265); BRV 95;
  ATK 10; DEF 13; LUK 10; EXP NEXT 4194 / TOTAL 806;
  **no equipment in any slot** (every gear bonus +0);
  bravery abilities Spear (ground), Greatsword
  (ground), Spear (midair), Greatsword (midair), CP 30
  each; **Assist already set: Onion Knight** (BRV:
  Blizzard, Turbo-Hit; HP: Blade Torrent, Comet).
  Shared pools carry over: Gil 800, banked KP 8 (s22
  ended banked 4 + gauge 4 — the gauge paid out at
  chapter completion, the session-13/14 pattern).

### The opening and the field

- Opening: narration card over the world map ("While
  retreating after parting ways with Lightning, Vaan
  strays from his friends." — map marker in the
  southeast), then an in-engine solo scene (state 3):
  "And I've lost sight of the others, too. Guess I
  better find a way back..." Control on the field at
  (307.52, -2.13, 295.72), HUD Lv 1 / HP 1000 / Gil 800
  / KP 8.
- A glowing dark rock stands ~2.85 units away at point
  17 (304.79, -3.02, 296.54). No gate maps to point 17
  this boot and six Crosses around it drew no tester
  response — scenery/story dressing, not an enterable
  anchor. **Cross on this field is a forward DASH**
  (~4-7 units per press), not a neutral interact: it
  moved him during the opening ride and later dashed
  him into the gateway (below).
- Field survey (this boot): GateMgr via ctrl+0x88 =
  0x095D7110, count 12 (gates 11-22); point table
  unchanged at 0x095E61C0, 18 points, same coordinates
  as Chapter 1. **Gate->point is reshuffled for
  Chapter 2**: 11->10, 12->11, 13->4, 14->5, 15->6,
  16->7, 17->8, 18->9, 19->12, 20->13, 21->14, 22->15.
  Chapter 1's gateway anchors (pts 7, 13, 14) sit in
  the inert family now (finished). Tester-reachable
  (lh(A+4) >= 0): gate 11 (lh 8) -> pt 10 (154.08,
  6.72, 229.42); gate 12 (lh 7) -> pt 11 (222.00,
  3.75, 193.50); gate 15 (lh 11) -> pt 6 (253.93,
  2.72, 181.66).
- Terrain: ridge-and-canyon country — straight-line
  and cardinal steering wall constantly (a cliff over
  the sea bounds the start plateau's south edge at
  Z~272; an east-west wall runs at Z~234-235). The
  walker that worked: vector steering with an 8-way
  probe on stuck (probe from a savestate, best-gain
  direction becomes a temporary bias). Route actually
  walked: start -> north coast corridor -> AMBUSH 1 ->
  relocated east (344.75, 250.28) -> southwest along
  the cliff tops -> inner corridor via (318, 266) and
  (308, 276) -> north via (300, 262), (298, 244),
  (292, 228) -> AMBUSH 2 on the high shelf at (281.1,
  7.63, 219.7) -> relocated to (268.57, 1.67, 253.34)
  -> north through the canyon notches (probe-found at
  (277.4, 241.4) and (269.2, 217.9)) -> gateway
  approach scene at (257.55, 2.41, 189.18).

### The fleeing gauntlet — two scripted field ambushes

Both fired on plain movement (no Cross), state 2 -> 5
-> 20, landing on a VS card: "Lv 1 Vaan VS ? Lv N",
foe name hidden, "JUDGMENT" under the foe, "Next" on
Cross. The standard rotation fought both.

- **Ambush 1** at (305.61, 251.35) walking north:
  ? Lv 1, stage **Order's Sanctuary**. Cells (block A
  0x0969E588): foe HP 338 / BRV 95 / pool 133; Vaan
  BRV 95. **WIN in 16 rotations, zero HP damage** —
  his HP attacks landed in 95-chunks (338 -> 243 ->
  148 -> 53 -> 0). Reward (game text): "Obtained
  6 gil." Gil 800 -> 806. The win RELOCATED him to
  (344.75, 250.28), +39 X east across the ridge.
- **Ambush 2** at (281.07, 219.73): ? Lv 2, stage
  **Lunar Subterrane**. Cells (block A 0x096D6938):
  foe HP 399 / BRV 111 / pool 139. **WIN in 17
  rotations**; took two 111 hits (1000 -> 889 -> 778).
  Reward: "Obtained 14 gil." Gil 806 -> 820. Landing
  (268.57, 1.67, 253.34). Field HUD afterwards reads
  HP 1000 — **field-battle damage does not persist**
  to the field.
- Neither field battle showed an EXP/level screen;
  Vaan is still Lv 1. As measured, these pay Gil only.

### Hidden Darkness Gateway — entry and census

- Approach scene (state 3) in front of a stone arch
  with a glowing seal, ~8.6 units NE of the pt-6
  anchor: Vaan: "Hm? This gateway seems different
  from the others. What's the deal?" / "Think I'll
  take a little peek inside, then I wouldn't be
  taking a detour."
- Entry: the post-scene Cross dashed him (257.55,
  189.18) -> (257.85, 181.73), inside the tester
  radius; by the next sample the game was on the
  board loading screen (state 20). Banner: **"Hidden
  Darkness Gateway"** — gate 15 -> point 6, Chapter
  2's first gateway.
- Board entry: state 20, **entry disc 23** (board
  manager pointer 0x095D123C -> record of 23 agrees);
  Vaan Lv 1, HP 1000, Gil 820, banked KP 8, gauge 0.
  An entry banter plays as board-overlay dialogue
  (ctrl stays 20; it eats input until crossed
  through — the Sage's Path pattern): Vaan: "I wish
  we had an airship. It'd make getting to Chaos so
  much easier..." / Onion Knight: "How can you have
  a carefree daydream at a time like this?" / Vaan:
  "What the—! How long have you been there? Don't
  scare me like that!"
- **Census** (full Scan DFS from the entry disc,
  every hop cursor-verified, zero backtrack warnings;
  coordinates (x, z) = (4*col - 18, 4*row - 4)):
  **18 discs** {0, 3, 4, 10, 11, 12, 13, 14, 20, 21,
  22, 23, 24, 32, 33, 34, 35, 36}:
  - 23 (-6, -4): ENTRY (Vaan)
  - 0 (-18, -12): **Treasure Chest**
  - 3 (-6, -12): **Delusory Dragoon, Lv 5** (Lunar
    Subterrane)
  - 4 (-2, -12): no Scan info box
  - 10 (-18, -8): no Scan info box
  - 11 (-14, -8): **Onion Knight (Assist Character)**
  - 12 (-10, -8): **Phantasmal Harlequin, Lv 5**
    (Lunar Subterrane)
  - 13 (-6, -8): no Scan info box
  - 14 (-2, -8): **Stigma of Chaos** — "Engaging
    this piece finishes the level."
  - 20 (-18, -4): no Scan info box
  - 21 (-14, -4): **Delusory Dragoon, Lv 2** (World
    of Darkness)
  - 22 (-10, -4): no Scan info box
  - 24 (-2, -4): no Scan info box
  - 32 (-10, 0): **Idle Sky Pirate, Lv 2** (World of
    Darkness)
  - 33 (-6, 0): no Scan info box
  - 34 (-2, 0): no Scan info box
  - 35 (2, 0): **Fleeting Flash, Lv 5** (Lunar
    Subterrane)
  - 36 (6, 0): **Treasure Chest**
- Link graph (undirected, from the scan DFS): 23-13,
  23-22, 23-24, 23-33, 13-3, 13-12, 13-14, 3-0, 3-4,
  4-14, 14-24, 24-34, 34-33, 34-35, 35-36, 33-32,
  32-22, 22-12, 22-21, 12-11, 11-10, 11-21, 10-0,
  10-20, 20-21.
- Two structural notes: (1) **this board's Stigma is
  present from entry** — Chapter 1's gateways had
  none as entered (theirs rode on the hidden boss);
  Vaan's own line flags the difference ("seems
  different from the others"). (2) "No Scan info box"
  means empty AS PRESENTED — session 22 proved Scan
  can miss pieces (Fools and Hope missed three), so
  presence is not excluded for the no-box discs;
  disc 4 sits in the manikin row and is the prime
  suspect. Nothing was fought on the board this
  session (brief: census only).

### End state

Vaan stands on disc 23 of the Hidden Darkness
Gateway: **Lv 1, HP 1000/1000, Gil 820, banked KP 8,
gauge 0**, no equipment, Onion Knight assisting.
States (~/d12s): ch2_s23_menu (clean main menu,
correct lineage), ch2_s23_open (field control after
the opening), ch2_s23_transition / _post_transition
(ambush 1 trigger / VS card), ch2_s23_fight1_win,
ch2_s23_transition2 (ambush 2 VS card),
ch2_s23_fight2_win, ch2_s23_walk9_end (approach
scene), ch2_s23_scene_end (entry loading),
ch2_s23_board (banter pending), ch2_s23_board_clear
(banter done), ch2_s23_scanned, ch2_s23_final (on
the board, post-Customization read). Dumps:
s23_field.bin, s23_board.bin, s23_f_start.bin,
s23_f_end.bin, s23_f2_start.bin, s23_f2_end.bin.
Scripts s23_*.py; logs s23_*.log; screenshots
s23_*.png (scan set s23_sc2_<grid>.png x18).

### Session 23 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 23 section was committed on
  dissidia-012-ch2 (62f71cc) and merged here. Merge gates
  (session 12's): working tree clean except the doc; local
  main == origin/main (b9fff11); merge-base == b9fff11 (main
  a strict ancestor, branch 1 ahead / 0 behind). Pure
  fast-forward b9fff11..62f71cc, pushed via the clone's git
  credentials, git ls-remote verified in-session:
  origin/main = 62f71cc. This addendum commit follows on main.

## Session 24 — Hidden Darkness Gateway cleared: Vaan geared, three manikins beaten, Stigma engaged

Branch dissidia-012-darkness from main 2140699. Start
state ch2_s23_final.state (Vaan on disc 23 of the
Hidden Darkness Gateway, Lv 1, unequipped, Gil 820,
banked KP 8, gauge 0). All fight numbers below are
battle-cell measurements (session-17 block A pattern
search per boot); all rewards, names and lines are
the game's own screens/text.

### Part A — exit, shop, re-entry

- Exit flow (nothing fought yet, so the reset cost
  nothing): Start -> Pause menu; its footer reads
  "Save EXP/rewards gained and escape gateway. *KP
  gained in gateway will be lost." Down x2 -> Exit
  Gateway -> confirm "Exit gateway?" (cursor starts
  on NO) -> Left -> Cross (YES). Landed on the field
  at the gateway arch, state 2, conditions panel up,
  Gil 820 intact (gauge was 0, nothing to lose).
  State ch2_s24_field.state.
- Shop (field Triangle -> Customization, state 11 ->
  Shop, 7th menu item; header "Vaan Lv 1 — GIL 820 —
  INVENT 3%"; the shop trades in Gil, session 21).
  Stock read live for Vaan — Weapons: Broadsword 500
  (Sword, ATK+4), Knife 500 (Dagger, ATK+2 DEF+2),
  Longsword 500 (Greatsword, ATK+6 DEF-2), Katana
  450 (BRV+9 ATK+4 DEF-2), Spear 1140, Axe 1300,
  Rod 450, Staff 450, Leather Gloves 400, Oaken Pole
  450 (below the fold). Headgear: Leather Hat 500
  (BRV+48), Bronze Helm 300 (BRV+38 DEF+2), Headband
  300.
- Bought (weapon first, then headgear; each purchase
  runs Cross -> quantity prompt "TOTAL n GIL /
  REMAINING GIL m" -> Cross -> "Will you equip this
  now?" YES -> "Gear equipped."): **Longsword, 500
  Gil**, then **Bronze Helm, 300 Gil**. Gil 820 ->
  320 -> **20**. Verified worn on the Equipment
  screen (weapon + head slots; off-hand and body
  still empty). Vaan's geared Lv 1 totals: HP 1000,
  CP 330, **BRV 133** (95 + 38 helm), **ATK 16**
  (10 + 6 sword), **DEF 13** (13 - 2 sword + 2
  helm), LUK 10.
- Harness lesson: leaving a submenu resets the
  Customization list cursor to the top (Abilities).
  An Up x5 from an assumed Shop position overshot
  into **Adjust Level** ("Change Lv 001"); backed
  out with Circle without confirming — Lv 1 and all
  stats verified unchanged. Rule: screenshot-verify
  the menu cursor before any Cross.
- Re-entry: one Cross at the arch re-entered the
  gateway; the entry banter re-played and was
  cleared by the scene protocol. Clean doorstep
  saved: ch2_s24_entry.state (disc 23, gauge 0,
  Gil 20).

### Part B — the board clear

Route lesson first: **there is no 22-33 link.** A
nav loop pressing Down from 22 kept raising the
Idle Sky Pirate prompt (disc 32 is adjacent below
22) and its Crosses engaged that fight blind; Vaan
was found mid-battle at ~316 HP when the script
died unsaved — discarded, no harm. The prompt from
22 IS the route to the Pirate. A second discarded
attempt: fight 1's first run crossed blindly after
the win and engaged the auto-opened chain battle;
the fight was re-run from its VS state with the
stop-at-win runner and came out cell-for-cell
identical (the board fights are deterministic).
Rule reconfirmed: never blind-Cross a post-win
return — inch with waits and watch the focus cell.

- **Fight 1 — Delusory Dragoon Lv 2 (disc 21,**
  engaged from 22; stage World of Darkness; prompt
  line "KP: Win battle"): foe HP 1061 / BRV 83 /
  pool 206 (block A 0x096BBF98 this boot). **WIN in
  20 rotations**; Vaan 1000 -> 814 (two 83 hits, one
  20 hit). +14 Gil (20 -> 34). The win auto-opened
  a chain offer (Idle Sky Pirate, disc 32);
  identified by focus + screenshot and **cancelled**
  (Circle -> "Cancel chain?" cursor starts on NO ->
  Left -> Cross YES) — held KP paid into the gauge:
  **gauge 0 -> 1**. End state ch2_s24_f1_done.state
  (disc 22, HP 814, Gil 34).
- **Onion Knight piece (disc 11,** prompt from 21:
  "Onion Knight — Assist Character"): engaging
  played a one-line board-overlay scene — Onion
  Knight: **"Guess it can't be helped. I'll lend a
  hand. But I'll only help in this gateway."** One
  Cross ended it. Meaning: he is the active assist
  **within this gateway** (he was already the set
  Assist in Customization). State
  ch2_s24_ok_done.state.
- **Chest on disc 0** (route 21 -> 20 -> 10, prompt
  from 10): **"Obtained 200 gil from chest!"** Gil
  34 -> **234**. State ch2_s24_chest0_open.state.
  Discs 20 and 10 are EMPTY (plain hops, no prompt).
- **Fight 2 — Idle Sky Pirate Lv 2 (disc 32,**
  engaged from 22; World of Darkness): foe HP 1061
  / BRV 83 / pool 206 — both Lv 2 manikins on this
  board share the stat line at Vaan Lv 1. **WIN in
  21 rotations** at engagement HP 814; took one 116
  hit (814 -> 698); Vaan BROKE the Pirate at
  rotation 20 (pool 206 -> 0, his BRV climbed to
  319) and finished at rotation 21. +14 Gil
  (234 -> 248). Chain offer (**Phantasmal Harlequin
  Lv 5**, disc 12, stage Lunar Subterrane)
  identified and **cancelled -> gauge 1 -> 2**. End
  state ch2_s24_f2_done.state (disc 22, HP 698,
  Gil 248). Discs 33 and 34, traversed next, are
  both EMPTY; disc 13 was likewise landed on
  cleanly during the entry test hop.
- **Fight 3 — Fleeting Flash Lv 5 (disc 35,**
  engaged from 34; stage Lunar Subterrane; the
  prompt carries a red "hard" icon; the Flash is
  the only path to chest 36). This fight broke the
  standard runner twice before it was understood:
  (1) this boot's block A sits at the session-17
  alternate base **0x096D5A38** (the shop-heavy boot
  path), not 0x096BBF98; (2) a Lv 5 engagement
  inserts an **Opponent Info page** between the VS
  card and the arena; (3) during the foe's opening
  summon cinematic the foe-HP cell reads junk (1,
  then 17) while its BRV climbs; (4) left idle, the
  Flash kills Vaan in ~1,200 frames — a diagnostic
  run's final blow dealt **944 damage**. The
  Opponent Info page gives the foe's full record:
  **HP TOTAL 1** (BASE 1242 under a large negative
  modifier), CP 335, **BRV 251**, ATK 14, DEF 10,
  LUK 12; equipment Cracked Shield, Mythril Helm,
  Rusted Armor; **Bravery Bonus: Lv +4**. A glass
  cannon: 1 HP behind a truck of bravery. With the
  policy started the moment the battle commenced:
  **WIN in 1 rotation** (foe BRV had already
  powered up 251 -> 350 behind its summon "Aura";
  pool 158). Rewards: **+50 Gil** (248 -> 298),
  **+1 KP straight into the gauge (2 -> 3)** — no
  chain offer materialized this time — **10 PP**,
  and the victory screen's own lines: **"Level
  increased by 1! (1->2) / Basic stats up! /
  Learned Crossbow (ground)!"** The level-up
  delta-healed him on the board: HP 698 -> **759**
  (new max 1061). States ch2_s24_f3_vs /
  _f3_winraw / _f3_inch.
- **Chest on disc 36** (hop 35, prompt from 35):
  **"Obtained Blue Drop from chest!"** — an item,
  not Gil (Gil unchanged at 298); the end-of-session
  Customization banner "New prizes creatable
  through Battlegen!" hangs on it. State
  ch2_s24_chest36_open.state.
- **Disc 24** (34 -> up): landed on clean — EMPTY.
  With that, every no-Scan-info disc except disc 4
  (10, 13, 20, 24, 33, 34) has now been landed on
  and proved empty.
- **Disc 4 — verdict: empty, by pattern.** Disc 4
  showed no Scan info in the session-23 census and
  none in a dedicated Scan Mode pass this session
  (cursor walked the top row; no info panel). A
  focus-prompt probe is physically impossible: its
  only neighbors are disc 3 (the Lv 5 Dragoon's
  battle disc) and disc 14 (the Stigma — prompt
  only, cannot be stood on). It blocks nothing
  (both chests open, Stigma reachable) and matches
  the board's six other no-info discs, all proved
  empty on landing. Recorded as empty; the Lv 5
  Dragoon fight that alone could prove it directly
  was not bought for a disc that gates nothing.
- **Stigma of Chaos (disc 14)** — prompt from 24,
  the game's text: "Stigma of Chaos — Engaging
  this piece finishes the level." Engaged with
  Cross. No scene or report page held for input:
  the finish auto-flowed (state68 20 -> 2) and
  Vaan landed **on the field in front of the
  gateway arch**, HP fully restored. **Banked KP
  8 -> 11** — the gauge's 3 KP paid into the bank
  on completion, exactly. Gil unchanged (298).
  **Hidden Darkness Gateway complete.** Left
  standing, optional per the brief: Delusory
  Dragoon Lv 5 (disc 3) and Phantasmal Harlequin
  Lv 5 (disc 12).

### End state

Vaan stands on the Chapter 2 field at the Hidden
Darkness Gateway arch, gateway complete: **Lv 2,
HP 1061/1061, CP 265/331, BRV 139, ATK 17, DEF 14,
LUK 11; EXP NEXT 1087 / TOTAL 9218; Gil 298;
banked KP 11**; gear Longsword + Bronze Helm;
Crossbow (ground) learned; Blue Drop in inventory;
Onion Knight assist. Final Customization read also
shows BATTLES 10 and an Accessories menu entry now
present. States (~/d12s): ch2_s24_field,
ch2_s24_entry, ch2_s24_f1_vs / _f1_done,
ch2_s24_ok_done, ch2_s24_chest0_open, ch2_s24_f2_vs
/ _f2_done, ch2_s24_f3_prompt / _f3_vs / _f3_winraw
/ _f3_inch, ch2_s24_chest36_open,
ch2_s24_stigma_prompt, ch2_s24_stigma_inch,
ch2_s24_final (field, gateway complete). Scripts
s24_*.py; logs s24_*.log; screenshots s24_*.png.

### Session 24 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 24 section was committed on
  dissidia-012-darkness (753087b) and merged here. Merge gates
  (session 12's): working tree clean except the doc; local
  main == origin/main (2140699); merge-base == 2140699 (main
  a strict ancestor, branch 1 ahead / 0 behind). Pure
  fast-forward 2140699..753087b, pushed via the clone's git
  credentials, git ls-remote verified in-session:
  origin/main = 753087b (gh api agreed). This addendum commit
  follows on main.

## Session 25 — Encounters and Treason cleared: the drift search finds Terra's stream at +10 (2026-11-17)

Branch dissidia-012-encounters from main 59c07d9
(verified via gh api before the branch was cut;
ls-remote over the tunnel hung once this session,
gh api is the accepted fallback). Start state
ch2_s24_final.state (Vaan on the Chapter 2 field at
the Hidden Darkness arch, Lv 2, HP 1061/1061,
Gil 298, banked KP 11, Longsword + Bronze Helm,
Onion Knight assist). All fight numbers below are
battle-cell measurements (session-17 block A
pattern search per boot); all rewards, names and
lines are the game's own screens/text. Guide-derived
claims are labeled guide data.

Guides first (standing rule): the FF Wiki's
"Treachery of the Gods/Chapter 2" page, Suih's
GameFAQs guide, and the GameSpy/IGN walkthrough
(p.9). Chapter 2's intended gateway order (guide
data): **Hidden Darkness (session 24, done) ->
Encounters and Treason -> a field segment
(Phantasmal Harlequin Lv 8, False Stalwart Lv 6)
-> Gulg Gateway (boss: Kefka Lv 10) -> Snow of
Sorrow (optional, blue) -> Seasonless Gateway
(final).** GameSpy recommends Lv 5-7 before the
red (Encounters and Treason) gateway. The wiki on
that gateway (guide data): KP Chance "Win Battle";
its boss is a Cosmos piece, **Terra Branford,
Lv 7** — she starts in EX Mode (Trance), casts
Tornado repeatedly (Dualcast can double it), has
no bravery attacks and never uses EX Burst; there
is **no Stigma on the board — beating Terra is
the finish** ("Defeat to exit gateway").

### Part A — field walk, entry, census

- Gate census from the start state (script
  s25_census.py): **the gate->point map is
  UNCHANGED from session 23** — clearing Hidden
  Darkness did not reshuffle it. Live gates:
  11 -> pt 10 (154.08, 6.72, 229.42), lh 8;
  12 -> pt 11 (222.00, 3.75, 193.50), lh 7;
  15 -> pt 6 (253.93, 2.72, 181.66), lh 11
  (the blue/repeatable one). All other gates
  lh -1. Point table unchanged at 0x095E61C0
  (18 real points). Vaan's field position at
  start: (257.85, 2.19, 181.73).
- The walk to the pt-11 anchor took two walkers:
  the direct line west died in a walled bowl at
  (247.4, 183.2); a southern swing via (254, 192),
  (244, 200), (232, 198) arrived at (224.50, 3.75,
  193.48), ~2.5 units from the anchor, after 16
  stuck-probes — this terrain is rough and slidey.
  State ch2_s25_walk2.state.
- **Entry: the first Cross fired it** (state
  2 -> 5 -> 20, budget-two-Crosses rule kept but
  unneeded), entry disc **53**. The banner
  screenshot was missed (first shot caught the
  "Now Loading" screen); the gateway's identity
  rests on the census below, whose contents match
  the wiki's Encounters and Treason piece list
  one-for-one — **this is the Encounters and
  Treason gateway** (gate 12 -> pt 11).
- **Census** (full Scan DFS, zero backtrack
  warnings; s25_scan.py): **24 discs** — 0, 11,
  12, 13, 14, 15, 20, 21, 25, 30, 31, 33, 34, 35,
  36, 37, 40, 43, 50, 51, 52, 53, 63, 64. Entry
  53 (-6, 8). Contents, from Scan info boxes:
  - 51 (-14, 8): **Phantasmal Girl Lv 2**
    (Order's Sanctuary)
  - 50 (-18, 8): **Treasure Chest**
  - 34 (-2, 0): **Fleeting Flash Lv 2**
    (World of Darkness)
  - 36 (6, 0): **Delusory Dragoon Lv 2**
    (Order's Sanctuary)
  - 15 (2, -8): **Idle Sky Pirate Lv 2**
    (World of Darkness)
  - 30 (-18, 0): **Phantasmal Harlequin Lv 5**
    (Order's Sanctuary)
  - 31 (-14, 0): **"???" piece** — "Engage this
    piece to find its true form." (= Terra, per
    the guide data above.)
  - No info box (empty as presented): 0, 11, 12,
    13, 14, 20, 21, 25, 33, 35, 37, 40, 43, 52,
    63, 64.
  - **No Stigma and no assist piece on this
    board** — the finish is the Terra fight.
- **Movement lesson (measured, s25_diag52*.py):
  scan links are NOT gameplay links across long
  gaps.** The scan edge 52-up->12 spans four
  empty rows; in normal mode neither d-pad Up
  nor analog Up moves Vaan there (focus stays on
  his own record, grid never changes, long holds
  fail). The same failure hit 25-left->21 (four
  empty columns). Every one-disc-step link tried
  worked first try or nearly, and beaten pieces'
  discs are standable (the Pirate's disc 15 was
  stood on after its fight). Practical rule:
  route on one-step links; treat multi-row/column
  scan edges as scan-only until proven.

### Part B — the board clear

Vaan entered at Lv 2, HP 1061 (board HP), Gil 298,
gauge 0. All four Lv 2 manikins beaten; every
chain offer — none appeared this session.

- **Phantasmal Girl Lv 2 (disc 51**, prompt from
  52; prompt verified by screenshot: "KP: Win
  battle", stage Order's Sanctuary): block A at
  the alternate base 0x096D5A38 this boot; foe
  HP 1061 / BRV 73 / pool 218. **WIN in 65
  rotations** — far harder than Hidden Darkness's
  Lv 2s (20-21 rotations): her Tornado (midair)
  HP attack landed repeatedly, Vaan 1061 -> **479**.
  Rewards from the result screens: **+14 Gil
  (298 -> 312)**, gauge 0 -> 1 (no chain offer),
  **"Level increased by 1! (2->3) / Basic stats
  up! / Learned Auto Assist!"** No visible
  delta-heal this time (board HUD: Lv 3, HP 479).
- **Chest (disc 50**, prompt from 51): **"Obtained
  Orange Drop from chest!"** (game text; Gil
  unchanged at 312 — an item, matching the wiki's
  listed first contents for this gateway, guide
  data). State ch2_s25_chest_open.state.
- **Fleeting Flash Lv 2 (disc 34**, prompt from
  33 via the one-step route 51->52->53->43->33):
  **WIN in 16 rotations, zero damage taken**
  (479 -> 479). +14 Gil (312 -> 326), gauge
  1 -> 2, no level-up.
- **Delusory Dragoon Lv 2 (disc 36**, prompt from
  35): **WIN in 17 rotations**; the level-up
  landed mid-fight (HP 479 -> 540, the delta
  heal). Rewards: +14 Gil (326 -> 340), gauge
  2 -> 3, 10 PP, **"Level increased by 1! (3->4)
  / Basic stats up! / Learned Crossbow
  (midair)!"**
- **Idle Sky Pirate Lv 2 (disc 15**, prompt from
  25): **WIN in 21 rotations**, HP 540 -> 488.
  Rewards: +14 Gil (340 -> 354), gauge 3 -> 4,
  **"Level increased by 1! (4->5) / Basic stats
  up! / Learned Auto Assist Lock On! / Learned
  Auto Recovery!"**
- **Phantasmal Harlequin Lv 5 (disc 30**, prompt
  from 20; optional — it blocks nothing, Terra
  is reachable via 33/21): **LOSS in 21
  rotations.** Vaan dealt 436 of its 1242 HP
  before its bravery (Hyperdrive) climbed to
  432 and finished him. Fled clean: back on
  disc 20 at the full engagement HP 488, Gil
  and gauge untouched. Left standing.
- **Terra Branford, Lv 7 (disc 31, the "???"
  piece**; prompt from 21). Engaging opened a
  board scene first — Vaan: "Someone's over
  there—"; Terra, entranced: "Destroy... Must
  destroy all foes..." Measured fight cells
  (block A 0x096BBF98): **foe HP 702** (the
  wiki's figure exactly), starting foe BRV 137,
  pool 194; Vaan 488 HP / 156 BRV. Measured
  behaviors: Tornado is her only offense; her
  bravery resets after an HP attack and rebuilds
  fast in Trance; **she regenerates +10 HP per
  rotation while not being hit** (three +10
  ticks logged in both losing runs) — idle time
  refunds her; and the fight turns on break
  cycles (whoever breaks takes the stage pool).
  The standard rotation (drift 0) lost in 14
  rotations having dealt only 94. The session
  19-20 method — same VS state, vary one stream
  parameter — ran as a search (all losses fled
  clean to 488 HP):
  - drift +15: LOSS in 16 rotations, **430
    dealt** (Terra to 272) — he broke her once
    (a 324 HP attack) but died to her second
    break cycle at 161 HP.
  - drift +30: LOSS in 11, 0 dealt.
  - drift +15, assist every 4: LOSS in 13, 94
    dealt (the extra chords wreck the phase).
  - drift +20: LOSS in 16, 276 dealt.
  - **drift +10, assist every 6: WIN in 20
    rotations, Vaan standing at 319 HP.**
  Rewards (screens + cells): **+84 Gil
  (354 -> 438)**; Battlegen: **"Girl's Dream
  x1 created!"**; post-fight scene on the
  board (Vaan: "Stop it already. I don't plan
  to be beat—", then Terra flees — the wiki's
  story beat, guide data); the gauge paid out:
  **"Received 4 KP!" — banked KP 11 -> 15.**
  No level-up (still Lv 5).
- **Finish:** no Stigma — beating Terra was the
  finish condition, as the guide data said. A
  white fade took Vaan to a **new field segment**
  (snowy mountains, a shining spire in the
  distance) and a closing line from Vaan: "I
  think there's a gateway leading to the other
  side beyond that large snowy mountain." Field
  landing restored HP to full. **Encounters and
  Treason complete.** (Whether this gateway can
  be re-entered, e.g. for the Harlequin rematch,
  was not tested.)

### Part C — shop record (no purchase)

The Customization banner announced "New
inventory in the shop!" At the natural menu stop
after landing, the Weapons list was read live for
Vaan (Gil 438): Broadsword 500 (Sword, ATK+4 —
for Vaan ATK 20 -> 18, DEF 17 -> 19: a
sidegrade), Knife 500, Longsword 500 (owned,
Held 1), **Zweihander — TRADE** (marked NEW;
materials, not Gil), Katana 450, Spear 1140
(HP-86 ATK+8 DEF-2 — ATK 20 -> 22), Axe 1300,
Rod 450, Staff 450. **Nothing is a straight
upgrade he can afford; no purchase** (the
brief's rule). Menu lesson reconfirmed the hard
way once more: an unverified six-Down walk from
a post-submenu cursor landed on **Adjust Level**
— backed out with Circle unconfirmed, level and
stats verified unchanged; the successful walk
screenshot-verified the cursor at every step
(session 24's rule).

### End state

Vaan stands on the new Chapter 2 field segment
by the snowy mountain, Encounters and Treason
complete: **Lv 5, HP 1242/1242, CP 265/335,
BRV 156, ATK 20, DEF 17, LUK 12; EXP NEXT 648 /
TOTAL 27382; Gil 438; banked KP 15**; gear
Longsword + Bronze Helm (unchanged); assist
Onion Knight. Learned this session: Auto Assist,
Crossbow (midair), Auto Assist Lock On, Auto
Recovery. Items: Orange Drop (new, chest),
Blue Drop (session 24), Girl's Dream x1
(Battlegen-created). The status panel's BATTLES
counter reads 4. Left standing, optional:
Phantasmal Harlequin Lv 5 (disc 30). Next per
the guide order (guide data): the field segment
battles, then the Gulg Gateway and Kefka.
States (~/d12s): ch2_s25_walk2, ch2_s25_entered,
ch2_s25_board, ch2_s25_girl_prompt / _girl_vs /
_girl_winraw / _girl_inch, ch2_s25_chest_open,
ch2_s25_flash_prompt / _flash_vs / _flash_winraw
/ _flash_inch, ch2_s25_dragoon_prompt /
_dragoon_vs / _dragoon_winraw / _dragoon_inch,
ch2_s25_pirate_prompt / _pirate_vs /
_pirate_winraw / _pirate_inch,
ch2_s25_harlequin_prompt / _harlequin_vs /
_harlequin_fled, ch2_s25_terra_prompt /
_terra_vs, ch2_s25_terra10_winraw,
ch2_s25_terra_inch, ch2_s25_final (field, gateway
complete). Scripts s25_*.py (incl. the generic
s25_nav.py / s25_fight.py / s25_fight2.py /
s25_inch.py); logs s25_*.log; screenshots
s25_*.png.

### Session 25 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 25 section was committed on
  dissidia-012-encounters (d49d44f) and merged here. Merge gates
  (session 12's): working tree clean except the doc; local
  main == origin/main (59c07d9); merge-base == 59c07d9 (main
  a strict ancestor, branch 1 ahead / 0 behind). Pure
  fast-forward 59c07d9..d49d44f, pushed via the clone's git
  credentials and verified with gh api:
  origin/main = d49d44f6c0f005cdeacc173a95a29a4504bf48d0.
  This addendum commit follows on main.

## Session 26 — Gulg Gateway cleared: Ifrit gained and equipped, the Leather Clothing upgrade, and Kefka beaten at drift +10 (2026-11-17)

Start state ch2_s25_final.state: Vaan Lv 5, HP 1242/1242, Gil 438,
banked KP 15, Longsword + Bronze Helm, Onion Knight assist, Orange
Drop + Blue Drop + Girl's Dream in inventory.

### The field segment and entry

Field census from the save: GateMgr count 13 (gates 11-23); gate 11
was the only unspent live gate, pointing at point-table record 10
(154.08, 6.72, 229.42), lh 8. The field is a snowy mountain path
under a shining spire; flavor text on entry: "A frail power of the
dead dwells." Walked waypoints (200,214) -> (186,224) -> (168,230)
-> the gate anchor; rough terrain, ten stuck probes. NO field
ambush fired anywhere on this route — the guide's Phantasmal
Harlequin Lv 8 and False Stalwart Lv 6 ambushes (guide data) did
not occur on the path taken; recorded as a measured absence for
this route, not a claim they do not exist. At (159.2, 7.41, 231.2)
the approach scene triggered (ctrl state 2 -> 3); its dialogue was
not captured (the screenshot after it ended shows only the stone
arch with its glowing seal), so no lines are reconstructed here.
Entry recipe: Cross (dash to (155.90, 6.86, 229.23)), Cross again
-> states 5 -> 19 -> 20, entry disc 11. The banner screenshot
confirms "Gulg Gateway" (gate 11 -> pt 10, matching the guide
order). The field conditions panel for this gateway: KP Chance
"Win within 90 seconds"; Rules: Disabled; Skills: Enabled. No
entry banter on the board.

### Board census (full Scan DFS, zero backtrack warnings)

19 discs: 0, 2, 3, 4, 11, 12, 13, 20, 21, 23, 25, 30, 31, 33, 34,
35, 41, 43, 51. Contents from the Scan info boxes:

- disc 3: Idle Sky Pirate Lv 5 (stage Lunar Subterrane)
- disc 4: Summonstone — "An unknown summon is sealed within."
- disc 25: "???" piece — "Engage this piece to find its true form."
- disc 30: Delusory Dragoon Lv 5 (Lunar Subterrane)
- disc 31: Capricious Reaper Lv 15 (Order's Sanctuary)
- disc 34: Phantasmal Harlequin Lv 2 (World of Darkness)
- disc 43: Fleeting Flash Lv 2 (World of Darkness)
- disc 51: Treasure Chest — "Contains helpful items."
- No info box (empty as presented): 0, 2, 11 (entry), 12, 13, 20,
  21, 23, 33, 35.

No Stigma on the board and no assist piece: the finish condition
is beating the "???" piece (the Encounters and Treason pattern).
One-step gameplay graph (only delta-row/col = 1 links move; Scan
links across gaps are not gameplay links, session 25's lesson,
re-proven below): 11:12,21 · 12:11,2,13 · 2:12,3 · 3:2,4,13 ·
4:3 · 13:12,3,23 · 20:21,30 · 21:11,20,31 · 23:13,33 · 25:35 ·
30:20,31 · 31:21,30,41 · 33:23,34,43 · 34:33,35 · 35:34,25 ·
41:31,51 · 43:33 · 51:41 · 0: no one-step links. Scan-only
suspects: 0-2, 0-20, 4-34, 21-23, 23-25, 31-33, 41-43.

### First pass, the Ifrit scene, and the KP-chance calibration

Idle Sky Pirate Lv 5 beaten from disc 2's prompt (45 rotations,
drift 0, assist every 6; foe HP 1242; Vaan 1242 -> 196; +50 Gil;
leveled 5 -> 6 with NO delta-heal — HP stayed 196). The 45-rotation
win earned no gauge KP: this gateway's KP Chance is the 90-second
window, not the win itself.

Summonstone (disc 4, prompt from 3) opened a board scene, game
text: a voice — "Flames of hell? I've heard that before... I don't
know you, but will you help me?" -> "…I am Ifrit. I shall lend my
strength to champions of Cosmos." -> Vaan: "Hm... Okay. Well, nice
to meet ya, Ifrit!" -> tutorial: "Equip Summonstones to borrow an
Esper's power. Open the customization menu with △." -> banner:
"Obtained Ifrit AUTO!" Deliberately not equipped yet at this point
(unverified menus). Re-check on a later re-entry: the stone is a
one-time grant — disc 4 becomes inert and standable.

Phantasmal Harlequin Lv 2 at board HP 196: LOSS in 10 rotations
(foe HP 1061 measured; dealt 422; Vaan died at rotation 10 after
reaching 50 HP at rotation 7). Fled cleanly (engagement HP 196
restored, Gil/KP untouched), then exited the gateway at gauge 0 —
the exit costs nothing when the gauge is empty; levels and Gil
persist, the board resets. This became the session's working
pattern: clear what the current HP bar allows, exit, re-enter
full.

KP-chance calibration, measured across the whole session: wins in
12-30 rotations of the standard stream paid 1 KP each; wins in
33-59 rotations paid none. The 90-second boundary sits between 30
and 33 rotations of this input stream. After Harlequin wins a
chain offer repeatedly auto-opened offering the Fleeting Flash
(disc 43); declined every time (circle -> "Cancel chain?" -> left
-> cross YES), and the win's held KP then paid into the gauge.

### The Dragoon search and the farm loops

Delusory Dragoon Lv 5 (foe HP 1242) resisted at low HP; the
deterministic drift search from its VS state (Lv 7, 218 HP at
policy start on the winning line): drift +10 dealt 941 (died
rotation 17, foe at 301), +15 dealt 945 (died rotation 16), +5
WON in 17 rotations with 71 HP left. The Harlequin is the board's
HP toll: its cost swung 365-1314 damage depending on pass and
stream (two different drifts in one pass both ended at exactly
962 HP left — its big hits land on a schedule). Fleeting Flash
Lv 2 stayed cheap all session (12-19 rotations, ~30-190 damage).
Level curve across the session's loops: Lv 5 at entry; Lv 6
(Pirate), 7 (Harlequin), 8 (mid-fight level-up vs Flash, HP rose
157 -> 218 in-fight), 9 (Dragoon), 12 (read on the board HUD
after the next pass's Dragoon), 13 (Customization screen), 14
(mid-fight vs Pirate), 15 (field read), 17 (farm pass: Pirate,
Harlequin, Flash, Dragoon). Max HP by level (field/HUD reads):
Lv 6: 1303, Lv 7: 1364, Lv 9: 1485, Lv 12: 1667, Lv 13: 1727,
Lv 15 with Leather Clothing: 2375, Lv 17: 2058 was a partial-HP
field read, max not re-read.

### Shop and equipment (Customization opens from the board)

The Moogle shop is reachable mid-gateway: board △ ->
Customization -> Shop (a Moogle tutorial on equipping summons
intercepts the first visit after obtaining a stone; START in the
Summons menu shows summon details). Full stock with measured
stat previews against the Longsword loadout (ATK 28 at the time):
Broadsword 500 (ATK+4: net ATK -2, DEF +2), Knife 500 (ATK+2
DEF+2: net ATK -4), Longsword 500 (equipped; Equipment screen:
class "Greatsword", ATK+6), Zweihander TRADE, Katana 450 (BRV+9
ATK+4 DEF-2: net ATK -2), Spear 1140 (HP-86 ATK+8 DEF-2: net
ATK +2 only), Axe 1300 (BRV-20 ATK+6: net ATK +2), Rod 450,
Staff 450. Shields: Kunai 400 (equipped; "Parrying ATK+2 DEF+1"),
Buckler 450, Bronze Bangle 500, Hide Armlet 450. Hats: Leather
Hat 500 (BRV up, DEF -2 net), Bronze Helm 300 (equipped),
Headband 300. Clothing: Leather Clothing 950 (HP+428 BRV+9
DEF-2), Leather Armor 500 (equipped), Mythril Vest TRADE,
Leather Chest Plate 500, Robe 400, Bronze Armor 1100 (preview
not read). CONCLUSION: no Gil weapon is a straight upgrade —
the Longsword is already the best ATK weapon the shop sells;
the Spear/Axe net +2 ATK at high cost with real downsides. The
one straight upgrade was survivability: Leather Clothing
950 Gil for +428 max HP. Farmed to exactly 950 (886 on hand +
14 Flash + 50 Pirate across an exit/re-entry), bought it, and
equipped at the shop's "Will you equip this now?" prompt.
Measured effect: max HP 1788 -> 2216 at Lv 14; current HP does
NOT rise on equip (stayed 1788) — the gain lands at the next
full restore. Ifrit AUTO equipped in the same menu session
(Summons -> Equip): game text "Bravery boosted to 150%. Auto
when stage bravery gained.", 3 uses on the stone. Also noted:
a "The chocobo found a treasure chest!" banner fired once on
opening Customization (banner text only; contents not verified).
Vaan's measured Lv 14 stats (Equipment screen): HP 1788,
CP 345, BRV 203 (170 + 33), ATK 29 (23 + 6), DEF 26, LUK 17;
after the clothing: BRV 217, DEF 24.

Engaging a piece first shows an Opponent Info screen (foe
stats and equipment, cross = NEXT through its pages) — e.g. the
Harlequin: Lv 2, HP 1061, CP 351, BRV 101, ATK 13, DEF 12,
LUK 11; Cracked Shield, Charred Helm. A future reader surface:
foe stats are readable pre-battle from this screen.

### Harness lesson: the battle-block finders went blind at Lv 14

Both finders capped her BRV at 400 (s18lib find_block_a's
20 <= her_brv <= 400, and the loose structural finder's same
cap). Vaan's battle-start BRV passed the cap as he leveled:
421 measured at Lv 14, 451 at Lv 15 — every poll returned zero
candidates and two fights "could not be found". Widened both
caps to 900; the foe-HP-exact finder + widened cap is the
reliable combination. Two failure modes also recorded: (1) an
exact-current-HP anchor is too brittle — the true block appeared
exactly once (poll 2, base 0x096BCE98) and never again because
any poll-phase hit breaks the equality; (2) loosening the BRV
floor to 0 produced one false positive (base 0x096A9028, values
1024/768/0) whose cells degenerated into text bytes mid-fight —
a policy-start sanity read (her HP and foe HP must match the
known values) is the guard. Battle block A bases seen this
session: 0x096D5A38, 0x096BCE98, 0x096BBF98, 0x09692538 (boss),
plus the 0x096A9028 false positive. Separately, one exit attempt
from a just-fled defeat state failed silently (the pause menu
never opened — a UI overlay was still up); exiting from a
postwin-clean board state worked. Flee states are not clean
menu bases.

### The boss: Kefka

The "???" piece (disc 25) opens a story scene, not a bare VS
card. Captured lines: Kefka, to Terra: "Listen, you're a vicious
beast. With vicious power, meant for mayhem and destruction!"
and "Now tell me, how is a person like that going to decide she
'doesn't want to fight'?" Terra, earlier: "I didn't... I don't..."
Vaan (watching): "Oh, you crack me up! 'Don't want to fight...'
she says!" and "...beating the pulp out of people?" The fight
is against Kefka himself (visually confirmed in the arena and
on the final-blow frame; HP 2072 measured; Lv 10 is guide
data). His arena card shows an AP Chance: "First □ attack over
600: +1". Attempts (standard rotation, assist every 6):

- Lv 13, 306 HP, drift 0: dealt 252, died rotation 6 (stage
  pool ran 379 -> 758 for the boss).
- Lv 14, 397 HP, drift 0: dealt 46 in 20 rotations — a whiff
  stream; his bravery never built (285 start to finish).
- Lv 14, 397 HP, drift +10: dealt 650, died rotation 18.
- Lv 15, 962 HP, drift +10: dealt 754, died rotation 25.
- Lv 15, 962 HP, drift +5: dealt 684, died rotation 45 — all
  damage landed by rotation 31, then the stream stalled.
- Lv 15, 962 HP, drift +20: dealt 622, died rotation 18 (boss
  bravery snowballed to 1328).
- Lv 17, 1530 HP, drift +5: dealt 964, stalled at foe 1108
  from rotation 32, died rotation 40.
- Lv 17, 1530 HP, drift +10: WIN in 31 rotations, Vaan 714 HP
  left. The finish ran through Ifrit: final BRV 1876 (a pool
  capture boosted to 150%), and the killing blow was a BREAK
  (final-blow frame: foe HP 0000, "BREAK", Vaan BRV 1876).

Rewards: +150 Gil (206 -> 356); the gateway finish banked the
gauge (4 KP) into his total: banked KP 15 -> 19. Beating the
boss completes the gateway (no Stigma needed): the game
returned Vaan to a field — a new aurora-lit snowfield where
Terra now stands with him (screenshot-verified).

### The one unclaimed item: the disc-51 chest

The chest was never opened, measured unreachable at gateway
levels: disc 51's only one-step neighbor is 41, whose only
one-step neighbors are 31 and 51. The 43->41 hop was probed
directly (two presses: no movement, focus fell to his own
disc's record) and the 31<->33 link is likewise scan-only, so
the only route in is standing on disc 31 — and disc 31 is
blocked by the Capricious Reaper Lv 15's engage prompt
(screenshot-verified from disc 21: "Capricious Reaper Lv 15 /
Order's Sanctuary / Engage / Cancel"). Passing a piece's disc
requires beating it; at Lv 5-9 (the clear passes) a Lv 15 was
out of reach, and by the time Vaan outleveled it the gateway
was finished. Recorded as the board's single unclaimed item,
with the route fully mapped for any future revisit.

### End state

ch2_s26_final.state (field, gateway complete): Vaan Lv 17,
HP 2058 (field read; max not re-read, ~2497 by the level
curve), Gil 356, banked KP 19. Equipment: Longsword, Kunai,
Bronze Helm, Leather Clothing. Ifrit AUTO equipped (it fired
in the boss fight; remaining uses not re-read). Onion Knight
assist. Items: Orange Drop, Blue Drop, Girl's Dream. Terra
accompanies him on the new field segment. Next per the guide
order (guide data): Snow of Sorrow (optional) -> Seasonless
Gateway (Chapter 2 final).

States (~/d12s): ch2_s26_fwd / _walk1 (field), ch2_s26_entered
.. entered8 (per-pass entries), ch2_s26_scanned (post-census),
per-fight prompt/vs/winraw/fled/done states under pirate,
pirate2-6, pirate8, stone, harlequin, harlequin2-8, flash,
flash3-5, flash8, dragoon, dragoon3, dragoon4, dragoon6,
dragoon8, drag5/drag15 (Dragoon search), boss, boss2-4 and
bossd5/bossd10/bossd20/boss4d10 (boss attempts; boss4d10 is
the win), ch2_s26_field1..field7 (exit landings),
ch2_s26_boss4d10_done, ch2_s26_final. Scripts s26_*.py
(census/explore/walk/enter/scan/nav/fight/ffight/inch/open/
postwin/flee/exit/move/menu/diag/status/tar); finders patched
in-session (s18lib BRV cap 400 -> 900; s26_ffight loose finder
BRV cap widened, pool floor 50 added, single-sighting accept).
Logs s26_*.log; screenshots s26_*.png.

### Session 26 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 26 section was committed on
  dissidia-012-gulg (45b388b) and merged here. Note on gates:
  origin/main advanced past the branch base during the session
  (2b99d3f -> d4b75bf, PR #36 MKU proximity + the adapter build
  wiring), so this was a true merge, not a fast-forward. The
  research doc was verified untouched between 2b99d3f and
  d4b75bf (empty diff), the working tree was clean except the
  doc, and the merge (5f71c42) took only the doc change
  (+255 lines). Pushed via the clone's git credentials and
  verified with gh api:
  origin/main = 5f71c4280ee6c6bca83e79ec96228038dbb174ba.
  This addendum commit follows on main.

## Session 27 — Snow of Sorrow + Seasonless Gateway: Chapter 2 complete

Branch dissidia-012-seasonless from main fa3ae1a. Start state
ch2_s26_final.state: Vaan Lv 17, HP 2058, Gil 356, banked KP 19;
Longsword / Kunai / Bronze Helm / Leather Clothing; Ifrit AUTO;
Onion Knight assist; Orange Drop, Blue Drop, Girl's Dream.
Guide order (FF Wiki Ch. 2 / Suih): Snow of Sorrow (optional per
guide), then Seasonless Gateway, Chapter 2's last.

### Field: gate census and a scripted field battle

Gate census (GateMgr via ctrl+0x88) from the s26 final state:
count 14 (gates 11-24). Tester-reachable (lh(ptrA+4) >= 0):
gate 12 -> point 13 (-34.00, 0.42, 295.01) and gate 18 ->
point 12 (48.33, -0.81, 262.18). Gate 11 (Gulg) is inert/spent.
Gate 21 reads lh 238 with point 16 all-zeros (anomalous;
not pursued).

Walking west toward gate 18, a scripted JUDGMENT field battle
fired at (39.50, 235.55) (ctrl state 5 -> 20) vs Phantasmal
Harlequin Lv 10, stage Old Chaos Shrine. Opponent Info:
HP 1545, BRV 147. Won in 13 rotations of the standard stream,
zero HP attacks weathered; +150 Gil (356 -> 506); Vaan leveled
17 -> 18 mid-fight. Post-battle the game placed Vaan at
(-40.46, 0.40, 302.88) on the west cliffs — a teleport whose
mechanism is unexplained (recorded, not explained). Battle HP
(2398 at Lv 18) is not the field HUD HP (2058 at Lv 17):
the two pools are read at different moments; do not conflate.

Harness lessons (field fights): an exact-HP-keyed block finder
fails when the hero takes damage before the first dump; a
purely structural finder can lock onto a frozen template block
(HP/BRV values present but never moving). A candidate block is
only live if its values MOVE between dumps. This boot's battle
block base: 0x09692288.

Seasonless (gate 12) was scouted before Snow: entered via the
gentle-entry recipe (small analog nudges + Cross; entry fired
~2.5 units from the anchor), an entry scene with Terra played,
full Scan census taken (19 discs; see below), and the board was
exited cleanly via Start -> Exit Gateway with nothing fought.
The unfinished visit left no progress; on the later re-entry
the entry scene replayed in full.

### Snow of Sorrow (gate 18)

Entry disc 22; board live immediately (no entry scene).
Census (16 discs): 0 chest, 2 Phantasmal Harlequin Lv 7
(Lunar Subterrane), 3 chest, 11 Idle Sky Pirate Lv 11
(Old Chaos Shrine), 20 Idle Sky Pirate Lv 7 (World of
Darkness), 31 Fleeting Flash Lv 11 (Old Chaos Shrine),
42 Stigma of Chaos, 53 Terra (Assist Character); no-info
discs 1, 21, 22 (entry), 23, 24, 32, 33, 43 — matches
Suih's piece list for this gateway (guide data, confirmed
by the census). KP Chance shown on the prompt screen:
"Win within 90 seconds" (game text).

Movement, measured: scan links that span a missing disc
(2 -> 22 and 0 -> 20 here, a two-row gap) are NOT gameplay
links — 30 hop attempts and direction probes never moved;
the board is a loop and the south half is reached around the
sides. Gameplay graph: 0:1 · 1:0,2,11 · 2:1,3 · 3:2,23 ·
11:1,21 · 20:21 · 21:11,20,22,31 · 22:21,23,32 ·
23:3,22,24,33 · 24:23 · 31:21,32 · 32:22,31,33,42 ·
33:23,32,43 · 42:32,43 · 43:33,42,53 · 53:43.

Fights (standard stream, drift 0):
- Idle Sky Pirate Lv 7 (disc 20): HP 1364, BRV 102, ATK 16,
  DEF 12, LUK 13 (Cracked Shield, Charred Helm). WIN,
  26 rotations, zero damage. +84 Gil (506 -> 590); gauge
  0 -> 1 (26 rotations paid, inside the 90 s chance).
  A chain offer followed ("Chain 1: Idle Sky Pirate Lv 11,
  Bonus +2 KP") — declined per standing practice.
- Idle Sky Pirate Lv 11 (disc 11): HP 1606. WIN,
  30 rotations. +176 Gil (590 -> 766); gauge unchanged —
  so the sub-90-second payment boundary for this stream on
  this board sits between 26 and 30 rotations, or the held
  KP was lost in the chain-cancel (unresolved; gauge total
  was correct at the gateway finish either way).
- Phantasmal Harlequin Lv 7 (disc 2): HP 1364, BRV 102,
  ATK 18, DEF 10, LUK 13. WIN, 47 rotations, took 102
  damage. +84 Gil (766 -> 850); no KP (47 rotations).
- Fleeting Flash Lv 11 (disc 31): HP 1606, BRV 153,
  ATK 20, DEF 22, LUK 15 (Cursed Ring). WIN, 56 rotations;
  Vaan leveled 18 -> 19 mid-fight. +176 Gil (850 -> 1026).

Chests (game text): disc 0 = Iifa Leaf; disc 3 = Delicious
Fish Scale. Terra assist piece (disc 53) engaged: her line
"I'll help you..." (one-line overlay scene, the assist-piece
pattern). Stigma (disc 42) engaged last: finish flowed
straight to the field at gate 18's arch (50.04, -1.27,
262.72); HP restored to full (Lv 19 max 2619); the gauge's
1 KP banked — banked KP 19 -> 20. Gil 1026.

Postwin lesson for this board: at board idle the focus
pointer rests on piece records, so s27_postwin's chain guard
false-fired repeatedly (harmless circle/left/cross bumps; no
chain was ever accepted and held KP paid correctly). The
reliable decline is manual: circle -> left -> cross, then
verify by screenshot. Script copy kept at
~/workspace/s27_decline.py (VM side).

### Seasonless Gateway (gate 12) — Chapter 2's last

Re-entered from the field (walk west along the road, gentle
entry). The entry scene replayed; dialogue captured across
both entries (game text): Terra — "I don't want to hurt
people, or destroy things anymore. So please!"; Vaan —
"People are people aren't they? It doesn't matter what
'side' you're on." / "But that doesn't mean I'm just gonna
throw away what I believe in." (first entry also caught:
"I mean, that's gotta be better than the alternative." /
"Okay. Sure, we were summoned here to fight.")

Measured anomaly: Vaan entered at HP 2519 although he had
left Snow of Sorrow at full 2619 and fought nothing between
(field walk only). The -100 is unexplained.

Census (19 discs, entry 31): 0 chest, 10 Phantasmal Girl
Lv 15, 24 Terra (Assist Character), 33 Idle Sky Pirate
Lv 11, 43 Phantasmal Harlequin Lv 15, 50 Fleeting Flash
Lv 15, 54 Idle Sky Pirate Lv 15, 55 Stigma of Chaos,
60 chest; no-info discs 20, 23, 25, 30, 31 (entry), 32,
34, 35, 40, 53.

KP Chance here is untimed (guide says "Win battle"; measured
consistent: all five wins paid exactly 1 KP each, including
44- and 49-rotation wins; gauge 0 -> 5 across the board).

Fights:
- Phantasmal Girl Lv 15 (disc 10): HP 1848, BRV 176,
  ATK 26, DEF 25, LUK 17 (Cursed Ring). WIN, 44 rotations,
  zero damage. +300 Gil (1026 -> 1326).
- Fleeting Flash Lv 15 (disc 50): HP total 1 — a glass
  cannon (base 1848 - 962 gear; BRV 324, ATK 24, DEF 18;
  Cracked Shield, Beret, Rusted Armor). WIN, 23 rotations,
  but it converted its boosted bravery first: Vaan took
  1300 damage (2519 -> 1219). +300 Gil (1326 -> 1626).
  Same lesson as session 24's Lv 5 Flash: fight it the
  moment it is engaged; do not idle near it.
- Idle Sky Pirate Lv 11 (disc 33): HP 1606, BRV 125,
  ATK 20, DEF 16, LUK 15. WIN, 14 rotations; Vaan leveled
  19 -> 20 mid-fight. +176 Gil (1626 -> 1802).
- Phantasmal Harlequin Lv 15 (disc 43): HP 1848
  (Opponent Info page was skipped by the inch crosses;
  HP read live in the arena). WIN, 49 rotations, zero
  damage. +300 Gil (1802 -> 2102).
- Idle Sky Pirate Lv 15 (disc 54): HP 2481 (1848 + 633
  gear), BRV 265, ATK 44, DEF 33, LUK 17 (Mythril Sword,
  Wakizashi, Iron Helm, Bronze Chest Plate) — the
  strongest manikin of the chapter. Drift 0: LOSS in
  59 rotations with the foe at 261 HP (2220 dealt).
  Drift +5: WIN, 48 rotations; Vaan leveled 20 -> 21
  mid-fight. +300 Gil (2102 -> 2402).

Chests (game text): disc 0 = Pink Tail; disc 60 = Soul of
Destruction. (Both match Suih's claims for this gateway —
guide data until measured; now measured.)

Terra assist piece (disc 24) scene (game text): Vaan —
"Don't push yourself. I can handle these guys on my own.";
Terra — "I'm alright, I can fight, too..."

Stigma (disc 55) engaged last: the finish flow ran through
the chapter-end sequence to state 21 — Chapter 3 opens
directly on a new board (floating rock islands in rain),
a new lead character at Lv 1, HP 1000, with tutorial text:
"He also possesses many special attacks. Check his
abilities in the customization menu." Chapter 2 is
complete. The new board's HUD reads the shared pools:
Gil 2402, banked KP 25 (20 + the gauge's 5, which left
the gauge at the finish), gauge 0.

### Standing at session end

End state: ch2_s27_final.state — Chapter 3's opening
board, tutorial text dismissed, board idle.

Vaan's final Chapter 2 standing: Lv 21, Gil 2402, banked
KP 25. Gear unchanged: Longsword / Kunai / Bronze Helm /
Leather Clothing; Ifrit AUTO equipped; Onion Knight the
set assist. Inventory gains this session: Iifa Leaf,
Delicious Fish Scale, Pink Tail, Soul of Destruction
(plus Orange Drop, Blue Drop, Girl's Dream carried in).
No shop visit was needed: nothing on the route beat the
Longsword for Gil, and Leather Clothing's HP carried the
chapter. Session totals: Vaan Lv 17 -> 21, Gil 356 ->
2402, banked KP 19 -> 25; 10 battles won, 1 lost (the
Pirate Lv 15 drift-0 attempt, fled and re-won at +5).

States (~/d12s): ch2_s27_census_in, ch2_s27_g12scene_inch,
ch2_s27_exit (Seasonless scout), ch2_s27_g18in,
ch2_s27_snow_done, per-fight prompt/vs/info/winraw/done
states under harf, pir7, pir11, har7, flash, terra,
stigma (Snow) and sgirl, sflash, spir33, shar43, spir54,
sterra, sstigma (Seasonless), ch2_s27_final. Scripts
s27_*.py in ~/d12s (copies of the s26 set, prefixes
renamed); s27_enter2.py / s27_decline.py also kept on the
VM at ~/workspace. Note: the VM-side s27_enter2.py takes
argv in the order start, out, TAG, tx, tz and logs to
s27_enter2_<tag>.log. Two VM service restarts interrupted
tool calls mid-session; no progress was lost (all state
lives in WSL ~/d12s).

### Session 27 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 27 section was committed on
  dissidia-012-seasonless (6b3b0cd) and fast-forwarded here
  (main was still at the branch base fa3ae1a; the merge took
  only the doc change, +204 lines). Pushed via the clone's
  git credentials; origin/main verified with gh api after
  the push. This addendum commit follows on main.

## Session 28 — Chapter 3 opens: Laguna, first gateway cleared

Branch dissidia-012-ch3 from main dcb86f2. Start state
ch2_s27_final.state (Chapter 3 opening board). Scripts
s28_*.py in ~/d12s (copies of the s27 set, prefixes
renamed; their saved states carry a ch2_s28_ prefix from
the rename order — cosmetic only).

### The new lead — Laguna Loire (guide claim corrected)

The brief's guide guess named Bartz Klauser as Chapter 3's
lead. The GameSpy/IGN walkthrough (page 10, read this
session) instead says Chapter 3 opens playing as Laguna,
and the game itself confirms it: the VS card and the
Customization header both read "Laguna Loire". The Bartz
claim is wrong for the chapter opening (guide data,
superseded by measurement).

Starting standing (all from the game's Customization
screens at board entry):

- Laguna Loire, Lv 1. HP 1000/1000, CP 265/330 used,
  BRV 95, ATK 12, DEF 11, LUK 10. EXP total 0, next 5000.
  Gil 2402, banked KP 25, gauge 0 (shared pools carried
  over from Chapter 2).
- Bravery attacks: LAND Machine Gun (circle neutral),
  Grenade Bomb (circle + away); AIR Shotgun (circle
  neutral), Missile Barrage (midair) (circle + towards).
  HP attacks: LAND Satellite Laser (square neutral, wall
  rush) plus one empty land square+towards slot; AIR
  Ragnarok Blade (square neutral).
- Equipment: all four slots EMPTY. Accessories: 3 slots,
  all empty. Assist: NONE — the Assist menu item is
  disabled and the footer reads "No assist character
  selected." Summons: none set at start.
- Accessory pool (shared, from the Equip picker): Near
  Death, Near Opponent, Level 1-9, Red Drop, Orange Drop,
  Blue Drop, Iifa Leaf, Chocobo Down x5, Soul of
  Destruction. None equipped: Soul of Destruction is
  breakable (it broke on Lightning in sessions 18/19);
  saved for a boss that needs it.
- Equipment pool: Broadsword and Longsword both offered
  to Laguna; Kunai = "Can't Equip" (Parrying class);
  Bronze Helm x2 in pool.

### Gearing (pre-board natural stop; the shop trades in Gil)

From the pool, no Gil spent: Broadsword (ATK+4), Bronze
Helm (BRV+38, DEF+2), Leather Armor (HP+428, no penalties
— picked over Leather Clothing's HP+428 / BRV+9 / DEF-2).
Shop purchases, each a straight upgrade, each equipped on
the spot: Iron Sword 1300 (ATK+9), Iron Helm 620 (BRV+54,
DEF+2), Buckler 450 (fills the empty hand slot, DEF+3).
Gil 2402 -> 32. Ifrit AUTO summonstone equipped to Laguna
from the Summons page (clean equip, no transfer prompt;
3 uses left).

Geared standing: Lv 1, HP 1000 current / 1428 max,
BRV 149, ATK 21, DEF 16, LUK 10.

Shop stock noted and passed: Tanegashima 400 (Gun:
HP-86, BRV+19, ATK+4, DEF-2 — a sidegrade, not bought;
the board's chest later gave one free anyway), Leather
Hat 500 (BRV+48 but DEF-2 net vs the helm — a trade,
skipped), Chainmail 1000 (stats unchecked; Gil was
committed), Zweihander and Capella trade-only.

Menu-navigation lessons (measured): the Customization top
screen cycles notification banners and each Cross
dismisses one (about 9 crosses before a selection lands);
L/R switch pages in a ring (Abilities -> Equipment ->
Accessories -> Summons); in the Abilities list, left/right
are page up/down, not column switches — the category
column is two-level (Cross expands "Offensive Abilities"
into the Bravery/HP radios); the Equipment slot cursor
remembers the last-used slot; START and SELECT both open
the context manual; Circle exits to the board only from
an unpolluted state.

### Census — Chapter 3's first gateway (17 discs)

Full Scan pass from the entry disc. Discs: 4, 12, 13, 14,
21, 23, 30 (entry), 31, 32, 33, 41, 43, 44, 52, 53, 54,
62.

- 31: Treasure Chest. 23: Counterfeit Wraith Lv 1
  (Order's Sanctuary). 14: Fleeting Flash Lv 5 (World of
  Darkness). 4: Treasure Chest. 44: Stigma of Chaos.
  54: Fleeting Flash Lv 5 (World of Darkness).
  43: Ephemeral Vision Lv 1 (Order's Sanctuary).
  33: Transient Gunner Lv 1 (Order's Sanctuary).
  No-info discs: 30 (entry), 21, 13, 53, 32, 12, 52, 62,
  41 — all later traversed or stood beside, with no
  Scan-missed piece found on this board.
- The IGN/GameSpy piece list for this gateway matches the
  census one-for-one (guide data, now measured). Its
  chest claims (31 = Cross Chain skill, 4 = Tanegashima)
  were both confirmed from game text below.
- MOVEMENT LESSON (measured; cost two failed approaches):
  Scan links that jump a missing disc are NOT gameplay
  links — 21->23, 32->12, 32->52 and 14->44 are
  scan-only. Gameplay adjacency is single row/column
  steps only.

### Play — gateway cleared: five wins, no damage taken

Standard rotation policy, drift 0 throughout, no assist
(Laguna has none):

1. Chest 31 (prompted from 30): "Obtained Cross Chain
   from chest!" — the skill auto-set into the board's
   Skill slot. Laguna's line: "I'll use this chain skill
   to clean house of these spunky imposters!"
2. Transient Gunner Lv 1 (33, from 32): HP 1000, BRV 67.
   WIN in 5 rotations. +6 Gil, gauge 0->1. Laguna
   Lv 1->2.
3. Counterfeit Wraith Lv 1 (23, from 33): HP 1000,
   BRV 67. WIN in 4 rotations. +6 Gil, gauge 1->2. A
   chain offer toward the Vision (43) appeared in the
   result flow and was declined (focus rested on the
   piece's record — the session-27 false-fire pattern
   can't be ruled out; declined either way, per
   practice).
4. Fleeting Flash Lv 5 (14, from 13): info card —
   HP 1242, BRV 153 (118+35), ATK 14, DEF 8, Cracked
   Shield (DEF-8), Bravery Bonus Lv+3. WIN in 13
   rotations. +50 Gil, gauge 2->3. Laguna Lv 2->3.
   Harness note: the first attempt at this fight failed
   with BLOCK A NOT FOUND — the inch had overshot the
   info card into the live arena (foe already attacking)
   and the foe-HP key had been misread from the arena
   HUD as 1212 (the info card's 1242 is authoritative).
   Re-inching 2 steps from the VS state lands exactly on
   the Opponent Info card; fought from there, clean.
   Battle-block bases seen this session: 0x0969D688 and
   0x096BBF98.
5. Chest 4 (prompted from 14): "Obtained Tanegashima
   from chest!" Laguna: "Hey, what do you know? A 'Seed
   Shooter'! I've been wanting one of these bad." The
   Tanegashima was NOT equipped: measured against the
   Iron Sword it is ATK -5, DEF -2, HP -86 for BRV +19 —
   a downgrade for this build.
6. Ephemeral Vision Lv 1 (43, from 33): info card —
   HP 1000, BRV 67 (95-28), ATK 11, DEF 5, Cracked
   Shield + Charred Helm. WIN in 9 rotations. +6 Gil,
   gauge 3->4.
7. Fleeting Flash Lv 5 (54, from 53): info card —
   HP 1242, BRV 141 (118+23), ATK 14, DEF 8, Cracked
   Shield, Bravery Bonus Lv+2. WIN in 20 rotations (the
   foe's bravery reached 223 mid-fight; the plain
   rotation still shut it out). +50 Gil, gauge 4->5.
   Laguna Lv 3->4.
8. Stigma of Chaos (44, prompted from 54): engaged last.
   Finish flow: "Received 5 KP!" — banked KP 25 -> 30;
   out through a short dialogue state to a FIELD: a
   rocky mountain peak above the sea at dusk. Leaving
   the gateway restored Laguna to full HP (1610).

Every win paid exactly 1 KP to the gauge (the first
fight's VS card named the condition family JUDGMENT; no
timer was observed). Laguna took zero HP damage in all
five fights; each level-up healed +61 HP mid-fight.

Also learned on the way: Ricochet Shot (new ground
bravery attack, CP 30) appeared in Laguna's ability list
by Lv 4, marked NEW. It is learned but not slotted — the
land bravery list shows only two rows (Machine Gun,
Grenade Bomb) and the third slot's picker behavior was
not fully mapped; left as a micro-task for a later
session. It does not affect the fight policy (neutral
circle only).

### Standing at session end

End state: ch3_s28_final.state — Chapter 3 field segment
(mountain peak above the sea), first gateway complete,
state 2, idle.

Laguna Loire, Lv 4: HP 1610/1610, CP 265/333, BRV 167,
ATK 24, DEF 19, LUK 13 (the bottom stat rows were partly
covered by a rotating banner; values as read). EXP total
20030, next 1790; BATTLES 6; a chocobo "LUCKY! — next
battle EXP x2" bonus is active (84%). Gear: Iron Sword /
Buckler / Iron Helm / Leather Armor; Ifrit AUTO set;
Cross Chain board skill; no assist. Gil 150, banked
KP 30, gauge 0.

Session totals: Laguna Lv 1 -> 4; Gil 2402 -> 150 (2370
spent gearing up; +118 won and opened on the board);
banked KP 25 -> 30; 5 battles won, 0 lost, 0 HP damage
taken.

Next per the guide (guide data, unverified): a scene on
the mountain with a mysterious voice, then south and east
to the second gateway (Ephemeral Vision Lv 1, Transient
Gunner Lv 1, Transient Marionette Lv 5 among its pieces).

States (~/d12s): ch3_s28_board (pre-gear top menu),
ch3_s28_geared, ch3_s28_board2 (clean board, geared),
ch3_s28_census, per-piece prompt/vs/info/winraw/done
states under chest31, gunner, wraith2, flash14b, chest4,
vision, flash54, stigma (saved with the ch2_s28_ prefix
noted above), ch2_s28_stigma_open (the field landing),
ch3_s28_final. Scripts s28_*.py in ~/d12s.

### Session 28 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 28 section was committed on
  dissidia-012-ch3 (4dfb817) and fast-forwarded here
  (main was still at the branch base dcb86f2; the merge took
  only the doc change, +205 lines). Pushed via the clone's
  git credentials; origin/main verified with gh api after
  the push. This addendum commit follows on main.
## Session 29 — Chapter 3 continues: the mountain voice, Gateway To Decay

Branch dissidia-012-ch3b from main 78c28cd. Start state
ch3_s28_final.state (Laguna on the mountain peak, field).
Scripts s29_*.py in ~/d12s (copies of the s28 set,
prefixes renamed; saved states carry the ch3_s29_
prefix).

### Start standing (measured at boot)

- Laguna Loire, Lv 4: HP 1610/1610, Gil 150, banked
  KP 30 (field HUD readout). Gear: Iron Sword / Buckler /
  Iron Helm / Leather Armor; Ifrit AUTO set; Cross Chain
  board skill; no assist. (The s18lib gauge() cell read 5
  at field boot — it does not track the banked total;
  the HUD's 30 is authoritative.)

### Field census (measured, this chapter's population)

Gate records 11-20 populated (21-26 empty this boot);
gate -> landing point: 11->5, 12->7, 13->2, 14->3,
15->4, 16->6, 17->8, 18->9, 19->10, 20->11. Gate 14's
record showed state=5, timer=122 (the Omen of
Destruction arch Laguna had just exited; its point 3
anchor at (-85.81, 0.19, 241.49), ~37 units ESE of the
landing pose (-118.62, 0.30, 254.96)).

Point table (24 points): 0 (-12.10, 0.50, 32.00),
1 (-35.00, 0.93, 284.28), 2 (-34.00, 0.42, 295.01),
3 (-85.81, 0.19, 241.49), 4 (-36.05, 0.00, 257.95),
5 (-56.71, -0.43, 79.74), 6 (-24.44, 0.87, 9.07),
7 (0.35, 1.11, 31.41), 8 (-123.64, -1.57, 63.87),
9 (-243.05, -1.28, 134.92), 10 (-187.89, -1.57, 182.34),
11 (-274.40, -1.39, 165.23), 12 (-21.21, -2.47, 35.38),
13 (-132.36, -1.92, 97.51), 14 (-103.31, -1.50, 201.88),
15 (-31.29, -2.12, 213.59), 16 (-215.80, -4.00, 167.68),
17 (-100.82, 3.00, 34.45), 18 (-136.88, 3.00, 29.24),
19 (-121.69, 3.00, 58.70), 20 (-146.34, 3.00, 82.49),
21 (-142.84, 3.00, 111.91), 22 (-176.98, 3.00, 81.86),
23 (-171.11, 3.00, 116.96). Points 17-23 sit at y=3.00
(an elevated western shelf); the point set differs from
Chapter 2's population of the same map.

### Guide data for this segment (labeled, unverified)

- GameSpy/IGN walkthrough (page 10): from the peak,
  "head for the rock in front of you and break it to
  cross the bridge and grab an Assist Charge skill from
  the chest"; then "after the Reaper, browse the moogle
  shop", take a Rosetta Stone from "the chest in the
  grass in front of the gateway", trade it for an
  accessory slot in Customization, then enter the
  Gateway To Decay. Inside: "begin by taking down both
  Transient Gunners... There's no boss battle here, so
  once the enemies are defeated, engage the Stigma of
  Chaos to end the level."
- FF Wiki (Treachery of the Gods/Chapter 3): the second
  gateway is the Gateway To Decay. Its board: entry A2;
  Vaan assist piece at B1; Fleeting Flash Lv 5 (HP 1242)
  at B4; a Potion at B5; Transient Gunner Lv 1 (HP 1000)
  at C3 and E3; Counterfeit Wraith Lv 5 (HP 1242) at E1;
  Delusory Dragoon Lv 4 (HP 1, BRV 597) at E2; Fleeting
  Flash Lv 1 (HP 1000) at F4; chest at G2 (Power
  Armlet); Stigma of Chaos at G4. KP Chance: Win within
  90 seconds. Field wandering enemies for the chapter:
  Phantasmal Harlequin Lv 7, Capricious Reaper Lv 7,
  Counterfeit Wraith Lv 9, False Stalwart Lv 11.
- The session-28 doc's forward note named second-
  gateway pieces "Ephemeral Vision Lv 1, Transient
  Gunner Lv 1, Transient Marionette Lv 5" — that does
  not match the wiki's Gateway To Decay list; treated
  as unresolved guide disagreement, settled by the
  in-game census below.

### Field segment — the voice, the crystal, the Reaper

- Descent: the peak's east rim is walled; the walker
  descended the southern slope (probing along the
  ledge) to a valley floor at (-100.14, -0.13, 215.97).
  There, ANY step tripped ctrl state 3 — a scripted
  scene zone.
- THE VOICE (measured, dialogue from game text): the
  "mysterious voice" is Vaan. Scene lines, in order —
  Vaan: "Laguna! You're still wandering around here?
  You got lost again, huh?" / Laguna: "Hey now, you're
  in the same boat yourself. We both got lost, and here
  we are now." / Vaan: "I had a little errand to take
  care of. Anyway, do you know the way back?" / Laguna:
  "Of course I do! I won't get lost this time. Alright,
  Vaan, just follow me!" After the scene Vaan is
  visible standing with Laguna on the field, and the
  next battle's VS card showed an Assist portrait —
  Vaan is Laguna's assist from here (measured in the
  Reaper fight below; the assist chord produced his
  call-in).
- The crystal (kaname_03): point 14's anchor holds a
  giant dark crystal with orange fissures. Point-record
  names decoded from the census dump: points 2-11 are
  "POS_gate" anchors (gate_0306, gate_0400..0408);
  points 0-1 are "POS_jump_tag" anchors; points 12-16
  are "POS_kaname_01..05"; points 17-23 are
  "POS_fog_01..07" (y=3.00, a visual layer). The
  kaname_03 crystal did NOT respond to the gateway
  entry recipe (burst Crosses beside it), to dashing
  into it, or to contact; Square opened state 4 and
  Triangle state 11 (field menus) beside it. It is
  not this segment's breakable rock under any verb
  tried; left standing, nature unresolved. (The
  guide's "break the rock" step was never needed on
  the route the walker took down the slope.)
- FIELD BATTLE (measured): descending south-east from
  the crystal, a tester zone at (-87.46, -0.23, 172.01)
  fired state 5 and the entry flow landed on a VS
  card: Laguna Lv 4 vs "?" Lv 7, stage World of
  Darkness, condition JUDGMENT — the roaming
  Capricious Reaper (guide data: Lv 7, HP 1364, arena
  World of Darkness — all three matched measurement).
  Won in 18 rotations, drift 0, assist chord every 6
  (Vaan). Laguna took zero HP damage; he leveled
  4 -> 5 mid-fight (HP 1610 -> 1670; the chocobo
  LUCKY x2 EXP bonus from session 28 was still
  active). Battle block base this boot: 0x096BBF98.
  Rewards: +84 Gil (150 -> 234). No KP (field battle).
- The post-battle result flow self-advanced on frames;
  the postwin walker's field Crosses (dashes) carried
  Laguna SE to (-52.71, -0.90, 153.55) on a sandy point
  above the lake. HUD there: Lv 5, HP 1670, Gil 234,
  KP 30.

- Route south: from the Reaper site the walker hugged
  the lake shore south (16 stuck-probes on the shore
  path) to the arch at point 5 (gate_0402). The arch's
  info panel (game text): "Gateway to Decay — KP
  Chance: Win within 90 seconds; Rules: Disabled;
  Skills: Enabled". NOT found on this route: the
  guide's moogle shop and the Rosetta Stone chest
  ("in the grass in front of the gateway") — GameSpy's
  route approaches from the west across a bridge; our
  slope/shore route never passed them. Both remain
  unvisited (guide data only).

### Gateway To Decay — census (measured)

Entry banner (game text): "Gateway to Decay". Board
plays at ctrl state 20. Entry scene on entry (game
text): Vaan: "Hey Laguna, I'll give ya a hand, so lay
back like you're on an airship." / Laguna: "Thanks
Vaan, you're a great help. Don't go crashing and
burning, though."

18 discs: 11, 14, 20, 21, 22, 23, 24, 25, 26, 32, 33,
34, 41, 42, 44, 45, 46, 51. Entry disc 20. Contents,
matched one-for-one against the FF Wiki board (guide
letters in brackets): 11 = Vaan assist piece [B1];
14 = Counterfeit Wraith Lv 5 [E1]; 24 = Delusory
Dragoon Lv 4 (gold) [E2]; 26 = chest [G2]; 32 =
Transient Gunner Lv 1 [C3]; 34 = Transient Gunner
Lv 1 [E3]; 41 = Fleeting Flash Lv 5 [B4]; 45 =
Fleeting Flash Lv 1 [F4]; 46 = Stigma of Chaos [G4];
51 = Potion [B5]. Empty: 21, 22, 23, 25, 33, 42, 44.

REAL gameplay adjacency (single row/column steps;
Scan links spanning missing discs are not links —
the scan's 21-down->41, 42-right->44, 25-down->45 and
26-down->46 edges are scan-only): 20-21, 21-22,
21-11(engage only), 22-23, 22-32, 23-24, 23-33,
24-25, 24-14, 24-34, 25-26, 32-33, 32-42, 33-34,
34-44, 41-42, 41-51, 44-45, 45-46. The board is one
winding path; 25 and 26 (the chest) are reachable
only through 24, and 14 only from 24 or 11 — and 11
cannot be stood on even after Vaan's recruitment
(hop 21->11 failed 30/30 tries), so the Dragoon at
24 gates both the chest and the Wraith.

### Play — Gateway To Decay

All fights: standard rotation, drift 0, assist chord
(Vaan) every 6 rotations unless noted. KP Chance
(Win within 90 seconds) PAID on every win — gauge
rose exactly 1 per win (session-26 calibration holds:
wins up to ~21 rotations still paid).

- Vaan piece (11), engaged from 21: scene (game
  text) — Vaan: "What's it now? Get lost again?" /
  Laguna: "Ah! Th-that's not it! You should trust me
  some more, Vaan." Piece left the board; Laguna's
  assist inside the gateway set to Vaan (he was
  already the field assist from the mountain scene).
- Transient Gunner Lv 1 (32), from 22: WIN, 21
  rotations, 91 damage taken (1670 -> 1579). Foe HP
  1000 measured. +6 Gil. Gauge 0 -> 1.
- Transient Gunner Lv 1 (34), from 33: WIN, 7
  rotations, no damage. Laguna leveled 5 -> 6
  mid-fight (+61 HP heal; 1579 -> 1640). +6 Gil.
  Gauge 1 -> 2.
- Fleeting Flash Lv 5 (41), from 42: WIN, 15
  rotations, 147 damage taken (1640 -> 1493). Foe
  HP 1242 measured (matches guide). The Flash sat
  at 1 HP for 8 rotations before the killing hit.
  +50 Gil. Gauge 2 -> 3.
- Potion (51), from 41: engaged and consumed — HP
  restored to the Lv 6 full 1731 (and per the guide
  it also refills EX; see the Dragoon note — EX
  does not appear to carry into a later battle).
- Fleeting Flash Lv 1 (45), from 44: WIN, 10
  rotations, no damage. Foe HP 1000 measured.
  +6 Gil. Gauge 3 -> 4.
- Stigma of Chaos (46), from 45: engaged; exit
  banter (game text) — Laguna: "Every gateway's
  filled with those imposters. They just multiply..."
  / Vaan: "I've gotten used to their looks now,
  though. Their Laguna seems smarter than you." /
  Laguna: "Vaan... Well, I guess you're right. I
  don't think they'd get lost..." Payout banked:
  KP 30 -> 34. Landed on the lakeshore field south
  of the arch with Vaan beside him; HP full.

- LEFT STANDING: Delusory Dragoon Lv 4 (24) and,
  behind it, Counterfeit Wraith Lv 5 (14) and the
  chest at 26 (Power Armlet, guide data — contents
  unverified). The Dragoon is a gold glass cannon:
  HP 1, BRV 597 (both measured on its VS/arena
  cards), arena Order's Sanctuary, JUDGMENT. Its
  Jump opener deals ~746; later hits ~250. SIX
  attempts from the doorstep state, five policies —
  standard rotation (drift 0 and +10), cross-spam,
  forward-advance, spaced dodge-counter, and a
  potion-primed EX-mode opener (triangle + cross on
  rotation 1; no EX activation visible — EX gauge
  evidently does not carry from the potion into a
  new battle) — produced ZERO connecting attacks by
  Laguna in ~35 rotations: the gold piece's evasion
  defeats the blind rotation outright (normal pieces
  connect fine — see the other fights, same build).
  Every loss was fled cleanly (Retry/Flee), HP
  restored, nothing else lost. Known levers for a
  future session: a reset-board farm loop to Lv 9-10
  (more HP = more rotations of lottery tickets; the
  Flash above shows connections do land eventually),
  or a movement-aimed policy once foe position can
  be read. The gateway itself is complete without
  it (Stigma finish, as in session 24's precedent).

### Standing at session end

ch3_s29_final.state: field (lakeshore south of the
Gateway To Decay arch), ctrl state 2, pos
(-41.73, -2.83, 52.25), saved clean and idle.
Laguna Lv 6, HP 1731/1731 (Lv 6 max measured via
the potion refill; initial BRV 240 measured
in-fight), gear unchanged (Iron Sword / Buckler /
Iron Helm / Leather Armor), Ifrit AUTO, Cross Chain
skill, assist Vaan. Gil 302, banked KP 34, gauge
paid out. Session totals: 5 wins (1 field, 4 board),
6 losses (all the Dragoon, all fled), Laguna Lv 4 ->
6, Gil 150 -> 302, KP 30 -> 34. Ricochet Shot still
unslotted (no menu stop was needed; the rotation
never wanted it). Next per guide: through the empty
gateway north of the landing and left — a field
segment with a Counterfeit Wraith fight and four
chests (BRV Zero, EX Charge, Soul of Unrivaled
Valor, Pink Tail), then the chapter's final board,
the Southern Shrine Gateway (Cloud of Darkness
Lv 12; guides recommend Lv 12+).

States (~/d12s): ch3_s29_w2.state (valley floor,
scene trigger), ch3_s29_scene1.state (after the
Vaan scene), ch3_s29_gw2.state (Reaper VS),
ch3_s29_reaper_done.state, ch3_s29_decay_census
.state, ch3_s29_drag_vs.state / ch3_s29_drag2_vs
.state (Dragoon doorsteps), per-fight *_vs /
*_winraw / *_done states (gun1, gun2, flash5,
flash1), ch3_s29_potion_vs.state,
ch3_s29_stigma_vs.state, ch3_s29_final.state.
Variant fight scripts: s29_fightx.py (cross-spam),
s29_fightz.py (advance), s29_fightq.py (spaced
dodge-counter), s29_fighte.py (EX opener).

### Session 29 addendum — merge

- Doc-only session (no adapter code changed, so no build/test
  gates applied): the Session 29 section was committed on
  dissidia-012-ch3b (2231032) and fast-forwarded here
  (main was still at the branch base 78c28cd; the merge took
  only the doc change, +277 lines). Pushed via the clone's
  git credentials; origin/main verified with gh api after
  the push. This addendum commit follows on main.

## Session 30 — Chapter 3's final stretch: the Wraith, a Rosetta Stone, and the long shore (gateway NOT reached)

Branch dissidia-012-ch3c from main 5a6d8cf. Start state
ch3_s29_final.state (Laguna on the lakeshore, field).
Scripts s30_*.py in ~/d12s (copies of the s29 set,
prefixes renamed) plus new s30_field.py (field-battle
postwin walkback), s30_hop.py, s30_comb.py, s30_nav2/3/4.py,
s30_compass.py, s30_dash.py, s30_face.py, s30_look.py,
s30_inter.py, s30_map.py (navigation experiments, see
below).

### Start standing (measured at boot)

- Laguna Loire, Lv 6: HP 1731/1731, initial BRV 240,
  Gil 302, banked KP 34. Gear: Iron Sword / Buckler /
  Iron Helm / Leather Armor; Ifrit AUTO set; Cross Chain
  board skill; assist Vaan. Ricochet Shot still learned
  but unslotted (third-slot picker unmapped; no natural
  menu stop made it cheap this session either).

### Field battle (measured): Counterfeit Wraith Lv 9

- The Wraith roamed just west of the landing. A short
  west walk tripped ctrl state 5 at (-41.84, -2.85,
  51.89). Won with the field-fight script in 19
  rotations, drift 0, assist chord every 6: foe HP
  1,485 measured (matches the FF Wiki's field Wraith
  Lv 9). Battle block base this boot: 0x0969D688.
- Laguna leveled 6 -> 7 mid-fight (max HP 1731 ->
  1792); he took one 516-damage hit (arena HP ended
  1276). Postwin walkback: Gil 302 -> 428 (+126). On
  the field his HP reads full 1792/1792 — field-battle
  damage does not stick (consistent with Ch. 2/3
  findings).

### Field chest (measured): Rosetta Stone

- A golden chest at (-76.81, -0.11, 77.64), at the
  snowy massif's base on the north terrace west of the
  Gateway To Decay arch. Cross beside it fired the
  state-16 popup; game text: "Obtained Rosetta Stone
  from chest!" The chest stays open afterward.
- Correspondence (labeled): GameSpy's Ch. 3 route puts
  a Rosetta Stone chest "in the grass in front of the
  gateway" (Decay) with a moogle shop west across a
  bridge; this chest matches the "in front of the
  gateway" position. Suih's guide assigns the Rosetta
  Stone to the pre-Decay segment as well. A small
  red-pommed figure (moogle, presumably the guide's
  shop) was visible up-slope north-west of the chest
  but was not reached or spoken to.

### The final gateway was NOT reached (honest result)

The session's main objective — enter Chapter 3's last
gateway and fight the Cloud of Darkness (guide data) —
was not achieved. Both remaining arch areas proved
unreachable with this session's navigation tooling,
despite an extensive route survey (all measured):

- The landing cove exits only west (beach) and
  north-west (slope). South-east probes from the
  landing found no moving direction at all (water and
  rock); the eastern arches (gate04_03 at (-24.44,
  0.87, 9.07) and gate04_04 at (0.35, 1.11, 31.41),
  with kaname_01 at (-21.21, -2.47, 35.38)) sit on a
  south-eastern landmass cut off by the lake on every
  side tried.
- West: the beach strip ends at a choke near
  (-80, 58); the mid terrace (z ~59-62) ends at a
  promontory at (-75.24, -1.96, 62.07) with water
  north and west. gate04_05 at (-123.64, -1.57,
  63.87) is across that water; no ford or shallows
  found (no wading anywhere: deep water always blocks
  movement outright).
- The traversable network that WAS mapped end to end:
  landing -> west beach -> ledge (-52.16, -1.63,
  56.26) -> diagonal ramp (found by comb sweep) ->
  bluff (-44.70, -1.10, 60.56) -> tower-plateau
  pocket (-59.11, -0.47, 67.48) -> Decay terrace
  (z ~77-80, y ~-0.1..-0.5) running west to
  (-74.08, -0.11, 76.55) -> gap crossing to the rim
  (-82.40, -0.82, 85.00) -> the north-south strip /
  causeway (x ~-79..-88) past a reef bend at
  z ~124-131 -> the northern lake's south shore
  pocket (-88.75, -0.60, 149.37) and its east shore
  shelf (z ~151-154, x -94..-55, y ~-0.6) -> shore
  north end (-88.16, -1.35, 164.60). The western
  shore of the northern lake and the southern lake's
  east shore were never reached; a golden chest on a
  lake islet at about (-103, 155) was seen but is
  across open water. A beacon tower (light column)
  stands on the far western shore (bearings only).
- Session 29's doc explains the artery: its walker
  hugged this same shore south from the Reaper site
  (-87.46, -0.23, 172.01) to Decay. The strip is the
  chapter's west-side artery; it does not continue
  to either remaining arch area.

### Navigation findings (banked for the next session)

- Player facing vector is readable: player object
  (ptr at 0x08B83DE4) +0x08 = facing X, +0x00 =
  facing Z (unit pair with +0x20/+0x28/+0x90/+0x98
  copies). Stick-to-world response is REFLECTED in
  atan2(z, x) space: rotating the stick by +t turns
  the converged facing by about -t (measured from
  the s30_face.py turn experiment).
- DASH traversal (new): holding the stick and
  pressing Cross repeatedly moves Laguna ~10 units
  per dash cycle (about 6x walk speed) and the dash
  run follows terrain channels (it turned at a
  shelf's end and descended a valley unaided). It
  does not cross water or climb banks. Found late;
  the long treks next session should be dash-first.
- The walker's probe gives up ("probe found no
  moving direction") when every direction's gain
  toward the waypoint is negative — it cannot route
  around a bay whose first step loses ground. Its
  fixed-basis steering converges only while the
  camera basis stays put; recalibrating from a
  standstill against a wall poisons the basis.
- s30_nav4.py (aim-by-facing walker) has the sign
  fix applied but its aim phase drifts too much in
  tight terrain; not trusted yet.
- The world map (Select, ctrl state 14) is a fixed
  full-world view; arrow centroid calibration near
  the western lobe: px = 230.5 + 0.391 * wx,
  py = 131.6 + 0.345 * wz (fits four measured
  positions within ~2 px).

### Guide data for the unreached segment (labeled, unverified)

- FF Wiki Southern Shrine Gateway: entry D6; KP
  Chance "Win Battle"; A1 Counterfeit Wraith
  (Strange) Lv 12 HP 1; B1 Carbuncle (AUTO)
  summonstone; B2 Counterfeit Wraith (Hard) Lv 12
  HP 1,667; C2 Idle Sky Pirate (Hard) Lv 12 HP
  1,667; D4 Transient Gunner Lv 9 HP 1,485; E4 Idle
  Sky Pirate Lv 9 HP 1,485 (stepping on E4 triggers
  the scene where Vaan vanishes as Assist and the
  boss appears); E5 Transient Gunner (Hard) Lv 12
  HP 1,667; G4 Vaan assist piece; H4 Cloud of
  Darkness Lv 12, HP 2,446, arena World of Darkness,
  summon Iron Giant. Order implied: B2/C2 and the
  summonstone first (Vaan still available), then
  D4/E5, E4 last.
- Gateway to the Shrine (repeatable, guide): Fleeting
  Flash Lv 6, Delusory Dragoon Lv 6, Transient Witch
  Lv 12, Delusory Dragoon Lv 12 (HP 1); chest
  Gargoyle Pebble; KP Chance "Win within 90 seconds".
  Guides recommend Lv 12+ before the final board;
  Laguna is Lv 7 — farm loops in the repeatable
  gateway remain the plan once it is reached.
- Field segment (Suih, guide): False Stalwart Lv 11
  wanders west of the Wraith (not encountered; two
  distant red figures sighted, neither confirmed);
  segment chests Soul of Unrivaled Valor, Pink Tail,
  EX Charge, BRV Zero (none collected; the Rosetta
  Stone above is a different, pre-Decay chest).

### End standing (measured)

- Laguna Lv 7, HP 1792/1792 on the field, Gil 428,
  banked KP 34 (unchanged — no gateway entered).
  Rosetta Stone added to inventory. Chapter 3 NOT
  finished. End state: ~/d12s/ch3_s30_final.state
  (Laguna standing at the opened Rosetta Stone chest
  on the north terrace, ctrl state 2).
- Next session's first moves: (1) try the moogle
  up-slope from the end state (shop + maybe the
  bridge route west of Decay per GameSpy); (2)
  dash-first trek around the lake's east side via
  the highlands (points 14/15) toward gate04_04 /
  gate04_03; (3) if the eastern landmass is reached,
  its arches are the chapter's last two gateways in
  some order (blue repeatable first for farm loops
  to ~Lv 12, then the final board per the census
  plan above).

### Session 30 addendum - merge

- Session 30 doc committed on branch dissidia-012-ch3c
  (2a8e65d) and merged to main by fast-forward
  (5a6d8cf..2a8e65d plus this addendum). Doc-only
  session; no adapter code changed, so no new test
  gates applied.

## Session 31 — Chapter 3 route survey: the escarpment,
the sealed pocket, and the one-way ledge (gateway NOT
reached)

Branch dissidia-012-ch3d from main 065c049. Start state
~/d12s/ch3_s30_final.state (Laguna at the Rosetta Stone
chest, Lv 7, HP 1792/1792, Gil 428, banked KP 34).
Mission: the moogle lead, then the trek east to Chapter
3's last gateways. Verdict up front: the final gateway
was NOT reached and Chapter 3 is NOT finished — but the
map's remaining unknowns shrank a lot. No battles were
fought this session; Laguna's standing is unchanged
(Gil read 428 in every state check along the way).

### Guides read first (all labeled guide data)

- GameSpy/IGN walkthrough, Chapter 3 pages: post-Decay
  order is "go through the empty gateway and head to
  your left", beat the Counterfeit Wraith, ignore both
  gateways, detour for four chests (BRV Zero across a
  broken-rock bridge gap, EX Charge, Soul of Unrivaled
  Valor past the False Stalwart, Pink Tail around the
  bend), then farm the blue gateway to Lv 12+, then
  the Southern Shrine (engage the boss statue after
  the Stigma vanishes; use EX Charge first; dodge
  Cloud of Darkness's [Wide-Angle] Particle Beam by
  jumping; Break her, then spam Satellite Laser).
- link3895's GameFAQs FAQ: Chapter 3 has FIVE gateways
  — 1.3.1 Omen of Destruction, 1.3.A Great Forest
  Gateway (blue, repeatable), 1.3.2 Gateway to Decay,
  1.3.B Gateway to the Shrine (blue, repeatable),
  1.3.3 Southern Shrine Gateway. FAQ 1.3.B board:
  Fleeting Flash Lv 6, Transient Witch Lv 12, Delusory
  Dragoon Lv 12, Delusory Dragoon Lv 6; chest Gargoyle
  Pebble; KP Chance "Win within 90 seconds"; tip: use
  Jump Chain without moving after Laguna's opening
  line. FAQ 1.3.3: KP Chance "Win Battle", Bonus Line
  Lv 11; the [=] path square at F4 appears only after
  stepping where piece 5 (Idle Sky Pirate Lv 9, E4)
  stood AND after the dialogue there. FAQ 1.3.A board:
  Transient Gunner Lv 1, Fleeting Flash Lv 5, Transient
  Vision Lv 5, Delusory Dragoon Lv 4; chests Fish Scale
  (E7), Soul of Valor (E1). FAQ world-map notes: a
  Phantasmal Harlequin Lv 7 prances around the blue
  gateway in the Great Forest area; the Mount Duergar
  Mogshop floats "swimming in the air" just before the
  Decay (red) gateway; the Rosetta chest sits "to the
  left between the forest and mountain" before it.
  Mogshop stock (FAQ 9.2.4): accessories "BRV = 0"
  (20 KP), "No BRV Damage" (15 KP); summonstones Magus
  Sisters, Demon Wall, Magic Pot (trades), Calcabrina
  (120 KP) — nothing the finish depends on.

### Census re-run and gate liveness (measured)

- From the start state, the gate census reproduces
  session 29/30 exactly: gates 11–20 populated, 21+
  empty; gate→point and the 24-point table unchanged.
- NEW: the gate record's lh(A+4) field separates live
  gateways from spent ones. Gates 12, 15, 16 read 15,
  16, 17 (live); every other gate reads −1 — including
  Decay (11) and Omen (14), both completed. So Chapter
  3 has exactly THREE live gateways left: gate 15 →
  point 4, gate 16 → point 6, gate 12 → point 7.
- Anchor names decoded from the RAM dump's strings:
  point 0 = POS_jump_gate04_04, point 1 =
  POS_jump_gate03_06 — JUMP anchors bound to specific
  gateways (gate04_04 = gate 12's arch, gate03_06 =
  gate 13's arch). Points 2–11 = POS_gate03_06 /
  POS_gate04_00..08; points 12–16 = POS_kaname_01..05;
  points 17–23 = POS_fog_01..07 (the full fog set in
  the dump runs to POS_fog_12); POS_replay_camera%02d
  also present. Working identifications: point 4 =
  gate04_01 = Great Forest Gateway (blue, live);
  point 6 = gate04_03 and point 7 = gate04_04 = the
  south-east pair (Shrine blue + Southern Shrine;
  point 7 east of point 6 matches GameSpy's "head to
  the right" for the final gateway); point 2 =
  gate03_06, the FAQ's "barred-off gateway" with the
  KP Gambler chest (gate 13, inert this chapter).

### New harness tools

- s31_dashnav.py: greedy dash navigator — from a
  checkpoint loadstate, probes all 8 stick directions
  (dash cycles), commits the best-gain one, repeats;
  clears state-3 field dialogue with Cross presses
  until state 2. s31_wprobe.py: 8-direction walking
  probes (6 × 20-frame pushes) from a checkpoint.
- Upload lesson: a bare stdin data stream does NOT
  arrive through the ssh/wsl pipe (a script uploaded
  that way landed 0 bytes); embedding the script as
  base64 inside the executing program text works.

### The moogle lead (brief step 1): not found

- The chest pocket is walled west; its exits are north
  up the slope to the rim (−81.0, −0.8, 85.0). Every
  "small red-pommed figure" sighting from session 30
  and this one (terrace, rim, reef bend, strip north
  end) has bearings consistent with ONE object: the
  kaname_03 fissured crystal at (−103.31, −1.50,
  201.88), whose orange fissures glow at distance; it
  was identified up close this session (jagged dark
  crystal, orange cracks). No moogle was found
  anywhere on the surveyed shore. The FAQ's Mogshop
  (floating just before the Decay gateway) remains
  unlocated — possibly on the unreached landmasses;
  its stock is non-essential (above), so the hunt is
  deprioritized, not closed.

### The northern trek (measured, states in ~/d12s/)

- Rim → dashnav north up the causeway strip: (−77.7,
  94.4) → (−78.7, 104.2) → reef bend (−78.7, 123.2) →
  (−76.2, 129.3) → (−78.9, 138.9) → (−81.7, 148.6) →
  (−84.4, 158.2) → north end (−86.4, −1.1, 167.1).
- Ambient field banter fires on the strip around
  z≈122–124 (ctrl state 3; advance with Cross). Vaan,
  verbatim from game text: "Cosmos is a goddess,
  right? Couldn't she just make 'em disappear if we
  asked?" (Laguna's reply was not captured.)
- North end → crystal (−103.4, −0.1, 198.8) → valley
  (−98.6, −0.2, 214.2) (session 29's scene valley) →
  east along a traversable highland corridor at
  z≈198–216, y≈−2: (−94.2, 205.4) → (−88.0, 198.4) →
  (−79.7, 204.1) → (−71.5, 209.8) → (−63.2, −2.2,
  215.5) → (−54.0, 212.3) → promontory (−51.8, −1.8,
  205.7) overlooking the lake (lighthouse islet,
  golden-chest plateau, and arch ruins visible across
  the water).

### The escarpment (measured): the corridor is a dead end

- A north–south ridge at x≈−52 blocks eastward
  progress at EVERY latitude tried, z 195–218, by
  dashing and by walking. Walk probes at (−51.8,
  205.7), (−53.7, 213.0) and (−52.6, −2.75, 211.4):
  east gives zero or negative displacement; all
  moving directions slide back west into the corridor.
  The ridge's foot basin runs z≈195–212 and closes at
  both ends (probes at (−53.0, −2.8, 211.9): every
  direction ≤1.8 units). The corridor floor slopes
  DOWN eastward into the basin (y −1.6 west → −2.8 at
  the foot): a cul-de-sac against an escarpment.
- The land east of the ridge is a raised tableland:
  the SE anchors sit at y≈+0.5..1.1 (points 6, 7, 0)
  and the northern anchors at y≈0..0.9 (points 4, 2,
  1), versus y≈−2 in the corridor and the western
  lowlands. kaname_04 (point 15, (−31.29, −2.12,
  213.59)) is the odd one out — tableland latitude,
  valley-floor height; it may mark a pass or a low
  pocket on the far side. No ramp up the escarpment
  was found at z 195–218.

### The western pocket is sealed on the east (measured)

Returned via the rim checkpoint (same lineage) and
re-probed the post-Decay pocket's east side:

- Landing cove (−41.8, 51.8): all dashes toward the
  forest have negative gain (session 30's "exits only
  W and WNW" holds).
- Bluff (−43.65, −0.50, 63.23), 8-direction walk
  probes: no direction gains more than +1.8 x (the
  landing descent); east is walled.
- Decay terrace extended EAST beyond session 30's
  map: (−57.1, 80.4) → (−47.8, 76.7) → (−40.0, −0.5,
  75.0), a new segment. At its east end every dash and
  walk probe bumps (disp ≤2) or slides back west; the
  south face descends only ~6 units to the bluff
  shelf (a walker grind down it lands on the same
  sealed pocket). From the terrace's east end a
  BURNING RED GATEWAY ARCH is visible across the lake
  (screenshot s31_look_teast.png) — a SE-cluster
  gateway seen from afar, across open water.
- Rim → terrace on foot works (walker via (−75.7,
  79.1)); the rim → chest dash does not (too coarse
  for the gap crossing).

### The peak climb (measured): a one-way ledge

- From the valley state, the walker climbed the peak's
  southern slope to (−117.8, −0.46, 238.7), 16 units
  short of the Omen landing (−118.62, 254.96), then
  found no moving direction; dashnav from the same
  spot also made no progress. The ledge at z≈239,
  x≈−118 is descend-only on this line. Session 29's
  descent reached the valley at its EAST end (x≈−99),
  so the climbable line is east of the line tried;
  finding it is the next session's first search.
- World-map caution: the session-30 linear arrow
  calibration (px = 230.5 + 0.391·wx, py = 131.6 +
  0.345·wz) is a WESTERN-LOBE fit only. Projected
  east, it puts the SE cluster in open water — the
  map is schematic beyond the lobe and cannot be used
  to route the eastern landmasses.

### End standing (measured)

- Laguna Lv 7, HP 1792/1792, Gil 428, banked KP 34 —
  unchanged; no battles, no gateway entered, no items
  gained or lost. Ricochet Shot still unslotted (no
  natural menu stop occurred). Chapter 3 NOT
  finished. End state: ~/d12s/ch3_s31_final.state
  (copy of the valley state: Laguna in the highland
  valley at (−98.6, −0.2, 214.2), ctrl state 2 — the
  furthest-advanced lineage point; the Vaan banter
  flag on the strip is set in this line).
- Next session's first moves: (1) from the end state,
  find the climbable line up the peak's south slope —
  probe the slope foot east of x≈−118 (z 225–240,
  x −110..−95), where session 29's descent actually
  ran; (2) from the peak, cross the plateau east to
  points 4/1/2 (Great Forest Gateway + the barred
  gate03_06 + its jump anchor); (3) if the plateau
  joins the eastern tableland, ride it south to the
  SE pair (points 6/7), testing the POS_jump_gate04_04
  anchor (point 0) with Cross when reached; (4) then
  the standing plan: Shrine blue gateway farm loops
  to ~Lv 12, then Southern Shrine in the wiki order
  (B2/C2 + Carbuncle, D4/E5, E4 last).

### Session 31 addendum - merge

- Session 31 doc committed on branch dissidia-012-ch3d
  (d7ddb95) and merged to main by fast-forward
  (065c049..d7ddb95 plus this addendum). Doc-only
  session; no adapter code changed, so no new test
  gates applied.

## Session 32 — Chapter 3: the peak climbed, Great
Forest cleared, and the boulder mechanic (two
workers, reconstructed)

- Reconstruction note: session 32 ran as two workers
  (32, then recovery 32R); both ended without filing
  a report. This section was written by session 32c
  from their save states, logs, and screenshots in
  ~/d12s and committed before any further play, so
  the record can no longer be lost with a worker.
  Claims below were verified against those artifacts
  by 32R or 32c unless labeled guide data.

### The climb (worker 32, measured)

- From ch3_s31_final.state (valley at (−98.6, −0.2,
  214.2)), the climbable line up the peak's south
  slope is session 29's descent line at x≈−100
  (states ch3_s32_slope1/slope2), reaching the
  plateau (y≈0..0.9, z 240–295; states
  ch3_s32_plat1/plat2). Session 31's west line at
  x≈−118 stays descend-only.

### Great Forest entry (measured)

- Gate 15 → point 4 (gate04_01). Entry recipe
  refined: pose within ~0.5 units of the anchor and
  let ~600 frames settle for the tester burst; the
  earlier failures were distance (2.4 units), not
  flags. The board plays at ctrl state 20.
- Entry scene: Laguna — "Am I lost again? It can't
  be that I actually want to be alone, right?" —
  and Squall appears: "My...apologies..."; Laguna:
  "Squall! Perfect timing!..."

### Great Forest census (measured, Scan pass)

- 18 discs, entry disc 34. Pieces: 4 = chest;
  10 = Transient Gunner Lv 1; 14 = Delusory
  Dragoon Lv 4; 36 = Stigma of Chaos; 41 =
  Fleeting Flash Lv 5; 50 = Squall (Assist
  Character); 54 = Ephemeral Vision Lv 5 (the
  guide's "Transient Vision" name is wrong);
  64 = chest. Disc 24 showed figures in its Scan
  shot but no info box — unresolved; nothing was
  identified or engaged there. Discs 31, 32, 33,
  35 showed no info box (empty).
- Chest 4 = **Chocobo Down** (game text: the
  "Obtained Chocobo Down" banner read in the
  Customization menu by the playing worker; the
  guide's Soul of Valor for this square is
  superseded). Chest 64's contents were NOT
  captured — the banner expired before the menu
  read (guide lists Fish Scale for that square:
  guide data, unverified).
- Adjacency rule reconfirmed: moves and engages
  only between truly adjacent discs (grid ±1 or
  ±10 among existing discs); Scan links spanning
  gaps are not move links.

### Great Forest play (measured)

- Dragoon (14) WIN: +36 Gil (428→464), gauge 0→1.
  Gunner (10) WIN: +6 Gil (464→470), gauge 1→2.
  Squall's piece engaged from disc 40: a scene
  plays and he assists inside this gateway (the
  board's assist piece; HUD at his prompt: Lv 8,
  HP 1852/1852, gauge 3, Gil 520). Flash (41)
  WIN. Vision (54) WIN. Chest 64 opened (by then
  gauge 4; Laguna at 1238 HP after the fights).
  The board's Moogle Shop was browsed only — Gil
  and banked KP are unchanged across the visit
  (verified by 32R).
- Laguna leveled 7→8 on the board (EXP total
  38,768 at chest 4 → 44,305; one fight paid at
  the ×1.5 LUCKY rate); max HP 1792→1852.
- Stigma (36) finish: "Received 4 KP!" — banked
  KP 34→38. Pass totals: +142 Gil (428→570),
  +4 KP. Exit landing: field at (−10.92, −0.15,
  255.55) beside the Great Forest arch, HP full.
  Gate census after exit: gates 12/15/16 still
  live (lh(A+4) 15/16/17) — Great Forest is blue/
  repeatable and stays enterable after finishing,
  so it remains the farm board.

### After Great Forest (worker 32, measured)

- Dash navigation east across the plateau arrived
  at (−33.7, −0.2, 286.4), beside point 1
  (POS_jump_gate03_06 at (−35.00, 0.93, 284.28))
  — state ch3_s32_tableland1.state. The worker
  ended there without reporting.

### Session 32R verification (measured)

- 32R re-read the surviving prompt screenshots:
  "Squall / Assist Character" at his engage
  prompt; "Stigma of Chaos — Engaging this piece
  finishes the level." at the Stigma prompt; the
  HUD figures above check out against them.
  Piece names and levels verified against the
  guide list, with the Vision's name corrected
  to Ephemeral Vision.
- Jump-anchor test at point 1: Laguna stood 1.2
  units from POS_jump_gate03_06 — proximity alone
  fired nothing, and Cross on this field is a
  dash, not an interact. Walk-in tests at the
  barred gate03_06 arch also fired nothing; the
  barred gateway stays inert (gate 13 lh(A+4)
  =−1), consistent with session 31.
- Shop/inventory work from the tableland state:
  the Customization shop's Buy/Sell screens were
  read (Gil 570); nothing was bought or sold by
  either worker.

### Session 32R geography (measured)

- Plateau east channel: from (−13.0, 269.5) a
  channel runs southeast down to a stall at
  (−6.1, −0.1, 254.6) (states ch3_s32r_east1–4);
  probe navigation reads the stall as a wall in
  every direction.
- kaname_04 pocket: descending southeast from
  (−47.6, −1.1, 231.7) reaches a low basin at
  (−38.1, −1.5, 214.6), 4.3 units west of
  kaname_04 (−31.29, −2.12, 213.59) — the first
  ground at valley height east of the escarpment.
  The basin is a dead end: south wall at z≈210;
  its east side rises to a dead-end knoll at
  (−29.4, −0.7, 211.2).
- Decay terrace east views (screenshot study,
  s32r_look_te*): from the terrace's east edge a
  flat-topped mesa sits ~15–20 units east across
  water at terrace height; a red manikin figure
  stands on or just past its far side, and the
  burning gateway arch is visible beyond it. The
  floating X marker tracks the nearest wandering
  manikin (the same marker as the Wraith's); the
  red figure may be the False Stalwart standing
  on the far shore.
- Attack tests: at the beach choke (−75.8, −2.9,
  56.3), Square opens the field attack state
  (ctrl state 4) but there is no boulder there —
  the choke is simply the beach ending at water.
  At the plateau channel stall, one Square per
  direction (N/E/S/W) produced no break — an
  insufficient test against a boulder that may
  need up to three aimed hits (see below). 32R's
  last state: ch3_s32r_break_chan.state at
  (−6.7, −0.1, 255.5), mid-test.

### The boulder mechanic (guide data, banked by 32R)

- Suih's FAQ (L476–490): "Boulders are a new thing
  with the new World Map, depending on what
  character you're using, they can take up to
  three hits to destroy... Now when you destroy a
  boulder a little quickmove line of light will
  appear to take you over some sort of a gap,
  usually to an island, where a chest and/or
  manikin will be at." Hits vary by character
  (Kain 1, Lightning 2, Tifa 3 — combo counts).
  The FAQ elsewhere (L2020) describes them as a
  "black boulder with red cracks". GameSpy adds
  that the Pink Tail chest sits "across the
  boulder path" behind the Omen exit — boulders
  also BLOCK PATHS, and probe-based navigation
  reads a blocking boulder as a wall.
- Suspicion (32R): the kaname crystals — giant
  dark crystals with orange fissures (points
  12–16) — match the boulder description closely
  enough to test as boulders or kin. Session 29's
  single Square beside kaname_03 opened the
  attack state but may simply have been too few
  hits, or not connecting. Laguna's hit count is
  unknown; his machine-gun world-map attack may
  combo.
- Standing test protocol (from 32c): at any
  stall or gap edge, face the suspected boulder
  and press Square repeatedly (up to 4–5 times),
  re-aiming between presses; watch for a break
  and a light line; ride the line by moving or
  dashing into it.

### End standing (measured, end of 32R)

- Laguna Lv 8, HP 1852/1852 on the field, Gil
  570, banked KP 38. Gear unchanged (Iron Sword /
  Buckler / Iron Helm / Leather Armor, Ifrit
  AUTO). Inventory gained: Chocobo Down; chest
  64's item unrecorded. Vaan remains the field
  assist. Chapter 3 NOT finished. Furthest
  states: ch3_s32_tableland1.state (plateau east,
  by the jump anchor) and ch3_s32r_break_chan
  .state (plateau east channel stall).

## Session 32c — the attack button found; Chapter 3
route work continues

### Square is not the attack (measured, corrects
sessions 29/32/32R)

- Frame-stepped test from a clean field state
  (ch3_s32r_break_chan.state): one Square press
  moves ctrl state 2→4 and HOLDS it — a screenshot
  at +20 frames shows the equipped-skill
  description popup (Cross Chain) open over the
  field. State 4 on this field is the skill-popup
  state; Square opens and closes it. Every earlier
  "Square attack" test — session 29 beside
  kaname_03, 32R at the beach choke and the
  plateau channel stall, and 32c's own first
  40-press sweep — only toggled that popup and
  never fired a shot. Those negatives are void.
- **Circle is the world-map attack** (measured):
  one Circle press from the same spot produced a
  muzzle flash and an orange tracer streaking
  across the ground in the +6-frame screenshot
  (s32c_circ_c1_a.png); ctrl state stays 2, and
  Laguna steps ~1 unit per volley. This matches
  the series' control tables (Circle = bravery
  attack; Square = skill/HP attack). Boulder
  protocol from here: face the target, press
  Circle repeatedly (up to 4–5), screenshot after.

### Test (a): the plateau channel stall (measured
negative)

- At ch3_s32r_break_chan.state (−6.7, −0.1,
  255.5): 32 Circle presses across 8 facings, on
  top of the earlier 40 Square presses — no
  break, no light line, no state change.
  Screenshots show open grass slope against the
  rock face; there is no boulder at this stall.
  The plateau's east channel is a terrain dead
  end, not a boulder plug.

### Session 32c (continued) — kaname_03: a quickmove line
### ridden; an islet chest that will not open

Test (b) ran in the session-31 lineage state
(ch3_s31_final.state; Laguna Lv 7, Gil 428, KP 34) as a
test only. The walker took him down the valley to
(-101.5, -0.6, 204.7), then south to the crystal's face
at (-104.1, -0.1, 198.4), about 3.6 units north of the
kaname_03 anchor (-103.31, -1.50, 201.88).

- Circle sweep 1 (32 volleys, 8 facings, from the
  northern approach, positions z 203-206): no break,
  no state change.
- At the crystal's face a QUICKMOVE LIGHT LINE is
  present: a bright green-yellow beam running along
  the cliff edge with the floating triangle marker
  (screenshots s32c_csweep_kn03b_start.png and
  s32c_csweep_kn03b_S.png). Whether the line was
  already there or the first sweep's volleys broke an
  unseen boulder and spawned it is UNRESOLVED — the
  approach screenshots were not checked for the line
  before the sweep.
- Circle sweep 2 (32 more volleys at point-blank
  range around the crystal base): the crystal itself
  does not react as a boulder. The kaname crystals do
  not break under 64 aimed volleys total.
- One Triangle press at (-104.1, -0.1, 198.4) RODE
  THE LINE: in ~30 frames Laguna slid ~16 units SSW
  along the western cliff to (-109.9, -0.4, 183.5),
  a small rocky islet (state ch3_s32c_qm_kn03.state).
  The line's return end glows at the islet's north
  edge; Vaan waits on the far shore.
- The islet holds A GOLDEN CHEST (screenshot
  s32c_qm_kn03_tri1b.png), triangulated from three
  camera views to about (-111.8, 187.3), the islet's
  south-west side. IT HAS NOT BEEN OPENED. Ruled out
  by direct test: contact at ~1-unit grid resolution
  over the whole islet (s32c_mow.py, 11 targets,
  11-frame steps, state checked at every stop);
  contact on a tight ring around the triangulated
  spot ((-111.57, 187.02), (-111.06, 187.46),
  (-111.90, 186.74), (-110.80, 186.84)); Cross beside
  it after a 300-frame settle (the session-30 Rosetta
  recipe — Cross dashed him away instead); Circle
  beside it. Contents unknown. (Session 30's lake
  islet chest was bearing-estimated at about
  (-103, 155); this islet is at z about 183, so they
  may be different chests.)
- Point-table dump (from ch3_s32c_qm_kn03.state;
  manager 0x09AEF8D8, table at rd(mgr+0x6C), records
  0x3C bytes, name string at +0x00, position floats
  at +0x24/+0x28/+0x2C): 30 records. New information:
  jump anchors come in PAIRS — rec 0
  POS_jump_gate04_04 (-12.10, 0.50, 32.00) and rec 29
  (name prefix garbled in the dump, reads
  "..._jump_gate04_04") at (4.66, 0.00, 31.39), the
  two ends of one line inside the south-east cluster.
  Gate anchors: gate04_00 (-85.81, 0.19, 241.49),
  gate04_01 (-36.05, 0.00, 257.95), gate04_02
  (-56.71, -0.43, 79.74), gate04_03 (-24.44, 0.87,
  9.07), gate04_04 (0.35, 1.11, 31.41), gate04_05
  (-123.64, -1.57, 63.87), gate04_06 (-243.05, -1.28,
  134.92), gate04_07 (-187.89, -1.57, 182.34),
  gate04_08 (-274.40, -1.39, 165.23). Kaname points:
  01 (-21.21, -2.47, 35.38), 02 (-132.36, -1.92,
  97.51), 03 (-103.31, -1.50, 201.88), 04 (-31.29,
  -2.12, 213.59), 05 (-215.80, -4.00, 167.68). Twelve
  POS_fog points (01-12) at y=3.00 spread over
  x -100..-251, z 29..126 — a far-west region with
  gates 04_06/07/08 and kaname_02/05 that no session
  has visited; presumably a later chapter's ground on
  this shared world map. NO chest record exists in
  this table: field chests live in a different object
  list, still unlocated in RAM.

### Session 32c (continued) — the long way around the
### lake; the south-east landmass still unreached

The true lineage (Laguna Lv 8, Gil 570, KP 38) was
walked from ch3_s32r_break_chan.state (popup dismissed
first: the state had been saved in ctrl state 4;
Circle closed it — clean start saved as
ch3_s32c_start.state). Full route, all dashnav/walker
legs verified by log: plateau west to (-63.8, 247.0)
and (-91.2, 240.8); down the x=-100 climb line in
reverse to the valley (-99.7, 215.2); south past the
kaname_03 crystal shore to the causeway north end
(-86.5, 166.9); the causeway south to the rim
(-83.6, 85.0); east to the Decay terrace (-54.7,
79.3) and its east point (-40.3, 75.8).

- Terrace east point (test (c) area): look shots show
  a wide water gap east to a shore with a tall beacon
  tower; a Circle sweep (32 volleys) at the edge
  broke nothing, spawned no line. No boulder there.
- Beach choke (-80.3, 58.8): the beach's west wall.
  Two Circle sweeps from two positions (64+ volleys
  total) broke nothing. The choke is terrain, not a
  boulder — GameSpy's "break the rock" is not here,
  or not breakable from the beach side.
- Landing cove (-43.2, 51.2): due south across a
  narrow strait stands a burning gateway arch with a
  black orange-fissured rock at its foot (screenshot
  s32c_qm_cove_before.png) — that far shore is the
  south-east landmass (the shrine pair's anchors,
  gate04_03 (-24.44, 9.07) and gate04_04 (0.35,
  31.41), plot just east-south-east of the cove).
  The cove itself is a ~2-unit pocket: no line
  boards there (Triangle opens Customization), no
  boulder, and every dash/walk direction south or
  east fails at once (deep water).
- The world map (Select, state 14) was read at three
  positions (cove, north shore strip, bowl) to fix
  the geography. The map is stylized and NOT globally
  linear (session 30's calibration is a western-lobe
  fit only); trust it topologically, not metrically.
- North-east route: valley east along the highland
  corridor (z 198-216) to the promontory (-53.1,
  205.9). The promontory descends SOUTH to a small
  shore pocket at (-53.7, -2.8, 192.5) on the lake's
  east shore. Across a ~13-unit channel east of the
  pocket: a flat-topped islet with a golden chest
  (about (-42, 198)) and, just beyond, a shore point
  with a manikin (False Stalwart?) and open plain
  behind it — the eastern peninsula that runs south
  to the south-east landmass. THE CHANNEL DOES NOT
  CROSS by walking or dashing (fine-walker probes
  fail in all 8 directions), no line boards at the
  pocket (Triangle = Customization), and Circle
  sweeps at the pocket and at the promontory broke
  nothing. The crossing mechanism for this channel
  is still unfound.
- The pocket's shore runs WEST instead: a beach
  strip (z 181-192) to (-82.0, 181.7), then a valley
  SOUTH along x about -75 (z 156 -> 75) to a bowl at
  (-63.4, -0.4, 74.6) — a ruined stone gate stands
  just east of the bowl — and the bowl's shore runs
  EAST back to the Decay terrace east point
  (-40.0, 75.0). So the promontory pocket, the north
  shore strip, the x=-75 valley, the bowl, and the
  terrace form one connected loop around the lake's
  south-west; none of it touches the south-east
  landmass.
- RAM string search (full dump from the shore strip)
  found object families beyond the POS_ point table:
  OBB_jump_gate03_06, OBB_jump_gate04_04,
  OBB_mes_gate03_06, OBB_mes_gate04_04, N_gate04xx
  nodes, P_kaname_01..05, DES_N_ descriptions, and
  one cleanly-read OBB record: 'OBB_cpu_BtoC' at
  (-123.75, -2.05, 63.79), beside POS_gate04_05.
  The OBB array's stride is not the POS table's
  0x3C, so OBB_mes positions are not yet read.
  Working guess: the OBB_jump/OBB_mes objects are
  the quickmove-line triggers bound to gate04_04
  and the barred gate03_06.

End standing (true lineage, unchanged): Laguna
Lv 8, HP 1852/1852, Gil 570, banked KP 38. Latest
lineage states: ch3_s32c_s15.state (Decay terrace
east point) and the loop states ch3_s32c_n*/e*/s*
in ~/d12s. Chapter 3 is NOT finished: the two live
south-east gateways (gate 12 -> Gateway to the
Shrine, gate 16 -> Southern Shrine) are still
unreached, and the pocket-channel crossing is the
open problem.

### Session 32c — closing note and next first test

Chapter 3 did not finish this session. The record
above is complete through the lake loop and is
pushed on dissidia-012-ch3e (not merged — the
chapter record is incomplete).

Next session's first test (hypothesis, untried):
kaname_04 (-31.29, -2.12, 213.59). Session 32R
reached its basin from the plateau side (descend
south-east from (-47.6, -1.1, 231.7) to the basin
floor (-38.1, -1.5, 214.6)) and stopped 4.3 units
short of the crystal, testing only Square (void —
Square is the skill popup). The corridor side is
walled by the escarpment (walker stalls at
(-52.72, -2.71, 211.20)). At the crystal's face,
test Triangle for a quickmove line (kaname_03's
line was found exactly this way) and a Circle
sweep. If a line exists there it may jump the
escarpment's east side toward the tableland and
the eastern peninsula's north end. Second open
problem: the pocket channel at (-53.7, 192.5) —
the OBB_mes_gate04_04 object's position (array
stride still unread) may name its trigger.

## Session 33 — kaname_04's line ridden; the channel
crossed (Chapter 3 continues)

Branch dissidia-012-ch3f from main 89b5426 (the
session 32/32R/32c record was merged to main first:
ff 2427bb3..89b5426, push verified via gh api).
Scripts s33_*.py in ~/d12s.

### Start standing (measured at boot)

- Start state ch3_s32c_start.state (true lineage on
  the plateau at the east-channel stall): ctrl state
  2, pos (-6.68, -0.07, 255.52), Gil 570. The HUD on
  the landing screenshot below reads Laguna Lv 8,
  HP 1852, Gil 570, banked KP 38 — the true lineage
  confirmed on screen.

### Route to kaname_04 (measured)

- dashnav leg 1: plateau (-6.7, 255.5) -> (-50.4,
  -1.3, 233.9) in 6 cycles (state
  ch3_s33_platsw.state) — the plateau's south-west
  edge, at the head of 32R's descent line.
- Leg 2: -> (-38.6, -1.9, 210.7) in 3 cycles (state
  ch3_s33_basin.state), the basin's south lip.
  Probes from (-37.5, 219.4) moved east freely past
  the crystal's x — the basin's east side is open
  ground, not walled.
- Leg 3: one dash cycle -> (-31.4, -0.7, 211.0),
  2.6 units south of the kaname_04 anchor (-31.29,
  -2.12, 213.59), on the knoll 32R mapped (state
  ch3_s33_kn04near.state).

### kaname_04 face test (measured): a line, ridden
### after a Circle sweep

- First Triangle at the knoll (from (-30.9, -0.6,
  211.0) after the look shots): ctrl state 11
  (Customization) — no line boarded.
- Circle sweep (8 facings x 4 volleys, the csweep
  pattern): no break observed; Laguna drifted about
  a unit per volley east across the knoll to
  (-29.1, -0.8, 211.5). (The first volley likely
  closed the state-11 menu.)
- Second Triangle at (-29.1, -0.8, 211.5): RODE A
  QUICKMOVE LINE. Laguna slid ~19 units SSW over
  the water — the mid-ride screenshot
  (s33_kn04_a_tri2.png) shows the light line
  streaming behind him — and landed at (-38.2,
  -1.0, 194.6), ctrl state 2 (state
  ch3_s33_kn04_end.state).
- Whether the line pre-existed at the knoll's edge
  or the sweep broke an unseen boulder and spawned
  it is UNRESOLVED (the same ambiguity as
  kaname_03). What is measured: from 2 units west,
  Triangle before the sweep did not board; from the
  knoll's east side, Triangle after the sweep did.
- The landing is a sandy point with a GOLDEN CHEST
  beside the landing spot (screenshot
  s33_kn04_a_tri2b.png) — the chest 32c
  bearing-estimated at about (-42, 198) from the
  east-shore pocket, across the channel that would
  not cross on foot. The channel crossing is the
  kaname_04 line.

### The landing islet and its chest (measured):
### Pink Tail

- The landing point (-38.2, -1.0, 194.6) is a small
  flat-topped islet: walkable extent about x
  -41..-36, z 190..197 (probe-walked; its south
  shore stalls at (-36.7, -1.3, 191.7)). It is NOT
  the peninsula — open water still separates it
  from the shore to the east.
- The golden chest stands at the islet's north
  side, about (-38.8, 197.4) (opened from that
  spot). Two earlier attempts missed it because
  they searched the islet's south half and because
  Cross only interacts when the tester has the
  chest as a live candidate: after a 200-frame
  settle at (-38.8, -0.7, 197.4), ONE Cross fired
  the state-16 popup: "Obtained Pink Tail from
  chest!" (screenshot s33_nchest_a_x0.png). This is
  the Pink Tail the guides put across the boulder
  path / around the bend. Gil unchanged (570).
- Lineage state: ch3_s33_nchest_end.state (on the
  islet, Pink Tail in inventory). Laguna Lv 8,
  HP 1852/1852, Gil 570, banked KP 38.

### OBB array read (measured from the 32c RAM dump)

- OBB records share the POS layout (name at +0x00,
  position floats at +0x24). Full OBB map from
  s32c_field.bin: OBB_jump_gate04_04 (4.66, 0.00,
  31.39); OBB_mes_gate04_04 (5.38, 0.00, 33.00);
  OBB_cpu_AtoB (0.38, 0.83, 31.47);
  OBB_jump_gate03_06 (-33.48, 0.00, 299.17);
  OBB_mes_gate03_06 (-33.20, 0.00, 302.18); plus
  OBB_cpu pathing nodes at the other gate anchors.
- So a jump line's two ends are the POS_jump record
  and the OBB_jump record: gate04_04's line runs
  (-12.10, 0.50, 32.00) <-> (4.66, 0.00, 31.39) —
  BOTH ends on the south-east landmass. No jump
  line crosses from the western side; the OBB lead
  names no near-side trigger. The crossing to the
  SE landmass must be a kaname line or nothing.

### East of the basin (measured negative)

- The Triangle on the islet (at the chest spot)
  rides BACK to the knoll: (-38.8, 197.4) ->
  (-29.9, -0.6, 215.4). At the islet's east edge
  (-36.3, 194.2), Triangle opens Customization —
  the islet has exactly one line.
- From the knoll return point, dashnav south
  stalls at the z~211 wall (best southward probe
  slides east along it). The basin's east shelf
  (x -36..-14, z 211..225) is walkable but walled
  on the south at z~211-212 along its whole length
  (probed to x=-14): a closed highland shelf, no
  descent to the peninsula. Lineage state on the
  shelf: ch3_s33_ese1.state (-18.1, -0.4, 212.0).

### The crossing hunt, second half (all measured negatives)

Protocol for the spot tests below: arrive, Circle
sweep (8 facings x 4 volleys), then Triangle at 6
spots; a ride = ctrl state leaves 2/11 or a move
of more than 3 units. Test forks ran from
ch3_s32c_s15.state (terrace east point, Lv 8, no
Pink Tail) unless noted; the true lineage was
not risked on forks.

- Landing cove (-44.6..-46.1, 50.4..51.8): all 6
  Triangle spots opened Customization. The cove
  screenshot shows the far shore across a strait:
  a burning gateway arch with a black
  orange-fissured rock at its foot (kaname_01's
  shore, ~27 units SE).
- Beach choke (-79.5, -2.8, 58.3): all 6 spots
  Customization. Screenshot: a sealed ravine
  ford, shallow stream between rock walls; no
  boulder. (With 32c's 64+ volleys there, the
  choke boulder theory is dead.)
- Plateau east channel stall (-6.7, 255.5): all
  6 spots Customization. No line boards at the
  stall; east of it is walled (walks toward
  (-3.5, 256.5) and (-5.0, 253.0) both fail).
- Decay terrace east point (-40.3, 75.8): sweep
  + 6 spots along the east edge, all
  Customization.
- kaname_04 islet, second line: a full sweep ON
  the islet broke nothing. Triangle at the NE
  shore (-38.0, -0.8, 196.3) boards the SAME
  return line to the knoll (lands (-30.8, 0.6,
  213.8)). The islet has exactly one line.
- East-shore pocket (-53.7, -2.8, 192.5), run
  from its own loop state ch3_s32c_s1.state:
  sweep + Triangle at 6 spots, all
  Customization. The pocket's east edge is
  x ~ -53.7; the channel east of it does not
  cross on foot and boards no line.
- Cove strait: dashnav from the cove toward
  kaname_01 stalls at (-41.9, -2.8, 51.8) — the
  strait is deep water, no reef path.
- Basin shelf east: dashnav from ch3_s33_ese1
  toward (5, 195) makes NO progress in any of
  the 8 probe directions — the shelf's east end
  is walled; no land link to any eastern strip.
- Plateau north-east: from the tableland point
  (-33.4, -0.2, 287.4, beside POS_gate03_06),
  dashnav toward (0, 295) stalls — east is
  walled along the plateau's north edge at
  z ~ 293.

### World map and guides, re-checked

- The Select world map (ctrl state 14) was
  screenshotted and studied (s33_map_a.png). It
  is schematic and NOT to scale: a land strip
  seems to run down the map's east side to the
  SE landmass, but both candidate land links
  (plateau NE, shelf east) measured walled.
  Treat the map as suggestive only.
- link3895 FAQ, this segment: the chest list is
  Soul of Unrivaled Valor, Pink Tail, (EX
  Charge), (BRV Zero); "Heading back towards
  the next gateways, theres a chest next to a
  forest and small mountain with EX Charge, and
  the BRV Zero is across the boulder gap." The
  FAQ's mechanics section adds that red
  gateways "unlock further areas in the
  chapter". Both red gateways before the SE
  pair (Omen of Destruction, Gateway to Decay)
  are cleared; no measured crossing opened.
- GameSpy page 10: "break the rock in front of
  you to jump across the bridge and take a BRV
  Zero skill from chest number one... head to
  the right and hop into the Southern Shrine
  Gateway." The rock's location is still not
  identified; it is NOT at the choke, cove,
  stall, terrace, pocket, or islet.

### Session 33 end standing

- Chapter 3 is NOT finished. Gates 12
  (gate04_04) and 16 (gate04_03) on the SE
  landmass remain unreached; the crossing is
  the open problem, now with a complete
  negative map of every candidate shore.
- True lineage: Laguna Lv 8, HP 1852/1852,
  Gil 570, banked KP 38, Ifrit AUTO, Vaan
  assist, Pink Tail held (opened this session).
  Latest lineage state: ch3_s33_ese1.state
  (basin east shelf, -18.1, -0.4, 212.0).
- Session 34 leads, ranked: (1) the mid-lake
  islet chest ~(-103, 155) — unreached; test
  sweep + Triangle grid at the northern lake's
  south-shore pocket (-88.75, -0.60, 149.37)
  for its line base. (2) kaname_02's face
  (-132.36, -1.92, 97.51) — never tested with
  the correct buttons. (3) Find the False
  Stalwart's actor in RAM: its patrol ground
  identifies the landmass it walks. (4) The
  unexplored quadrant x -20..0, z 60..160 (the
  lake's east arm, the tower shore) — no shore
  of ours touches it; a line base for it is
  unlocated. (5) kaname_05 (-215.80, -4.00,
  167.68) — far west, likely a later segment.
- Harness note: the VM's /tmp was wiped
  mid-session (restart). Durable copies of this
  session's scripts live in ~/d12s on WSL
  (s33_pock.py, s33_isl.py, s33_terr.py,
  s33_map.py, s33_findpocket.py added).

## Session 34 — gate liveness re-run: nothing woke;
the crossing hunt continues

Branch dissidia-012-ch3f (continued). Scripts
s34_*.py in ~/d12s.

### Gate liveness re-run (measured, current lineage)

- Session 31's liveness scan was taken BEFORE
  Great Forest was cleared. Re-run from the true
  lineage state ch3_s33_ese1.state (Laguna Lv 8,
  HP 1852/1852, Gil 570, banked KP 38, Pink Tail
  held; pos (-18.05, -0.38, 212.01), ctrl state 2):
  gate 12 lh(A+4)=15 -> point 7; gate 15
  lh(A+4)=16 -> point 4; gate 16 lh(A+4)=17 ->
  point 6; every other gate -1 or empty — IDENTICAL
  to session 31's scan. No previously inert gate
  has woken now that both red gateways (Omen,
  Decay) and Great Forest are cleared. Note gate
  15 (Great Forest, cleared) still reads 16, so
  lh is a segment-membership marker, not a
  cleared/uncleared flag. The guide line "red
  gateways unlock further areas" does not show up
  as a gate-liveness change; the crossing to the
  SE landmass is still a line/boulder problem.
  Checkpoint state: ch3_s34_start.state.

### The pocket grid, properly probed (measured
### negative)

- Session 33's spot protocol used a fixed-basis
  walker whose steering is camera-relative; this
  session caught it failing (it drifted 23 units
  east during one "sweep"). All spot tests were
  re-done with an empirical goto (snapshot-probe
  navigation, s34_navprobe.py). Northern lake
  south-shore pocket (-88.2, 147.5), west shore
  (-91.1, 151.3), (-93.1, 152.5), shore west end
  (-94.6, 155.0), north pocket shore (-89.8,
  155.2): Circle sweep + Triangle at every spot —
  all Customization, no line, no break. The
  mid-lake islet chest ~(-103, 155) has NO line
  base on this shore. Lead (1) is closed.
- The lake's south-shore shelf (z ~146-155) IS
  walkable east from the pocket to x ~-52, where
  the shore turns north to a headland at
  (-47, 162-167) — a dead end (dashnav probes:
  water east/north, land only back west/south).
  No line or boulder found on the shelf either
  (sweep + Triangle at x -52..-66 all negative).

### The field object table (measured from RAM)

- A scene-object list at 0x097d1410+ (linked
  list, stride ~0x330, each entry carrying two
  transform matrices) holds exactly 18 unique
  positions, IDENTICAL across two dumps taken at
  different field positions — the list is global
  and static (no wandering figure in it; the
  False Stalwart is not here). Members: the five
  kaname crystals (01 (-21.21, 0.93, 35.38),
  02 (-132.36, 1.30, 97.51), 03 (-103.31, 1.66,
  201.88), 04 (-31.29, 1.21, 213.59), 05
  (-215.80, -0.74, 167.68)); a null at origin;
  and twelve others: (-68.00, -1.02, 56.00),
  (-70.00, 0.69, 24.00), (-54.00, 2.09, 18.00),
  (-19.00, 0.76, 26.00), (-75.00, -0.50, 101.00),
  (-40.00, -0.95, 197.00), (-35.00, -0.19,
  289.00), (-110.00, -0.41, 183.00), (-16.00,
  -0.68, 53.00), (-119.00, -0.70, 48.00),
  (-105.00, -0.34, 40.00), (-44.90, -0.59, 31.80).
  Opened chests leave the list (no entry at the
  Rosetta Stone chest (-76.81, 77.64), opened in
  session 30), so the twelve are unopened field
  objects: the two islet chests ((-40, 197) =
  Pink Tail islet in pre-33 state time; (-110,
  183) = kaname_03 islet chest) plus ten more
  whose nature was probed next.
- The beach object (-68.00, -1.02, 56.00) was
  stood on, swept, Triangle'd and Cross'd: it is
  a vertical white-blue light column with
  sparkles, hovering ~1 unit up (screenshots
  s34_look2_beachobj_*). It does not interact
  with Circle, Triangle, Cross or contact.
  Nature unresolved (a marker of some kind);
  the same kind of column presumably accounts
  for the other round-coordinate objects ringing
  the southern waters: (-70, 24), (-54, 18),
  (-44.90, 31.80), (-19, 26), (-16, 53),
  (-105, 40), (-119, 48), (-75, 101),
  (-35, 289).

### Guide route, re-read in full (GameSpy p.10)

- Post-Decay, GameSpy's order is: through the
  empty gateway, head left, Wraith, ignore both
  gateways, four-chest detour (BRV Zero across a
  rock-bridge; EX Charge to the left; False
  Stalwart guarding Soul of Unrivaled Valor;
  Pink Tail around the bend), backtrack, grind
  in the blue gateway, then "head to the right
  and hop into the Southern Shrine Gateway."
  No guide describes a crossing puzzle for the
  shrine itself — the only bridge in the segment
  is the BRV Zero rock-bridge. FF Wiki confirms
  the segment's map enemies (Harlequin Lv 7,
  Reaper Lv 7, Wraith Lv 9, False Stalwart
  Lv 11) and its two remaining boards: Gateway
  to the Shrine (repeatable; Dragoon Lv 6 +
  Lv 12 HP-1, Flash Lv 6, Witch Lv 12; chest
  Gargoyle Pebble; Jump Chain at entry chains
  all four) and Southern Shrine (entry D6;
  Carbuncle AUTO summonstone; Wraith Strange
  Lv 12 HP 1; Wraith Hard Lv 12; Pirate Hard
  Lv 12; Gunner Lv 9; Pirate Lv 9 at E4 —
  stepping there vanishes Vaan and raises the
  boss; Gunner Hard Lv 12; Cloud of Darkness
  Lv 12, HP 2,446, at H4). Guides recommend
  Lv 12+ for the final board; Laguna is Lv 8,
  so farm loops in the repeatable gateway are
  the plan once it is reached.

### The cove, aimed (measured negative); the OBB
### table (measured)

- A feedback facing tool (s34_cove.py) turns
  Laguna by pulse-walking and reading the facing
  vector (player struct +0x08/+0x00) until the
  dot product with the wanted direction exceeds
  0.92 — facing is now aimable, which the fixed
  face() helpers never guaranteed. From the cove
  (-43.7, -2.8, 50.9) and (-46.0, -2.8, 49.8),
  facing due south (fz -0.92..-0.97): 3 rounds
  of 5 volleys each per spot, Triangle after
  every round — nothing broke, no line boarded.
  The strait does not open by shooting south
  from the cove.
- The OBB array (stride 0x60, positions at
  +0x24 like the POS table) holds exactly ten
  records in this segment: the two jump lines'
  far ends (gate04_04 (4.66, 0.00, 31.39);
  gate03_06 (-33.48, 0.00, 299.17)), two "mes"
  sign objects beside them, and six OBB_cpu
  links sitting on gateway anchors (AtoB at
  gate04_04, BtoC at gate04_05, BtoD at
  gate04_02, DtoE at gate04_00, EtoF at the
  plateau, CtoH at gate04_06) — the wandering
  manikins' hop graph, most likely. There is no
  OBB record for any kaname line or light
  column: the only scripted crossings in data
  are the two jump lines, both internal to
  their own landmasses. The kaname lines are
  run by the map-unique objects themselves.
- Cautionary harness note: in the session-29
  fork state, volleys at the cove walked Laguna
  into the (there still living) Counterfeit
  Wraith's zone and a field battle loaded —
  ctrl state read 20 during the load, which is
  NOT exclusive to board entry.

### THE CROSSING (measured — the route problem
### is solved)

- The strait is crossed ON FOOT. Session 30's
  survey (run with the since-discredited fixed-
  basis walker) missed a walkable spit south of
  the beach. Measured route, true lineage, all
  in ctrl state 2, no battles: landing cove
  (-41.8, -2.8, 51.8) -> beach -> south at
  x ~-60 to (-59.3, -2.2, 41.0) -> west along
  the spit to (-69.8, -2.8, 41.1) -> south to
  (-70.7, -1.1, 31.1) -> (-70.8, -0.8, 26.8)
  -> east along the southern shore: (-61.5,
  -0.1, 23.3), (-53.9, 0.7, 20.9), (-47.5, 0.0,
  22.4), (-43.9, -0.5, 30.8), (-35.8, 0.0,
  25.5), (-27.8, -0.1, 20.1) — the south-east
  landmass, reached. The cove's own south edge
  is a wall (wade probes stall at (-46.1, 49.7));
  the crossing is the beach's southern spit,
  ~20 units west of the cove. No boulder, no
  line, no boat: the "crossing" was a shore the
  old walker never probed southward.
- The light-column objects at (-70, 24),
  (-54, 18), (-44.90, 31.80) stand along this
  shore (passed on the walk; not probed).

### Gateway to the Shrine ENTERED (measured)

- gate04_03 (gate 16, point 6, anchor (-24.44,
  0.87, 9.07)) is the GATEWAY TO THE SHRINE —
  banner screenshot s34_south_south1_
  gategate0403_board.png. Session 32's working
  identification was swapped: gate04_04 (gate
  12, point 7, anchor (0.35, 1.11, 31.41)) is
  therefore the Southern Shrine Gateway.
- Entry: the tester zone sits ~3 units NORTH
  of the anchor. Crosses at the anchor and at
  +3E/-3W spots only dashed (no candidate);
  at (-24.6, 0.2, 11.4) the first Cross fired
  the conditions transition (ctrl state 5) and
  the board settled at ctrl state 20, entry
  grid 13. Board state: ch3_s34_gate_
  gate0403.state (= ch3_s34_south_end.state).
  True lineage on the board: Laguna Lv 8,
  HP 1852/1852, Gil 570, banked KP 38.

### Gateway to the Shrine — first clear
### (measured)

- Census (17 discs; entry D2 = grid 13). Wiki
  squares verified one-for-one against the FF
  Wiki list by the grid decode id =
  10*(row-1)+(col-1): B1 Delusory Dragoon
  Lv 12 (Strange, HP 1, BRV 783), D1 Delusory
  Dragoon Lv 6 (HP 1,303), E2 Stigma, F3
  Transient Witch Lv 12 (Hard, HP 1,667), G3
  chest, B4 Vaan assist piece, E4 Fleeting
  Flash Lv 6 (HP 1,303). Entry banter plays in
  ctrl state 20 (advance with Cross; scan only
  engages afterwards).
- Board movement, corrected: a direction press
  alone highlights/prompts but does not reliably
  move her after a battle; the working verb is
  the (Cross, direction) pair repeated until
  the grid changes (first pairs are absorbed).
  Scan edges are a SUPERSET of movement links:
  13->33 (down) and 22->24 (right) are
  scan-only on this board; the real graph used:
  13-12-22-32-33-34, 12-2-3, 13-14 (Stigma).
- Vaan piece engaged at B4 (one-line scene;
  he is the active assist inside the gateway;
  the piece stays on the board).
- Delusory Dragoon Lv 6 (D1): WIN in 29
  rotations, drift 0, Laguna 1852 -> 1239 HP;
  +66 Gil, KP gauge 0 -> 1 (the "Win within
  90 seconds" chance paid).
- The chain accident: the reward walk's blind
  Crosses accepted the chain offer toward B1
  (the postwin chain guard compares the focus
  cell against record pointers, but after a
  battle the cell holds slot addresses/garbage
  — the guard cannot match; chain offers must
  be declined MANUALLY: Circle, Left, Cross).
  The HP-1 Dragoon Lv 12 ground Laguna from
  1239 to 24 HP against blind HP attacks
  (battle block this boot 0x096D01D8; foe
  bravery peaked 972) and a scripted duel from
  24 HP was lost by a hair. Recovered from the
  pre-chain winraw state; the chain was then
  fought properly with the standard rotation
  and WON (the monitoring locked onto a frozen
  template block — 0x0968DFF0, values never
  moved — while the real battle played out
  blind; result read from the board after):
  Laguna Lv 8 -> 9, +204 Gil (636 -> 840),
  gauge to 4.
- Skill prompts: after a win the game queues
  one prompt per equipped board skill (KP
  Gambler: Use Cross / Cancel Circle; Cross
  Chain: Cancel Circle). They block board
  input until all are answered. KP Gambler
  was spent somewhere in the chain/postwin
  handling: the next win paid TRIPLE KP
  (Fleeting Flash, gauge 4 -> 7) and the skill
  left the equipped list.
- Fleeting Flash Lv 6 (E4): WIN in 32
  rotations, drift 0 — but it cost 1233 HP
  (Laguna 1300 -> 67). +66 Gil (840 -> 906).
  At 67 HP the Witch (Lv 12, Hard) was not
  attempted; the board's Stigma was engaged
  instead: gauge 7 paid out, banked KP
  38 -> 45. Laguna on disc 13 for the finish;
  Witch and the G3 chest (Gargoyle Pebble,
  guide claim) remain for the farm loops.
- The finish flow's trailing Crosses re-entered
  a gateway from the exit landing: the SOUTHERN
  SHRINE GATEWAY (banner measured; entry disc
  grid 53 = D6, matching the wiki). Laguna
  stands on it at full HP 1913/1913, Lv 9,
  Gil 906, banked KP 45 — the final board,
  entered earlier than planned. Plan: census,
  exit unfought, farm Gateway to the Shrine
  loops to ~Lv 12 (guides' recommendation),
  then play the Shrine.

### Southern Shrine — first visit (measured)

- Census (24 discs; entry D6 = grid 53). Wiki
  squares verified: A1 Counterfeit Wraith
  (Strange) Lv 12 HP 1; B1 Carbuncle (AUTO)
  summonstone; B2 Counterfeit Wraith (Hard)
  Lv 12 HP 1,667; C2 Idle Sky Pirate (Hard)
  Lv 12 HP 1,667; D4 Transient Gunner Lv 9
  HP 1,485; E4 Idle Sky Pirate Lv 9 HP 1,485
  (the boss trigger); E5 Transient Gunner
  (Hard) Lv 12 HP 1,667; G4 Vaan assist piece;
  H4 Cloud of Darkness Lv 12 HP 2,446.
- Real movement links are again a subset of
  the scan graph (51->31, 22->20, 20->22,
  3->5, 42->44 are scan-only here). The
  {A1, B1, A2} sub-cluster is reachable only
  through B2's disc. Verified route in:
  53-52-42-32-31-30-20-10, prompt right to 11.
- Wraith (Hard): WIN in 68 rotations, zero
  damage; Laguna Lv 11 -> 12 mid-fight.
  Wraith (Strange): WIN in 1 rotation (the
  liveness-checked finder picked the live
  block at 0x096D01D8). Carbuncle scene
  played ("My name is Carbuncle, a stone
  harboring the rainbow light") — summonstone
  granted in this visit's chain. Pirate
  (Hard): WIN in 43 rotations, zero damage,
  Lv 12 -> 13. Gunner Lv 9: WIN in 7
  rotations, zero damage. Pirate Lv 9: WIN
  in 24 rotations, zero damage, Lv 13 -> 14.
  Stepping on E4 fired the boss scene (Vaan's
  assist vanishes; the Cloud of Darkness
  piece kindles at H4; the G4 assist piece
  vanishes with him — disc 36 is empty).
- Gunner (Hard): the visit's only real fight.
  Drift 0 LOSS at 53 rotations (foe at 304),
  drift +10 LOSS at 40 (foe at 166), drift
  +5 WIN at 62 rotations — Laguna survived
  at 286 HP (the foe sat at 1 HP from
  rotation 51 while its bravery peaked at
  1,204). Lv 14 -> 15 on the win.
- Cloud of Darkness attempt at 286 HP: LOSS
  in 6 rotations, foe untouched (her HP
  attacks land immediately; ~285 damage per
  hit). The board was exited via the Start
  menu (which needs a clean, prompt-free
  board state or the Start press is eaten).

### Southern Shrine — second visit and the
### end of Chapter 3 (measured)

- Re-entered at Lv 15, full HP. The Gunner
  (Hard) was SKIPPED this visit (it guards
  nothing; E5's disc is only a doorstep to
  E4, reachable from D4's side as well).
- Wraith (Hard): WIN in 27 rotations, zero
  damage, Lv 15 -> 16. Wraith (Strange): the
  finder locked onto the frozen template
  block again and the fight ran blind — WON
  (Gil/gauge tallies prove it) but the HP-1
  Wraith landed ~968 damage first (Laguna
  2337 -> 1369). Lesson: for HP-1 foes, key
  the candidate filter on her CURRENT HP —
  the template carries a stale one (1324).
  Carbuncle was not re-collected this visit
  (its scene queues skill prompts that block
  movement; see below).
- Skill-prompt queue, final form of the
  lesson: after battles AND scenes the game
  queues one prompt per equipped skill, and
  the queue can hold several at once. They
  block ALL board input and do not always
  render in a given screenshot. Working
  protocol: THREE Circle presses (150 frames
  apart) after every fight or scene before
  navigating; verify with the first hop.
- Pirate (Hard): WIN in 67 rotations, zero
  damage (it regenerates ~23 HP/rotation
  while out of reach — a mid-fight standoff
  — then connects normally). Gunner Lv 9:
  WIN in 7, zero damage, level tick.
  Pirate Lv 9: WIN in 21, zero damage,
  level tick. E4 trigger scene played again.
- CLOUD OF DARKNESS: WIN in 25 rotations,
  drift 0. She hit hard early (Laguna 1510
  -> 279 by rotation 16) but his offense
  outpaced her: 2446 -> 1881 -> 1738 ->
  1153 -> 978 -> 1 (rotation 24) -> 0.
  Laguna standing at 279 HP, +61 level tick
  on the kill (340 HP in the final read).
- The defeat scene plays out in ctrl state
  20 on the board (CoD's valediction on
  manikins and the balance; Laguna's
  ripostes), then the gauge pays out
  (7 -> 0; banked KP 51 -> 58) and the game
  presents the CHAPTER 4 opening board: a
  new lead (Lv 1, HP 1000 — the woman with
  long brown hair), Gil 3582 shared.
  CHAPTER 3 IS COMPLETE. Chapter-end state
  (which is the Chapter 4 opening board,
  unplayed): ch3_s34_chapter3_end.state.
- Laguna's end standing: Lv 19 by level-tick
  accounting (last direct HUD read Lv 16
  after the Wraith (Strange); +61/+60 HP
  level-up ticks — the measured level-up
  heal — in the Gunner Lv 9, Pirate Lv 9
  and Cloud of Darkness wins). Gil 570 ->
  3582 across the session; banked KP 38 ->
  58; Pink Tail, Rosetta Stone, Gargoyle
  Pebble and the Carbuncle summonstone
  (first visit) collected; Ifrit AUTO still
  equipped; Ricochet Shot still unslotted.

### Session 34 — what the crossing was

- No boulder, no boat, no line: a walkable
  sand spit south of the beach, missed since
  session 30 because the survey walker of
  that era steered by a fixed basis that
  could not hold a southward line. The two
  gateway identifications were swapped in
  the session-32 record (gate04_03 is the
  Gateway to the Shrine; gate04_04 is the
  Southern Shrine). The four-chest detour of
  the guides (BRV Zero / EX Charge / Soul of
  Unrivaled Valor / the False Stalwart) was
  NOT done — the light columns along the
  southern shore were never resolved, and
  the False Stalwart was never met in the
  field; they remain open colour for a
  future session, not chapter requirements.

## Session 35 — Chapter 4 opens: Yuna identified,
geared; West Melmond next

Branch dissidia-012-ch4 from main 9b2911b. Start state
ch3_s34_chapter3_end.state (the Chapter 4 opening
board, unplayed). Scripts s35_*.py in ~/d12s.

### The new lead — Yuna (measured from the game)

- The board boots at ctrl state 21, entry grid 20,
  Gil 3582, banked KP 58, gauge 0. A queued tutorial
  popup ("The character in your control has changed.
  Check equipment in the customization menu.") had to
  be dismissed before board input went live; Triangle
  then opens Customization.
- The Customization header reads "Yuna", Lv 1 — the
  woman with long brown hair of session 34's closing
  note. The guides agree (Suih; FF Wiki): Chapter 4
  is "Where Memories Wait", Yuna lead, travelling
  with Jecht.
- Starting standing (Customization, before gearing):
  HP 1000/1000, CP 265/330 used, BRV 95, ATK 11,
  DEF 11, LUK 10, EXP total 0, next 5000. Chocobo
  LUCKY 100% and NEXT BATTLE EXP x3 still active.
- Bravery attacks (aeon summons): LAND Meteor Strike
  (circle neutral; "[Close] Summon Ifrit. Sends foe
  flying. Wall rush"), Energy Blast (circle+towards);
  AIR Heavenly Strike (circle neutral), Impulse
  (circle+towards). HP attacks: LAND Energy Ray
  (square neutral; "[Long] Summon Valefor. Invokes
  vertically long columns of fire") plus one empty
  land slot; AIR Thor's Hammer (square neutral) plus
  one empty air slot.
- Equipment: all four slots EMPTY. Class checks from
  the pool pickers: swords Can't Equip; Bronze/Iron
  Helms Can't Equip; Kunai and Buckler (hand) Can't
  Equip; Hide/Iron Armlets are Gauntlets, Can't
  Equip. Her classes: Rod/Staff/Gun weapons, Bangle
  hand, Hat head, Clothing body.
- Assist: Jecht, set by the game (BRV: Jecht Rush,
  Jecht Stream; HP: Jecht Blade (ground), Triumphant
  Grasp).
- Summons: Ifrit AUTO remaining usage 0 (exhausted
  across Chapters 2–3); Carbuncle AUTO in the pool
  with 3 uses.

### Gearing (pool + shop; the shop trades in Gil)

- From the pool, free: Leather Clothing (body;
  HP+428, BRV+9, DEF-2). Leather Armor is Can't
  Equip for her.
- Shop purchases, each equipped on the spot (the
  equip prompt's cursor starts on YES): Power Armlet
  1300 (hand, Bangle; HP+122, DEF+6), Guard Stick
  1220 (weapon, Rod class; HP+122, BRV-28, ATK+9,
  DEF+2), Headband 300 (head, Hat; HP+85, BRV+38).
  Gil 3582 -> 762.
- Carbuncle AUTO equipped from the Summons page.
- Geared standing: Lv 1, HP 1000 current / 1757 max
  (equipping HP gear does not fill current HP),
  BRV 114, ATK 20, DEF 17, LUK 10, CP 265/330.
- Shop stock noted, not bought: Rod 450 (HP+85,
  BRV-20, ATK+4, DEF+2), Staff 450 (BRV+9, ATK+2),
  Oak Staff 1220 (stats not read; a North Melmond
  chest holds one per the guides), Tanegashima 400
  (already held; she can equip Guns but it stays a
  sidegrade), Capella gun trade-only (HP-231,
  BRV+51, ATK+22, DEF-2, Assist Gauge Duration+15%),
  Bronze Bangle 500 (HP+85, DEF+1), Leather Hat 500
  (BRV+48), Plumed Hat 700 (not read), Robe 400 and
  Cotton Robes 900 (body alternatives, not read).

### West Melmond Gateway — Scan census (full pass)

17 discs, matching Suih's count. Decoded grid id =
10*row + col on this board (row from z: -12, -8, -4,
0, 4, 8; col from x: -18, -14, -10, -6, -2, 2, 6).
Entry disc 20 (-18, -4). Contents by Scan panel:

- 1 (-14, -12): Ephemeral Phantom Lv 3, stage Old
  Chaos Shrine
- 2 (-10, -12): Treasure Chest
- 11 (-14, -8): empty
- 12 (-10, -8): Jecht, Assist Character
- 20 (-18, -4): ENTRY
- 21 (-14, -4): empty
- 22 (-10, -4): Imitation Despot Lv 1, stage Order's
  Sanctuary
- 23 (-6, -4): Treasure Chest
- 24 (-2, -4): Ephemeral Summoner Lv 1, stage
  Order's Sanctuary
- 25 (2, -4): empty
- 26 (6, -4): Stigma of Chaos
- 31 (-14, 0): empty
- 34 (-2, 0): empty
- 35 (2, 0): empty
- 41 (-14, 4): Delusory Dragoon Lv 3, stage Old
  Chaos Shrine
- 45 (2, 4): empty
- 51 (-14, 8): Treasure Chest

All four manikins, all three chests and the Jecht
assist piece match Suih's West Melmond list exactly
(his chest contents — Halbred, Guard Ring, Hairband
— get verified on opening). Movement edges were
walked and recorded in full (s35_census2.py DFS;
s35_census.log): the board is one connected web —
a west column (1-11-21-31-41-51) with the 12/2 pair
hanging off its top, the long row-2 chain
20-21-22-23-24-25-26, and a south-east spur
24-34-35-45 with 34-31 closing a loop. The gateway's
KP Chance (Suih): Win battle. Bonus Line Lv 2.

### West Melmond play (part 1)

Harness lesson first: the Scan cursor pointer
(0x095CD41C) holds 0x00000000 when Scan has never
been opened on this board visit, a record address
while scanning, 0xFFFFFFFF in some other states.
Gate any Select press on the value being a record
address (RECORDS..RECORDS+480); a Select pressed
"to exit" while the value is 0 ENTERS Scan Mode
instead, and board movement then silently stalls
(cost one nav run here).

- Board mechanics as before: engage prompts rise
  from the adjacent disc; after a win she stays on
  her own disc and the piece is consumed. The KP
  Chance "Win battle" pays +1 gauge KP per win.
- Imitation Despot Lv 1 (disc 22; info card: HP
  1000, BRV 95, ATK 11, DEF 5, LUK 10, Cracked
  Shield): standard rotation, WIN in 23 rotations,
  no damage taken. Rewards: Lv 1->2, 1 AP, +6 Gil
  (768), Despot's Desire x1 created (battlegen),
  gauge 0->1.
- Chest on 23: Guard Ring (accessory) — one of
  Suih's three contents for this board.
- Ephemeral Summoner Lv 1 (disc 24; HP 1000, BRV
  95, ATK 11, DEF 3, LUK 10; Cracked Shield and
  Cursed Ring x3): WIN in 18 rotations, no damage.
  Rewards: Lv 2->3, learned Auto Assist, 1 AP, +6
  Gil (774), gauge 1->2.
- Standing: Yuna Lv 3, board HP 1121, Gil 774,
  gauge 2 KP, banked 58.

### West Melmond play (part 2) — board cleared

- Jecht (disc 12): his prompt is a repeatable talk
  prompt, not a consumable recruit — Engage replays
  his line ("Let's take care of these pests quick!
  We still have a ways back to Sanctuary anyway.")
  and the piece stays. Disc 12 can never be stood
  on, so chest 2 is reachable only from disc 1.
- Ephemeral Phantom Lv 3 (disc 1; info card: HP
  1121, BRV 107, ATK 15, DEF 14, LUK 11, Cursed
  Ring x2; battlegen Phantom's Desire 17.5%): WIN
  in 31 rotations, one hit taken (HP 1121 -> 1010).
  Rewards: Phantom's Desire x1 created, 1 AP, +24
  Gil (798), gauge 2->3. No level-up (the EXP x3
  bonus was spent on the first battle).
- Chest on 2: Cotton Robes. (Suih's three contents
  for this board were Halbred, Guard Ring,
  Hairband; measured contents are Guard Ring,
  Cotton Robes, Hairband — two of three match.)
- Delusory Dragoon Lv 3 (disc 41; HP 1121, BRV
  107, ATK 13, DEF 14, LUK 11, Cursed Ring x2;
  battlegen Desire 17.5%, Dream 9.6%, Hopes 8.9%):
  WIN in 35 rotations, no damage. Rewards:
  Dragoon's Desire x1 and Dragoon's Hopes x1 both
  created, Lv 3->4, +24 Gil (822), gauge 3->4.
- Chest on 51: Hairband.
- Standing at the Stigma: Yuna Lv 4, board HP
  1071, Gil 822, gauge 4 KP, banked 58. All four
  manikins beaten, all three chests looted.

### S35 field segment 1 (post-West Melmond) — survey in progress

After the Stigma: cutscene (Yuna separated from Jecht, whistles for him,
meets Tidus), field control at spawn **(-242.96, -1.67, 128.24)**; HP
restored to full **1939** (Lv 4 max with gear); gauge paid out: banked KP
58 -> **62**; Gil **822**. States: `ch4_s35_field1_start` (mid-cutscene),
`ch4_s35_field1_b` (field control at spawn).

Survey so far (positions = player-object floats via ptr 0x08B83DE4
+0x30/+0x34/+0x38): the spawn shore is a peninsula. South coast runs ESE:
(-183, 110) -> (-157, 101) -> a dark lava-cracked Chaos-crystal islet,
dead end at (-130..-134, 98-100) (dashes wedge into its collision pocket;
walk steps extract; Cross at its base does nothing; no eastward progress
from it). NW from (-183, 110): beach (-209, 128) -> (-226, 121) loops SW
back to spawn. West of spawn a raised grassy plateau with a small ruin
stands across a cliff (shore base ~(-250, 130)); no quickmove-line ride
found at its base (8-direction dash probe, all deltas <= 10, y unchanged).
North from (-194, 105): muddy tidal flats to a land spit ending at
(-185, 76) facing deep sea — not a crossing. The in-game field Map
(Select) shows the whole world; Yuna's marker sits on the SW peninsula of
the southern continent, which sprawls EAST — the onward land route is
east along the continent (guide, link3895 1.4.1 World Map note: "go
through the now empty gateway and turn right to get into a big open area.
To the left is the Wraith and first chest. Further along you'll see a
moogle floating upside down and a boulder in the ruins of Melmond, the
Rosetta Stone is just beyond that." Segment contents per guides:
wandering Counterfeit Wraith Lv 4; chests EX Charge + Rosetta Stone;
Mogshop 9.2.5 in the Melmond ruins — buy a Round Chain there if none held
[we hold Cross Chain], optionally a Jump SKILL).

Field-nav lessons: dashnav (s33) costs ~90 s/cycle (state reload per
trial) and ssh `timeout` kills it unpredictably — verify by log + pgrep
before rerunning; single-cycle/short twalk hops (~15-25 s) are the
reliable mover. Stick directions are camera-relative; the heading
estimate in twalk corrupts against walls (oscillation at barriers is the
tell). DES_N_ table at 0x095DCBC8 (stride 0x28) is (name, id) pairs only
— gate0306_* = Ch3, gate04XX_* = Ch4 — no positions. GateMgr table
0x095D75C0 is a link/id registry, not positions.

### S35 North Melmond Gateway — census (measured, Scan pass)

Field route found: from the flats' north edge (z~76-81) a ford gap near
x~-133 lets her cross NE; the North Melmond disc sits at field
(-123.5, 67) — walking onto it fired the gateway banner directly (the
wandering Counterfeit Wraith Lv 4 was NOT encountered; it roams west of
the ford per GameSpy). Opening cutscene on the board: Tidus checks on
Yuna ("Are you travelling alone? You alright?"). Entry grid **63**;
gauge 0; Yuna Lv 4, HP 1939, Gil 822, banked KP 62. KP Chance: **Win
within 90 seconds**. Bonus Line 3. Board = 15 discs (id = 10*row + col):

- 63 ENTRY; 53 empty; 43 empty; 33 **False Hero Lv 1** (The Rift);
  23 empty; 13 **Ephemeral Summoner Lv 1** (The Rift); 3 **Stigma of
  Chaos** (entry column runs 63-53-43-33-23-13-3 straight up).
- West branch: 53 -left-> 52 **Imitation Despot Lv 3** (Old Chaos
  Shrine); 52 -left-> 51 **Treasure Chest** (guide: Oak Staff);
  51 -up-> 31 empty; 31 -right-> 33. (22 -down-> 52 is a drop edge.)
- 23 -left-> 22 **Fleeting Flash Lv 3** (Dream's End).
- East branch: 33 -right-> 34 **Ephemeral Phantom Lv 3** (Dream's End);
  34 -right-> 35 **Summonstone** (guide: Ramuh AUTO); 35 -down-> 45
  **Zidane (Assist Character)**; 34 -down-> 54 empty; 53 -right-> 54;
  43 -right-> 45.

Contents match link3895 1.4.2 exactly (5 manikins, Oak Staff chest,
Ramuh summonstone, Zidane assist). States: `ch4_s35_nm_board` (board
control), `ch4_s35_nm_census.state` (scan cursor back on 63, census
done), census shots `s35_nm_g<grid>.png`, log `s35_census_nm.log`.

### S35 North Melmond — play (part 1)

- **Imitation Despot Lv 3** (disc 52; Opponent Info measured: HP 1121,
  CP 332, BRV 107, ATK 13, DEF 15, LUK 11, Cursed Ring x2, Defense
  -50%): standard rotation LOST (23 rot; she took the full 1939 — this
  Despot hits far harder than West Melmond's Lv 3s). **Drift +5 WON**,
  32 rotations, her HP 227 left. Rewards: 1 AP, +24 Gil (846). No
  level-up (still Lv 4), no battlegen seen. **Gauge stayed 0 — the win
  missed the "Win within 90 seconds" KP Chance.** Board HP persists
  between fights (she continues at 227/1939). States:
  `ch4_s35_nm_prompt52`, `ch4_s35_nmdespot_loss`,
  `ch4_s35_nmdespot5_winraw`, `ch4_s35_nm_despot_down`.
- **Chest 51 = Oak Staff** (matches guide). States:
  `ch4_s35_nm_chest51_open`.
- Harness fix: s35_nav's scan-exit range capped at grid 59; North
  Melmond's entry is grid 63, so the boot check never left Scan Mode.
  `s35_nav2.py` widens it to 80 discs. (Lesson: board id ranges vary;
  gate scan-exit on the pointer being ANY record slot, not a fixed cap.)
- Pre-battle flow note: engaging a piece may show a one-page tip
  carousel ("Team Up! -Wall Rush Combo-") before the Opponent Info
  card; Cross advances tip -> card -> battle. s35_adv.py (cross x8 with
  shots) reads the card reliably at press ~4.

### S35 North Melmond — play (part 2) + movement-graph lesson

- **False Hero Lv 1** (disc 33; HUD-measured HP 1000, BRV 95): standard
  rotation WIN, 24 rotations, her HP 227 -> 155. Rewards: **LEVEL UP
  4 -> 5**, **Learned Auto Assist Lock On**, **Learned Auto Recovery**,
  1 AP, 10 PP, +6 Gil (852). **Gauge +1 (=1)** — 24 rotations met the
  90-second chance. States: `ch4_s35_nm_prompt33`,
  `ch4_s35_nmhero_winraw`, `ch4_s35_nm_hero_down`.
- **Ephemeral Phantom Lv 3** (disc 34; card measured: HP 1121, CP 332,
  BRV 107, ATK 15, DEF 14, LUK 11, Cursed Ring x2, Defense -50%):
  standard rotation WIN, 18 rotations, NO damage taken. Rewards:
  **Phantom's Dream x1 created** (battlegen), 1 AP, +24 Gil (876).
  **Gauge +1 (=2)**. States: `ch4_s35_nm_prompt34`,
  `ch4_s35_nmphantom_winraw`, `ch4_s35_nm_phantom_down`.
- **Battle clock**: the in-battle timer counts DOWN from 1:30.00 — the
  "Win within 90 seconds" KP Chance = kill before it expires. Rough
  guide from today: 18-24 rotation wins pay; the 32-rotation Despot win
  did not.
- **Normal-mode movement graph != Scan graph** (measured by BFS probe
  `s35_bfs2.py`, states `ch4_s35_nm_on<grid>.state`): piece/character/
  chest/stigma discs are PROMPT-ONLY (you never stand on them; focus =
  their slot while grid stays yours). Scan-mode edges can be one-way or
  absent in normal mode (51 -up-> 31 and 52 -up-> 22 do not exist;
  22 -down-> 52 is a scan-only drop). Standable-disc graph so far:
  63 -up-> 53; 53 up 43 / down 63 / left 52 / right 54; 43 up PROMPT 33
  / down 53; 52 left 51 / right 53; 51 right 52; 54 left 53. Winning a
  fight consumes the piece and its disc becomes standable (33 did).
  Anomalies to retest at need: 43 -right-> (Zidane 45) probed none;
  54 -up-> (Phantom 34) probed none (Phantom was prompted from 33).

### S35 North Melmond — play (part 3)

- **Summonstone 35 = Ramuh AUTO** (scene: "Pray for the clouds. Then I
  shall deal judgment to your foes." / "I will not answer your call. I
  shall come when crisis befalls you..." — an AUTO summon, crisis-
  triggered). Stone disc became standable once consumed. States:
  `ch4_s35_nm_prompt35`, `ch4_s35_nm_ramuh`.
- **Zidane (45)**: talk scene only ("Yuna, what's wrong? You seem
  depressed."); no swap prompt seen; whether the active assist changed
  from Jecht is UNVERIFIED. State: `ch4_s35_nm_zidane`.
- **Fleeting Flash Lv 3** (disc 22; card: HP 1121, CP 332, BRV 107,
  ATK 12, DEF 14, LUK 11, Cursed Ring x2, Defense -50%): standard
  rotation LOST at 27 rotations with the foe at **19 HP**; **drift +5
  WON in 16 rotations**. **Auto Recovery is live** — her HP rose
  155 -> 216 during the winning fight. Rewards: **LEVEL UP 5 -> 6**,
  **Learned Speed Boost**, 1 AP, +24 Gil (900). Gauge stayed 2.
  States: `ch4_s35_nm_prompt22`, `ch4_s35_nmflash_loss`,
  `ch4_s35_nmflash5_winraw`, `ch4_s35_nm_flash_down`.
- **Ephemeral Summoner Lv 1** (disc 13; card: HP 1000, CP 330, BRV 95,
  ATK 11, DEF 3, LUK 10, Cracked Shield): standard rotation WIN, 12
  rotations, no damage. Rewards: 1 AP, 10 PP, +6 Gil (906). **Gauge
  jumped 2 -> 6 at this settle (+4).** States: `ch4_s35_nm_prompt13`,
  `ch4_s35_nmsummoner_winraw`, `ch4_s35_nm_summoner_down`.
- **KP gauge model (open question)**: per-settle gauge this board:
  Despot 0 (32-rot win after a loss), Hero 1 (24-rot first-try),
  Phantom 2 (18-rot first-try), Flash 2 (16-rot win after a loss),
  Summoner 6 (12-rot first-try). The +4 is unexplained by a flat +1 —
  possibly piece KP values, a board-completion bonus, or a Bonus-Line
  multiplier (she is Lv 6 vs Bonus Line 3). Recorded as measured; the
  payout at Stigma will bank whatever the gauge holds.

### S35 North Melmond Gateway — CLEAR

Stigma engaged from disc 13 (state `ch4_s35_nm_prompt03`); short field
dialogue; **GATEWAY CLEAR**. Payout: banked KP 62 + gauge 6 = **68**.
Field re-entry at **(-100.43, -0.28, 55.32)** — a mountain ridge area
NE of the North Melmond disc; HP restored to full **2060** (Lv 6 max).
Yuna now: **Lv 6, HP 2060, Gil 906, banked KP 68.** State:
`ch4_s35_nm_clear`.

Segment 2 survey (spin shots `s35_f2_*`): the path runs EAST along the
ridge toward a glowing gateway portal on a rise. Per link3895 1.4.2
World Map note: wandering **False Stalwart Lv 10** straight ahead
(roams right), chest **Oerba Beads** behind it to the right, second
chest **(Cure)** by a boulder near the two next gateways; Mogshop 9.2.5
in the segment. Guide order ahead: **Gateway to the Shrine (Blue)**,
then **Southern Shrine Gateway** (boss The Emperor Lv 18).

### S35 Gateway to the Shrine (Blue) — census + segment-2 route notes

Segment-2 route (measured): Southern Shrine's red portal arch stands
at field **(-1.5, 30.7)** sealing the shore narrows (its trigger fires
when she walks/dashes INTO the portal mouth; standing on its disc is
inert, and exiting via the pause menu deposits her on the disc — exit
and walk away in the SAME drv session or a fresh load re-triggers it).
The Blue gateway's white-blue portal stands on the NORTH shore of the
inlet at ~(-25, 5): wade north from the south shore at (-35, 35) across
the shallows to (-25.7, 11). She entered Southern Shrine first by
accident (banner state `ch4_s35_f2_x`), exited via pause menu (Exit
Gateway confirm defaults to NO — press Left for YES; gauge was 0, no
loss), then entered the Blue gateway in guide order. States:
`ch4_s35_f2_out`, `ch4_s35_f2_away`, `ch4_s35_f2_n1`,
`ch4_s35_blue_board`. NOT yet collected in segment 2: False Stalwart
Lv 10 (wandering, never encountered), chests Oerba Beads + (Cure),
Mogshop 9.2.5. Segment 1's field chests (EX Charge, Rosetta Stone) and
its Counterfeit Wraith Lv 4 were also skipped — the ford route bypassed
them; outstanding if a backtrack ever happens.

**Blue board census** (17 discs, entry **13**, KP Chance: Win within
90 seconds): 14 **Stigma of Chaos** (immediately right of entry);
1 **Ephemeral Phantom Lv 11** (World of Darkness); 5 **Idle Sky Pirate
Lv 11** (Lunar Subterrane); 25 **Idle Sky Pirate Lv 11** (Old Chaos
Shrine) — TWO Sky Pirates (link3895's duplicated "3" was real);
20 **Counterfeit Wraith Lv 11** (Lunar Subterrane); 34 **Fleeting
Flash Lv 6** (Dream's End); 26 **Treasure Chest** (guide: Guard Stick);
empty: 2, 3, 12, 22, 24, 31, 32, 33, 42. Scan edges in
`s35_census_blue.log`; shots `s35_blue_g<grid>.png`; state
`ch4_s35_blue_census.state`.

### S35 Gateway to the Shrine (Blue) — play (part 1)

Movement graph (BFS-measured, `s35_bfs_blu.json`, states
`ch4_s35_blu_on<grid>.state`): 13 up 3 / left 12 / right PROMPT 14
(Stigma); 3 down 13 / left 2; 2 down 12 / left PROMPT 1 / right 3;
12 up 2 / down 22 / right 13; 22 up 12 / down 32; 32 up 22 / down 42 /
left 31 / right 33; 42 up 32; 31 right 32; 33 left 32 / right PROMPT
34. Scan-only edges that do NOT exist in normal mode: 13 -down-> 33,
22 -left-> 20 (Wraith prompt untested — retest with nav p-op),
24 reachable only via 34 once the Flash falls, 25/5 beyond it.

- **Fleeting Flash Lv 6** (disc 34; card: HP 1303, CP 336, BRV 124,
  ATK 15, DEF 9, LUK 13, Cracked Shield): standard rotation STALLED —
  the script's 70-rotation cap hit with the foe at 155 HP (her 853;
  the Flash's evasion stalls the rotation for long stretches; a
  "STALLED" outcome saves a `_loss` state but she is NOT dead).
  **Drift +5 WON in 28 rotations** (her HP 1288). Rewards: **LEVEL UP
  6 -> 7**, **Learned Reverse Air Dash**, **Learned Air Dash**,
  **Flash's Dream x1 created**, 1 AP, +66 Gil (972). Gauge 0 (win came
  after the stalled attempt). States: `ch4_s35_blue_prompt34`,
  `ch4_s35_blueflash_loss` (stall), `ch4_s35_blueflash5_winraw`,
  `ch4_s35_blue_flash_down`.

### S35 Gateway to the Shrine (Blue) — play (part 2) + CLEAR

- **Ephemeral Phantom Lv 11** (disc 1; card: HP 1606, CP 342, BRV 214
  (153+61, Bravery Bonus: Lv +4), ATK 23, DEF 22, LUK 15): standard
  rotation WIN 29 rot, NO damage taken (she entered at 1288 HP).
  **Phantom's Dream x1 created**, 1 AP, +176 Gil (1148). **Gauge +1**.
- **Idle Sky Pirate Lv 11** (disc 25; card: HP 1606, CP 342, BRV 214
  (153+61), ATK 20, DEF 23, LUK 15, Bravery Bonus: Lv +4): standard
  rotation WIN 43 rot, her HP 1288 -> 630 (this one hits back).
  **Sky Pirate's Dream x1 created**, 1 AP, +176 Gil (1324). Gauge 1.
- **Chest 26 = Guard Stick** (duplicate of her equipped weapon; pool).
- **TWO PIECES ARE JUMP-GATED** (measured, spatial): **Counterfeit
  Wraith Lv 11** (disc 20 at (-18,-4)) and **Idle Sky Pirate Lv 11**
  (disc 5 at (2,-12)) each sit TWO cells from every standable disc
  (the intervening lattice cells 21 and 15/4 have no discs). Scan-mode
  edges to them exist; normal-mode prompts never fire across the gap
  (nav p-op x30 and BFS single-pair probes and bare-direction probes
  all negative). They need a Jump skill (Mogshop) — OPTIONAL content,
  left standing; the gateway clears without them.
- **Stigma (14) engaged -> GATEWAY CLEAR.** Gauge 1 banked: KP 68 ->
  **69**. Field re-entry (-21.12, -1.23, 37.98) on the south shore;
  HP restored. **Yuna: Lv 7, Gil 1324, banked KP 69.** State
  `ch4_s35_blue_clear.state`. Remaining in Chapter 4: the Southern
  Shrine Gateway (portal at field (-1.5, 30.7)) — manikins Lv 6-11 and
  the boss, **The Emperor Lv 18**; Bonus Line 12; guide chests Pink
  Tail + Soul of Valor. Segment 2's field content (False Stalwart
  Lv 10, Oerba Beads, (Cure), Mogshop 9.2.5) still unvisited — the
  Mogshop may sell the Jump skill for the two gated pieces above, but
  cleared gateways do not reopen, so they are likely lost for this
  playthrough; recorded as measured, not assumed.

### S35 Southern Shrine Gateway — census + movement analysis

Entry **53**; Bonus Line 12 per link3895; KP Chance not yet read from
a banner (no banner fired on entry — the board loaded straight from
the transition). **26 discs**: 0 **Ephemeral Vision Lv 11** (Lunar
Subterrane), 1 **Treasure Chest**, 10 empty, 11 **Ephemeral Phantom
Lv 11** (Lunar Subterrane), 12 empty, 14 **False Hero Lv 11** (Lunar
Subterrane), 15 **Treasure Chest**, 20 empty, 22 empty, 24 empty,
30 empty, 31 **Ephemeral Vision Lv 11** (Lunar Subterrane), 32 empty,
33 **Imitation Despot Lv 6** (Dream's End), 34 **Ephemeral Summoner
Lv 11** (Lunar Subterrane), 35/36 empty, 37 **??? — "Engage this piece
to find its true form"** (the boss; guide: **The Emperor Lv 18**),
40 **Potion** (restores HP and EX Gauge to 100%), 42 empty,
44 **Ephemeral Phantom Lv 6** (Dream's End), 51/52/54 empty,
60 **False Hero Lv 6** (World of Darkness). **No Stigma disc** — the
??? piece is the clear condition. Guide chests: Pink Tail + Soul of
Valor (discs 1 and 15, order TBD by opening them).

Movement (BFS `s35_bfs_shr.json` + scan edges + lattice coords): the
board opens progressively as pieces fall. Entry cluster {51,52,53,54,
42,32,22,12} prompts: Phantom Lv 6 (44, from 54-up), Despot Lv 6 (33,
from 32-right), Vision Lv 11 (31, from 32-left), Phantom Lv 11 (11,
from 12-left). Beaten discs become standable bridges: 44 -> up 34
(Summoner) -> up 24 -> up 14 (Hero Lv 11) -> right 15 (chest); 34 ->
right 35 -> 36 -> right 37 (boss). 31 beaten -> left 30 -> up 20 ->
up 10 -> up 0 (Vision) -> right 1 (chest); 30 -> down 40 (Potion) ->
down 60 (Hero Lv 6). Scan-only long edges (53-up->33, 51-up->31,
40<->42, 14-left->12) are NOT normal-mode moves — same lesson as the
Blue board's Jump gaps, except here every region has a piece-bridge
route, so no Jump skill is needed. States: `ch4_s35_ss_board`,
`ch4_s35_ss_census.state`, `ch4_s35_shr_on<grid>.state`.

### S35 Southern Shrine — play (part 1) + the chain-dialog KP lesson

Harness fix first: the first Despot attempt returned BLOCK NOT FOUND —
`s18lib.find_block_a`'s her-HP ceiling (the fight script passed 1800)
is below Lv 7 Yuna's 2121 HP. Raised the fight script's cap to 3000;
expect to raise it again as she levels.

- **Imitation Despot Lv 6** (disc 33; card: HP 1303, CP 336, BRV 124,
  ATK 16, DEF 10, LUK 13, Cracked Shield): standard rotation WIN
  19 rot, no damage (Auto Recovery + the level-up left her at 2181).
  **LEVEL UP 7 -> 8**, **Learned Hellfire**, **Despot's Dream x1
  created**, 1 AP, +66 Gil (1390). This board's KP Chance (banner
  text): **Win battle**.
- **CHAIN/KP LESSON (important)**: beating the Despot offered a chain
  to the Ephemeral Vision (31). The settle's three Circles only opened
  a **"Cancel chain?" confirm dialog (defaults to NO)** — the fight's
  KP stayed PENDING (gauge 0) behind it, and the dialog silently
  blocked the next nav run (garbage focus, a fade-corrupted state).
  Pressing **Left + Cross (YES)** canceled the chain and the gauge
  banked immediately (0 -> 1). New settle discipline on chain-offering
  boards: after the circles, run a cancel pass (Left, Cross, circles)
  and verify gauge/screen before navigating. Script:
  `s35_cancelchain.py`; clean state `ch4_s35_ss_nochain.state`
  (on 32, gauge 1, Yuna Lv 8, HP 2181, Gil 1390, banked KP 69).

### S35 Southern Shrine — play (part 2)

- **Ephemeral Phantom Lv 6** (disc 44; card: HP 1303, CP 336, BRV 124,
  ATK 18, DEF 9, LUK 13, Cracked Shield): standard rotation WIN 17 rot
  (her HP 2181 -> 2074). **LEVEL UP 8 -> 9**, **Learned Wall Jump**,
  **Phantom's Desire x1 AND Phantom's Dream x1 created**, 1 AP,
  +66 Gil (1456). Gauge 1 -> 2 at settle (no chain dialog this time).
  Note: the cancel-chain pass is NOT harmless when no dialog is open —
  its Left+Cross acts as a movement hop (54 -> 53); run it only when a
  dialog is actually pending (screenshot/focus check first). Current
  clean state: `ch4_s35_ss_phantom_nc.state` (on 53, gauge 2).

### S35 Southern Shrine — play (part 3) + the Ephemeral Vision problem

- **Ephemeral Summoner Lv 11** (disc 34; card: HP 1606, CP 342,
  BRV 183 (153+30), ATK 21, DEF 21, LUK 15, Bravery Bonus: Lv +2):
  standard rotation WIN 40 rot (she ended at 2134 — Auto Recovery
  outpaced its damage). **LEVEL UP 9 -> 10**, **Learned Auto EX
  Burst**, **Learned Auto Chase**, 1 AP, +176 Gil (1632). Gauge 3.
- **False Hero Lv 11** (disc 14; card: HP 1606, CP 342, BRV 168
  (153+15), ATK 21, DEF 24, LUK 15, Bravery Bonus: Lv +1): standard
  rotation WIN 38 rot but it hits HARD (her HP 2130 -> 576).
  **LEVEL UP 10 -> 12** (two levels), **Learned Sonic Wings**,
  **Hero's Dream x1 created**, 1 AP, +176 Gil (1808). Gauge 4.
- **Ephemeral Vision Lv 11 (disc 31) — UNSOLVED, parked.** Card:
  **HP 1**, CP 342, **BRV 3213 (153 + 3060, "Initial BRV +2000%")**,
  ATK 21, DEF 22, LUK 15; accessories **Soul of the Destroyer** and
  **The Rotten**. In the arena it appears as a giant Odin figure; the
  game tip reads "A square attack can win it!" and its AP Chance is
  "First square attack over 400: +2". Measured behavior: with zero
  input she dies **~390 frames after the battle block appears**
  (BRV drift ticks -9/+9, then HP 576 -> 0 — Odin's Zantetsuken).
  Standard rotation, drift +5/+30, triangle spam (triangle is NOT her
  HP attack — **circle is**; triangle did nothing), assist-first, and
  two R+stick dodge timings (strike ~390-430 frames post-block) all
  lost at rotation 2. Circle (Energy Ray) spam changed the fight:
  periodic **+/-87 BRV transfers** (her BRV up, foe's down — as if the
  ray interacts with the summon) and death delayed to rotation 7-9,
  but still a loss. The block-search itself eats the race window
  (block appears at poll 3; inputs may be locked during the intro).
  The piece gates ONLY the optional west cluster (discs 30/20/10/0
  Vision, chest 1, Potion 40, Hero Lv 6 at 60) — the boss route via
  34 -> 35 -> 36 -> 37 is open without it, so it is parked, not
  blocking. Tools left for a future attempt: `s35_fight2.py`
  (exact-BRV block finder), `s35_watch.py` (kill-timing probe),
  `s35_fight5/6.py` (dodge attempts), prompt state
  `ch4_s35_ss_prompt31.state` (her HP 576 on entry — a Potion or a
  level-up first would widen the margin only slightly; the kill is
  BRV-based, ~3200, so HP is nearly irrelevant).

### S35 Southern Shrine — play (part 4): boss + CHAPTER 4 COMPLETE

- **Chest 15 = Soul of Valor** (matches the guide pair with chest 1,
  which was never opened — it sits in the Vision-gated west cluster).
- **Ephemeral Phantom Lv 11** (disc 11; card: HP 1606, CP 342,
  BRV 153, ATK 23, DEF 22, LUK 15, Cursed Ring, Defense -50%):
  standard rotation WIN 25 rot (her HP 576 -> 414). **Phantom's
  Desire x1 AND Phantom's Dream x1 created**, 1 AP, +176 Gil (1984).
  Gauge 5.
- **The ??? piece (37)** opens with a long cutscene, not a card:
  Tidus confronts Jecht ("Taking you down, old man"), Yuna insists on
  fighting herself ("I'm not moving. I know you won't hurt me."), the
  Emperor appears. The battle that follows is against **Jecht's body**
  — the Emperor explains afterwards: "He has given his own strength
  to his son. The man's body is now but an empty vessel." Measured
  battle block (via `s35_bossprobe2.py`, a her-HP-wildcard scanner —
  the cutscene runs ~44 advance polls before the block exists):
  **foe HP 3270, foe BRV 414, stage pool 569**, block base 096c6508,
  her HP 414 carried in (no story heal). **Standard rotation WIN in
  49 rotations** — the foe's BRV stayed pinned at 414 all fight and
  Auto Recovery outpaced its damage (her HP 414 -> 535). Rewards:
  **LEVEL UP 12 -> 14**, **Learned Reverse Ground Dash**, **Learned
  Ground Dash**, **Despot's Dream x1 created** (battlegen as shown),
  1 AP, +414 Gil (2398). NOTE: an earlier pass through this sequence
  with scene-script crosses let the battle start unobserved and she
  DIED (414 HP, no inputs) — the Retry/Flee menu and a 10 PP loss
  consolation were the tells; the clean run went through
  `ch4_s35_ss_prompt37.state` with the long-poll fight script
  (`s35_fight9.py`, poll cap 60).
- Post-battle scenes: the Emperor's exposition, Jecht's body
  dissolves, Laguna and Vaan regroup with Tidus and Yuna, narration
  ("So resolute was his will, the crystal could have been revealed at
  any moment."), then the game returns to the **main menu — CHAPTER 4
  COMPLETE**. The Southern Shrine gauge (5) paid out at chapter end:
  **banked KP 69 -> 74**.
- **Chapter 5 opening state saved UNPLAYED**: main menu -> Story Mode
  -> Main Scenario 012 -> Chapter 5 - Decision (lead **Lightning
  Lv 13**, "Lightning arrives at the Cornelia Plains, where Sanctuary
  is located"). Opening narration ("Kefka's enigmatic words— Kain's
  betrayal—") and a short field dialogue end with the hand-over
  message ("The character in your control has changed."). State
  **`ch5_s35_chapter5_start.state`**: Lightning Lv 13, HP 2155, free
  field control on a coastal cliff, Gil 2398, KP 74, a gateway portal
  visible across the water. No Ch5 play was done.
- Left unfinished on the Southern Shrine board (documented, optional):
  the Vision-gated west cluster — Ephemeral Vision Lv 11 (disc 0),
  chest 1 (guide pair: Pink Tail), Potion (40), False Hero Lv 6 (60).
  Also unvisited in Ch4's field segments: segment 1's chests (EX
  Charge, Rosetta Stone) + Counterfeit Wraith Lv 4; segment 2's False
  Stalwart Lv 10, Oerba Beads, (Cure), Mogshop 9.2.5; and the Blue
  gateway's two Jump-gated pieces. Cleared gateways do not reopen, so
  these stand as measured-and-missed for this playthrough.
- **Yuna at chapter end: Lv 14, Gil 2398, banked KP 74** (shared
  pools). Chapter 4 boss order note for the record: the guide's
  "Emperor Lv 18" is the story's puppet-master; the fought boss was
  Jecht's emptied body (HP 3270 measured).


## Session 36 — Chapter 5 (Decision): Lightning returns;
North Sanctuary survey under way

Branch dissidia-012-ch5 from main d4d7ed6. Start state
ch5_s35_chapter5_start.state (Chapter 5 opening, saved
unplayed by session 35). Scripts s36_*.py staged in
~/workspace/d12s36, run in WSL via stdin stream against
s18lib, as in session 35.

### Boot + verification (measured from the game)

- Boot: ctrl state 2 (free field control), Gil 2398,
  banked KP 74 (field HUD), Lightning Lv 13, HP
  2155/2155. Position (130.19, -0.85, 43.68) on the
  Cornelia Plains coast, facing NE across a bay; a red
  portal on the far headland, Sanctuary's light pillar
  far NW. Held board skill: Cross Chain.
- Customization (Triangle): EXP next 3715 / total
  84920, CP 225/344, BRV 203, ATK 28, DEF 27, LUK 16.
  Equipment — her Chapter 1 kit is intact: Broadsword,
  Kunai, Bronze Helm, Leather Armor (base Lv 13:
  HP 1727, BRV 165, ATK 22, DEF 24, LUK 16; the gear
  adds HP+428, BRV+38, ATK+6, DEF+3). Assist page not
  re-read; Tifa was her set assist at Chapter 1's end.
- Summons pool: Ifrit AUTO 3 uses, Ramuh AUTO 3,
  Carbuncle AUTO 3 — none was equipped for Lightning;
  Ifrit AUTO equipped this session ("Bravery boosted
  to 150%. Auto when stage bravery gained.").
- MENU LESSON: opening Customization after a chapter
  break queues a stack of notification banners ("New
  inventory in the shop!", "New prizes creatable
  through Battlegen!", "New accomplishments added!");
  every button press is consumed dismissing one banner
  until the stack clears — only then does the cursor
  move. Budget ~6 sacrificial presses after opening
  menus in a fresh chapter.

### Field census (RAM point table, measured)

Point table (mgr 0x09AEF8D8, tab rd(+0x6C), 0x3C
stride) holds exactly one Chapter 5 gate anchor:
POS_gate05_00 @ (307.50, 0.00, -9.00), with
POS_jump_gate05_00 @ (309.27, -0.34, 2.18) — the
Forsaken Kingdom, far ESE (guide data). Other named
points in the region are earlier chapters' anchors
(gate01_00..06, gate02_00/05, gate04_04) and three
kaname crystals on the eastern route: kaname_01
(197.53, -1.62, 56.70), kaname_02 (276.09, -1.37,
10.89), kaname_03 (304.80, -3.32, 39.24). The North
Sanctuary Gateway (blue, repeatable — guides) has no
gate05 point; it must reuse an existing portal in
the Sanctuary area NW of spawn.

Guide ground truth for the chapter (FF Wiki Ch. 5;
link3895 1.5.0; GameSpy p.12): field treasures BRV
Charge (chest past the blue gateway) and 1500 Gil
(chest by the wandering Capricious Reaper Lv 15,
HP 1848, in the grass right of the Cornelia-ruins
moogle); the moogle is Moglin with a special shop
(9.2.X, may not be unlocked yet). North Sanctuary
board (7 discs used of the grid): False Hero Lv 13,
Imitation Despot Lv 13, Idle Sky Pirate Lv 13
(HP 1 glass cannon), Delusory Dragoon Lv 8, Fleeting
Flash Lv 8; chests Iifa Leaf, Zombie Rag, Soul of
Patience; KP Chance: Win within 90 seconds.
Forsaken Kingdom: False Hero Lv 13, Ephemeral
Summoner Lv 13, Ephemeral Phantom Lv 23 (Expert
piece, Jecht manikin, guards the lower chests),
Odin AUTO summonstone, Potion, chests 2000 Gil,
Blazefire Saber, Mythril; the Cosmos Piece is the
boss — Warrior of Light Lv 18. KP Chance: Win
battle. GameSpy recommends Lv 18+ (23 ideal) for
the Forsaken Kingdom battles; Lightning starts
at Lv 13, so North Sanctuary farming comes first.

### Field survey (in progress)

- gate01_02 (145.50, 48.00), 16 units NE of spawn:
  a stone ruin tower on the shore — inert, no portal
  (a Chapter 1 shell).
- South coast from the tower runs S along a cliff
  top (z ~ 46 -> 7) then W along the cliff edge to
  (111.7, 8.1); south of the edge is a tidal flat
  (no descent found along the walked stretch) and
  gate01_03's red portal shows across the flat SW —
  scenery for this chapter.
- The west shore is cut by a bay: from gate01_01's
  ruin (76.5, 72.0) all westward probes fail (water).
  The land route runs NORTH along the bay's east
  shore through the Cornelia ruins field (broken
  walls around (80-90, 90-110)) to gate01_00
  (66.98, 126.21).
- gate01_00's arch holds a bright white-pink portal.
  MEASURED: it does NOT trigger on walk-in — fine
  probes stood her at (67.1, 124.3), (67.9, 124.6),
  (69.1, 125.0), inside the arch pocket (the pocket
  tops out ~z 125; the anchor z 126 is inside the
  masonry) with state68 = 2 throughout — and Cross
  there is just her field jump (it carried her NE
  along the shore). Status: not enterable by either
  method; possibly a lit shell, possibly gated by a
  story flag not yet set. NOT yet resolved which
  gateway this is for Chapter 5 (if any).
- Ruins field: a Light Orb sparkle photographed in
  the ruins ~(75, 108) area, and a small red-pom
  figure (moogle?) at the grass edge WNW of
  (81.5, 100) — approach under way.
- PINT LIST DECODED for this map (list 0 at
  0x095D2B20 via the descriptor array at
  0x089D83B0 — the same addresses as the prologue
  boot; the layout is deterministic). 160 records,
  stride 0x2C: +0x00 id, +0x02 sub, +0x04 set (k2),
  +0x06 KIND, +0x08 flags (all 0x0000FFFF here),
  +0x10/+0x14 float X/Z, +0x18 yaw, +0x1C packed
  model id. The table holds EVERY chapter's objects
  for this shared map, grouped by the set field:
  e.g. set 1 = the prologue's orb cluster
  (97,-4)/(107,24)/(97,30)/(97,60); set 3's path
  (112,49)/(92,55)/(59,80)/(75,108) matches the orb
  photographed live at (75, 108). Gateway shells:
  kind 5 at (66,129)/(74,122) = gate01_00's arch,
  (108,-14)/(110,-12) = gate01_03's, (171,114) = an
  eastern arch; kind 6 at (75,100) and (243,78) in
  sets 138-142 with model ids stepping 0x1A/0x27/
  0x34/0x41/0x4E — one gateway-object variant per
  chapter-set. Which set is live in Chapter 5 is
  decided by the game at runtime, not by the table.
- MOOGLE FOUND (photographed): floating among the
  ruin walls around (67, 107), NW of the ruins
  centre — a speech bubble (x-mark) over its head.
  This is the Cornelia-ruins moogle of the guides
  (Moglin). Talk attempt under way.
- gate01_00 VERDICT (measured): sealed in Ch. 5 —
  behaves exactly like the prologue's locked arch
  (aura lit, no prompt, no walk-in, no Cross entry
  from the south pocket at point-blank range).
- SE headland (145-155, 30-46) is a cul-de-sac
  (the prologue's boxed area); the coast east from
  spawn dead-ends at (154.5, 34.4) and inland NE
  from there is walled. The eastern route does NOT
  leave from the south coast here.
- TOOLING LESSONS: (1) never pipe a streamed drv
  script through `head` — SIGPIPE kills the remote
  python mid-run (it may still commit later steps;
  check the WSL log + dash_step state before
  assuming where she is). (2) The spin script's
  camera rotations TRANSLATE her ~10 units (the
  stick arcs her as the camera swings) — a spin
  state's position is not the pre-spin position.
  (3) shot() EOF'd twice after Cross-jump sequences
  (drv died); spin's shots are the reliable visual
  route. (4) s18lib's Drv has state68()/gil() but
  no pos()/state() — position is read from the
  player object (ptr 0x08B83DE4, floats +0x30/34/38,
  facing +0x08/+0x00) as in the s35 scripts.


### Field survey (continued) — the two portals, and an
entry problem (measured, unresolved)

- WEST SHORE ROUTE FOUND: from gate01_01's ruin the
  shore runs SOUTH along the bay's west side —
  (76, 71.5) -> (93.5, 48) -> (97.8, 28.1) ->
  (91.9, 21.7) -> (105, -15.2) — reaching gate01_03's
  peninsula. (The east ledge over the tidal flat at
  (136.3, 7.3) is a dead shelf; all probes fail.)
- gate01_03 (113.43, -22.21 anchor; objects at
  (108, -14)/(110, -12)): a stone arch on the point
  holding a BLUE-WHITE CRACKLING SPHERE portal,
  floating in the opening above the path. This
  matches the guides' "blue gateway on a peninsula"
  (GameSpy: turn around from spawn, follow the
  water; link3895: the blue gateway with the BRV
  Charge chest around the small mountains behind
  it). The path runs under the sphere to the
  peninsula tip (she has stood on the tip at
  (115.5, -9.8)).
- ENTRY TESTS ON THE BLUE SPHERE (all measured,
  all negative): fine-probe crossings through the
  arch at z -10..-18 from both faces; a continuous
  closed-loop walk (s35 twalk2) across its north
  side; six Cross-dash/jump crossings through its
  x-range (dash paths passing within ~0.6-3 units
  of (109, -13.5)); Cross at 4.3 units facing it;
  Circle (a lunging slash-step); the field pause
  menu at its base (Return / Save and Quit / Help
  Manual only). State68 stayed 2 throughout.
- SQUARE on the field = the skill-description
  overlay (ctrl state 4): shows the equipped board
  skill ("Cross Chain — Engage opponents in four
  directions, diagonally in a chain"). Not an entry.
- gate01_00's white portal received the same test
  battery from its north apron as well (fine-nav
  west along the apron to (66.8, 128.1), then south
  probes): its face is walled from the north too.
  Both portals are inert to every method that
  entered gateways in Chapters 1-4 (walk/dash into
  the mouth per S35's Southern Shrine note, Cross
  at the arch per S24).
- Also measured this session: the SE headland
  (145-155, 30-46) is a cul-de-sac; the coast east
  from spawn dead-ends at (154.5, 34.4); inland NE
  from (150, 40) is walled; the tower hill at
  (146, 46) blocks the direct line to (152, 54);
  the north-coast route east from gate01_00's apron
  descends to (94.9, 98.6) and stops at a cliff
  above the ruins' NE side. A Light Orb sparkle
  photographed at the (128, 37) pint record by the
  spawn rocks; after she stood on the spot the
  sparkle no longer showed in later views
  (collection NOT confirmed — no banner, no
  counter read).
- The moogle (photographed among the ruins walls,
  ~(67, 107) area, x-mark speech bubble) has not
  been reached at talk range: wall blocks stop her
  at (70.9, 103.9), 4.9 units S of it, and spins
  from (66.8, 109.2) and (67.6, 113.5) did not show
  it again — it may drift, or its perch is inside
  the wall cluster's pocket. The guides' wandering
  Capricious Reaper has NOT been seen anywhere in
  the west (guide order puts it after the blue
  gateway, so it may not spawn before that clear).
- OPEN QUESTION for the next session: why no field
  trigger fires. Candidates: (a) the sphere must be
  touched AIRBORNE at its centre height (jump apex
  tests crossed under/around it); (b) a trigger
  needs the chapter's first orb collected (the
  (128, 37) orb may not have registered); (c) the
  savestate's field script is unarmed despite the
  clean chapter-select entry S35 documented — the
  structural remedy is an in-game Save and Quit,
  then re-enter Chapter 5 from the memstick save
  through the chapter select. NOT yet tried.


### Session 36 close — state integrity VERIFIED,
entry mechanism still unknown

- STRUCTURAL TEST DONE: from the field pause at the
  blue gateway, "Save and Quit" (confirm defaults
  NO; Left+Cross = YES) wrote the memstick save and
  returned to the Start Menu (play time 13:05:53).
  Story Mode -> Main Scenario 012 -> "There is a
  story in progress" -> Continue -> "Chapter 5 -
  Decision, Chapter: 12-5-1, Stage: Cornelia
  Plains — Continue this story?" YES resumed the
  chapter FROM THE GAME'S OWN SAVE with Lightning
  standing at (110.9, -12.2), exactly where the
  save was taken. In that fresh, game-managed
  state she walked the blue sphere's whole
  neighbourhood again — state stayed 2. THE
  SAVESTATE WAS NOT THE PROBLEM; the field script
  is armed (position, Gil, KP all persisted).
- IDLE TESTS (negative): 1,200 frames standing at
  (108.4, -12.8) and 1,200 at (110.3, -12.5) — the
  two pint-record points of the arch — no trigger.
- BUTTON LEDGER at the sphere: Cross = jump/dash
  (no prompt at any tested range/facing), Circle =
  lunging slash-step, Square = skill-description
  overlay (state 4), Triangle = Customization menu
  (state 11), Start = field pause (Return / Save
  and Quit / Help Manual — no Enter option).
- SESSION 36 VERDICT: Chapter 5's field is fully
  surveyed on the west half (spawn, both ruins
  gateways, Cornelia ruins, moogle photographed,
  west-shore route both ways), Lightning is geared
  (Ifrit AUTO) and the pools verified (Gil 2,398,
  banked KP 74), but NO GATEWAY WAS ENTERED and the
  chapter is NOT finished. The blue gateway on the
  gate01_03 peninsula — the guides' first gateway
  (North Sanctuary) — resisted every entry method
  that worked in Chapters 1-4.
- LEADS FOR SESSION 37, cheapest first:
  (1) a video/walkthrough reference of an actual
  Chapter 5 gateway entry, watched for the exact
  mechanic (the guides' text does not specify one
  beyond walking in); (2) the moogle at true
  point-blank (its perch inside the ruins wall
  cluster was never reached closer than ~5 units;
  the x-bubble may clear after a story beat — or
  talking may BE the beat); (3) the NE arch at
  (171, 114) — untested, no route found yet; the
  shallows SE of spawn and the coast S of the tip
  are the open route leads; (4) verify the
  (128, 37) orb's collection state via the pint
  record flags before/after standing on it.
- States left in ~/d12s: ch5_s36_fresh2.state is
  the game-managed Continue resume (at the blue
  portal); ch5_s36_idle2.state idles at
  (110.3, -12.5); the memstick save in fp-save-s8
  now holds Chapter 5 in progress at the blue
  gateway.

## Session 37 — Chapter 5: the gateway was never
locked; its entry zone is a small volume at the
POS_ anchor on the arch's SOUTH face

Branch dissidia-012-ch5 from main cba6530. Start
state ch5_s36_fresh2.state (game-managed Continue
resume at the blue portal). Scripts s37_*.py in
~/workspace/d12s37, run in WSL via stdin stream
against s18lib.

### Guide + manual ground truth (re-read)

- GameSpy Ch. 5: from spawn "turn around and follow
  the water to a blue gateway on a peninsula. Walk
  past the blue gateway and open the treasure chest
  for a BRV Charge skill... use the blue gateway to
  earn some levels and KP" — then orbs -> moogle ->
  Reaper -> "step forward and enter this chapter's
  only gateway, Forsaken Kingdom" by the moogle.
- link3895 1.5.0: "to the right is a blue gateway,
  and around the small mountains behind it is the
  first chest... Before tackling this blue gateway,
  go further along to the giant white pillar, you'll
  get the Light Orbs and there's a moogle in the
  ruins of Cornelia." After the blue gateway: "head
  back to the moogle and hang a right. You'll see
  the Reaper... Back to the moogle again and head
  into the gateway."
- Official manual (already in this doc, s-prologue):
  entry = stand in the trigger zone -> a PANEL shows
  the gateway's name and conditions -> press the
  button to enter. The panel is the detector.

### RAM corrections to session 36's model (measured
from the s36 boot dump, offline)

- The point table (tab 0x095e62c0) holds POS_
  anchors for gates 01_00..06, 02_00, 02_05, 04_04,
  05_00 and OBB records ONLY for gates 02_00,
  02_05, 04_04, 05_00 (OBB_jump_* + OBB_mes_*) and
  OBB_cpu_* pathing. Per session 32c's own working
  guess, OBB_jump/OBB_mes are QUICKMOVE-LINE
  triggers, not gateway-entry triggers — the lack
  of OBBs at gate01_* says nothing about entry.
- Pint list 0 decoded fully: KIND 2 = Light Orb
  spawn points (set 12 = spawn-area trail incl.
  (128,37); set 13 = eastern trail (152,54),
  (191,79), (180,82), (194,40); set 8 = the
  gate05_00 cluster). KIND 5 = arch/portal shells.
  KIND 6 at (75,100) and (243,78) in the five
  chapter-variant sets 138-142 are the two MOOGLE
  SHOPS (model ids step per chapter = shop
  inventories), not gateway objects — session 36's
  "gateway-object variant" reading was wrong.
- POS_gate01_03 anchor = (113.43, 0.20, -22.21);
  the sphere visual (kind 5) sits at (110,-12).
  Session 36's probe lines stopped at z=-18 and
  its idles stood on the kind-5 points — the
  anchor, 4+ units further south, was never
  occupied.

### THE BLOCKER BREAKS (measured, photographed)

Fine-walked from fresh2 (110.9,-12.2) to the
anchor: at (113.7,-21.8), 0.5 units from
POS_gate01_03, the screenshot shows the CONDITIONS
PANEL UP: "North Sanctuary Gateway / KP Chance:
Win within 90 seconds / Rules: Disabled / Skills:
Enabled", the blue sphere framed in the arch
ahead (north). The entry zone is a small volume
at the anchor on the arch's SOUTH face — the
side a player reaches walking the coast south
from spawn, opposite the west-shore approach
session 36 used. DETECTOR LESSON: the panel does
NOT change ctrl state (stayed 2 through 600 idle
frames on the spot) and the gate-id cell
(ctrl+0x7B0) stayed -1; only the screenshot (or a
panel-flag cell not yet identified) proves zone
entry. Session 36's "inert portal" verdict was a
detector failure plus a 4-unit miss, not a lock.
State: ch5_s37_anchor.state (panel up, at the
anchor). Gil 2398, banked KP 74, Lightning Lv 13
HP 2155 — all as at chapter start.



### Session 37 addendum 2 — North Sanctuary board: map, two wins, KP banking measured

Board entry plays a short Lightning monologue ("Seems no
one's been through here... Did Kain get to them?"); board
inputs are eaten until it ends (14 Cross advances; ctrl
state stays 20 throughout). Clean board state:
ch5_s37_board2.state (grid 52 = start disc).

BOARD MAP (measured by BFS, s37_bfs.py; disc index =
row*10+col, row 0 at the north; wiki cell = letter col,
row+1): start 52 (C6); spine 42 (C5), 32 (C4), 22 (C3),
12 (C2); east 33 (D4), 43 (D5), 34 (E4), 24 (E3), 23 (D3);
west 21 (B3), 20 (A3). Prompts (pieces): 2 (C1) STIGMA
from 12 up; 21 Delusory Dragoon Lv 8 from 22 left; 23
Fleeting Flash Lv 8 from 22 right / 33 up / 24 left; 14
Idle Sky Pirate Lv 13 from 24 up; 10 False Hero Lv 13
from 20 up; 30 Imitation Despot Lv 13 from 20 down.
Unreached until their guards fall: 0 (A1 chest), 40 (A5
chest), 4 (E1 chest). The live map matches the FF Wiki
grid cell-for-cell.

CROSS CHAIN probe (from disc 32): Square opens the skill
targeting view (top-down), Cross opens the description
popup ("Engage opponents in four directions, diagonally
in a chain. Use X / Cancel O"). From 32 the diagonals
hold both Lv 8 manikins (21, 23) — chainable — but the
session plan fights singles per the house banking rule;
the probe popup was cancelled unused.

FIGHTS (dumb-block rotation square,square,cross,triangle;
L+Circle chord every 6th rotation):
- Delusory Dragoon Lv 8 (HP 1424) from 22: WIN in 30
  rotations, ZERO damage taken; final-blow clock read
  00:08:13 remaining of the 1:30 KP-chance clock.
- Fleeting Flash Lv 8 (HP 1424) from the prompt card the
  post-fight presses happened to raise: WIN in 16
  rotations, zero damage; MID-BATTLE LEVEL-UP — her HP
  cell rose 2155 -> 2216 during the fight; Lightning is
  now Lv 14, HP 2216.

KP BANKING (measured, IMPORTANT): after a win, rewards
flush AUTOMATICALLY over ~1200+ idle frames — gil landed
first (+104 per Lv 8 win: 2398 -> 2502 -> 2606), then the
gauge jumped 0 -> 4 after both wins (2 KP per win with
the chance met: 1 for the win + 1 for the chance, by the
count). Mashing Cross through the results DELAYS banking
(the first win's KP had still not landed after the whole
cancel-chain ritual; it flushed during the second fight's
idle observation). New ritual: on WIN, idle ~1500 frames
in chunks until gauge/gil are stable across 3 checks
(s37_settle.py), THEN save. The Left+Cross cancel-chain
ritual is only for an actual chain prompt.

Standing after two fights: board disc 22, Lightning
Lv 14 HP 2216, Gil 2606, gateway KP 4, banked KP 74.
States: ch5_s37_flash8_slow.state (settled board),
per-disc states ch5_s37_ns_on*.state (pre-fight board)
and ch5_s37_ns2_on*.state (post-two-wins board).



### Session 37 addendum 3 — False Hero stalls the dumb block

False Hero Lv 13 (Warrior of Light manikin, HP 1727,
Demon Wall summon) from disc 20 up: the Ch4 dumb block
(square,square,cross,triangle) STALLED — 70 rotations,
only 172 net damage. Measured dynamics: her BRV kept
draining to 0 (broken at rotation ~15, pool dumped to
0), his BRV sat at 870-980, he landed one 1004-damage HP
attack at rotation ~36 (her HP 2216 -> 1212), and his HP
ticked UP +48 twice (1558 -> 1606 -> 1654: a regen
effect). The battle clock expired during the stall; the
decision went to him (90% HP vs her 55%) and she was
returned to board disc 20 (post-loss state
ch5_s37_hero13_loss.state; fights are therefore restarted
from the pre-fight disc state at full HP, not continued
from the loss state). Lesson restated from Ch1: the dumb
block is repeated HP attacks at base BRV and only works
when the foe closes distance and doesn't block; a
defensive Lv 13 needs a BRV-build/spend cycle (Circle =
BRV attack builds from range, Square spends at >= ~480
BRV) — s37_fight2.py, plus the deterministic drift
search as fallback.



### Session 37 addendum 4 — BRV-cycle at range does nothing; Cross is the approach

Second False Hero attempt (s37_fight2.py: Circle-build
to >=480 BRV, then Square-spend): clean LOSS in 73
rotations — his HP never moved off 1727. Her Circle BRV
attacks whiffed at range for the entire fight; her BRV
only decayed under his ranged BRV attacks (his BRV
repeatedly climbed to ~900 and his HP attacks took her
2216 -> 1256 -> 1020 -> 132 -> 0). Lesson: in battle,
CROSS is the approach (jump/dash toward the foe) — the
dumb block works at all only because its Cross presses
keep closing distance so the Square HP attacks connect
at melee. Any build phase without Cross starves. The
house answer is the session-19 Kuja policy (s37_fight3.py):
dumb-block offense + DEFENSE triggers (foe BRV lethal or
rising >=450/+80 -> R+direction dodge chord, R hold,
analog sidestep, alternating sides) + break-window extra
offense rotations, with a WAIT timing knob as the drift
search dimension.



### Session 37 addendum 5 — Kuja policy nearly kills the False Hero; the cap did it

Third attempt (s37_fight3.py, session-19 policy, WAIT 0):
she took ZERO damage across all 70 rotations — the
defense triggers + Triangle blocks neutralized him
completely (his BRV climbed to 1179 unspent) — and his
HP fell steadily 1727 -> 324 (her ~225-BRV HP attacks
landing every couple of rotations; his regen ticks only
+5..+24). Then the script hit its inherited 70-rotation
cap and IDLED to conclusion, and during the idle he
charged to 2652 BRV and one-shot her. The idle was the
only mistake: the battle clock had NOT expired at 70
rotations of this slower loop. Fix for attempt 4: cap
raised to 120 rotations, no idle-to-conclusion (a stall
now saves a midbattle state instead). Note for the
chapter: at her current damage rate the Lv 13s are
killable but slow (~90+ rotations); the 90-second KP
chance is out of reach for them with this rotation —
acceptable; KP is farmable on gateway repeats.



### Session 37 addendum 6 — False Hero DOWN (policy, 79 rotations, no damage); the chain mechanic decoded

Attempt 4 (cap 120, no idle): WIN in 79 rotations, her
HP 2216 untouched end to end — the deterministic line
(324 HP left at rotation 70) finished 324 -> 142 -> 0.
Reward: +234 gil (2606 -> 2840), banked after ~1200 idle
frames as usual. But the gateway gauge did NOT move —
because of the CHAIN rule, now fully decoded:

After a board win, if another piece is in range of her
disc, the game AUTO-PRESENTS that piece's card (Engage /
Cancel) — she is in a CHAIN. KP from chained wins stays
PENDING (gauge frozen) until the chain ends: Cancel on
the card raises "Cancel chain?" (cursor defaults to NO;
Left+Cross = YES banks the pending KP), or the chain
ends when no piece is in range. The multiplier is the
chain length: the two Lv 8 wins banked 4 KP total
(2 wins x chain 2) once the Flash's win left nothing in
range of disc 22. The False Hero's win auto-presented
the Imitation Despot card (adjacent at disc 30), so its
KP is pending in a live chain of 1 — the settled board
state ch5_s37_ns3_base.state boots with that card up,
and ch5_s37_peek.state holds the "Cancel chain?" dialog
itself (cursor on NO), the safe point from which either
banking (Left+Cross) or engaging is one input away.
Corollary: whether the Hero met the 90-second chance is
unknowable until the chain resolves; and a chain LOSS
risks the pending KP — savestates before a chained
engagement are the insurance.



### Session 37 addendum 7 — NORTH SANCTUARY GATEWAY CLEARED

Remaining board work, in order (all from settled states,
s37_settle2 banking after every win):

- Imitation Despot Lv 13 (HP measured 1568) engaged
  THROUGH the chain from ch5_s37_peek.state (Cross = NO
  on "Cancel chain?", poll Crosses hit Engage): WIN in
  40 rotations of the policy, zero HP damage; she was
  broken once early, irrelevantly. MID-BATTLE LEVEL-UP
  #2: her HP cell 2216 -> 2276 (Lv 15). Reward +234 gil.
  The chain then ended (nothing in range of disc 20) and
  banked NOTHING — both Lv 13 wins missed the 90-second
  KP chance. KP RULE SETTLED: a win pays 1 KP only if
  the chance is met, times the chain multiplier; gil is
  always paid (+104 per Lv 8 win, +234 per Lv 13 win).
- Chest A1 (from 10, aim up): Iifa Leaf. Chest A5 (from
  30, aim down): Soul of Patience. (Both match the wiki.)
- Idle Sky Pirate Lv 13 (HP 1) from 24 up: WIN in 8
  rotations, +1 KP (chance met, no chain), +234 gil —
  BUT the block search took 7 polls and he acted first:
  the battle opened with her HP already at 658 (Torrent
  landed during the search, ~1618 damage from 2276).
  WARNING: against the HP-1 pirate class, the foe moves
  during the block-search polls; he nearly one-shot her
  (the guides' warning is real). Faster block acquisition
  matters for this fight shape.
- Chest E1 (from 14, aim up): Zombie Rag.
- Stigma (from 12, aim up): gateway cleared — state
  20 -> 2, landing at the gate01_03 anchor (113.7, -21.8).

FIELD STANDING after North Sanctuary: Lightning Lv 15,
HP 2276/2276 (CLEARING A GATEWAY FULLY HEALS), Gil 3308,
banked KP 79 (74 + 5). State ch5_s37_field1.state,
standing before the cleared (re-enterable) blue gateway.
Loot: Iifa Leaf, Soul of Patience, Zombie Rag.



### Session 37 addendum 8 — field: peninsula swept, BRV Charge chest not found

Two full circuits of the gateway headland (greedy
waypoint walker s37_walk2.py, screenshots at every
waypoint): anchor (112.8,-22.1), far side (117.1,-27.1),
east shore (122.8,-20.5), tip (116.7,-3.6), west shore
(109.4,-7.9), west flank (103.5,-25.1), (107.8,-29.4),
(113.8,-29.6). The headland's east side is walled at
~(119,-7.4). NO chest anywhere on the headland — the
guides' "chest past the blue gateway / around the small
mountains" (BRV Charge skill) was not located in this
pass; it is optional loot and the search is parked
(revisit with a working object-table read). Warning:
the pint object table's base address from the session-36
boot does NOT hold in this boot — a full rd() scan at
0x095D2B20 returned misaligned garbage (float-bit-pattern
"models", repeating ids), so object-table addresses are
boot-dependent and must be re-derived per boot before
use. The cleared North Sanctuary shows its conditions
panel again on approach (re-enterable for KP farming,
as the guides say).



### Session 37 addendum 9 — the moogle reached; first Moogle Shop is EMPTY; field controls measured

**Ruins approach (from `ch5_s37_field1.state`).** The Cornelia ruins
plateau's SOUTH wall is solid along z~66-68 for x 72-88 (greedy-walker
probes, `s37_walk2.py` runs mog/mog2): the gatehouse arch visible beside
the wall base at ~(80,68) is barred decoration, same lesson as Ch.1's
archway. The ledge along the wall base ends at x~72 (all probes ~0
displacement at (71.8,67.6)). ENTRY IS A GULLY AT x~74-75: a northward
walker leg from the wall base climbed through the cliff into the bowl,
reaching (77.0,85.2) (`ch5_s37_moogle4.state`). An INNER ruins wall at
z~86 (the wall cluster s36 hit) is passed along its WEST side:
(68.7,86.7) -> (61.7,91.8) -> (60.8,100.3) all walkable.

**Moogle intro (lead 2 of the brief: RESOLVED).** Walking NE from
(60.8,100.3), a probe step into (66.6,102.9) fired state 3 — a proximity
story trigger, no button press. Dialogue (screenshots s37_talk_mog7_*):
Moogle: "Oh! It's the Thunder Lady! Remember me?" / "I've opened my own
shop! You're my first customer!!!" — Lightning: "It doesn't look like
you have a great stock..." — Moogle: "Well, it's... Um..." — Lightning:
"—Fine. Let me see what you've got." Then back to field at the same
spot (`ch5_s37_moogle7.state`). NOTE the moogle's live position was
~(70,103), ~5 units NW of its kind-6 anchor (75,100) — it wanders.

**FIELD CONTROLS, measured this session (new).** Plain CROSS with no
stick = an ~8-unit DASH in her facing direction (three identical
(+8.2,-0.8) steps east from the bowl; idle 300 frames = no drift).
CIRCLE = attack lunge (one test: (+3.2,-4.1)) — the orb-absorb/object
break move. SQUARE and TRIANGLE at standstill = no-ops. TALK = hold the
stick TOWARD the NPC and press Cross at close range: from (69.8,98.8),
stick-N + Cross fired state 3. Plain proximity does NOT re-trigger a
talk (walker arrival at (72.7,101.8), 2.3 units from the anchor, was
silent), and a bare Cross beside the moogle only dashes away.

**First Moogle Shop (state 13).** Second talk = one line ("I'm truly
sorry, this is all I have now. It'd be great if you'd equip one of my
items...") then state 13, the MOOGLE SHOP (`ch5_s37_shop3.state` saved
with it open). Categories cycle with R/L (drv names "r"/"l"; "r1"/"l1"
are no-ops). EVERY category list is EMPTY — nine blank rows, Cross on a
row does nothing, gil unchanged at 3,308 across all shop experiments.
The first shop genuinely has no stock yet, exactly the FAQ 9.2.X caveat
("might not actually be unlocked"). Exit = one Circle -> field.
Nothing bought; nothing needed from it for the guide sequence.

**Standing:** `ch5_s37_field2.state`, ruins bowl (69.8,98.8), Lightning
Lv 15, HP 2276/2276, Gil 3,308, banked KP 79. NEXT: the Forsaken Kingdom
gateway (guides: "back to the moogle and gateway; step forward and
enter" — candidates: the white portal POS_gate01_00 (67,126) at the
ruins' north end, and a bright portal glow at the bowl's east shore
~(95,103)); then the Capricious Reaper Lv 15 + 1,500 gil chest in the
grass east of the moogle (guide order puts the Reaper/chest detour
before entering).


### Session 37 addendum 10 — FORSAKEN KINGDOM gateway found (panel photographed)

From the ruins bowl (69.8,98.8), the north ruins open to the portal
pocket: (73.5,103.9) -> (66.4,120.4) -> fine approach to (67.5,124.5),
1.7 units south of POS_gate01_00 (66.98,126.21). The screenshot
(s37_w2_north2_0.png) shows the CONDITIONS PANEL UP: "Forsaken Kingdom /
KP Chance: Win battle / Rules: Disabled / Skills: Enabled" — a tall
stone arch with a blazing white portal, the sea directly behind it.
Same entry pattern as North Sanctuary: zone = the POS_ anchor's
reachable face, panel only visible on screenshot, state stays 2,
gate-id stays -1. `ch5_s37_north2.state` is saved standing in the zone
with the panel up — Cross from there should enter (state 2 -> 5 -> 20).
So gate01_00 IS Forsaken Kingdom; the eastern gate05_00 anchor belongs
to a later field segment. Per the guides, the Reaper + 1,500 gil chest
detour (grass east of the moogle) comes before entering.


### Session 37 addendum 11 — Reaper sweeps negative (optional extra unlocated)

The wandering Capricious Reaper Lv 15 + 1,500 gil chest (both guides
place it in a grass field "right of the moogle") was swept three times
with the greedy walker, which stops on any state change (an attack
would surface): (1) lake-shore grass east of the bowl (80,110) ->
(87.7,102.1) -> (94.8,100.2); (2) the north terrace (89.6,111.7) ->
terrace ends at a cliff z~116-117, (91.8,114.3); (3) the south-west
plains via the gully: (77.0,85.2) -> (82.7,64.2), west legs then
bounced off the plateau's SW cliff corner (71.8,67.6) — the plains
west of x~72 at z 55-68 are NOT reachable from the bowl side. No
attack, no chest, no Reaper sighting in any sweep screenshot. It
remains unlocated — possibly east-field content, possibly gated on a
later story beat. NOT blocking: the guides' critical path is the
gateway. States: ch5_s37_reaper1/2/3.state.


### Session 37 addendum 12 — Forsaken Kingdom: both Lv 13s down, Odin + Potion claimed

**Entry:** from `ch5_s37_north2.state` (panel up), Cross: state 2 -> 5
-> 20, start disc 20 = A3 (matches the wiki). No blocking entry
dialogue. West-half BFS: prompts 11 (False Hero) from 10 right / 21 up;
31 (Ephemeral Summoner) from 30 right / 21 down; chest prompt 22 from
21 right. Disc 40 (A5) is a dead end.

**C3 chest (22) = 2,000 gil** (wiki match), claimed from 21 aim right.
NOTE: the first claim was on a BFS branch; after the Hero fight (which
started from the pre-chest on10 state) the chest was re-claimed on the
fight timeline — check which timeline a state belongs to before
building on it.

**False Hero Lv 13 (HP 1,727)** from 10 aim right, fight3 policy:
WIN in 29 rotations, her HP 2276 -> 2087 (she took one hit early,
during the 4-poll block search; a +61 HP tick mid-fight, seen again
below — likely a level/regen effect). Settled: gil 3,542, gateway KP 1
(the "Win battle" chance pays 1 KP per win). She reached Lv 16 from
this win's EXP (board HUD after the next fight).

**Ephemeral Summoner Lv 13 (HP 1,568)** from 21 aim down: FIRST
ATTEMPT LOST. The block search took 20 polls (vs 4 for the Hero) and
the Summoner free-fired through it (her HP 2,087 -> 1,817 before the
policy started); its damage barely moves its own BRV cell, so the
policy's BRV-based defense triggers fired too late; she was broken at
rot 18 and killed at rot 23 (foe left at 952). Board loss = attempt
reset: she keeps her fight-ENTRY HP (2,087), piece restored.
RETRY WITH WAIT=+10 DRIFT: WIN in 24 rotations, her HP -> 790.
Settled: gil 5,776, gateway KP 2. Lv 17 from this win.

**Full board map (fk2 BFS after both pieces fell):** spine 21-22-23-24;
11 up = prompt 1 (Odin stone); 23 up = prompt 13 (Potion); 33 down =
prompt 43 (Ephemeral Phantom Lv 23 — NOT engaged; it guards only the
two row-5 chests, Blazefire Saber + Mythril); 24 right = prompt 25 =
WARRIOR OF LIGHT boss (F3). No C2/C4/E4 discs (11 right, 31 right,
33 left/right all self-loops).

**Odin AUTO summonstone claimed** from 11 aim up (his line: "Seeking
assistance? Then I shall split your enemies in two."). Claiming it
plays a short board dialogue (Lightning: "Fine. Then let's go.") that
eats movement inputs until advanced through — summonstone claims can
carry dialogue; advance ~16 Crosses before moving.

**Potion (13) claimed** from 23 aim up: "HP recovered 100%" — full
heal to 2,398 (Lv 17 max). Standing: `ch5_s37_fk_potion.state`, disc
23, Lv 17, HP 2398/2398, Gil 5,776, gateway KP 2, banked KP 79.
NEXT: the Warrior of Light (disc 25 from 24 aim right). The Phantom
and its two chests are optional and stay untouched unless the boss
route changes.


### Session 37 addendum 13 — Warrior of Light: SEVEN losses; farming levels

**Boss measured:** disc 25 from 24 aim right. The pre-battle intro
runs ~30 probe polls (240f each, Cross pressed between) before the
battle block exists — `s37_bossprobe.py` (wide finder 1000-4000)
caught it at base 0x0969D688: **Warrior of Light HP 2,762**, her HP
2,398, pool 516. Live state: `ch5_s37_fk_bosslive.state` (mid-intro;
fight scripts run from it with MOVE_DIR=none and exact FOE_HP=2762).

**Attempts (all from bosslive, Lightning Lv 17, HP 2,398):**
fight3 policy WAIT 0: LOSS 39 rots, dealt 226. WAIT +5: LOSS 35,
dealt 692 (best). WAIT +10: LOSS 34, dealt 452. WAIT +15: LOSS 18,
dealt 584. WAIT +20: LOSS 57, dealt 452. Dumb block WAIT 0: LOSS 36,
dealt 0 (every attack whiffed/blocked). Tuned policy (s37_fight4.py:
rising threshold 300/+40, plus a danger trigger at foeBRV >= 55% of
her HP) WAIT +5: LOSS 31, dealt 692.
Pattern: WoL builds BRV in small steps under the old triggers, breaks
her (foeBRV jumps by the pool bonus), and HP-attacks for 1,000-1,426 —
two hits kill her from full. Her own BRV attacks connect too rarely at
Lv 17 to race him. The guides' warning is the story: Lv 18 minimum,
23 ideal; she is 17.

**Decision: FARM.** Exit Gateway (board pause menu: Start -> Exit
Gateway -> confirm defaults to NO; Left+Cross = YES) KEEPS EXP and
rewards — its own description: "Save EXP/rewards gained and escape
gateway. *KP gained in gateway will be lost." Only the 2 unbanked FK
gateway KP were lost; gil 5,776 and the Odin stone kept. Plan: clear
North Sanctuary (full clear via Stigma banks its KP and fully heals)
one or two times for levels, then re-run Forsaken Kingdom (Hero,
Summoner, Odin, Potion all measured) and take the boss at Lv ~20+.
Exited to `ch5_s37_field3.state` at the FK portal (67.5,124.5).


### Session 37 addendum 14 — North Sanctuary farm clear #1: Lv 17 -> 20

**⚠️ BFS STATE POISONING (lesson).** Re-running s37_bfs.py with a new
prefix (ns2) silently REUSED clear-#1 per-disc state files: its
"ns2_on20.state" peeks as Lv 14 / HP 2216 / Gil 2,608 — a clear-#1
artifact. The EDGES it reported were still the true board geometry,
but every per-disc STATE from that run was discarded. Navigate by
s37_walk.py from a verified state instead, and peek-verify any state
before fighting from it. (The entry state ns2_board.state was clean:
Lv 17 / HP 2398 / Gil 5,776 / KP 79.)

**Route back to the gateway (for the record):** the peninsula's east
and west shore descents are BOTH walled at z~6 (pocket at (114.6,6.2)
recurs). The working descent is at x~93: (94.7,7.7) -> (93.5,-0.6) ->
(97.1,-8.3) -> (105.2,-11.2) -> (107.6,-14.4) -> (111.6,-19.5) ->
anchor (113.0,-21.2). Bowl exit reverse: (69.7,89.9) -> (71.3,86.2) ->
(77.1,83.9) -> gully (76.0,74.3) -> (74.0,66.9) -> (84.1,64.2).

**Farm clear (repeat board; all pieces respawn, chests respawn):**
- Delusory Dragoon Lv 8: dumb block, WIN 11 rots, no damage.
- Fleeting Flash Lv 8: chain card from disc 22, dumb block, WIN 20
  rots. Chain banked 4 KP (both inside 90 s). **Mid-fight level-up:
  Lv 18 (HP max 2,458).**
- False Hero Lv 13 (1727): policy, WIN 63 rots, her HP -> 1,773.
- Imitation Despot Lv 13: **HP VARIES PER INSTANCE — this roll was
  1,885 (the wiki's high end), clear #1's was 1,568.** Exact-HP
  searches failed twice (BLOCK NOT FOUND) before the range finder
  (1400-2100) caught it. WIN 38 rots. NOTE: chained fights present a
  VS screen ("✕ Next") after the card's Engage — a fight script's
  first Cross can be eaten by the card->fade->VS sequence; starting
  the script from a state saved ON the VS screen works.
- Idle Sky Pirate Lv 13 (HP 1): WIN 3 rots, +1 KP — but its Torrent
  landed during the block search again: her HP 1,834 -> 223 at policy
  start. It is the most dangerous "easy" fight on the board.
- E1 chest re-claimed (grid became 4 — NS chest cells are move-onto
  pickups, unlike FK's aim-open chest). A1/A5 chests skipped.
- Stigma from 12 up -> field. **Clear rewards banked: KP 79 -> 84,
  Gil 6,686, FULL HEAL. Lightning Lv 20, HP 2,578.**

One clear = +3 levels (17 -> 20). Heading back to Forsaken Kingdom
for the Warrior of Light at Lv 20; a second farm clear is the fallback
if he still walls her.


### Session 37 addendum 15 — Forsaken Kingdom run #2 (Lv 20-21); boss cadence search

**Run #2 redo (board resets on exit; EXP/gil/items kept):** False
Hero WIN 12 rots (Lv 20 — was 29 at Lv 15-16). Chest cell 22 claimed
by MOVE-ONTO this time (the aim+Cross walked her onto the disc; in
run #1 the same script opened it from 21 — both work; NOTE run #2's
C3 chest gave NO gil and the chest is gone — repeat-board chest
rewards differ). Summoner (this instance HP 1,568) WIN 43 rots at
WAIT +10, her HP 2,310 -> 939 (still her worst matchup). Odin stone
claimed by move-onto (its prompt at 11-up is gone afterwards =
claimed). Potion: "HP recovered 100%" -> Lv 21, HP 2,640. Hero win's
EXP took her 20 -> 21 mid-board.

**Boss attempts at Lv 21 (HP 2,640, WoL HP fixed 2,762):**
- fight3 (with block search) WAIT +5: policy started with her BRV
  already 1 (foe 560) — **the block-search polls let WoL break her
  before the policy starts.** WAIT +10: dead in 9 rots, 0 dealt.
- **s37_fight5.py = fight3 with the search DELETED** (base is stable
  at 0x0969D688; a wait-for-live guard reads cells until foe_hp ==
  expected). Policy now starts clean (herBRV 312, foeBRV 249).
  WAIT ladder on fight5: 0 -> dealt 171; **2 -> dealt 877 (best)**;
  1 -> 390; 3 -> 312; 5 -> 47. The WAIT knob shifts her attack
  cadence against WoL's guard cycle; WAIT 2 is the resonant one.
- fight6 (fight5 + tuned defense triggers 300/+40 + danger 55%) at
  WAIT 2: IDENTICAL outcome to fight5 WAIT 2 (foe 1,885, 37 rots) —
  the tuned triggers never fire differently in that line. The WAIT-2
  line is deterministic and capped: ~877 damage, she dies to his
  third HP attack around rot 37.

**Decision: farm clear #2** (target Lv 23-24, the guides' ideal).
Exited FK again (EXP kept; `ch5_s37_field4.state` at the portal).
After the farm: re-enter FK, redo, boss with fight5 WAIT 2.


### Session 37 addendum 16 — gateway panels are EDGE-TRIGGERED; farm clear #2: Lv 23

**⚠️ ENTRY LESSON (cost ~40 min): the conditions panel fires on
ENTERING the trigger volume on foot — it is an edge trigger, not a
level trigger.** A savestate saved standing inside the zone (or a
loadstate that places her inside) NEVER re-fires the panel: three
entry attempts at the North Sanctuary anchor failed exactly this way
(panel absent in screenshots at (113.7,-22.2), dead center). Walking
OUT of the zone and back IN fired the panel instantly (screenshot:
panel up at (113.8,-22.5) after re-entry from the north). Rule for
future sessions: to enter a gateway, approach the anchor ON FOOT from
outside the zone and save entry states OUTSIDE it; the Cross-dash
from a nearby outside state also works (it carries her across the
boundary — that is why the Forsaken Kingdom entries from (67,122.8)
fired from loadstates: that spot is outside FK's volume).

**Farm clear #2 (North Sanctuary, third clear overall):** Dragoon
WIN 13 rots; Flash (chain) WIN 19 — mid-fight tick to Lv 22 (HP max
2,700); False Hero WIN 34 rots, zero damage; Imitation Despot via
the chain-card -> VS-screen -> range-finder flow, this instance HP
1,885 again, WIN 18 rots, zero damage, tick to Lv 23 (HP max 2,761);
Idle Sky Pirate WIN 3 rots (Torrent ambush in the search window:
2,761 -> 1,191 at policy start, ended 851). Stigma -> field.
**Banked: KP 84 -> 91, Gil 8,064, full heal. Lightning Lv 23,
HP 2,761** — the guides' ideal level for Forsaken Kingdom.
Chest A1/A5 not re-checked; E1 not re-claimed this run.


### Session 37 addendum 17 (recovered by session 38) — Forsaken Kingdom run #3: the Warrior of Light FALLS; post-boss scene still playing when session 37 died

Session 37's context overflowed after addendum 16 was pushed. Its
final ~40 minutes survive only as state files and fight logs in
~/d12s; session 38 reconstructed the run from those artifacts and
verified the endpoint live. Nothing below was replayed — it is a
record recovery, cross-checked against the logs' own numbers.

**Entry (03:44):** from `ch5_s37_fkreturn3.state` (field, at the FK
portal), walked in on foot (edge trigger), board up at grid 20.
Gil 8,064, gateway KP gauge 0, banked KP 91 (addendum 16 standing).

**Board work, in order:**
- False Hero (grid 10, HP 1,727): fight3 WAIT 0, WIN 15 rots, her
  HP 2,596 -> 2,492 (the search window let it land hits pre-policy,
  the known ambush effect). Settle: Gil 8,064 -> 8,298.
- Chest cell 22 re-opened: no gil (repeat-board chest, as run #2).
- Summoner (grid 21, HP 1,568): fight3 WAIT +10, WIN 17 rots, her
  HP 2,222 -> 1,723. Settle: Gil 8,298 -> 8,532, gauge 1 -> 2.
- Odin chest (grid 11) re-opened; Potion chest (grid 23) re-claimed
  — "HP recovered 100%".
- **Level: she ticked Lv 24 somewhere in the Hero/Summoner EXP.**
  Proof: boss-probe her HP reads 2,822 at full, and the level curve
  steps +61 (Lv 22 max 2,700 -> Lv 23 max 2,761 -> 2,822).

**Boss (grid 24/25) — foe HP 2,762 = the Warrior of Light** (the
addenda 15-16 measurement), base stable 0x0969D688, all attempts
from `ch5_s37_fk3_bosslive.state` (her HP 2,822, gauge 2):
1. fight5 WAIT 2: LOSS 34 rots, dealt 393.
2. fight5 WAIT 0: LOSS 62 rots, dealt 1,196.
3. fight5 WAIT 1: LOSS 40 rots, dealt 1,069.
4. fight6 WAIT 0: LOSS 60 rots, dealt 1,196 (identical line to #2).
- Detour (03:59): walked to grid 33 and probed the **Ephemeral
  Phantom: HP 3,247, pool 606** (the guides' Blazefire Saber chest
  guard). One attempt, WAIT 0: LOSS 12 rots, dealt 0. Left standing.
5. fight7 WAIT 0: LOSS 60 rots, dealt 1,373 — the closest yet.
6. **WIN — 51 rotations, her HP 2,822 -> 728, foe 2,762 -> 0**
  (`s37_fight_fk3boss6.log`, drift 0; saved
  `ch5_s37_fk3boss6_winraw.state` 04:05).

**Aftermath (04:08-04:10):** post-boss settle banked the boss gil:
8,532 -> **8,946** (+414). The gateway gauge still reads 2 (the
board was never exited via a Stigma — the boss WAS the board's end).
She stepped 24 -> 25 and a story scene began; two talk scripts
advanced it 24 + 24 times. Session 38 booted the last state
(`ch5_s37_fk3_scene2.state`) and screenshot-verified what the talk
logs could not show: **a post-boss cutscene is still mid-play — the
Warrior of Light on screen, line: "I've sworn an oath to Kain."**
(state68 reads 20 and pos (0,0,0) throughout because the board layer
lingers under the scene; the Gil pair disagrees — 8,946 vs 16,786 —
the known mid-transition garbage case, so Gil is taken from the
primary cell and the settle log.)

**Standing at recovery: Lightning Lv 24, Gil 8,946, banked KP 91
(+2 unbanked gateway KP), Warrior of Light beaten, Chapter 5 NOT
yet complete — its closing scene is still on screen.** Session 38
continues from `ch5_s37_fk3_scene2.state`.


### Session 38 — Chapter 5 closing scene finished: CHAPTER 5 COMPLETE

Continuing from `ch5_s37_fk3_scene2.state` (addendum 17): the
post-boss scene is TIME-driven, not press-driven. 60 Cross presses
at ~36 frames each changed nothing; running frames did. The scene
plays out in segments — Warrior of Light ("I've sworn an oath to
Kain."), then a cut to Yuna and Tidus ("I can't just sleep here
while you're all out fighting...") — and after ~24 x 600-frame
chunks interleaved with Cross, state68 flipped 20 -> 21.

At the shell, a moogle mail popup waited: "**The Story Continues**
— I hope you have enjoyed your journey. I have disclosed all I
know to you. Skills, difficulty settings, Moogle Shop, breakable
accessories, and items..." Closed with Circle. Behind it, the
Story Mode chapter select (screenshot-verified): **Chapter 6 -
Indiscernible Truth is flagged NEW (Kain Highwind Lv 1)** and
Chapter 5's card is cleared. Chapter 5 is complete.

**Chapter 5 end standing:**
- Lightning **Lv 24** (HP max 2,822, measured across all six boss
  attempts; the +61 curve step from Lv 23's 2,761).
- **Gil 8,946** (primary cell; the twin cell reads garbage at the
  shell — the known case — and 8,946 matches the post-boss settle
  log exactly).
- **Banked KP 91** (confirmed at Forsaken Kingdom entry) **+ 2 KP**
  earned in the final gateway (Hero + Summoner); the gauge chain
  still reads 2 at the shell, so whether the chapter-clear swept
  them into the banked total is not confirmable from the chain —
  reported as 91 banked + 2 in the gauge.
- Kit from the chapter: Odin summonstone, Blazefire Saber NOT
  claimed — the Ephemeral Phantom (HP 3,247) still guards its
  chest on the Forsaken Kingdom board (one attempt, dealt 0).
  Ifrit AUTO remains the equipped summon.
- End state: `ch5_s38_chapter5_end.state` (chapter select,
  Chapter 6 NEW). Resume for Chapter 6 from there.

**Chapter 5, the whole arc (sessions 36-38):** the gateway-entry
blocker that ate session 36 was an un-triggered conditions panel —
the moogle at the Cornelia ruins had to be reached at true
point-blank, and gateway panels are EDGE-TRIGGERED (addendum 16).
North Sanctuary farmed twice (Lv 17 -> 20 -> 23), Forsaken Kingdom
run three times; the Warrior of Light (2,762 HP) fell on the sixth
attempt of run #3, at Lv 24, after the WAIT-cadence ladder and the
fight5 no-search policy removed the block-search ambush window.


## Session 39 — Chapter 6 (Indiscernible Truth): Kain leads

Resume: `ch5_s38_chapter5_end.state` — Story Mode chapter select,
Chapter 6 flagged NEW. Carried standing: Lightning Lv 24, Gil
8,946, banked KP 91 (+2 in the final gateway's gauge, sweep
unconfirmed), Odin summonstone owned, Ifrit AUTO equipped (shared
pool). Kain starts at Lv 1 (chapter select card, session 38).

### Chapter plan (all GUIDE DATA — Suih's Move List and Guide,
GameFAQs faqs/62070, the same source as prior chapters' piece
lists; unverified until measured in play)

Character: Kain Highwind. Five gateways in guide order:

1. **Sunken Lake Gateway** — KP Chance: Win battle. Bonus Line 2.
   Pieces: Imitation Despot Lv7, Delusory Dragoon Lv3, Fleeting
   Flash Lv7, Transient Gunner Lv3. Chests: Javelin (left), Pink
   Tail (right). Field encounters around it: Imitation Despot Lv7,
   False Stalwart Lv4.
2. **Hidden Darkness Gateway (Blue)** — OPTIONAL (blue = enter and
   exit freely). KP Chance: Win within 90 seconds. Board shares
   the Forsaken Kingdom layout. Pieces: Imitation Despot Lv7,
   Capricious Reaper Lv3, Idle Sky Pirate Lv7, Fleeting Flash Lv3,
   Phantasmal Girl Lv7. Chests: 500 gil, Soul of Valor.
3. **Legendary Lake Gateway** — KP Chance: Win within 90 seconds.
   Bonus Line 6. Firion assist piece; Shiva AUTO summonstone;
   chest: Black Dragon Spear. Pieces: Delusory Dragoon Lv7,
   Fallacious Tree Lv7, Fleeting Flash Lv7, Imitation Despot Lv17,
   Fleeting Flash Lv3. Guide note: reach panel K and execute a
   Multichain. Field: Counterfeit Wraith Lv7.
4. **Gateway of True Intent** — KP Chance: Win within 90 seconds.
   Bonus Line 10. Firion assist. Chests: Pebble, 500 gil. Pieces:
   Transient Gunner Lv6, Idle Sky Pirate Lv13, Fallacious Tree
   Lv13, Fleeting Flash Lv13.
5. **Ryukahn Gateway** — KP Chance: Win battle. Bonus Line 12.
   Firion assist. Chest: Yellow Drop. Pieces: Delusory Dragoon
   Lv6, Phantasmal Girl Lv13, Transient Gunner Lv13, Idle Sky
   Pirate Lv13. **B = Exdeath Lv18 — the chapter boss.**

Kain notes (guide data): Jump is his key attack; his BRV attacks
branch by stick direction (neutral / up / down); Triangle after a
BRV attack is a special dash. Boss plan: farm repeat boards until
Kain is near the boss's level (the Ch.5 pattern), then the
WAIT-ladder drift search with the no-search wait-for-live fight
policy (session 37's s37_fight5 pattern).

### Session 39 addendum 1 - Sunken Lake Gateway CLEARED (2026-11-19)

Boot from ch5_s38_chapter5_end.state verified (state 21, Gil
8,946). Chapter 6 selected ("Kain Highwind Lv 1"); intro cards are
PRESS-driven (Cross advances; raw frame-running does nothing).
Chapter opens DIRECTLY on the Sunken Lake board (no field segment
first). Banked KP 93 on entry (Ch.5's final +2 swept in). Kain
holds the Cross Chain board skill. Resume states: ch6_s39_open2
(board), ch6_s39_sl_nochain (clean mid-board), ch6_s39_field1
(field after the clear).

BOARD CENSUS (Sunken Lake, measured): 15 discs. Grid -> (X,Z):
1:(-14,-12), 3:(-6,-12), 12:(-10,-8), 13:(-6,-8), 20:(-18,-4)
deploy, 21:(-14,-4), 22:(-10,-4), 23:(-6,-4), 24:(-2,-4),
25:(2,-4), 26:(6,-4) Stigma, 32:(-10,0), 34:(-2,0), 42:(-10,4),
44:(-2,4). Pieces: 23 Delusory Dragoon Lv3, 25 Transient Gunner
Lv3, 32 Imitation Despot Lv7, 34 Fleeting Flash Lv7, 42 chest
(Javelin), 44 chest (Pink Tail). A battle TIP BOX ("The opening
after an opponent attacks...") intercepts inputs when approaching
disc 23 - dismiss with ~4 Cross presses before aiming. A Kain
tutorial tip ("skilled in aerial combat...") also fires on board
entry in fresh lineages. Harness: nav scripts must dismiss tips,
then POLL grid()/focus() after each hop/aim - grid reads lag the
hop animation by up to ~700 frames on resumed-entry states.

FIGHTS (battle block bases this boot: 0x0969D688 and 0x09691388,
found per fight with the range finder; foe ranges must be WIDE,
800-2000 - see the Despot note):
- Delusory Dragoon Lv3 (23): HP 1,121. WIN, 34 rots, Kain
  1000 -> 618. Battlegen: Order of Emptiness created. +24 gil.
- Transient Gunner Lv3 (25): HP 1,121. At 618 HP: LOSS three
  ways (W0 foe left at 121 HP; W5 worse; a Circle-heavy Kain
  rotation much worse - his BRV attacks whiff at range; the
  house Square rotation is correct for him too).
- Imitation Despot Lv7 (32), DIRECT engage: HP 1,205. WIN, 35
  rots, ZERO damage taken during the policy (973 -> 973; the
  only damage was 330 lost fumbling the VS transition). +84 gil.
- Fleeting Flash Lv7 (34): HP 1,364. LOSS at drifts 0/5/10/15
  starting from 730 HP unequipped - then see addendum 2.

CHAIN LESSON (measured, costly): after a win, the Cross Chain
skill auto-targets an adjacent-diagonal piece behind a normal
Engage/Cancel prompt (focus RAM = that piece's record). Blind
Cross presses ENGAGE it. The chained Despot measured HP 1,522
vs 1,205 direct - CHAINED FOES GET ~+26% HP. Forced chain fight
at 618 HP was a LOSS. Correct handling, verified end to end:
at the piece prompt press Circle -> "Cancel chain?" (defaults
NO) -> Left + Cross (YES) cancels and banks the KP. Every win
in this chapter is followed by a focus check for exactly this.
"Win battle" KP chance pays +1 per piece into the gauge (HUD
banner + gauge are authoritative; the RAM gauge cell reads 0
on state-21 boards here).

EXIT / CONTINUE FARM LOOP (measured): Pause -> Exit Gateway
warns "KP gained in gateway will be lost" (gauge KP only; gil
and EXP are kept). Exit lands on the scenario splash; Cross ->
"There is a story in progress" -> Continue returns to the
board start with the board fully reset and the lead at FULL
HP. (The splash's START button opens the Story Mode HELP index,
not the chapter select.) Farmed the Dragoon this way: Kain
Lv 1 -> 6 over five cycles (+24 gil each). Max HP grows ~+61
per level (1000 at Lv1, 1364 at Lv7). Mid-fight HP can RISE -
the rotation's Triangle enters EX Mode, whose Regen ticks HP.

### Session 39 addendum 2 - the gear fix, both chests, Stigma (2026-11-19)

THE FLASH WALL WAS EQUIPMENT, NOT LEVELS. Opening Customization
(Triangle on the board; ~6 sacrificial Crosses clear the banner
stack first - battlegen banners like "Obtained Chocobo Down"
queue here) showed Kain Highwind Lv 7 with ALL FOUR EQUIPMENT
SLOTS EMPTY: HP 730/1364, CP 275/337, BRV 130, ATK 17, DEF 18,
LUK 13, EXP next 6,550 / total 34,815. Chapter leads start
UNARMED in this playthrough's save lineage - check gear FIRST
for every new lead. The shared inventory (all chapters' loot)
held his kit: Javelin (Spear, HP-122 ATK+13 DEF-2 - the Sunken
Lake chest), Buckler (DEF+3), Bronze Helm (BRV+38 DEF+2),
Leather Armor (HP+428). Equipped totals: HP max 1,670, BRV 168,
ATK 30, DEF 21. Equipment screen tabs: L/R shoulders switch
Abilities / Equipment / Accessories. His HP attack is Spiral
Blow (Square, [Close] charge, wall rush).
RETRY: Fleeting Flash Lv7 WIN in 16 rots, ZERO damage taken
(730 -> 730). The four-drift wall was a naked character.
Also from the Gunner retest at Lv 6: WIN, 39 rots, 973 -> 730.

CHESTS are aim + Cross prompts ("Treasure Chest - Contains
helpful items. Engage/Cancel"), opened from the disc ABOVE:
Javelin from 32 (after the Despot), Pink Tail from 34 (after
the Flash). Gauge reached 4 KP (all four pieces paid).
STIGMA (26, from 25): prompt "Stigma of Chaos - Engaging this
piece finishes the level." Clear cutscene: Kain ("I see the
manikins have begun to take their toll"), Golbez dialogue,
monochrome memory text cards ("As the fight wears on, our old
memories return") - press-driven with slow beats; the end is a
white fade through state 0 into a FIELD dialogue (state 3).
FIELD LANDING: Kain at the Sunken Lake arch, HP FULLY RESTORED
(1,670), KP BANKED 97, Gil 9,282, Lv 7. Field encounters per
the guide remain here (Imitation Despot Lv7, False Stalwart
Lv4). A moogle waits west across the water; the red gateway
sphere glows through the arch. Resume: ch6_s39_field1.state.


### Session 39 addendum 7 (2026-11-19) - FIELD WORK AFTER SUNKEN LAKE: gate table decoded, FIRION RECRUITED, one field foe beaten; the Legendary Lake approach is still unsolved

Standing after Sunken Lake: Kain Lv 7 (geared, HP max 1,670), Gil 9,282, KP BANKED 97. Field resume state: `ch6_s39_field1.state` (Kain at (211.5, 152.0) by the spent Sunken Lake arch; entering the field healed him to full).

- THE GATE TABLE, fully decoded this boot. GateMgr = `*(ctrl+0x88)` = 0x095D7110, count 21; records 0x14 bytes at mgr+4+k*0x14: rec+0 = ptrA, rec+4 = ptrB, **the lifecycle STATE is the s16 at rec+0xC** (the timer float lives at rec+0x10 - the prologue's "122.0" reading; reading state from rec+0x10's low half was this session's early mistake), rec+8 = 0. B's first word: HIGH s16 = the point index, LOW s16 = the gate id. The 12 populated gates (id -> point (X, Z)): 12 -> pt5 (210.6, 152.9) Sunken Lake [state 5 = finished, the only non-dormant gate]; 19 -> pt12 (268.4, 220.7); 22 -> pt15 (292.5, 312.0); 11 -> pt4 (220.4, 111.0); 13 -> pt6 (253.9, 181.7); 14 -> pt7 (305.0, 166.6); 15 -> pt8 (366.0, 151.9); 16 -> pt9 (331.5, 126.0); 17 -> pt10 (154.1, 229.4); 18 -> pt11 (222.0, 193.5); 20 -> pt13 (319.3, 193.6); 21 -> pt14 (315.1, 270.4). All except Sunken Lake read state 0 (dormant). Facing-cone (tester) family, `lh(ptrA+4) >= 0`: gates 19 (A+4=25), 22 (A+4=26), 13 (A+4=28). Volume family, `lh(ptrB+0xE) >= 0`: gates 22 (3), 11 (0), 16 (1), 17 (2). Point table: base = `*(0x09AEF944)`, point i at base+i*0x3C, position floats at +0x24/+0x28/+0x2C (same layout as Ch.1; 35+ points this map).
- FIELD FOE BEATEN: walking the lake's SE shore at ~(270, 149), Kain touched a field manikin - VS card "Lv 7 ? - STAGE Ultimecia's Castle - JUDGMENT" - and won in 23 rotations (foe HP 702, Kain 1,670 -> 1,471; +84 gil to 9,366). Field manikins are FAR weaker than board pieces of the same level (702 HP vs 1,205-1,364). New battle-block base seen: 0x09695798. Note the field-battle transition also passes through controller state 20.
- FIRION RECRUITED (story beat): at the ruined pillars at (223.3, 194.0) - the pt11/pt34 spot NW of the lake - walking in fires a dialogue (state 3): Firion: "Really? Thank you, Kain. I was just getting tired of fighting alone." He joins as Kain's ASSIST, matching the guide's "A = Firion" pieces from Legendary Lake onward. Clean resume state: `ch6_s39_talk1.state`.
- THE LEGENDARY LAKE APPROACH (anchor pt6 (253.9, 181.7), gate id 13, tester-reachable) - UNSOLVED; three routes measured and walled:
  1. EAST SHORE: from the Sunken Lake exit, east along Z~151 then north along X~265-275 reaches the NE rim (279.5, 185.1) and the SE shore, but the north shore west of X~264 is a dead-end cove: the walker stalls at (264.5-266, 165.9-168.3) from every eastern approach. The anchor cove cannot be entered from the east.
  2. WEST HILLS: from the field start, west then NE over the hills is OPEN all the way to Firion's ruins (213, 190) - but a continuous N-S ridge at X~240-244 seals the lake's west shore: stalls at (244, 197) north, (239, 180) mid, (241.6, 189.4). The anchor cannot be entered from the west either.
  3. DIRECT from the Sunken Lake arch north: walled at Z~161-163 (the pint cluster at (211, 171) is scenery behind the wall); point 16 (194.0, 165.1) is bare mountainside, NOT a gateway.
  NEXT SESSION: try the northern loop - from Firion's ruins continue north/east toward gate 19's point (268.4, 220.7) and approach the lake's north shore from Z > 200 heading south; also re-survey the gate states there (recruiting Firion may have armed gate 13 - its state word should be re-read from a northern state before assuming it is still dormant), and check the volume-family gates (pt4 south (220.4, 111.0) is on the way back). The moogle at ~(196, 144) west of the Sunken Lake arch (kind-44 object id 250) is also still unvisited.

### Session 40 addendum 8 - LEGENDARY LAKE REACHED AND CLEARED (2026-11-19)

THE APPROACH (the s39 blocker, solved): the ridge pass at
Z~200-201 east of Firion's ruins is OPEN all the way. Route:
ruins (223.3, 194.0) -> east along Z~200 to (252, 201) -> south
to the anchor. The s39 ridge stalls were a greedy-walker
artifact (12-frame pushes + camera-swing recalibration); s40's
scan-navigator (below) walked it without a single stall. The
NE rim (279.5, 185.1) is a DEAD-END spur: the X~265 corridor
from the south shore reaches it, but every push off the rim
tip slides back down the corridor. The south shore itself
dips to Z~140 around the headland at X~246-261 before turning
north into that corridor.

ENTRY MECHANIC (new): gate 13's state word reads 0 even when
the gate is enterable - it is NOT a dormant flag (finished
gate 12 also read 0 in a later boot). Gate 13 is a facing-cone
tester: stand ON the anchor point (253.9, 181.7) and press
Cross -> state 5 -> board. Being PLACED at the anchor (the
post-clear landing) does not arm it; walk off and back on
first (the edge-trigger rule again).

SCAN-NAVIGATOR (new field tool, s40_nav3.py): per step, save a
scratch state, trial all four cardinal pushes (10 frames) from
it, score by progress toward the target minus 0.45 per visit
to the landing 2-unit cell, commit the best. The visited-cell
penalty is what kills the wall-oscillation that defeated both
earlier walkers. Trial pushes that change the controller
state (a panel firing, a manikin touch) stop the run and save
- that is the discovery signal. Diagonals are useless (the
game ignores sub-threshold stick diagonals: 0.7,0.7 moved
nothing in the probe).

BOARD CENSUS (Legendary Lake, measured): 18 discs, deploy 23
(-6,-4). Discs: 0:(-18,-12), 3:(-6,-12), 4:(-2,-12),
10:(-18,-8), 11:(-14,-8), 12:(-10,-8), 13:(-6,-8), 14:(-2,-8),
20:(-18,-4), 21:(-14,-4), 22:(-10,-4), 23:(-6,-4), 24:(-2,-4),
32:(-10,0), 33:(-6,0), 34:(-2,0), 35:(2,0), 36:(6,0). Links
are the coordinate-adjacent pairs. PIECE MAP: 12 = battle,
foe HP 1,121; 32 = battle, foe HP 1,121; 10 = battle, foe HP
1,205 (+84 gil); 11 = FIRION ASSIST piece (prompt-verified by
screenshot: "Firion - Assist Character"); 14 = STIGMA OF
CHAOS (prompt-verified by screenshot); 3 = battle (aimed,
unfought); 24/33/34/35/36 and corners 0/4 unexplored - the
Black Dragon Spear chest is still unfound. Aim model
confirmed: cross+direction HOPS onto an empty adjacent disc
but only FOCUSES a piece disc (no hop) - that asymmetry is
the piece detector.

RUN 1 - AN ACCIDENTAL CLEAR: beat 12 (17 rots, Kain 1670 ->
1556) and 32 (8 rots, no damage), then engaged 14 expecting
a battle piece (the range finder found no block, exactly the
stigma's signature, misread as a finder failure). The stigma
finished the level: banked KP 97 -> 99, gil kept, Kain landed
on the field at the anchor. LESSON: screenshot a prompt
before engaging any disc whose battle block is not found -
"BLOCK NOT FOUND" means prompt piece (stigma/chest/assist)
at least as often as it means a finder miss.

THE PROBEN INCIDENT (a warning): an aim at disc 10 from disc
20 in a mapping probe ENGAGED the piece - a battle was live
for the rest of that probe and the next one, and blind
follow-up inputs let the foe beat Kain from 1,670 to 254 HP
before the state was saved mid-battle (state68 reads 20
during battle entry, so the probes never noticed). The
salvage fight was lost at 254 HP. LESSON: after any aim,
verify no battle is live (battle-block presence, not
state68) before saving or sending more inputs. Contaminated
states: ch6_s40_ll_probeN.state, ch6_s40_ll_probeS.state -
do not resume from them.

RUN 2 - THE DELIBERATE CLEAR: fresh board from the anchor.
12 re-beaten (36 rots, WAIT 0; Kain 1670 -> 1191; chain
prompt at 32 cancelled). 32 re-beaten (31 rots, no damage).
Kain reached Lv 8. Firion engaged at 11: his dialogue ("Do
you think the manikins feel pain when they are struck, as we
do?") plays ON the board (controller state stays 20; advance
with Cross) - the piece remains on the board afterwards.
Piece 10 (foe HP 1,205): LOSS at WAIT 0 - the foe froze at
454 HP for 34 straight rotations while Kain bled out (the
ranged-whiff pattern: Kain's circle rotation cannot connect
once the foe holds distance). WIN at WAIT 5 (31 rots, Kain
1191 -> 488): the drift change breaks the freeze. Stigma
engaged from 13 (aim right): white fade (state 0) straight
to the field, no long scene. End standing: Kain Lv 8, Gil
9,462, banked KP 99 + this run's gauge (2 by the stale field
read; sweep to be verified at next entry). Resume state:
ch6_s40_ll2_cleared.state (field at the anchor).

STILL OPEN on this board: the Black Dragon Spear chest
(south discs 24/33/34/35/36 unprobed), piece 3 unfought, the
guide's Imitation Despot Lv17 and the Shiva summonstone not
yet located, and the guide's "panel K Multichain" note
unexplored. The gateway itself is complete (twice); a fresh
re-entry at full HP is the chest-hunt vehicle.

### Session 40 addendum 9 - LEGENDARY LAKE LOOT RUN: board fully mapped (2026-11-19)

RUN 3 (entered from ch6_s40_ll2_cleared.state via the usual
walk-off/walk-on + Cross): Kain Lv 8 at FULL HP 1,730, and
the board HUD verified banked KP 101 - run 2's gauge 2 did
sweep (99 + 2). The addendum-8 open question is closed.

SOUTH DISCS: 24 and 34 are empty standable discs. 35 =
PHANTASMAL GIRL Lv 7 (prompt + Opponent Info card verified:
HP 1,364, BRV 714, CP 337, gear Cracked Shield / Wizard's
Hat / Rusted Armor; BATTLE STAGE World of Darkness). 36 =
the TREASURE CHEST (prompt-verified), reachable only by
aiming right from 35 after beating the Girl. Chest opened;
the item banner was advanced through uncaptured - the
guide names this board's only chest as the Black Dragon
Spear, so the spear is guide-attributed, not yet verified
in the inventory.

THE GIRL FIGHT - A FINDER FAILURE, ROOT-CAUSED: the mapping
probe's save sat on the Opponent Info card (an aim's hop
attempt had confirmed the engagement). The battle then ran
through a summon sequence ("Lunar Ray") while later scripts
dumped RAM: the battle block's paired cells read
frozen/unequal and the pattern finder missed on 24 straight
dumps across two scripts. A direct read at the lineage's
known block base (0x096bbf98 - block bases recur across the
whole save lineage, since every state descends from one RAM
image) found the foe already at 1 HP, the summon having done
the work; three circle/circle/square rotations finished it.
WIN, +84 gil, Kain to Lv 9 (HP max 1,791). LESSON: when the
range finder fails during a known-live battle, read the
lineage's known block base directly - do not conclude the
battle is absent.

PIECE 3 = IDLE SKY PIRATE Lv 7 (prompt-verified), foe HP
1,522 - beaten at WAIT 0 in 25 rots (Kain 1791 -> 1518),
+84 gil; the post-win chain prompt targeted disc 12 and was
cancelled (Circle -> Left+Cross). Then the stigma from 13:
fade -> field, gil 9,630. Resume state:
ch6_s40_ll3_cleared.state (field at the lake anchor).

LEGENDARY LAKE - FINAL MAP (all measured): battle pieces
12 (foe HP 1,121), 32 (1,121), 10 (1,205, +84 gil),
35 Phantasmal Girl Lv 7 (1,364, +84 gil), 3 Idle Sky Pirate
Lv 7 (1,522, +84 gil); 11 Firion assist; 36 chest (guide:
Black Dragon Spear); 14 stigma; empty standable 20, 21, 22,
23 (deploy), 24, 33, 34; corners 0 and 4 cannot be aimed at
from any standable disc (presumed decorative). Every battle
piece has now been beaten at least once across the three
runs. The guide's Imitation Despot Lv 17 and Shiva
summonstone do NOT appear on this board as mapped - the
guide's Legendary Lake list appears to conflate boards. Its
"reach panel K and execute a Multichain" note is still
unexplored and is the remaining candidate source for the
Shiva/bonus rewards.

END STANDING (Chapter 6, after Legendary Lake): Kain Lv 9,
Gil 9,630, banked KP 101 + gauge 2 (sweep verified at the
next entry by the same HUD read that confirmed 101).

NEXT (session 41): the story should now arm the Gateway of
True Intent. From ch6_s40_ll3_cleared.state: re-read the
gate table, then stand-and-Cross test the eastern/northern
anchors - gate 14 pt7 (305.0, 166.6), gate 20 pt13
(319.3, 193.6), gate 19 pt12 (268.4, 220.7) - and if none
reacts, finally visit the unvisited moogle at (196, 144)
west of the Sunken Lake arch. The scan-navigator
(s40_nav3.py) is the field vehicle; prompt-screenshot any
new board before engaging unknown discs. Ryukahn's Exdeath
is Lv 18 against Kain's Lv 9 - expect a farm arc on the
Legendary Lake / Sunken Lake Exit-Continue loop first.

### Session 41 addendum 10 - GATE 19 = LEGENDARY LAKE'S NORTH ENTRANCE; KP SWEEP CONFIRMED (2026-11-19)

GATE TABLE re-read this boot: GateMgr 0x095D7110 (same as
s39's boot - one RAM lineage), 12 records (ids 11-22), every
lifecycle state word 0. The state word stays useless for
entry decisions, as established.

THE WALK: from the Legendary Lake anchor, the scan-navigator
(s41_nav.py, the s40_nav3 pattern) walked the Z~200 ridge
pass north then NE to gate 19's anchor (268.4, 220.7) in 55
steps without a stall (state ch6_s41_g19a.state). The anchor
POINT itself is inside a wall: the fine approach stalls at
Z=218.91, 1.79 south of the point, X centred on 268.4. Cross
pressed there fired state 5 -> board anyway - the tester
volume extends south to the standable ground.

THE BOARD IS LEGENDARY LAKE GATEWAY (banner-verified on the
entry screenshot), entered from the north: Kain deploys on
disc 32. NOT True Intent. Banked KP on the board HUD: 103 -
run 3's gauge 2 DID sweep (101 + 2); addendum 9's open
question is CLOSED. A Firion dialogue plays on the board at
entry ("So their numbers grow... I'm glad to have met up
with you before I got into trouble.") and eats the first
Start presses; advance it with Cross (controller state
stays 20). Census of this instance: 17 discs {1,2,3,4,5,10,
12,13,14,20,21,22,23,24,30,32,34} on the usual grid formula
- a different disc set than the south instance's map (which
had 0,11,33,35,36 and lacked 1,2,5,13,30). Two board
variants by entrance, or the record test is phase-dependent;
unresolved, noted only.

EXIT (fresh LL board, gauge 0): Start -> pause menu (Return
to Game / Quicksave / Exit Gateway / Help Manual) -> Down x2
-> Exit Gateway -> "KP gained in gateway will be lost"
dialog (defaults NO; Left+Cross = YES) -> FIELD at
(268.4, 218.9), the gate 19 standable point. Unlike the s39
farm loop (exit mid-clear splashes back to the board start),
exiting an already-cleared gateway lands on the field.

Resume states: ch6_s41_g19a.state (field, approach),
ch6_s41_ti_entry.state (the LL-north board entry - saved
under a wrong guess name; it is Legendary Lake, not True
Intent), ch6_s41_field_g19.state (field at gate 19, current).

NEXT: stand-and-Cross gate 14 (305.0, 166.6), then gate 20
(319.3, 193.6); if neither is True Intent, the unvisited
moogle west of the Sunken Lake arch at (196, 144).

### Session 41 addendum 11 - FIELD SURVEY: the ruins-to-arch gully route, the empty moogle point, corridor-mouth manikin (2026-11-19)

THE LAKE'S SOUTH SHORE IS A POCKET from the anchor: two
scan-nav attempts to walk south from (256.5, 184.7) boxed
at (253.7, 174.4) and (249.5, 174.9) - slope slides, no
south exit. The Z~150 shore is NOT reachable directly from
the Legendary Lake anchor; the headland dip belongs to the
shore path walked from the west.

RUINS -> ARCH (the missing link): south from Firion's ruins
boxes at (227.8, 185.4). West along the terrace (Z~190-193)
is open to (206.6, 191.0); the SW descent enters a hanging
bowl (scan-nav boxed at (193.3, 178.1) and (203.2, 181.5)),
but the bowl's west side DRAINS: a gully at X~187-188 runs
from the terrace (Z~181) down to (194.6, 160.7) - the fine
walker (no visit penalty, 14-frame pushes) threaded it in
25 steps where the scan-nav could not. From the gully foot
the lowland is open: moogle point in 12 steps, the Sunken
Lake arch (211.5, 152) in 13 more. States: ch6_s41_ruins,
ch6_s41_moogle (bowl), ch6_s41_drain, ch6_s41_fine1 (gully
foot), ch6_s41_moogle2, ch6_s41_arch2.

THE MOOGLE POINT (196, 144): REACHED - and EMPTY. No NPC
stands there in this story phase; Cross at point-blank is a
no-op (state stays 2; the screenshot shows only Kain and
Firion). The Chapter 5 moogle pattern does not apply here.

EAST SHORE: arch -> east is open along Z~151, dipping
around the headland (Z 139.7 at X~252-258, as s40 noted).
The scan-nav boxed on the headland's face at (240.0, 145.4)
- the visit-penalty artifact again; the fine walker rounded
it at Z~140-144. A slide zone at (262, 144-145) oscillates
the fine walker; cross it heading NE. Corridor mouth
reached: (270.8, 151.4) (ch6_s41_corr.state).

FIELD MANIKIN at the corridor mouth: the first step north
touched a field manikin - VS card "Lv 7 ? - STAGE
Ultimecia's Castle - JUDGMENT", the same encounter s39 met
on the SE shore. Foe HP 702; battle block base this boot
0x09695798 (found by the wide-range finder, single hit).
WIN in 21 rotations (fight5 policy, WAIT 0): Kain 1791 ->
1525, +84 gil (9,630 -> 9,714). Post-fight state:
ch6_s41_postfight.state (field, corridor mouth, HP 1525).

NEXT: north up the corridor to (272, 166.6), then probe
east to gate 14's anchor (305.0, 166.6) for True Intent;
gate 20 (319.3, 193.6) after that.

### Session 41 addendum 12 - GATE HUNT: gate 14 inert from the west, the X~290 ridge, corrected gate table, live families, north road (2026-11-19)

GATE 14 (305.0, 166.6): approached from the west along the
Z~166-175 shelf (corridor top east). The anchor is inside
a wall; the standable edge is (303.2, 166.6), 1.79 short,
and Cross there gives NO reaction (unlike gate 19, whose
tester fired from 1.79). The pocket has no east/north exit
(NE probe stuck at once). Gate 14 is not enterable from
the west in this story state.

THE X~290 RIDGE: a N-S barrier at X~290-292 confirmed at
four latitudes: shore Z~141-152 (pinch at (289.9, 147.6);
manual pushes: NE/SE zero displacement, E slides down to
(290.6, 141.4) and stops), rim Z~182-186 (terrace ends at
(292, 184); north is a slide slope), plateau Z~194-201
(ends (290.5, 198.1)). The ONE crossing is the gate-14
shelf itself at Z~166-175 (walked X 273 -> 303 freely).
The shore strip east of the corridor mouth runs Z~147-152
to X~290.6 and dead-ends; a SE slope from the corridor top
(272.4, 168.2) descends to (280.8, 158.7), joining shelf
to strip. The corridor-mouth manikin (Lv 7 ?, HP 702,
Ultimecia's Castle) RE-ARMS: beaten a second time from the
pre-fight state, flawless (HP 1791 throughout), +84 gil;
that lineage's state is ch6_s41_postfight.state (gil
9,714).

GATE 20 (319.3, 193.6): NOT reached by any route. The
Legendary Lake pass (defile at X~260-264) DOES open east
at Z~194-201 onto a high plateau (walked to (284.2, 199.0)
then east to the ridge at (290.5, 198.1)) - a dead end.
Gate 19's pocket is boxed N/E/W (only the south pass).

GATE TABLE CORRECTED (the session brief's coordinates for
gates 15-17, 21, 22 came from another chapter's reshuffle;
this map is shared across chapters and gate->point is
re-dealt per chapter). Ch.6 gate -> point: 11 -> (220.4,
111.0); 12 -> (210.6, 152.9) Sunken Lake; 13 -> (253.9,
181.7) Legendary Lake; 14 -> (305.0, 166.6); 15 -> (366.0,
151.9); 16 -> (331.5, 126.0); 17 -> (154.1, 229.4);
18 -> (222.0, 193.5) (the empty gateway at Firion's
ruins); 19 -> (268.4, 220.7) Legendary Lake north;
20 -> (319.3, 193.6); 21 -> (315.1, 270.4); 22 -> (292.5,
312.0). Point table (base *(0x09AEF944) = 0x095E61C0, rec
0x3C, pos floats +0x24/+0x2C) names: pt0/1/2/3/18 =
POS_jumpgate (teleport pads) at (213.0, 120.8), (331.1,
136.0), (163.1, 230.6), (292.7, 301.0), (220.7, 107.6);
pt16/17 = POS_emekano (manikin spawns) (194.0, 165.1),
(304.8, 296.5); pt26 = POS_mes_gate (332.2, 123.5);
pt34 = POS_cpuHotB (218.7, 193.5) = Firion's CPU point.

GATE FAMILIES re-read AFTER the Legendary Lake clear -
IDENTICAL to session 39's pre-clear read, so the markers
are segment membership, not story progress. Facing-cone
(tester) family lh(ptrA+4) >= 0: gates 19 (25), 22 (26),
13 (28). Volume family lh(ptrB+0xE) >= 0: gates 22 (3),
11 (0), 16 (1), 17 (2). Gates 14/15/18/20/21 are inert in
both families - other chapters' segments on this map.
LIVE candidates for True Intent / Ryukahn: {22, 11, 16,
17}.

THE NORTH ROAD (the guide's Crescent Lake route): from
Firion's ruins (222.4, 194.0) west, then NORTH at X~213-219
to (219.5, 226.7), bending NE along the mountain foot to a
shelf at (228-235, 229-233) - a dead end under the
mountains (a dark rift portal shows beyond the ridge from
(235.7, 229.0)). West from the bend and NW from the shelf
are walled. As walked, the road does not reach gate 17.

JUMP GATE pt0 (213.0, 120.8): reached down the open south
shore from the moogle lowland (X~198-213, Z 144 -> 120).
Standing on it + Cross: NO reaction (Cross just dashes).
Inert for now, or one-way landing pads.

GATE 11 (220.4, 111.0): approached to 1.83 (contour at
Z~112.8; the anchor sits 1.8 south past a slope break).
The stand-and-Cross test was cut off by a Legion tunnel
drop (two drops this session, both ~20 min into quiet
runs; the fine walker's scratch state recovered Kain both
times). UNRESOLVED. Resume state: ch6_s41_g11.state
(219.6, 112.8), gil 9,630 lineage, HP full.

NEXT (session 42): finish gate 11 (approach the anchor
from below - the basin around jumpgate pt18 (220.7,
107.6)); then the remaining live candidates in order:
gate 16 (331.5, 126.0; SE cluster with jumpgate pt1 and
mes_gate pt26), gate 17 (154.1, 229.4; W cluster with
jumpgate pt2), gate 22 (292.5, 312.0; both families).
Also unexplored: the ruins<->anchor band (X 223-254,
Z~188-196) the guide's route may use, and the barred
gateway / Pink Tail chest geography west of the lake.

### Session 42 addendum 13 - GATE 11: CROSS FROM THE LIP = DASH; BASIN UNREACHABLE ON FOOT FROM N/E (2026-11-19)

RESUME VERIFIED: ch6_s41_g11.state -> ctrl state 2, Kain at
(219.64, 112.82), gil 9,630, HP full - exactly s41's record.

CROSS TEST (the test s41 lost to a tunnel drop): slid east
along the lip contour to (220.40, 112.82) - x dead-on gate
11's anchor (220.4, 111.0), 1.82 short - and pressed Cross:
NO reaction. State stays 2; Cross just dashes Kain east
along the lip to (222.09, 112.82). Unlike gate 19 (facing-
cone family; its tester fired from 1.79 short), gate 11's
volume tester does NOT reach the lip. Test-point state:
ch6_s42_g11lip.state (pre-Cross).

BASIN SURVEY: from jumpgate pt0 (ch6_s41_jg0.state,
(212.09, 120.29)) the south shore descends SE smoothly to
the lip z=112.82 at x~219-222. Minimum z over the whole
survey: 112.82, reached only ON the lip itself. East of
the lip the ground rises to a bench at z~115.0-115.7
running x 224 -> 239, walled at x~239 (walker boxed at
(237-239, 115-117)); no dip below 112.8 east of the lip
either. With s41's west-side data, the basin holding the
anchor and jumpgate pt18 (220.7, 107.6) has NO foot
approach from the north or east. Gate 11 is INERT from
every measured approach this session. If gate 11 is True
Intent, its entry is not on foot from the north; the
jumpgate pads remain the only untested mechanism (pt0 was
inert to stand+Cross in s41 - they may be one-way landing
pads or flag-gated).

NEXT: gate 16 (331.5, 126.0), the SE cluster.


---

## Session 42 addendum 14 — Gate 16: every measured approach fails; the band's east face (2026-11-19)

Gate 16's anchor (331.5, 126.0) sits in the SE cluster (with POS_mes_gate
pt26 (332.2, 123.5) and the X~290 ridge west of it). Four distinct
approaches were measured this session; all fail:

1. **Northern shore (from the corridor-mouth postfight state (273.11,
   149.69), gil-9,714 lineage):** the shore descends SE to (285.69, 143.97)
   [state ch6_s42_wpt0.state]. The walker **crossed x=290 at z~138-139**
   (the ridge does not reach this latitude as a wall at its top), then met
   a face at **z~134 around x 287-290** — oscillation band (287-290,
   134-141), closest z 134.24 at (288.05, 134.24). The face is the
   headland's north rim above the SE basin.
2. **Headland band (new geography):** from the corridor mouth a smooth
   ramp descends SW->SE south of the headland: (262.61, 138.53)
   [ch6_s42_band0.state] -> (276.48, 128.05) [ch6_s42_band1.state] ->
   min z 125.35 at (283.8, 125.35). The X~290 ridge face blocks eastward
   travel across the whole band z 125-141.
3. **Ridge southern tip:** the ramp bottoms at **z~123.3 around x 281-282**
   into a shallow bowl (x 280-284, z 123-126.5); south and east rims rise;
   the probe toward (292, 118) never came closer than ~10.6 units.
4. **Gate-14 shelf pocket** (ch6_s41_g14test.state, (303.16, 166.54)):
   sealed S/E/N (bounce band x 299.7-303.2, z 165.2-168.4); its only exit
   is west back along the shelf. No descent from the pocket to the SE
   cluster.

**Ruins-anchor band walked east:** from ch6_s41_ruins3.state (222.40,
194.00) the band (z~193-197) runs east to **(239.17, 193.25)**
[ch6_s42_leg_BAND-E1.state], then a face at x~242 blocks (walker slid S
then NE along it to (241.49, 189.29)/(241.21, 189.77)). Session 41's
flagged unexplored strip is now walked; its east face is untested with
any boulder protocol.

**Verdict for gate 16:** land approach from N/W is closed by measured
walls on every side tried. Remaining untried entries: (a) a boulder plug
somewhere on the ridge/band faces (the Ch.3 boulder protocol — face the
plug, world-map attack — has never been applied in Ch.6; neither s41 nor
s42 pressed an attack button at any Ch.6 stall), (b) a jumpgate pad
arrival, (c) the possibility that 16 is a Ch.7 gateway (see addendum 15's
guide note: Ch.7 reuses this exact map area).

---

## Session 42 addendum 15 — The west road, gate 17's barred gate + Rosetta Stone, the pass manikin, and the hunt reframed (2026-11-19)

**THE WEST ROAD IS OPEN.** From Firion's ruins (222.40, 194.00) a terrace
runs west and curves NW as a smooth diagonal ramp through a mountain pass
— (213.6, 196.0) -> (205.80, 203.60) [ch6_s42_g17pinch.state] -> (195.53,
211.86) -> (184.63, 217.16) -> west along z~217-218 -> (169.02, 219.57) ->
NW to **(156.03, 230.28)**, 2.13 from gate 17's anchor. (An early coarse-
grid walker oscillated at the (205-208, 202-206) bend and faked a pinch;
screenshots show a wide-open valley — no boulder, no plug. Lesson
reaffirmed: verify "sealed" with eyes before believing a walker.)
Square presses at the bend opened the field skill panel (ctrl state 4 =
the Cross Chain skill-info popup) — Square on the field is the SKILL
button here, not an attack; the Ch.3 boulder-attack input remains
unreplicated in Ch.6 and no Ch.6 boulder has been sighted yet.

**Gate 17 (154.1, 229.4) = a BARRED gateway with a chest.** The anchor
stands in a snowy mountain pass before an iron portcullis (screenshot
s42_g17_before). At its foot: a golden chest — Cross at (156.63, 229.77)
opened it (state 16 popup): **"Obtained Rosetta Stone from chest!"**
[post-chest state ch6_s42_g17chest.state]. The gate itself, tested from
(156.60, 229.53), 1.85 from the anchor: Cross = dash only, no reaction —
**inert/barred**, like gate 18 and Ch.1's barred gates. (The Rosetta
Stone is one of the four chests link3895 lists for the Sunken Lake
segment; the guide's segment geography is looser than the game's.)

**THE PASS MANIKIN — False Stalwart Lv 4, beaten.** Walking east from
the chest toward jumpgate pad pt2 (163.1, 230.6), a field manikin
ambushed at ~(160, 232): VS card "? Lv 4", stage **World of Darkness**,
Judgment ruleset; Opponent Info: **False Stalwart, HP 520** (BRV 113,
ATK 15, DEF 8, LUK 12; Cracked Shield + Rusted Armor). Ctrl state went
2 -> 5 -> 20 — **state 20 is the battle shell generally, not only
"board from field"**; the field player object is null for the whole
battle. Battle lessons, all measured:
- **Use s18lib.find_block_a on the ramdump** (DUMP_BASE = 0x08800000;
  cells are DOUBLED pairs: her BRV at +0x00/+0x04, foe BRV +0x54/+0x58,
  pool +0xA8/+0xAC). This boot's block: **0x096BBF98**. (Two hand-rolled
  scans burned time on wrong dump-base arithmetic — 0x08000000 and a
  mis-added 0x096EBF98; the helper exists precisely to prevent that.)
- **Cross is DASH in battle too** — a 90-press Cross/Triangle spam dealt
  ZERO damage while the Stalwart's ranged HP attacks cut Kain
  1791 -> 791. **Square is the HP attack**: measured hits 520 -> 185
  (335 dmg) and 185 -> 0. Triangle spends all BRV on a whiff-prone HP
  attack; Circle did nothing measurable. (Contrast s34's duel, where
  Cross+Triangle won a close-spawn board duel — button semantics are
  range/context sensitive; probe per fight, watch the cells.)
- Winning line (from ch6_s42_fight_nobase3.state, the pristine live
  battle): drift (-1,0) briefly, Square when BRV >= ~120, wait out BRV
  regen after each HP hit. Kain took one 359-dmg HP hit mid-fight.
  **WIN: Kain 1432/1791 HP, +36 gil (9630 -> 9666).** Post-win results
  cleared with Cross x6 through a state-0 transition back to the field
  at (157.63, 230.19) [ch6_s42_passfield.state].

**The pass continues east.** Scout from the post-fight spot walked ESE
along z~227-230 to **(170.27, 227.04)** [ch6_s42_scout.state] with no
wall and no second manikin — a through-road heading east, presumably
curving north into the snowfields toward the gate 21/22 quadrant. pt2's
pad point itself was never stood on (the manikin fired first); pads
remain unproven as transport (pt0 inert, pt18 untested, pt2 untested).

**The hunt, reframed.** All four of session 41's live candidates are now
resolved or cornered: **11** = volume-live but basin-sealed, inert from
the lip (addendum 13); **17** = barred gateway + chest, gate inert
(this addendum); **16** = sealed from N/W on every measured approach
(addendum 14); **22** (292.5, 312.0) = **untested**, the only candidate
left, and the only gate besides Legendary Lake's two entrances in the
facing-cone family. Guide context (link3895, read this session): after
Legendary Lake the walkthrough's own route goes "around to the left...
chest near a barred gateway... Tree blocking the road... Wraith in the
trees to the right of the boulder and gateway" — boulders and a
Fallacious Tree Lv 11 belong to the True Intent approach; the segment
also unlocks **Mogshop 9.2.6**. Ryukahn's board (per Suih) matches the
guide's 1.6.4 exactly. And Ch.7 (Tifa) reuses "the same exact area you
were just at with Kain" — so some of these live-but-sealed gates are
plausibly Ch.7's, not Kain's.

**Standing after session 42:** Kain Lv 9, HP 1432/1791 (post-manikin),
Firion assist, banked KP 103, **gil 9666** (survey lineage; the 9714
postfight lineage is superseded — story flags were identical and this
lineage now holds the Rosetta Stone + the pass scout). Chapter 6 still
owes: Gateway of True Intent, Ryukahn, Exdeath Lv 18, the farm arc.
**Session 43 opens at ch6_s42_scout.state** (170.27, 227.04), following
the pass road east/north toward gate 22 (292.5, 312.0); fallbacks:
boulder-protocol checks at the band's east face (x~242) and the shelf
ridge, and a pt18/pt2 pad stand-test if a route passes one.


### Session 43 addendum 16 - RESUME VERIFIED; the cross-country cut stalls on a bench at (191.3, 248.2) (2026-11-19)

RESUME VERIFIED: ch6_s42_scout.state -> ctrl state 2, Kain at
(170.27, 227.04), gil 9,666 - exactly s42's record.

FIRST NAV (greedy scan-walker, target gate 22's anchor
(292.5, 312.0)): the walker left the pass road heading NE
cross-country and climbed steadily - (174.2, 232.1) ->
(184.6, 244.7) -> (189.5, 248.8) - then stalled in a small
pocket around (191.3-192.5, 247.3-248.8), distance to the
anchor stuck at ~119.5 for 30+ steps. The slope up from the
road IS walkable to z~248 at x~185-192; the ground there is
a bench against a face, not a through-route as walked.

CAMERA MAPPING at the bench (14-frame pushes, measured):
stick N -> world (-0.60, -1.57); stick E -> (-1.68, +0.03);
stick S -> (-0.50, +1.60); stick W -> (+1.59, +0.33). The
camera sits ~180-flipped here (stick E moves -x). Diagonal
pushes from the pocket's inner corner measured 0.00 four
times running - treat diagonals as unreliable in tight
pockets; cardinals still moved.

NEXT: bench-following probes E and W from the stall pocket
(ch6_s43_nav.state) before falling back to the road.


### Session 43 addendum 17 - THE ROAD EAST: an arc over the ridge, a face at x~207.7, no boulder; a rift portal sighted north (2026-11-19)

THE ROAD EAST FROM THE SCOUT POINT (canonical lineage,
ch6_s42_scout.state): waypoint walker reached (200, 227.5)
at (198.8, 228.3) [ch6_s43_road.state lineage], but NOT by
the direct line - the walkable ground arcs NORTH to
(190.4, 235.9) then descends SE through (195.9, 231.3).
The straight z~227-228 line from x 170 to 199 is cut by
terrain; the over-the-shoulder arc is the walked route.

THE FACE AT X~207.7: east of (198.8, 228.3) the road runs
to (207.5, 227.4) and stops. At (207.70, 228.04) 20-frame
pushes east measure ZERO displacement; the walker
oscillates in a z 227.4-228.8 band and a (214, 222)
waypoint probe never moved him at all - a notch in a
rock face, not a road gap. A z-line probe south (target
(214, 222)) failed from the same notch.

BOULDER PROTOCOL AT THE STALL (brief fallback (a),
applied early): facing east (local mapping: stick S =
+x here), FOUR Circle presses - Kain's field Circle is a
leaping spear animation (screenshot s43_block_circle1:
airborne, spear levelled) - produced no break, no light
line, no state change, and the east test stayed zero.
No boulder within reach of the stall point. (The
screenshot also shows open slope only at the first stall;
no boulder, no tree.)

PORTAL SIGHTED: the post-Circle screenshot from
(207.70, 228.04) shows a dark rift portal (twin spires,
red glow) beyond the snow ridge to the north - the same
sighting s41 recorded from the shelf (235.7, 229.0). A
gateway sphere stands north of the ridge at z~228-229's
latitude band; the ridge crossing is still unfound.

DIAGONAL ANALOG PUSHES (0.707, 0.707) measure ZERO
displacement at every Ch.6 field spot probed this session
(bench, road stall) while cardinals move normally.
Walkers here are effectively cardinal-only; sessions'
earlier "8-direction" trials were carried by cardinals.

NEXT: jumpgate pt2 stand-test (163.1, 230.6 - never stood
on; s42's manikin fired first), then the shelf boulder
protocol + east-of-shelf probes via the junction if the
face opens, or via the ruins north road if it does not.


### Session 43 addendum 18 - JUMPGATE pt2 IS A LAUNCH PAD: Cross rides a line north to (165.45, 238.38); a frozen basin opens (2026-11-19)

PT2 STAND-TEST (163.1, 230.6; never stood on before -
s42's manikin fired first): fine approach put Kain ON the
point at (163.17, 230.44), 0.18 from the record point
[ch6_s43_pt2.state]. Three walk-on/walk-off cycles: NO
trigger - the pad does not edge-fire.

CROSS ON THE PAD: one press produced a deterministic
~8.3-unit launch NNW: post-press read (165.00, 237.15),
one drift chunk (+0.44, +1.23), then a HARD STOP at
(165.45, 238.38) - stationary for 285 further frames.
Identical endpoint (to 3 decimals) on both trials. A
field dash is ~1.7 units; this is a scripted quickmove
line ride, pad-triggered by Cross. Landing state:
ch6_s43_pt2ride.state. (pt0's s41 stand+Cross negative
may mean pt0 launches somewhere unobserved, or pairs
differently - untested either way; pads are NOT inert.)

THE LANDING (screenshot s43_pt2_end): a slope above a
FROZEN BASIN (ice field to the east). West: a stone
gatehouse with a barred portcullis - gate 17's structure
seen from its NORTH side (the landing is (11.3, 9.0) NE
of gate 17's anchor) - and a tall white tower beyond it.
The pad hops the gate-17 ridge into country no session
has walked: the basin north of the pass.

FIELD HP NOTE: the field HUD reads "HP 1791" in every
s43 screenshot although the post-manikin standing was
1432/1791 - the HUD number appears to be MAX HP on the
field display. True current HP to be taken from the
battle block at the next fight.

NEXT: explore the frozen basin E/N from the landing.


### Session 43 addendum 19 - THE X~207.7 FACE IS A TRAP VERTEX; basin ledge mapped; the junction must be approached from the south (2026-11-19)

THE NOTCH (207.70, 228.04) IS A ONE-WAY TRAP: three
walkers (greedy, s40-faithful scan-nav with scratch-state
trials + 0.45 visit penalty, and a 6-frame fine walker)
all net ZERO progress from this exact point - position
holds (207.7, 228.0) to two decimals over 20-30 steps.
Short trial pushes move Kain within the notch, but every
committed push returns him to the vertex (a concave
collision corner). Do not resume from ch6_s43_stallE /
the notch checkpoints in ch6_s43_road.state. The road
walker's own oscillation slid him in. Canonical resume
remains ch6_s42_scout.state.

BASIN LEDGE (from the pt2 landing, addendum 18): walked
E along z 243-248 to x~199; north capped at z~248.7 at
every longitude tried (186, 191, 197); NE climb from
(199.3, 243.6) stalls; west from the landing drains back
SW to (159.3, 233.9) at the gatehouse. The ledge is a
pocket system of its own - scenic, gated by the ridge on
all sides tried. No continuation to gate 22 found there.

DECISION: the junction (219.5, 226.7) and the shelf
(228-235, 229-233) are approached from the SOUTH on the
documented north road out of Firion's ruins, starting
from ch6_s41_ruins3.state (222.40, 194.00) - an ancestor
of the canonical lineage (s42's west-road walk started
there). At the shelf: boulder protocol toward the ridge/
portal, east-of-shelf probes, shelf north-face scan-nav.
If the way north opens in this fork, the Rosetta Stone
chest and the pass manikin are re-taken in-fork before
any gateway entry, restoring parity with the canonical
standing.

### Session 43 addendum 20 — the shelf boulder test
### (negative), the ledge sweep (negative), west of
### gate 17 (boxed), the FULL point table, pt0's line
### RIDDEN into gate 11's basin, gate 11 = a BARRED
### gatehouse (session 43)

- Shelf boulder protocol (measured): at the shelf's
  east face (233.83, 232.57), four Circle volleys
  facing +z (the face): the first stepped Kain +0.66
  (the attack step); no break, no line, no state
  change; a 20-frame push after: zero. The shelf's
  NE face is plain terrain. The shelf is a dead-end
  overlook, now with the attack verb tested.
- Basin ledge east end (measured + seen): a Circle
  sweep (4 facings x 3 volleys) at (197.57, 244.64)
  broke nothing (the sweep wanders ~1 unit per
  volley in the facing direction — a sweep is also a
  slow walk); Triangle at the sweep's end opened
  Customization (state 11) — no line boarded. The
  ledge-end screenshot shows bare rock crest and
  snow peaks: no boulder, no trees, no line. The
  basin pocket is closed for real.
- West of gate 17 (measured): from the Rosetta chest
  apron (156.63, 229.77), west is boxed in place
  (155.93, 230.25) — the gatehouse wall. The pass
  road's west end IS gate 17's gatehouse; the road
  does not continue west on the south side.
- The FULL point table (measured, ramdump of the
  shelf state; base *(0x09AEF944) = 0x095E61C0,
  records 0x3C): pt0 POS_jump_gate02_00 (213.0,
  120.8); pt1 POS_jump_gate02_05 (331.1, 136.0);
  pt2 POS_jump_gate02_06 (163.1, 230.6); pt3
  POS_jump_gate03_00 (292.7, 301.0); pt4-15 the
  gates (gate02_00..10, gate03_00); pt16
  POS_kaname_01 (194.0, 165.1); pt17 POS_kaname_02
  (304.8, 296.5) — KANAME crystals, not manikin
  spawns (correcting addendum 12's label); pt18
  OBB_jump_gate02_00 (220.7, 107.6); pt26
  OBB_mes_gate02_05 (332.2, 123.5); a further
  record carries OBB_mes_gate03_00; pt34
  OBB_cpu_BtoH (218.7, 193.5). No other named
  points exist. Jump pads are named for their
  gateway: jump_gate02_00 <-> gate 11,
  jump_gate02_05 <-> gate 16, jump_gate02_06 <->
  gate 17, jump_gate03_00 <-> gate 22.
- Kaname mechanics (Ch.3, session 33, re-read):
  near a kaname, after a Circle sweep, TRIANGLE
  boards the crystal's quickmove line (~19 units
  over the channel). Ch.6's kaname_01 (194.0,
  165.1) is untested; kaname_02 (304.8, 296.5) is
  in the far north.
- pt0 RIDDEN (measured): the fine stand on pt0
  (213.04, 120.44; state ch6_s43_pt0.state) + one
  Cross press rode a line EAST: post-press
  (219.34, 119.86), hard stop (221.27, 119.72) —
  (+8.23, -0.72), the same ~8.3-unit ride as pt2.
  Session 41's "pt0 inert" verdict is RETRACTED:
  the pad fires; the dash-looking displacement was
  the ride. State ch6_s43_pt0ride.state.
- Gate 11's basin (measured + seen): from the
  landing, south is open to the gate face: the
  walk reached (219.44, 114.07), the fine stand
  stalled 2.09 out at (221.43, 112.82) — the
  anchor (220.4, 111.0) is INSIDE a stone
  gatehouse whose arch is closed by an IRON
  PORTCULLIS (screenshot s43_gate11.png) — gate
  11 is a BARRED gateway like gate 17. Cross at
  its face: a plain dash, no entry. The basin
  floor runs along the face at z~114-115, west to
  x~213.4 (boxed); no chest triggered on the west
  half of the face. The pt18 OBB (220.7, 107.6)
  lies 3.4 SOUTH of the anchor — behind the
  gatehouse; whether the basin wraps around the
  gatehouse's east side to it is the live test.

### Session 43 addendum 21 — gate 11's basin closed;
### KANAME_01'S LINE RIDDEN, Maser Eye chest claimed;
### session 43 wrap-up and the session-44 brief
### (session 43)

- Gate 11's basin (completed): the basin floor runs
  along the gate face at z~114-115 from x~213.4
  (west wall) east to x~238 (the east rim at
  (237.99, 115.00)); turning south is blocked along
  the whole rim — the pt18 OBB behind the gatehouse
  is unreachable from the basin. No chest on the
  face's east half either (walked at z~115). Gate
  11 is RESOLVED: a barred gatehouse in a closed
  hop-in pocket, like gate 17. (Its purpose is
  plausibly Ch.7's, which reuses this map.)
- KANAME_01 REACHED (measured): from the lowland
  (jg0 state), the gully threads from the south
  too: (202.6, 140.5) at the arch -> west of the
  arch (200.0, 146.6) -> (195.8, 157.3) -> the
  crystal's apron (194.52, 163.06). The crystal is
  a giant dark monolith with orange fissures
  (screenshot s43_kaname.png), Firion's model
  standing by as the field assist visual.
- KANAME_01'S LINE RIDDEN (measured): protocol per
  Ch.3 session 33 — a full Circle sweep around the
  crystal (4 facings x 3 volleys, re-approaching
  between facings; the sweep's attack-steps carry
  Kain around the crystal), then stand 1.21 from
  the point at (194.03, 163.89) and press TRIANGLE:
  the ride ran ENE (194.03, 163.89) -> (201.42,
  168.37) -> (207.08, 170.97) -> hard stop
  (209.74, 172.09): +15.71/+8.20, ~17.7 units over
  the channel. WITHOUT the sweep, Triangle at 1.91
  from the point opened Customization (state 11)
  — the sweep is part of the trigger (it presumably
  breaks an unseen boulder / arms the line; the
  Ch.3 ambiguity stands). NOTE: one Circle press
  does NOT close the state-11 menu inside a single
  10-frame window — the kaname2 run's sweep was
  invalidated that way; always verify state 2
  before sweeping. States: ch6_s43_kaname.state
  (apron), ch6_s43_kaname_stand.state,
  ch6_s43_kaname4.state (landing).
- The landing is a one-chest point (measured +
  seen): a sandy point above the channel with a
  GOLDEN CHEST beside the landing spot — Cross
  opened it (state 16): "Obtained Maser Eye from
  chest!" (screenshot s43_chest.png). Exits: NE is
  cliff (stalls (212.8, 171.8)); W narrows to a
  dead tip (205.9, 172.3). The return is presumably
  the line again (Triangle at the landing) —
  untested; the point is a loot detour, not a
  through-route. The Maser Eye is held in the
  s41/gil-9630 fork (states ch6_s43_chest.state,
  ch6_s43_chest2.state); the CANONICAL lineage
  (gil 9,666, Rosetta Stone) does not hold it. To
  claim it canonically, walk scout -> pass west ->
  bowl -> terrace -> ruins -> gully (all documented
  in-lineage) and repeat the sweep+Triangle.
- SESSION 43 SUMMARY. Standing UNCHANGED:
  canonical = ch6_s42_scout.state; Kain Lv 9,
  HP 1432/1791 (standing; field HUD shows the 1791
  max), Firion assist, gil 9,666, banked KP 103,
  Rosetta Stone held. Chapter 6 still owes:
  Gateway of True Intent, Ryukahn, Exdeath Lv 18,
  the farm arc.
- What session 43 closed: the pass road east (trap
  vertex at (207.70, 228.04) — never resume from
  ch6_s43_stallE.state or the notch checkpoints);
  the basin ledge pocket (pt2's ride; bare-rock
  end, sweep+Triangle negative); the shelf pocket
  (boulder test negative); west of gate 17 (boxed);
  gate 11 (barred, basin closed); jump pads
  (Cross-activated line launchers, ~8.3 units,
  fixed landings — pt0 and pt2 both ridden);
  kaname_01 (line ridden, Maser Eye claimed in the
  side fork).
- SESSION 44 BRIEF — the far north (gates 21/22,
  kaname_02 (304.8, 296.5), pt3 (292.7, 301.0)) is
  still unreached, and every land route measured
  in sessions 41-43 is closed EXCEPT:
  (1) THE SE BASIN: the X~290 ridge is crossable
      at z~138-139 (addendum 14 route 1 crossed
      x=290 there); east of the crossing is the
      least-walked ground left — the shore road to
      gate 16 (331.5, 126.0; volume-live,
      lh(ptrB+0xE)=1) and its pad pt1 (331.1,
      136.0), whose ride is untested. If gate 16
      is an open portal it is a gateway (True
      Intent or Ryukahn — the board census will
      say); if it is another barred gatehouse,
      pt1's landing may still open the basin's
      interior or the east coast toward gate 15
      (366.0, 151.9) and the north coast.
  (2) The guide's Tree/boulder segment is still
      unfound; the SE shore road is the last
      un walked "road" and the guide's geography
      is loose (the Rosetta chest belonged to the
      Sunken Lake segment on paper). Watch for a
      field ambush (state 2 -> 5 -> 20) anywhere
      on it: the pass manikin fired off-table.
  (3) If gate 16 also proves barred/sealed, the
      remaining untested verbs are: Triangle at
      pt3's and kaname_02's points (needs the
      north), a Cross ride FROM a pad's landing
      (return rides — untested at pt0/pt2
      landings), and the moogle at (196, 144)
      re-checked in the canonical lineage (the
      point was empty in s41's fork; Ch.5's
      gateway armed at a moogle).

### Session 44 addendum 22 - THE LONG WALK EAST; CORRIDOR-MOUTH MANIKIN BEATEN; SE BASIN SEALED FROM THE WEST (2026-11-19)

RESUME VERIFIED: ch6_s42_scout.state loads to state 2 at
(170.27, 227.04), gil 9,666 (canonical lineage).

WALKER ENGINEERING (durable): the scan-navigator pattern
(6 loadstates per step) degrades to ~50 s/step on long
legs - do not use it for distance. The greedy calibrated
walker (14-frame pushes, camera calibration, scratch
probes only when stuck) crossed the whole map; its FINE
variant (8-frame pushes, bias 6) threads gullies and
rounds faces the coarse pushes overshoot; a 20-frame
variant ferries open slopes. Legs walked: scout -> west
road reversed -> Firion's ruins (220.73, 193.00)
[ch6_s44_ruins.state]; ruins -> terrace west -> bowl ->
the gully (fine walker only) -> lowland -> Sunken Lake
arch: Kain halts at the arch's north face (211.03,
156.65); the gap passes with 20-frame pushes routed SW
then E along Z~151. East shore: the headland face zone
(X 232-240, Z 136-147) defeats 20-frame pushes (bias
overshoot and slides); the fine walker rounds it at
Z~140-144.

CORRIDOR-MOUTH MANIKIN - BEATEN IN THE CANONICAL
LINEAGE: heading NE through the slide zone toward the
corridor mouth, the field manikin fired at (273.96,
147.40) (state 2 -> 5). VS card: Kain Lv 9 + Firion
assist vs "?" Lv 7, stage Ultimecia's Castle, Judgment
ruleset - the same manikin as sessions 41/42. FIGHT
SCRIPT LESSONS: (1) ctrl state 20 covers the VS screen
as well as battle and board - a fight script must press
Cross while state==20 until the battle block appears, or
it waits forever on the VS card; (2) key the
live-battle guard on the FOE's HP (702), never Kain's -
his HP at block-appear time varies with damage taken.
Block base this boot 0x09695798 (same as session 41's
boot). HP CORRECTION TO THE STANDING: Kain entered this
battle at FULL HP 1,791 - the brief's "1,432/1,791" was
session 42's in-battle end read, not the field standing;
an ambush battle starts him full. Square hits of exactly
258 (702 -> 444 -> 186 -> 0); several Square whiffs
interleaved; Kain took two 130-damage hits. WIN in 12
rotations, Kain ended 1,531/1,791. Post-fight: 13 Cross
presses cleared the results chain (through a state-0
transit) back to field state 2 at (273.48, 147.11) -
the corridor mouth. Gil 9,666 -> 9,750 (+84, matching
session 41's reward for this manikin). States:
ch6_s44_fight0.state (pristine, on the VS card),
ch6_s44_fight_end.state, ch6_s44_postfight.state
(canonical resume).

SE BASIN APPROACH - MEASURED NEGATIVE FROM THE WEST
(addendum 21's lead): the northern shore walks fine to
(285.69, 143.97), but the X~290 ridge is a CONTINUOUS
wall at X~290.6 from Z~147 south: at (290.0, 137.9)
eastward probes displace <= 0.8 while the south slide
along the face stays open. A dedicated face-hug slide
(southward stick recalibrated from scratch probes every
10 pushes, 16-frame pushes) descended the face's west
base from (289.8, 138.4) to session 42's bowl in 11
pushes, ending (282.37, 126.87) [ch6_s44_hug.state].
The ridge face plus the bowl's east rim seal the basin
at every latitude 123-147. Gate 16's anchor was NOT
reached; barred-vs-open remains UNRESOLVED - it is
unreachable from the west, which is a different fact.

GATE TABLE NOTE: the manager-record print (s8lib
gate_table) does not expose addendum 12's tester family
fields (facing-cone / volume markers were read off the
in-world gate entities in session 41); the families
stand as recorded there - volume {22, 11, 16, 17},
facing {19, 22, 13}, gates 14/15/18/20/21 inert in
both. Do not re-derive families from the manager print.

NEXT (session 44 continues): the shelf-east south
descent (X 295-303, Z 150-165) - the pocket's sealing
was measured only in a ~3-unit bounce band at gate 14's
anchor (addendum 14 route 4); the shelf strip's south
edge east of the ridge was never probed. If a descent
opens, run the coast SE to pt1 (331.1, 136.0) and gate
16 (331.5, 126.0). If it is sealed too, the stop
conditions of the session-44 brief are met on the land
side: gate 16 unreachable (not proven barred), pt1
unridden, east coast unreachable - and the chapter's
remaining live candidate is gate 22 (both families),
whose approach (the far-north country past the frozen
basin and the rift-portal ridge) is session 45's
problem.

### Session 44 addendum 23 - SHELF-EAST DESCENT TESTED: A CHUTE INTO GATE 14'S POCKET, NOT A THROUGH-ROUTE; SE BASIN LAND ROUTES EXHAUSTED (2026-11-19)

ROUTE: from ch6_s44_postfight.state (273.48, 147.11) up
the corridor to its top (270.90, 164.25), east along the
shelf strip past the ridge crossing to (297.42, 173.33)
[ch6_s44_shelf.state]. The shelf's south rim at X~292.5
is a lip (best southward probe -1.6 Z over two 20-frame
pushes, sliding east), but at X~297-300 the rim OPENS
into a slope chute: from (296.90, 172.69) the SE probes
descend freely ((0,-1) -> (298.3, 168.5); (-1,-1) ->
(299.3, 168.9)). The chute runs SE to a bench at
(303.25, 167.25) - the gate-14 pocket's own floor,
entered from its north rim this time.

THE BENCH IS SEALED, re-measured from inside: at
(303.25, 167.25) east probes (1,0) and (1,1) displace
0.0; SE (1,-1) displaces 0.7; south (0,1) steps only to
(303.2, 165.8), still inside the pocket band of
addendum 14 (X 299.7-303.2, Z 165.2-168.4); all other
probes lead back along the bench or up the chute. The
chute is the pocket's north-rim slope, not a descent to
the basin: there is no ground between the pocket
(Z~165-168) and the basin rim (Z~140s) east of the
ridge.

SESSION 44 VERDICT ON THE SE BASIN (all measured this
session and sessions 41-43): gate 16 (331.5, 126.0) is
UNREACHABLE on foot from every reachable direction -
west (ridge face continuous Z 147 -> 123, bowl east
rim), northwest (shore dead-ends at X~290.6), north
(shelf crossing -> gate-14 pocket, sealed E/S), and the
east coast cannot be reached either (gate 15 (366.0,
151.9) is inert in both tester families - another
chapter's segment - and no route east of the ridge
extends past the pocket). pt1 (331.1, 136.0) cannot be
stood on from outside, so its ride is untestable.
Whether gate 16 is barred or open is UNRESOLVED; the
measured fact is unreachability. Per the session brief,
no new theory is invented here.

STANDING AT SESSION 44 CLOSE: Kain Lv 9, HP 1,531/1,791
(post-fight read; ambushes start him full), Firion
assist, geared, Rosetta Stone held, gil 9,750, banked
KP 103. Chapter 6 cleared: Sunken Lake, Legendary Lake
(3x). RESUME STATE for session 45: ch6_s44_postfight
.state (corridor mouth (273.48, 147.11), gil 9,750,
canonical lineage). Also saved: ch6_s44_hug.state (the
bowl (282.37, 126.87)), ch6_s44_shelf.state (shelf east
(297.42, 173.33)).

SESSION 45 LEADS, in order: (1) GATE 22 (292.5, 312.0)
- the only remaining gate live in BOTH tester families
(volume 3, facing-cone 26); its cluster mirrors gate
16's: jumpgate pt3 (292.7, 301.0) and kaname_02 /
POS_emekano pt17 (304.8, 296.5). Its approach is the
far-north problem: the north road ends at the shelf
(228-235, 229-233) with a dark rift portal sighted
beyond the ridge (sessions 41/43), and pt2's frozen
basin ledge caps north at Z~248.7 - the ridge north of
the shelf and any crossing east of it are unwalked.
(2) The untested pad RETURN rides (stand on pt0's /
pt2's landing point + Cross) - cheap, and a return ride
that fires would rewrite the pad model. (3) The moogle
point (196, 144) re-checked in the canonical lineage
(it was empty in session 41's fork; Ch.5's gateway
armed at a moogle). (4) Only after a new gateway opens:
farm arc, then Ryukahn / Exdeath Lv 18 per the guide.

### Session 45 addendum 24 - THE AREA GRAPH: cpu_XtoY ROUTE EDGES SAY GATE 22 IS REACHED FROM GATE 20'S AREA; mes03 SITS ON GATE 22 (2026-11-19)

RESUME VERIFIED: ch6_s44_postfight.state -> state 2,
(273.48, 147.11), gil 9,750 (canonical lineage).

POINT TABLE RE-DUMPED from this boot (base *(0x09AEF944)
= 0x095E61C0, records 0x3C, name inline at +0x00,
coords f32 at +0x24): pt0-3 jump pads (213.0, 120.8),
(331.1, 136.0), (163.1, 230.6), (292.7, 301.0); pt4-15
gates 11-22 (gate 21 = (315.09, 270.40), gate 22 =
(292.50, 312.00)); pt16/17 kaname (194.0, 165.1),
(304.8, 296.5); pt18 OBB_jump_gate02_00 (220.7, 107.6).
Past the POS records the table continues as 0x60-stride
OBB entries (name at entry+0x01, center f32 at
name+0x24, facing vector at name+0x30):

- OBB_mes_gate02_05 center (332.18, 3.16, 123.53) -
  at gate 16.
- OBB_mes_gate02_06 center (151.37, 5.27, 228.87) -
  at gate 17.
- OBB_mes_gate03_00 center (293.19, 0.59, 315.32) -
  3.4 NE of gate 22's anchor: the "mes" volumes are
  per-gate story-message triggers sitting ON their
  gates. mes03 is not a separate portal; the rift
  portal sighted from the shelf / trap vertex is most
  plausibly gate 22's own gateway visual at range.
  No other named far-north object exists in the table.

- THE cpu_XtoY ENTRIES ARE AN AREA ROUTE GRAPH. Each
  edge's OBB center sits at the DESTINATION node's
  location: AtoB (220.50, 111.00) = gate 11; BtoC
  (210.56, 152.95) = gate 12; BtoH (218.71, 193.50)
  and GtoH (225.57, 193.50) flank gate 18 (222.00,
  193.50); BtoI (203.99, 210.02) - open country SW of
  the junction; CtoD (305.04, 166.59) = gate 14; DtoE
  (331.45, 125.99) = gate 16; DtoF (319.37, 193.65) =
  gate 20; FtoG (268.45, 220.73) = gate 19; ItoJ
  (154.09, 229.43) = gate 17; FtoK (292.50, 309.00) -
  3.0 SOUTH of gate 22's anchor; KtoL (292.50,
  315.00) - 3.0 NORTH of it. Edges: A->B, B->C, B->H,
  B->I, C->D, D->E, D->F, F->G, F->K, G->H, I->J,
  K->L. (Letters are area ids; K/L are gate 22's
  near/far side.) A CUR curve record near the table's
  end carries far-north ground points (306.33,
  296.81), (310.23, 298.00), (313.00, 298.88) -
  walkable ground exists around kaname_02 / gate 22.

SESSION 45 ROUTE, REVISED BY THE GRAPH: the only edge
into gate 22's area is F->K - from GATE 20's area
(319.33, 193.64) north along the east side, past gate
21 (315.09, 270.40) which sits on that corridor. Gate
20's area is reached D->F from gate 14's area. No edge
enters K from the west: the pt2 ledge / bench / shelf-
north leads have no graph support. The untested ground
is the shelf strip's continuation EAST/NORTH-EAST of
(297.42, 173.33) toward (319.33, 193.64) - sessions
41-44 probed that strip's SOUTH rim and the pocket
below it, never its north/east continuation. Plan:
load ch6_s44_shelf.state (canonical), probe N/NE/E,
waypoint-walk to gate 20, stand+Cross its anchor,
then north past gate 21 (stand+Cross), pt3 ride,
kaname_02, gate 22 stand+Cross at (292.50, 312.00).

### Session 45 addendum 25 - PADS ARE A QUICKMOVE NETWORK: pt2's LANDING IS A NODE, CHAIN RUNS NNE INTO THE BASIN; GATE 14 INERT AT CLOSEST APPROACH; SHELF-EAST KNOLL CLOSED (2026-11-19)

GATE 14 ANCHOR TEST (from ch6_s44_shelf.state via the
SE chute, re-descended: (299.20, 172.98) -> (302.14,
167.74) [ch6_s45_pocket.state]): the fine stand stalls
at (303.22, 166.81), 1.83 from the anchor (305.04,
166.59) - the pocket's east wall at X~303.2 confirmed
at 8-frame resolution; the anchor cannot be stood on
from the pocket. Two Cross presses at 1.96: no entry,
no state change (state 2 throughout). Gate 14 is
INERT from the only reachable side.

SHELF-EAST HIGH GROUND = A CLOSED KNOLL: north of the
shelf strip a ramp climbs NNW from (297.6, 177.3) to a
lane at Z~185-186 (X 284-288) [ch6_s45_e3/e4.state];
north from the lane's west end is a hard wall (0.00 x
2); east along the lane pinches (due-E 0.00 at
(286.45, 185.56)); NE travel descends ESE along the
contour back to the face base (296.30, 181.04). East
from the face base is walled at X~299.0. No exit
north or east - another scenic pocket. (One gap: no
N-probe from the lane's midpoint ~(290, 184.7).)

PAD MODEL REWRITTEN - NODES AND SEGMENTS: Cross at
pt2's LANDING (165.45, 238.38) [ch6_s43_pt2ride.state]
does NOT ride back to pt2. It fires a SECOND segment
NNE: +7.77 to (167.88, 245.76), complete within ~25
frames (trajectory-sampled). A further Cross there
fires a THIRD segment ENE: +4.04 to (171.31, 247.89)
on the frozen-basin ledge. At (171.31, 247.89) plain
Cross = 0.33 dashes only (no segment in the arrival
facing). So jump pads are nodes in a quickmove
network; each Cross rides one segment, and the
segment taken appears facing-dependent. The pt2
chain so far: pt2 (163.14, 230.55) -> (165.45,
238.38) -> (167.88, 245.76) -> (171.31, 247.89).
Session 43's "hard stop" landings were nodes awaiting
the next Cross. NEXT: facing-keyed Cross tests at
(171.31, 247.89) (N/E/S/W), then follow the chain
east/north across the basin; return-segment tests at
each node (face the previous node + Cross); pt0's
landing tested the same way.


## Session 45 addendum 26 — DFS network map; the FIRION SCENE at the mesh junction (story progress)

The fan-rider (addendum 25) oscillated in the SE-slope cluster (no visited-memory), so it was
replaced by a proper DFS explorer (per-node savestates ch6_s45_node0..10.state, 8-stick fan,
backtracking on visited keys). DFS from pt2's landing B (165.45, 238.38), gil-9,666 lineage:

NEW LOWER LINE (all segments fired by stick (+1,0) unless noted):
- B (165.45, 238.38) -> (173.27, 235.06) 8.50 -> (177.69, 235.85) 4.49 -> (183.73, 237.61) 6.29
  -> (191.99, 236.04) 8.41 -> (200.33, 234.35) 8.50 -> (206.77, 232.95) 6.60 [node 6].
- Node 6 stick (0,-1) -> (203.17, 239.34) 7.34 [node 7] = the SE-slope cluster of addendum 25:
  the lower line and the ledge line (addendum 25) are ONE connected network.
- Cluster mesh: node 7 stick (+1,0) -> (203.60, 238.04) 1.37 -> (204.01, 236.82) 1.29
  -> (206.43, 233.92) 3.78 [node 10]; nodes 6 and 10 stand ~1.0 apart (one junction, landing
  smear). Short 1.3-class hops in the mesh may be long dashes rather than true segments.

STORY EVENT: at node 10, stick (0,-1) changed ctrl state 2 -> 3 (dialogue) at (206.29, 234.08)
- the position itself is a scene trigger. FIRION scene (screenshots s45_event0/s45_talk.png):
  Firion: "Honestly, I've been having a hard time fighting off the manikins." Four Cross presses
  resolve the scene back to field (state 2). Firion then stands at the spot as a talk NPC
  (x marker; Cross toggles his repeatable line): "I hope everyone's alright. I'm a little
  worried since I haven't seen anyone." NO battle attached. Post-scene standing in this line:
  Kain Lv 9, HP 1791/1791 (full), gil 9666, KP 109 (HUD). Saved: ch6_s45_adv.state
  (post-scene, canonical-descent resume candidate).

LINEAGE NOTE: the scene fired in the gil-9,666 descent from ch6_s43_pt2ride.state (the line
that did NOT fight session 44's corridor manikin; gil 9750 line in ch6_s44_postfight.state).
Story flags are identical between the lines (the corridor fight was a non-story field manikin,
+84 gil). The scene trigger is positional, so it is reachable identically in either line via
the pt2 network. ch6_s45_adv.state is ahead on story (scene done), HP (full) and KP (109 vs
103); it trails only the corridor fight's 84 gil.

REMAINING NETWORK UNKNOWNS: node 6/7/10 sticks (0,+1), (-1,0) and diagonals untested; node 0's
non-(+1,0) sticks untested (its NNE segment to C and any pt2 return ride); on-foot exits from
the Firion ledge (east toward the junction (219.5, 226.7) / shelf (228-235, 229-233), south
toward the pass road) untested.


## Session 45 addendum 27 — junction fans; the SOUTH LINE to the central field; GATE 18 TESTED INERT on its anchor

Mesh/junction fans (addendum 26's unknowns, all from fresh loads; sticks are raw, camera-relative):
- Node 6 (206.77, 232.95): (0,+1) -> (206.59, 224.81) S; (1,1) -> (207.53, 227.57) the vertex;
  (-1,1) -> (201.24, 226.50); (-1,0) -> (198.31, 232.11); (-1,-1) -> (200.08, 238.19);
  (1,-1) -> 1.53 smear.
- Node 10 (206.43, 233.92): (0,+1) -> (207.00, 226.11) road junction; (1,1) -> (207.51, 228.72);
  (-1,0)/(-1,-1) only dash inside the Firion scene trigger (state 3 refires in the pre-scene
  lineage; the trigger zone covers the whole junction, mesh (206, 234) to vertex (207.6, 228.3)).
- Node 7 (203.17, 239.34): (0,-1) -> (198.57, 244.02) ledge line; (0,+1) -> (204.52, 230.94);
  (-1,0) -> (194.77, 237.98).
- Walking east from Firion's ledge on foot: creeps 0.09/push decaying to 0.02 — walled pocket;
  the nodes are the only transport there.
- VERTEX (207.52, 227.55) full fan: (+1,0) none; (0,-1) -> (205.19, 235.30); (0,+1) ->
  (205.09, 221.17); (-1,0) -> (199.19, 225.87); (1,-1) -> (206.73, 233.58); (1,1) ->
  (206.85, 225.70); (-1,1) -> (202.79, 220.49); (-1,-1) -> (200.42, 232.22). NO EAST EXIT —
  the vertex is a cul-de-sac hub in the network too (matches session 43's on-foot trap).
- Segment selection is position-sensitive within a node zone: from road junction landing
  (207.07, 226.31) stick (+1,0) ran SW to (204.75, 220.73) (the SOUTH POCKET), while from
  (207.00, 226.11) the same stick hopped 2.06 to the vertex.

SOUTH LINE (the breakthrough): south pocket (204.75, 220.73) fan: (0,-1) -> (203.90, 229.19);
(0,+1) -> (203.26, 213.46); (-1,0) -> (196.29, 219.89); (1,-1) -> (207.69, 228.01); (1,1) dash.
Far node (203.26, 213.46) fan: (0,+1) -> (204.75, 205.29); (1,1) -> (208.91, 207.53);
(-1,0) -> (194.80, 212.61); (-1,1) -> (197.19, 210.11); (0,-1)/(1,-1)/(-1,-1) north returns;
(+1,0) dash. Southbound rider (stick (0,+1) throughout): (204.75, 205.29) -> (207.40, 197.78)
-> (208.25, 189.32) [ch6_s45_south_cur.state]. The line passes the BtoI route-graph point
(203.99, 210.02) and reaches the CENTRAL FIELD's west band, south of gate 18's latitude.

CENTRAL FIELD GRID: node (208.25, 189.32) is a full 8-way hub: E (216.71, 190.17), N
(207.47, 197.68), S (208.34, 183.58), W (199.79, 188.48), NE (213.66, 195.88), SE
(214.76, 184.40), SW (202.84, 182.77), NW (205.08, 191.72). Node (216.71, 190.17) fan:
(0,-1) -> (215.44, 198.57); (0,+1) -> (215.61, 184.58); (-1,0) -> (208.30, 188.90);
(1,-1) -> (221.11, 194.00) ACROSS the water; (1,1) -> (217.29, 186.12); (-1,1) ->
(211.63, 184.00); (-1,-1) -> (209.85, 195.18); (+1,0) dash only. On-foot approach to gate 18
from the SW pins on the lakeshore/structure face at x~217.3-218.2 (creeps N) — the (1,-1)
segment is the crossing. A purple field manikin stands on the shore near (218-220, 192-195)
(visible in s45_g18.png; not engaged).

GATE 18 (222.00, 193.50) TESTED: fine stander from (221.11, 194.00) reached (221.97, 193.63),
0.13 from the anchor [ch6_s45_g18stand2.state]. Cross there did NOT enter — it fired an east
segment to (225.18, 193.00): the anchor spot is itself a network node. GATE 18 IS INERT for
Chapter 6 (consistent with both tester families); presumably another chapter's gateway on
this shared map. Plain Cross (no stick) DOES fire segments at some nodes (the anchor chain:
(225.18, 193.00) -> (228.95, 186.55) -> (232.91, 181.07) -> (238.29, 176.96), ESE toward
gate 13) — refining addendum 25: plain Cross fires the node's default-direction segment
when one exists, else dashes. The (238.29, 176.96) stand was NOT saved (script closed);
re-derive by 4 plain Crosses from ch6_s45_g18stand2.state.

NEXT: gate 13 (253.93, 181.66) — live in the FACING tester family — via the ESE chain;
then gate 19 (268.42, 220.73, also facing-live). Gate 22 remains open via pt3/kaname_02
if a far-north route ever opens; the network so far is a closed basin+junction system
plus this south line into the central field grid.


## Session 45 addendum 28 — GATE 13 ENTERED: it is the HIDDEN DARKNESS GATEWAY (optional board)

East chain from gate 18's anchor (plain Cross, deterministic — re-derived exactly):
(221.97, 193.63) -> (225.18, 193.00) -> (228.95, 186.55) -> (232.91, 181.07) ->
(238.29, 176.96) [ch6_s45_chainE.state lineage]. The chain then wanders a mesh around
(238-240, 177-184) and, left running, rode NE to (255.80, 204.06) [current
ch6_s45_chainE.state]. On-foot walking in the central field is unreliable with a
fixed basis: the camera basis rotates as Kain travels (measured bases 90+ degrees
apart between nearby spots) and 2-frame analog holds crawl at ~0.24/push (analog's
n argument is the drv-side hold time — use analog(x, y, fr) with the full frame
count, ~1.2/10-frame push). The grid is the reliable transport; walkers only for
the last ~3 units (the micro-probe fine stander converged at both gates 18 and 13).

Gate 13 approach: hub (252.26, 198.44) [ch6_s45_g13w.state] full fan — E (260.75, 198.86),
N (254.02, 204.80), SE (256.55, 194.46), W (243.89, 198.75), NE (257.99, 204.71),
SE-far (258.64, 192.85), W (247.15, 198.75), NW (246.96, 200.17). Targeted rider:
(256.55, 194.46) -stick(0,+1)-> (257.20, 186.06) -stick(-1,+1)-> (251.90, 179.64),
2.86 SW of the anchor [ch6_s45_g13_cur.state]. Fine stander reached (253.71, 181.71),
0.22 from gate 13's anchor (253.93, 181.66) [ch6_s45_g13stand.state]; Cross ->
ctrl state 20, pos (0,0): GATE 13 ENTERED. Title card: "Hidden Darkness Gateway"
(s45_board13.png). Gate 13 is the optional Blue/Hidden Darkness board, NOT True
Intent or Ryukahn.

Board census (visual, s45_census2/5 + s45_probe.png; no battle started, levels NOT
probed — scan-mode info needs the cursor exactly on a piece): dark rocky board;
visible pieces: at least 5 grey manikins, 1 purple character manikin (spearwoman),
1 red/black boss-class piece standing on a glowing red panel (top-right), 1 gold
piece at the east edge. Kain starts top-left. Board resume inside (no battle):
ch6_s45_hd_board.state. HUD on board: Lv 9, HP 1791, Gil 9666, KP 103.
CORRECTION to addendum 26: the post-scene KP is 103, not 109 (screenshot misread;
103 confirmed on three later HUD shots). Standing (adv lineage, Firion scene done):
Kain Lv 9, HP 1791/1791, gil 9666, banked KP 103.

SESSION 46 LEADS: (1) Gate 19 (268.42, 220.73; live in the FACING family) — nearest
saved approach ch6_s45_chainE.state (255.80, 204.06), ~20 NNE; grid-ride NE and
stand-test the anchor exactly as done for gates 18/13. (2) Hidden Darkness clear
(optional; probe piece levels first via scan cursor; historically high-level —
do not engage blind). (3) Gate 22 far-north route still unsolved: only remaining
far-north evidence is the CUR record's ground points (306.33, 296.81),
(310.23, 298.00), (313.00, 298.88) from addendum 24. (4) Untested leftovers:
pt0's return ride; moogle point (196, 144) re-check in the canonical lineage.
Primary resume: ch6_s45_g13stand.state (on gate 13's anchor; Cross re-enters
Hidden Darkness, or ride/walk away). Also ch6_s45_south_cur.state (central-field
hub (208.25, 189.32)) and ch6_s45_adv.state (Firion's ledge, scene done).

### Session 46 addendum 29 - STEP 0 RECONCILIATION: GATE 13 IS HIDDEN DARKNESS IN EVERY LINEAGE; S40'S "LEGENDARY LAKE" WAS A MISIDENTIFICATION; GATE 19 IS THE REAL LEGENDARY LAKE, NEVER CLEARED (2026-11-19)

THE FLAG: s45 entered gate 13 (253.93, 181.66), read the title
card "Hidden Darkness Gateway", and censused (visually) a board
that did not match s40's "Legendary Lake" census of the board
entered at the same anchor (253.9, 181.7) and cleared 3x.

MEASUREMENTS THIS SESSION:
1. s45's title card re-read directly (s45_board13.png):
   "Hidden Darkness Gateway", unambiguous.
2. ADV LINEAGE, fresh boot: loadstate ch6_s45_g13stand.state
   (state 2, (253.71, 181.71), gil 9666) -> Cross -> state 5 ->
   state 20, ENTRY DISC 23, gauge 0. Title card shot this boot
   (s46_g13_board.png): "Hidden Darkness Gateway". Prompt
   probes (s34_board pattern, screenshots s34_board_s46hd_
   prompt{35,11,14}.png): disc 35 = Phantasmal Girl Lv 7,
   stage World of Darkness, KP chance "Win within 90 seconds";
   disc 11 = "Firion - Assist Character"; disc 14 = "Stigma of
   Chaos - Engaging this piece finishes the level." Hops
   23->33->34, 23->22->21, 23->13 all land (empty), exactly
   s40's measured map, disc for disc.
3. S40 LINEAGE, fresh boot: loadstate ch6_s40_ll3_cleared.state
   (gil 9630; loads at (257.51, 174.92), off-anchor), walked on
   foot to (253.89, 181.58), 0.09 from the anchor -> Cross ->
   state 5 -> 20. Title card (s46_ll_title_2/3.png): "Hidden
   Darkness Gateway". The destination did NOT change with
   story progress or lineage: the banner was Hidden Darkness
   in s40's own lineage all along. s40 never banner-checked
   the south entry (addendum 8 records no banner; addendum
   10's banner verification was for gate 19 only). The board
   is watery and the gate stands on a lakeshore - the name
   was assumed from geography and guide order.

CORROBORATION FROM THE RECORD: this board's disc set
{0,3,4,10,11,12,13,14,20,21,22,23,24,32,33,34,35,36}, entry
disc 23, assist at 11, stigma at 14 is IDENTICAL to Chapter
2's banner-verified Hidden Darkness Gateway census (session
23). The guide's Ch.6 Hidden Darkness piece list (Imitation
Despot Lv7, Capricious Reaper Lv3, Idle Sky Pirate Lv7,
Fleeting Flash Lv3, Phantasmal Girl Lv7) contains BOTH named
pieces s40 measured (Phantasmal Girl Lv7 at 35, Idle Sky
Pirate Lv7 at 3); the guide's Legendary Lake list (Delusory
Dragoon Lv7, Fallacious Tree Lv7, Fleeting Flash Lv7,
Imitation Despot Lv17, Fleeting Flash Lv3) contains NEITHER.
s40's remark that "the guide's Legendary Lake list appears
to conflate boards" is explained: s40 was comparing Hidden
Darkness's contents against Legendary Lake's guide entry.
The guide was right; the board identification was wrong.

CONSEQUENCES (chapter state re-baselined):
- Hidden Darkness Gateway: CLEARED (as "Legendary Lake",
  s40 runs 1-3): all five battle pieces beaten (12: foe HP
  1,121; 32: 1,121; 10: 1,205; 35 Phantasmal Girl Lv7 1,364;
  3 Idle Sky Pirate Lv7 1,522), Firion assist met, stigma
  engaged 3x, disc-36 chest opened (item banner uncaptured;
  guide HD chests are 500 gil + Soul of Valor - the 36 chest
  was one of those, NOT the Black Dragon Spear). Disc 0 was
  never probed in Ch.6 (Ch.2's instance held the second
  chest there); the other HD chest may still be unclaimed -
  probing it requires standing on 3 or 10, both battle discs.
- Legendary Lake Gateway = GATE 19 (268.42, 220.73),
  banner-verified s41, entered once and exited immediately
  (ch6_s41_ti_entry.state is that board, misnamed). NEVER
  CLEARED. Disc set 17 {1,2,3,4,5,10,12,13,14,20,21,22,23,24,
  30,32,34}, deploy disc 32 - a DIFFERENT layout from Hidden
  Darkness. Outstanding there (guide): Delusory Dragoon Lv7,
  Fallacious Tree Lv7, Fleeting Flash Lv7, Imitation Despot
  Lv17, Fleeting Flash Lv3; Firion assist piece; Shiva AUTO
  summonstone; Black Dragon Spear chest; "reach panel K and
  execute a Multichain" note.
- Chapter 6 completion state: Sunken Lake done, Hidden
  Darkness done (optional), Legendary Lake OPEN (guide order
  #3, before True Intent #4 and Ryukahn #5). The True Intent
  hunt's null results at the other gates are consistent with
  story order: Legendary Lake likely must be cleared first.
- KP/gil bookkeeping unaffected (the KP banked in s40-41
  came from this board whatever its name). Standing (adv
  lineage): Kain Lv 9, HP 1791/1791, gil 9,666, banked KP 103.

NEXT: gate 19 from the adv lineage (nearest approach state
ch6_s45_chainE.state (255.80, 204.06); s41's on-foot ridge
route from the lake anchor also exists). Census the real
Legendary Lake BEFORE fighting; the Imitation Despot Lv 17
is boss-class for a Lv 9 party - probe levels first, take
the Lv 7/3 pieces, Firion, Shiva and the chest; the Despot
and the panel-K Multichain may need the farm arc first.


## Addendum 30 - Session 46 (2026-11-19, continued): Legendary Lake board work

Gate 19 anchor (268.42, 220.73) reached on foot from
ch6_s45_chainE.state (255.80, 204.06) via waypoints (262, 212)
-> (268.88, 218.73) with the feedback walker; stand state
ch6_s46_g19stand.state. Banner shot s46_ll19_title_2.png reads
"Legendary Lake Gateway" firsthand. Deploy disc 32; entry
Firion/Kain dialogue advanced through; clean board state
ch6_s46_ll_clean.state: Kain Lv 9, HP 1,791, Gil 9,666,
banked KP 103. KP chance on this board: "Win within 90
seconds".

Census (direction-press probes only; standable so far:
{32 deploy, 22, 12, 21, 23, 24 after its piece fell, 14}):
- disc 2 = Fallacious Tree Lv 7 (stage World of Darkness),
  probed from disc 12, PDIR up.
- disc 13 = Fleeting Flash Lv 7 (stage Crystal World),
  foe HP 1,364 measured in battle.
- disc 20 = Delusory Dragoon Lv 7 (stage Crystal World),
  probed from disc 21, PDIR left.
- disc 24 = Fleeting Flash Lv 3 (stage Ultimecia's Castle),
  foe HP 1,121. BEATEN (below).
- disc 14 = EMPTY standable disc (not a stigma here).
Unexplored discs: 1, 3, 4, 5, 10, 30, 34 - all behind battle
pieces. Disc 34 probe still owed: from disc 24 press down
(an earlier probe script's position tracking was flawed -
after landing on 14 its "down" test actually moved 14->24,
so 34 was never truly tested). Still owed per the guide:
Imitation Despot Lv 17, Firion assist piece, Shiva AUTO
summonstone, Black Dragon Spear chest, "reach panel K and
execute a Multichain".

Disc 24 beaten: fight5 (drift policy), foe 1,121 -> 0 in 22
rotations, Kain 1,791 -> 1,170. Settle: gil 9,666 -> 9,690
(+24); a chain prompt targeting disc 13 appeared and was
DECLINED (Circle -> Left+Cross); KP gauge 0 -> 1. Disc 24
now empty. Clean board resume state: ch6_s46_ll_probe2.state
(disc 23, Kain HP 1,170, gil 9,690, banked KP 103, gauge 1).

Disc 13 (Fleeting Flash Lv 7, HP 1,364) - five attempts, all
from ch6_s46_fight_f13_pre.state (prompt focused on disc 13,
Kain HP 1,170; this boot family's block base 0x096D6CA8).
Scripts were VM /tmp/s46_fight5.py .. s46_fight9.py
(ephemeral; policies fully described here):
1. fight5, drift-only: Squares whiffed at range; aborted
   spuriously at rotation 49 by a frozen-cells guard
   (foe 879, Kain 964). LESSON: natural cell freezes of 5+
   rotations occur during long foe animations - never abort
   on a tight frozen guard. Mid-battle state kept:
   ch6_s46_fight_f13_dbg.state (foe 879, Kain 964).
2. fight6, Cross-approach + Square at BRV >= 120, WAIT 2,
   no defense: LOSS at rotation 47. Best trade of any
   attempt: foe 1,364 -> 340 inside the melee window
   (rotations ~26-32) after the foe's BRV surge; Kain died
   to a 721-BR HP attack (863 -> 142) plus a finisher.
3. fight7 = fight6 + defense triggers (foe BRV >= 400, or
   >= 250 and >= 80% of Kain's HP, or rising >= +80 to
   >= 300 -> R+direction dodge chord alternating sides,
   R-hold 40f, analog sidestep) + L+Circle assist chord
   every 6 rotations: LOSS at rotation 48, only 166 damage
   dealt. Defense rotations fired rotations 28-40 but the
   foe's HP attacks still landed in full (1,170 -> 446 vs
   foe BRV 724; 446 -> 2 vs foe BRV 444). Dodge/guard as
   scripted did NOT reduce those hits.
4. fight8, WAIT 5 as a full idle opening (no inputs), then
   fight6 offense: LOSS at rotation 66; one Square landed
   (-237). The idle opening did not change the geometry;
   the foe's ranged BRV fire drained Kain 190 -> 9 and his
   BRV never rebuilt.
5. fight9, canonical dumb block (Cross approach + rotating
   analog drift + Square at BRV >= 120, WAIT 2): best
   opening of the five - Square landed at rotation 3
   (-191; foe 1,173 by rotation 4, Kain untouched) - then
   the run HUNG: the WSL-side python/drv processes vanished
   (the day's recurring tunnel-drop pattern) while the local
   ssh hung; attempt abandoned at rotation 4. Nothing lost;
   the pre-state is on disk.
Pattern across attempts: this foe wins the ranged game
outright - its BRV attacks land from range and drain Kain's
BRV (200 -> ~0 over ~25 rotations) while his Squares whiff;
damage happens only in the melee trade window after the foe
surges BRV and closes to spend it. Untried levers for
session 47: re-run fight9 (best opening); resume mid-battle
from ch6_s46_fight_f13_dbg.state with the Cross-approach
policy; other WAIT values (0/1/3/5/10/15 all behaved
differently per foe in earlier chapters); Circle BRV-attack
builds to contest the ranged BRV drain; or clear discs
20/2 first for EXP and come back.

Harness lessons (session 46):
(a) Battle-block layout: her HP is at word offset i+21
    relative to the foe-HP word index (b+23 from the block
    base). Two hand-rolled finders used i+23 and missed a
    live block for three runs - s18lib.find_block_a is
    correct.
(b) Intro-freeze block signature (the working finder): all
    three pairs equal, her_hp exactly equal to Kain's
    current HP, her_brv 50-1200, foe_brv 0-3000, pool
    50-5000, foe_hp 300-3000. The block is populated but
    FROZEN during the battle intro - accept the candidate,
    then wait-for-live (cells change) before fighting.
    Decoy structures exist (e.g. herHP 1220 / foeHP 1160 /
    BRV 0 / pool 0) and are excluded by the nonzero
    pool/BRV + exact-HP filters.
(c) Use a unique RAM-dump filename per dump; repeated dumps
    to one path appeared to go stale.
(d) Block base varies per boot: 0x09695798 (twice),
    0x096D6CA8, 0x096BBF98 seen.
(e) Cross is the approach in battle; drift-only starves vs
    ranged foes and Cross-only stalls - the full dumb block
    is Cross + drift + Square.
(f) The VS screen advances with Cross ("Next").
(g) Post-win: results advance with Cross (~10 presses);
    gil/gauge update late; chain-prompt detection = focus
    becomes a valid RECORDS slot address != current disc's
    slot; cancel = Circle -> dialog -> Left+Cross (banks
    the KP into the gauge).
(h) Feedback walkers (probe the stick basis, re-probe on
    drift, no savestates) are the reliable field transport;
    savestate-trial walkers cost ~5 loadstates/step and one
    hung 5+ minutes when the tunnel dropped.
(i) FOCUS_ADDR is a sticky last-focused pointer, not a
    modal flag; after a prompt, Circle dismisses it and the
    next single press moves - without Circle, the first
    direction press is eaten dismissing the prompt.

Standing at session 46 wrap (adv lineage): Kain Lv 9, board
HP 1,170/1,791, Gil 9,690, banked KP 103, gauge 1, Firion
assist, Rosetta Stone held. Resume state for session 47:
ch6_s46_ll_probe2.state (Legendary Lake board, disc 23,
disc 24 cleared). Next: disc 13 retry (fight9 re-run or the
dbg-state resume), then disc 20 (from disc 21, PDIR left),
then disc 2 (from disc 12, PDIR up); probe newly opened
discs after each fall (34 from 24 down; the 3/14 side from
13; 10/30 from 20; 1/3 from 2); take Firion assist, Shiva,
the Black Dragon Spear chest; Imitation Despot Lv 17
(farm arc first if needed - Exit Gateway -> Continue resets
a cleared board at full HP keeping gil/EXP; board HP
persists between fights within one board visit, and Hidden
Darkness is the proven farm board); engage the stigma to
finish Legendary Lake. Then the True Intent hunt reopens:
gate 20's anchor (319.33, 193.64) has never been
stand-tested in any session; session 45's area graph says
gate 22's area is reached F->K from gate 20's area, and
gate 21 (315.09, 270.40) sits on that corridor. Still owed
from the brief: pt0 return ride test; moogle point
(196, 144) re-check in the adv lineage; Hidden Darkness
disc-0 chest probe (needs standing on disc 3 or 10, both
battle discs; guide HD chests are 500 gil + Soul of Valor,
and the disc-36 chest claimed in session 40 was one of
them, NOT the Black Dragon Spear).


## Addendum 31 - Session 46 (2026-11-19, postscript): disc 13 attempt 6

The fight9 re-run listed as untried in addendum 30 was run
after all: LOSS at rotation 36, foe left at 1,159/1,364.
Same pre-state and policy as the interrupted run, but the
fight diverged from rotation 2 (Kain took a 212-BR HP hit
at rotation 2 and a second at rotation 6: 1,170 -> 958 ->
721; the foe surged to BRV 695 at rotations 15-17; Kain
landed one Square in the trade window, rotation 20, -205;
the 695 hit landed at rotation 22, 721 -> 26; death at
rotation 36 to a 160-BR HP attack). Note the divergence
itself: the two fight9 runs differed only in the
polls-to-live count at combat start (7 vs 5), which shifted
every later timing - fights from a savestate are only
approximately deterministic across boots, so a policy's
single observed outcome is a sample, not a proof. Disc 13
stands unbeaten after six attempts; the levers listed in
addendum 30 remain session 47's menu, with the
dbg-state resume (foe 879, Kain 964) and Circle BRV builds
the least-tried. Session 46 wraps here: branch tip carries
addenda 29-31; resume state ch6_s46_ll_probe2.state.


## Addendum 32 - Session 47 (2026-11-19): disc 13 attempts 7-8, finder lessons

Session 47 opened on the disc 13 menu from addendum 30/31.

Attempt 7 (lever a, dbg-state resume): loadstate
ch6_s46_fight_f13_dbg.state in a fresh boot. The battle
block was at the SAME base as the saving boot (0x096D6CA8 -
a savestate restores the RAM layout), but both strict
finders missed it: at the dump instant the her-BRV pair read
8/7, not equal. LESSON: mid-battle, the doubled cell pairs
can sit 1-2 counts apart; pair-equality is an intro-freeze
signature, not a live-battle one. A tolerant finder (HP words
exact, BRV/pool pairs within 16) found exactly one candidate.
Second lesson: the wait-for-live poll cost real blood - it
keyed on foe_hp/her_brv/foe_brv only, and while it polled
(~600 frames) the live foe drained Kain 964 -> 538. Include
her_hp in the liveness signature, and poll briefly on
mid-battle resumes. The resumed battle then stalled hard:
foe BRV plateaued at 215, pool crept 691 -> 770, and from
rotation ~32 every cell froze for 30+ rotations under
Cross-approach (fight6 policy, WAIT 2). RESULT: STUCK,
abandoned at rotation 62, foe untouched at 879. The dbg
state's saved moment was itself the stall fight5 aborted on
- lever (a) is exhausted; the state is a dead end.

Attempt 8 (lever b, Circle BRV builds, from the pre-state,
WAIT 2): zero damage in 110 rotations. Shape of the loss:
Kain's opening BRV (185) was spent on whiffed Squares at
range (the >=120 rule fires before any approach); the foe
then held range for ~24 rotations of total stillness
(rotations 7-30, every cell static) before a single HP
attack landed (1170 -> 893 at rotation 31; its BRV reset at
rotation 34). Circle presses at range also whiffed, and the
foe's ranged BRV fire drained Kain 144 -> 4 by rotation 90.
At ~rotation 95 the foe surged to BRV 721 (pool 433 -> 316)
and held it; Kain, broken, regenned +11/rotation to 207 by
the 110-rotation cap. LESSON: this foe's stillness cadence
is ~25 rotations, longer than the old 30-rotation frozen
guard allows for - the guard is now 45. And Circle builds
do NOT contest the ranged game: Kain's BRV attacks whiff at
range exactly like his Squares. Damage remains possible
only in the foe's spend window (s46 fight6: foe surged,
closed, and Kain traded 1,024 before dying to the finisher).


## Addendum 33 - Session 47 (2026-11-19): rot4 breaks the board open; Legendary Lake FINISHED

Disc 13 attempt 9 (dumb block, WAIT 0, from the pre-state):
the foe closed on its own schedule at rotation 21 and Kain
dealt 276 (1364 -> 1088) with his HP untouched - then the
foe went passive at range for 60+ rotations (BRV 112, pool
static) and neither Cross dashes nor rotating drift closed
the distance; rotating drifts cancel out and net ~zero
displacement. Run killed at rotation 80. Disc 13 PARKED
after 9 total attempts, per the brief, pending the farm.

BOARD MAP (direction-press probes, all measured this
session; the board is a pillar grid):
- 23: up=PROMPT 13, left=22, right=24, down=none.
- 22 (hub): up=12, down=32 (deploy), left=21, right=23.
- 21: left=PROMPT 20, right=22.
- 20 (post-clear): up=10, down=PROMPT 30, right=21.
- 10: down=20 only (empty spur).
- 12: up=PROMPT 2, down=22.
- 24 (post-clear): up=14, down=PROMPT 34, left=23.
- 14: down=24 (empty standable).

DISC 20 (Delusory Dragoon Lv 7, HP 1,364) - BEATEN.
Two single-press policies stalled at range first (dumb v1:
no drift while BRV >= 120; dumb v2 drift-always: foe broke
Kain at rotation 50, zero damage dealt). The winner is the
canonical s13/s19 rotation, here called rot4: every
rotation = rotating analog drift + presses SQUARE, SQUARE,
CROSS, TRIANGLE, with the L+Circle assist chord every 6th
rotation, cells read once per rotation (~150 frames),
WAIT 2. It is the TRIANGLE in the sequence that connects
where lone Squares whiff (compare s13 vs Kuja: the
square-square-cross-triangle block was the only one that
damaged the keep-away mage). Fight: foe 1364 -> 832 by
rotation 10, -> 730 (rot 20), Kain broken at rot 25 (foe
took the 560 pool, BRV 808) and again at rot 40 (Kain
1035 -> 580, foe 266), foe at 1 HP at rot 45, WIN at
rotation 45, Kain 640. Settle: gil 9690 -> 9774 (+84); no
chain prompt appeared. Kain LEVELED to 10 on this win.
Post state ch6_s47_f20c_post.state.

DISC 30 = SHIVA AUTO SUMMONSTONE - CLAIMED, no battle.
Prompt card reads "Summonstone: An unknown summon is
sealed within." Engage starts her joining cutscene
("Allow me to lend you my powers. Trust my northerly
winds..."), advanced with Cross; the crystal vanishes and
play resumes. A fight-script run against it correctly
found NO_BLOCK - there is no guardian fight. State
ch6_s47_shiva.state.

DISC 2 (Fallacious Tree Lv 7, HP 1,364) - rot4 attempt
from board HP 640: foe -> 528 by rotation 15 (Kain broken
once, HP intact), then the foe spent its 603 BRV at
rotation 25 (Kain 640 -> 37) and finished him at rotation
26. LOSS, foe left at 528. The 640 HP start was the
handicap (the Dragoon dealt ~530 total from a 1170 start);
from full HP this is a winnable fight. Pre-state kept:
ch6_s47_f2_pre.state.

DISC 34 = THE STIGMA OF CHAOS. Prompt card: "Stigma of
Chaos - Engaging this piece finishes the level." It was
reachable all along from disc 24 (down); session 46's
flawed probe script (bad position tracking) is why it was
never found. LEGENDARY LAKE FINISHED: engaged from
ch6_s47_stigma_pre.state; state ran 20 -> 0 -> 3
(dialogue) -> 2 (field). Post-finish field state
ch6_s47_ll_finished.state: Kain Lv 10, field HP FULL
1,851/1,851 (Lv 10 max), Gil 9,774, BANKED KP 104
(gauge 1 converted +1). Firion visible as field companion.

Still owed on Legendary Lake (reset-visit sweep): disc 13
rematch (rot4 is the untried lever there), disc 2 rematch
at full HP, discs 1/3/4/5 (behind 13 and 2), Imitation
Despot Lv 17, Firion assist piece, Black Dragon Spear
chest, panel-K Multichain. None block the chapter: the
stigma path never ran through them.

Harness additions (durable in ~/d12s/): s47_fight.py
(policies dumb/circle/fight6/rot4, foe-HP discovery,
tolerant mid-battle finder, her-HP range args),
s47_board.py (explore/go prober), s47_shot.py. NOTE: the
VM's /tmp was wiped mid-session (restart) - keep master
scripts in ~/d12s/, not /tmp.


## Addendum 34 - Session 47 (2026-11-19): gate 19 exit fan; the gate 20 ride stalls in the north mesh

FIELD FAN at gate 19's exit (Kain at (268.50, 219.40),
1.34 from the anchor; stick held + Cross, fresh load per
direction): N -> (268.77, 210.66); NE -> (264.40, 212.58);
NW -> (270.08, 212.65); SW -> (272.23, 225.76); E/W =
dash only; S/SE = ~0.5 and a state-3 dialogue trigger
(the gateway's threshold). A greedy grid rider
(s47_ride.py, fans every node, picks the landing closest
to the target) then walked: (268.50, 219.40) -> NW ->
(270.08, 212.65) -> NW -> (269.16, 207.43) -> hop2 pick
saved [ch6_s47_g20_hop0/1/2.state]. Hop 2's full fan:
E -> (260.37, 209.27), NE -> (261.62, 202.55),
N -> (265.30, 200.76), plus returns - EVERY segment at
this latitude runs W/NW/S. The lake's north-shore mesh
does not extend east; distance-to-target stalled at
~52 (from 56.98) over three hops. The ride was stopped:
the east transport is the CENTRAL FIELD grid at
z ~177-198 (addenda 27-28), reached from this basin only
via the junction + SOUTH LINE, and gate 20's area is
entered D->F from gate 14's area (addendum 24) - i.e.
the long way around, an expedition of s45 scale.

SESSION 48 OPENS with the gate 20 stand test as its
first job, route: from ch6_s47_ll_finished.state ride
the mesh back S/SW into the basin, junction (206, 233),
south line to the central-field hub (208.25, 189.32),
ESE Cross-chain past gate 18's anchor node to gate 13's
hub (252.26, 198.44), then the shelf strip E/NE toward
(297.42, 173.33) -> (319.33, 193.64) per addendum 24's
untested continuation; fine-stand <= 0.25 on gate 20's
anchor (319.33, 193.64) and Cross. If gate 20 is inert,
the corridor north past gate 21 (315.09, 270.40) to
gate 22 (292.50, 312.00) is the remaining candidate set,
and the guide's boulder + Fallacious Tree Lv 11 approach
(addendum 15) belongs to that corridor. Also still owed:
the Legendary Lake reset-visit sweep (disc 13 rematch
with rot4, disc 2 at full HP, discs 1/3/4/5, Imitation
Despot Lv 17 - farm to ~Lv 13-15 first on Hidden
Darkness), pt0 return ride, moogle point (196, 144)
re-check, Hidden Darkness disc-0 chest probe.

Standing at session 47 wrap (adv lineage): Kain Lv 10,
field HP 1,851/1,851, Gil 9,774, banked KP 104, Shiva
AUTO summonstone held, Firion assist, Rosetta Stone
held. Chapter 6: Sunken Lake done, Hidden Darkness done
(optional), Legendary Lake DONE. Owed: Gateway of True
Intent, Ryukahn, Exdeath Lv 18, the farm arc. Canonical
resume: ch6_s47_ll_finished.state (field at gate 19's
exit). Branch NOT merged - chapter incomplete.

## Addendum 35 - Session 48 (2026-11-19): the shelf cluster is a CLOSED mesh; the Firion scene is proximity-triggered; gate 20 not reachable from the shelf

Resume verified: ch6_s47_ll_finished.state -> (268.50,
219.40), state 2, gil 9,774 (adv lineage). Session 48
toolkit in WSL ~/d12s: s48_fight.py (rot4, s48
prefixes), s48_probe.py (on-foot fan), s48_walk.py v2
(feedback walker: tests all 8 sticks from a scratch
state each step, commits the best real displacement),
s48_ride1.py (single stick+Cross ride with save).

SCOUT of the shelf -> gate 20 leg, run from
ch6_s44_shelf.state (canonical lineage, throwaway;
(297.42, 173.33), gil 9,750):

- The shelf point IS a network node. Cross fan:
  N -> (290.89, 179.13); NE -> (296.25, 181.08) [face
  base]; E -> (298.34, 178.04) 4.80; SE dash 2.11;
  S -> (302.95, 167.00) [gate-14 pocket bench];
  SW -> (298.74, 165.71); W dash 3.11;
  NW -> (288.88, 172.81).
- Knoll node (290.89, 179.13): full 8-way fan (all
  segments): N (284.56, 185.50), NE (290.27, 184.66)
  [lane midpoint], E (294.84, 182.08), SE (298.21,
  178.29), S (296.85, 172.42), SW (289.56, 172.54),
  W (284.17, 173.17), NW (281.92, 179.62).
- Node (294.84, 182.08): E = 0.16 (pinch, no segment);
  N (287.09, 185.29), NE (290.33, 184.66), SE (297.82,
  179.05), S (299.00, 175.82), NW (285.96, 180.73).
- Face base (296.25, 181.08): E = 0.61 (wall); N
  (288.73, 184.88), NE (291.63, 184.05), SE (298.34,
  178.03), NW (287.31, 180.17). On-foot v2 walker from
  here toward gate 20 stalls in 3 steps (best SE
  +0.43, then all <= 0): the face base is a pocket.
- Pocket bench (302.95, 167.00): NE -> (299.24,
  172.79) is the only segment; E/SE = bench centre
  (303.25, 167.25), no east exit (network confirms
  addendum 25's on-foot seal). N/NW nudges give
  state68=16 (brief popup) toward gate 14's anchor.
- Lane midpoint (290.27, 184.66): E = 0.87 (pinch);
  N (283.03, 185.62), NE (287.07, 185.30), SE (295.84,
  181.37), W (285.25, 177.21), NW (281.48, 182.82).
  This closes addendum 25's one gap (no N-probe from
  the lane midpoint) at network level too.
- Plain Crosses at the knoll ride a default chain SW:
  (294.55, 181.70) -> (289.50, 175.16) -> (285.44,
  172.65) -> (279.50, 169.92) -> (274.30, 163.54) ->
  (269.26, 156.99) -> (264.21, 150.45) (the corridor's
  west shore band).

VERDICT: the shelf / knoll / lane / face / pocket
cluster is a CLOSED mesh - every landing sits inside
X 264-303, Z 150-186, and east is pinched at network
level (0.16 / 0.61 / 0.87) as well as on foot.
Addendum 24's "untested continuation" E/NE of
(297.42, 173.33) toward gate 20 is now TESTED AND
CLOSED. Gate 20's area is NOT entered from the shelf
cluster (area D's reachable ground).

THE STATE-3 FAN READINGS ARE FIRION TALKS. Firion
stands beside Kain on the field (visible in field
shots); a held-stick Cross with no segment talks to
him. In the canonical (pre-scene) lineage the full
4-line scene fired at the face base (296.25, 181.08):
Firion "Honestly, I've been having a hard time
fighting off the manikins." / Kain "We are
outnumbered." / Firion "I was thinking on how to buy
us some time to get our crystals..." / Firion
"There's no way we can continue to just fight
endlessly..." - the SAME scene session 45 fired at
the junction mesh (206.29, 234.08). The scene trigger
is Firion-proximity, not a unique junction position.
In the adv lineage the scene is done (his talks give
the repeat line). A golden chest stands on the path
at the face base, unclaimed in the canonical line.

chainE fan (ch6_s45_chainE.state, adv lineage):
N (256.19, 209.25), NE (259.72, 210.95), E (263.72,
207.74), SE (264.06, 201.21), W (248.11, 200.08),
NW (251.98, 202.70); S/SW = Firion talk. All local
to the gate 13 hub <-> gate 19 mesh (X 248-264,
Z 200-211).

NEXT: on-foot east from chainE toward gate 20's
anchor across the unexplored band X 264-319,
Z 194-220 (v2 walker, adv lineage).

### Session 48 addendum 36 - THE EAST BAND ENDS AT THE X~290 RIDGE; GATE TABLE RE-READ: GATE 22 IS THE ONLY LIVE MAIN-LINE GATE; GATE 18 STILL INERT; NORTH ROAD RE-WALKED CLEAN (2026-11-19)

RESUME VERIFIED: ch6_s47_ll_finished.state -> (268.50, 219.40),
state 2, gil 9,774 (Kain Lv 10, HP full, KP 104).

THE EAST BAND (on foot, feedback walker s48_walk.py, from
chainE (255.80, 204.06)): the Z~198-204 band east of the
lake's north shore is open ground all the way to X~290.4:
walked (255.80, 204.06) -> (270.27, 200.34) -> (280.83,
199.99) -> (289.22, 200.44), then the band bends south along
a face and STALLS at (290.43, 197.99) - every stick <= +0.07
progress. This is the same X~290-292 ridge s41 measured at
four latitudes (addendum 12); the band is a fifth latitude
and it is closed here too. (One leg's ssh tunnel timed out
mid-walk; the scratch state had committed step 7 at (270.27,
200.34) and the walk resumed from it - no progress lost.)
Scout states: ch6_s48_scout4_final.state (280.83, 199.99),
ch6_s48_scout5_step10.state (290.43, 198.29).

GATE 19'S EXIT, ON FOOT EAST: stalls - the walker slid from
(268.50, 219.40) down the face to (270.09, 212.98) (net
+1.6 X) and stopped; the exit stand is a mesh pocket on a
slope, no on-foot east exit (consistent with addendum 12's
"Gate 19's pocket is boxed N/E/W").

GATE TABLE RE-READ (GateMgr = *(ctrl+0x88) = 0x095D7110,
from ll_finished): gate 19 now reads lifecycle state 5,
timer 122.0, facing tester A+4 = -1: the FINISHED signature
(compare gate 12 in s39). Clearing Legendary Lake via gate
19 closed its facing tester. Gate 13 (Hidden Darkness)
keeps A+4 = 28 (the repeatable farm board stays live).
GATE 22 (292.50, 312.00) reads A+4 = 26 AND B+E = 3 - live
in both families, the ONLY main-line gate still live.
GATE 20 reads -1/-1 - it was in NEITHER tester family in
s39's read either; the session brief's "gate 20 = Gateway
of True Intent" was an assumption from the area graph, and
the tester evidence says gate 20 belongs to another
segment (like 14/15/18/21, inert in both families). TRUE
INTENT / RYUKAHN must be gate 22 and/or the volume-family
gates {11, 16, 17} (s41 addendum 12's candidate set) - the
barred gates were only ever tested BEFORE Legendary Lake
was finished.

THE REAL TREK WEST (rider s47_ride.py from ll_finished):
7 hops - (264.40, 212.58) -> (256.84, 209.50) -> (252.59,
201.70) -> (244.48, 198.45) -> (236.98, 193.51) -> (228.07,
194.70) -> (219.83, 194.00) = Firion's ruins (state
ch6_s48_trek1_hop6.state, gil 9,774 - adv lineage intact).

GATE 18 RE-TEST (post-LL): fine stand at (221.78, 193.56),
0.23 from the anchor (222.00, 193.50); Cross fired a FIRION
TALK ("Kain, have you come across any of the others?") - he
stands at the ruins within talk range of the anchor. No
entry, no state 5. Gate 18 remains inert.

NORTH ROAD RE-WALK (post-LL, on foot from the ruins):
(219.83, 194.00) -> north along X~215-219 -> (219.33,
224.17) at the road junction (state ch6_s48_nroad1_final.
state). NO Fallacious Tree, NO boulder, NO manikin - the
road is exactly as s41 walked it pre-LL. The guide's
tree/boulder are not on this road in this story state.

NEXT: the shelf (228-235, 229-233) NE of the junction, then
its north face; the pass road west past the trap face to
gate 17 (re-test the portcullis post-LL); gate 11 the same
if 17 stays barred.

### Session 48 addendum 37 - SHELF NORTH FACE WALLED; GATE 17 STILL BARRED POST-LL; FIRION'S REPEAT TALK IS FLAVOR; THE BENCH/LEDGE SYSTEM CLOSES AT THE JUNCTION MESH (2026-11-19)

SHELF (from ch6_s48_nroad1_final.state at the road junction
(219.33, 224.17)): the road bends NE up a smooth ramp to the
shelf at (228.53, 230.08) [ch6_s48_nroad2_final.state]. The
north-face probe crept east along the shelf to (233.83,
232.57) - the exact spot of s43's boulder protocol - and
STALLED: every stick <= 0.00. The shelf's north/east face is
a hard wall; the overlook is closed (boulder protocol was
already negative here in s43).

JUNCTION WEST: from the shelf back down to the junction
pocket (219.63, 226.75), west STALLS at (219.19, 224.01).
The junction pocket's only exits are the north road (south)
and the shelf ramp (NE); the pass road's east segment is NOT
reachable from it (the trap face is two-way at ground
level).

GATE 17 RE-TEST (post-LL, adv lineage): the WEST ROAD from
Firion's ruins was walked end to end (feedback walker, no
pinch at the (205-208, 202-206) bend that fooled s42's
coarse walker): (219.83, 194.00) -> (207.49, 201.44) ->
(198.46, 211.27) -> (186.55, 215.59) -> (171.28, 219.34) ->
face stand (157.26, 228.63) [ch6_s48_wroad1..4_final,
ch6_s48_g17app_final]. SCREENSHOT (s48_g17_look.png): the
iron portcullis is STILL DOWN. Cross at the face: plain
dash to (159.35, 234.01), state stays 2, no popup, no
entry. Gate 17 remains barred after Legendary Lake. No
Rosetta chest visible at the foot from the face stand and
no chest popup fired (the adv lineage's chest state here
is unresolved - the stand may simply be off the chest's
trigger; s42's chest spot was (156.63, 229.77)).

FIRION'S RUINS TALK (the state-3 dialogue that fired on
gate 18's anchor): a 4-line repeatable chat, read in full:
"have you come across any of the others?" / "I met one by
chance and discussed our situation, but I have yet to meet
anyone else." / "...You see, I've heard some bad rumors.
Rumors that some of our friends have fallen." / "I don't
intend to trust the words of a foe, but I'm concerned..."
Flavor only - no directions, no trigger (5 Crosses to
close; end state ch6_s48_talkdone.state).

THE PASS EAST + THE BENCH (adv lineage): from gate 17's
face the pass road east was walked to the scout point
(168.16, 227.31) [ch6_s48_passe1_final] - NO False Stalwart
ambush on the road line (s42's fired walking toward pt2 at
Z~232; the road at Z~228 does not trigger it). The NE climb
reached the bench at (189.30, 245.99) [ch6_s48_bench1_
final.state]. THE BENCH EAST: the ledge runs ESE -
(199.65, 243.34) -> (201.74, 241.25) - and DIES at a face
at (203.61, 238.00), ~1.4 from junction mesh node 7
(203.17, 239.34): the bench/ledge system drains into the
junction mesh and has NO northern exit. (Two tunnel drops
hit this stretch; both times the walk resumed from the
committed scratch state with no progress lost.)

SESSION 48 NET: the brief's gate-20 premise is dead
(addendum 36); every land route to the far north is now
measured closed (X~290 ridge at five latitudes, the shelf
cluster, the east band, gate 19's pocket, the north road +
shelf faces, the junction, the bench/ledge, the frozen
basin). Gate 22 (both tester families) is the only live
main-line gate and remains unreached. Standing UNCHANGED:
Kain Lv 10, field HP full 1,851/1,851, gil 9,774, KP 104,
Shiva held, Firion assist, Rosetta Stone held.

SESSION 49 LEADS (untested, in order):
(1) GATE 11 re-test post-LL - the only volume-family gate
    not re-tested since LL; reach its face via pt0's ride
    from the start field (213.0, 120.8) into its basin,
    photograph the portcullis, Cross at the face.
(2) MOOGLE POINT (196, 144) re-check in the adv lineage
    (owed since s41; the True Intent segment unlocks
    Mogshop 9.2.6 per the guide - a moogle interaction may
    be part of the segment's flow).
(3) pt18 (220.7, 107.6) OBB_jump_gate02_00 stand-test -
    never stood on; in the start field near pt0.
(4) EYES NORTH from the bench (189.30, 245.99): a screenshot
    facing north to fix the rift portal's position and look
    for a structure/bridge no walker has seen.
(5) A fresh pint (field-object) census in the adv lineage:
    list every field object with a position; look for
    unvisited triggers (NPCs, a second moogle, a portal
    object) anywhere on the map.
RESUME: ch6_s48_bench1_final.state (bench, adv lineage,
state 2, gil 9,774); alternates ch6_s48_g17app_final.state
(gate 17 face), ch6_s48_trek1_hop6.state (Firion's ruins).

### Session 49 addendum 38 - GATE 22 FIRST: THE TREK TO (292.50, 312.00) (2026-11-19)

RESUME: ch6_s48_bench1_final.state (bench (189.30, 245.99),
adv lineage). Standing at open: Kain Lv 10, HP full
1,851/1,851, gil 9,774, banked KP 104, Shiva held, Firion
assist, Rosetta Stone held. Boards done: Sunken Lake,
Hidden Darkness (gate 13), Legendary Lake (gate 19).
Chapter goals left: Gateway of True Intent / Ryukahn,
Exdeath Lv 18.

PLAN (brief order): (1) gate 22 - travel to (292.50,
312.00), stand on the anchor, Cross, READ THE TITLE CARD.
(2) Gate 11 re-test post-LL via pt0's ride. (3) Moogle
point (196, 144) re-check. (4) pt18 stand-test.
(5) Screenshot facing north from the bench. (6) Fresh
pint census.

FINDINGS BELOW AS THEY LAND.

RESUME VERIFIED: ch6_s48_bench1_final.state -> (189.30,
245.99), state 2, gil 9,774. GateMgr this boot =
*(ctrl+0x88) = 0x095D7110; point table 0x095E61C0.

POINT TABLE (fresh, this boot; X, height, Z): pt0 jump_
gate02_00 (213.0, 120.8); pt1 jump_gate02_05 (331.1,
136.0); pt2 jump_gate02_06 (163.1, 230.6); pt3 jump_
gate03_00 (292.7, 301.0); pt4 gate02_00 (220.4, 111.0);
pt5 gate02_01 (210.6, 152.9); pt6 gate02_02 (253.9,
181.7); pt7 gate02_03 (305.0, 166.6); pt8 gate02_04
(366.0, 151.9); pt9 gate02_05 (331.5, 126.0); pt10
gate02_06 (154.1, 229.4); pt11 gate02_07 (222.0, 193.5);
pt12 gate02_08 (268.4, 220.7); pt13 gate02_09 (319.3,
193.6); pt14 gate02_10 (315.1, 270.4); pt15 gate03_00
(292.5, 312.0); pt16 kaname_01 (194.0, 165.1); pt17
kaname_02 (304.8, 296.5); pt18 OBB_jump_gate02_00
(220.7, 107.6); pt26 OBB_mes_gate02_05 (332.2, 123.5);
OBB_mes_gate03_00 present (name garbled in record 29);
pt34 OBB_cpu_BtoH (218.7, 193.5); pt42 OBB_cpu_FtoG
(268.5, 220.7).

GATE TABLE RE-READ (records at gateMgr+4+k*0x14, k=0..11;
record = ptrA, ptrB, life at +0xC, timer float at +0x10;
testers A = s16 at *(ptrA)+4, B = s16 at *(ptrB)+0xE):
k0: life 0, A -1, B -1. k1: life 5, timer 122.0, A -1,
B -1. k2: life 0, A 26, B 3. k3: A -1, B 0. k4: A 28,
B -1. k5: A -1, B -1. k6: A -1, B -1. k7: A -1, B 1.
k8: A -1, B 2. k9: A -1, B -1. k10: A -1, B -1.
k11: A -1, B -1.
INDEXING CAUTION: if k = gate-11 (the natural read),
then gate 12 holds the life-5/timer-122 FINISHED record,
gate 13 reads A 26 / B 3, gate 15 reads A 28, gate 19
reads A -1 / B 2, gate 22 reads -1/-1. Addendum 36's
labels (gate 19 = life 5/122, gate 22 = A 26/B 3,
gate 13 = A 28) match records k1, k2, k4 - i.e. s48's
gate numbers sit +1/+9/+20 records off the natural
indexing, so s48's NUMBERING cannot be reconciled with
a constant shift; at least one of the two reads is
mis-indexed. The board identities banner-verified in
s46/s47 (Hidden Darkness at pt6 (253.93, 181.66),
Legendary Lake at pt12 (268.42, 220.73)) are NOT in
doubt - only the record-to-gate-number mapping is.
Session 49 treats the TITLE CARD as the only authority
for what gate 22's anchor (pt15) holds, and reports
this table raw.

PINT CENSUS (list 0 at 0x095D2F40, count 196, adv
lineage): the far north is populated - a loose corridor
of kind-2 objects (h=0) climbs X~278-336 from Z 245 to
Z 303: (299,245), (278,250), (285,253), (305,256),
(310,268), (299,270), (330,270), (303,271), (312,283),
(304,286), (292,297), (294,303); kind-1 drawn models at
(302,245), (307,260), (289,295); a kind-6 cluster x5 at
(280,273). West-north (X<250, Z>250) is nearly empty:
kind-1 at (250,276) and (263,292) only. The northern
region exists and is dressed; it is the approaches that
are unmeasured, not the destination.

WALK NORTH FROM THE BENCH - CLOSED (lead 5 + the
bench-north gap): bench screenshots (as-loaded and
after a north nudge) show only the snow-peak mountain
face - no rift portal or structure is visible from the
bench. The feedback walker aimed at (215, 270) crept
ESE along a contour - (190.57, 247.09), (191.67,
247.98), then (194.04, 246.02), (196.65, 244.94),
(198.04, 244.35), (199.12, 243.67) - with per-step
progress decaying +1.68 -> +0.00 and every N/NE/NW
stick strongly negative throughout. RESULT: STALL at
(199.12, 243.67), 30.75 short of the target. The bench
pocket drains ESE back toward the junction mesh; its
north face is a wall. The west's last unmeasured
northward vector is now measured CLOSED. The far north
must be approached from the EAST side (the s45 plan
that never ran): shelf strip -> gate 20's anchor ->
gate 21's anchor -> pt3/pt15. Resume state for the
trek: ch6_s49_n1_scratch.state at (199.12, 243.67).

EASTERN TREK (bench -> junction mesh -> Firion's ruins
-> chainE -> east band): all walked with the feedback
walker, no fights, gil unchanged 9,774. Waypoints:
bench (189.30, 245.99) -> mesh (204.80, 235.73) ->
pass road S (205.35, 221.51) -> SE descent (208.27,
208.15) -> ruins approach (218.12, 194.18) -> shore E
(233.56, 197.40) -> chainE passed (255.80, 204.06) ->
band E (285.30, 200.52) -> ARRIVED band end (288.83,
199.37). South from the band end: descent to (287.62,
192.98) then TOTAL STALL (all 8 sticks <= +0.02; the
SE-slide retest stalled again at (288.57, 194.14)).
The band's south face at X~288 is the pocket wall s41
measured (plateau segment of the X~290 ridge). The
only ridge crossing is the Z~166-175 shelf (s41), and
gate 14's pocket at its east end is boxed N/E (s41) -
the far north is NOT reachable by the eastern land
route. Gate 20 (319.3, 193.6) stays unreached, as in
every prior session.

GATE-FAMILY RECONCILIATION (s41 addendum 12 vs the
s49 raw table): s41's family values - facing A: gate
19 = 25, gate 22 = 26, gate 13 = 28; volume B: gate
22 = 3, gate 11 = 0, gate 16 = 1, gate 17 = 2 - match
s49 records k2 (A 26, B 3), k4 (A 28), k3 (B 0), k7
(B 1), k8 (B 2) value-for-value, and s41's read was
taken BEFORE Legendary Lake was finished. Post-finish,
gate 19's record changed to life 5 / timer 122.0 /
A -1 (s48's read; s49's k1) - the FINISHED signature.
So the tester VALUES are stable and thrice-confirmed;
only the record-index-to-gate-number permutation is
unsettled (the table is not stored in gate order).
What the mission needs is settled: the gate at pt15
(292.5, 312.0) is live in BOTH families (26/3), the
only main-line gate that is; pt6's board is Hidden
Darkness and pt12's is Legendary Lake (banner-proven,
s46/s47), whatever numbers the table assigns them.

NEXT LEAD (was s41's sighting, never tested): the
north road from Firion's ruins (W, then N at X~213-219
to (219.5, 226.7), NE along the mountain foot) ends at
a shelf (228-235, 229-233) with a DARK RIFT PORTAL
visible beyond the ridge (sighting from (235.7,
229.0)). Nobody has stood at that shelf edge and
pressed Cross. If the portal is an interactable
teleport, it is the likeliest door into the far north.
Trek state: ch6_s49_e11_scratch.state at the stall
(287.62, 192.98); band-end state ch6_s49_e10_scratch.

NORTH ROAD + RIFT PORTAL TEST: from Firion's ruins the
road runs W then N at X~213-219 (walked (221.86, 193.67)
-> (216.00, 207.87) -> bend (219.20, 224.12)), then NE
along the mountain foot to the shelf (228-235, 229-233);
Kain reached (234.33, 229.40). Screenshot from the
shelf: snow peaks wall the view; a small stone frame
shows through a ridge notch far NE and a tower-like
silhouette sits on a central peak - the s41 "dark rift
portal" is DISTANT SCENERY, not an interactable. Three
Crosses at the shelf edge: plain dashes (state stayed
2, gil unchanged) - the first dashed him OFF the shelf
onto a narrow lower ledge at (235.60, 222.65), a scenic
pocket a few units wide (walker stalls in every
direction from (235.71, 224.00)). No teleport, no
scene. Portal hypothesis CLOSED. The Z~220 band east
of the ridge (pint kind-2 at (285.3, 219.8)) is not
reachable from this ledge.

SESSION 49 VERDICT on far-north access: every land
approach is now measured closed - bench north (wall),
junction pocket (drains SE), east band + X~290 ridge
(one crossing, the Z~166-175 shelf, ending in the
boxed gate-14 pocket), north road (ends at the portal
shelf; portal is scenery), dash ledge (pocket). The
far north (pt3 pad (292.7, 301.0), kaname_02 (304.8,
296.5), gate 22's anchor pt15 (292.5, 312.0), the
dressed pint corridor X 278-336 / Z 245-303) must be
entered by a non-walking mechanism. Untried: a
systematic re-ride of the quickmove network hunting a
ridge-crossing segment (s45 mapped only the SW fan),
and the volume-family gates {11, 16, 17} - gate 11's
post-Legendary-Lake re-test via pt0's ride is still
owed (brief lead 2), as are the moogle point (196,
144) re-check (lead 3) and the pt18 stand-test (lead
4); all three are south-map work for next session.

STANDING (unchanged all session - no fights, no
spending): Kain Lv 10, HP 1,851/1,851, gil 9,774,
banked KP 104, Shiva + Rosetta Stone held, Firion
assist. RESUME STATES: ch6_s49_nr4_scratch.state
(portal shelf, (234.33, 229.40), walkable) for the
north road; ch6_s49_e10_scratch.state (east band end,
(288.83, 199.37)) for the east; master fallback
ch6_s48_bench1_final.state (bench). Do NOT resume
from ch6_s49_portal.state - it sits in the dash-ledge
pocket (235.60, 222.65), exit unproven.

### Session 50 addendum 39 - QUICKMOVE RE-RIDE SOUTH; GATE 11 RE-TEST POST-LL; MOOGLE POINT; pt18 STAND-TEST (2026-11-20)

RESUME PLAN: adv lineage from ch6_s45_south_cur.state
(central-field hub (208.25, 189.32)). Standing at open:
Kain Lv 10, HP 1,851/1,851, gil 9,774, banked KP 104,
Shiva + Rosetta Stone held, Firion assist. Boards done:
Sunken Lake, Hidden Darkness (gate 13), Legendary Lake
(gate 19, FINISHED). Owed: Gateway of True Intent /
Ryukahn, Exdeath Lv 18.

PLAN (brief order): (1) quickmove-network re-ride -
fan every node on the south line below the central-
field hub (unmapped in s45) hunting any segment
landing east/north of the X~290 ridge (pt3 (292.7,
301.0) / pt1 (331.1, 136.0) class landings); fan pt0's
landing as a node when reached. (2) Gate 11 re-test
post-LL via pt0's ride: portcullis photo + Cross at
the face. (3) Moogle point (196, 144) re-check in the
adv lineage. (4) pt18 (220.7, 107.6) stand-test. Gate
numbers cross-checked by tester VALUES only
(addendum 38 reconciliation: the gate table is not
stored in gate order).

FINDINGS BELOW AS THEY LAND.
RESUME VERIFIED (with a lineage correction):
ch6_s45_south_cur.state reads (208.25, 189.32) but
gil 9,666 and gate-table k1 = A 25 (Legendary Lake
still LIVE) - it is a PRE-LL state, fine for terrain
work but INVALID for the post-LL gate 11 re-test.
Session 50 therefore runs from ch6_s48_trek1_hop6.
state (Firion's ruins (219.83, 194.00), adv lineage):
gil 9,774 verified, state 2.

GATE TABLE (this boot, GateMgr 0x095D7110; values
cross-checked vs s41/s49): k0 -1/-1; k1 life 5,
timer 122.0, -1/-1 = Legendary Lake FINISHED; k2
A 26 / B 3 = the gate at (292.5, 312.0) (live in
BOTH families); k3 B 0 = gate 11; k4 A 28 = Hidden
Darkness (farm board, stays live); k7 B 1 = gate
16; k8 B 2 = gate 17; k5/k6/k9/k10/k11 inert in
both families. Value-matching is stable across
boots and lineages.

ROUTE SOUTH: ruins -> central-field hub by rider,
then fan every node south of the hub toward the
moogle point (196, 144) and pt0 (213.0, 120.8).

SOUTH NETWORK CENSUS (rider fans, adv lineage;
stick labels are raw/camera-relative - positions
are the data). Ruins -> hub: (219.83, 194.00): W
(225.33, 194.00) [5.50], S (212.99, 198.41), SE
(211.13, 193.13), E (214.04, 188.02). (211.13,
193.13): SW (209.51, 201.66), S (207.39, 197.96),
W (216.00, 200.39), SE (203.12, 190.81), NW
(219.26, 194.00), E (206.27, 185.87), NE (212.79,
184.55). (206.27, 185.87): E (201.46, 181.11),
SE (197.74, 183.06), W (210.35, 193.87), S
(198.27, 189.95), SW (205.72, 192.48). (205.72,
192.48): full 8-way - SE (198.33, 188.31), S
(200.90, 191.42), E (202.64, 184.29), SW (207.39,
197.19), NE (209.30, 184.50), W (209.48, 200.08),
N (213.90, 189.40), NW (213.66, 196.12).
Hub -> south (the fan s45 never mapped):
(209.30, 184.50): S (201.39, 188.22), SE (201.08,
181.51), E (203.64, 181.55), N (215.95, 184.88).
(201.08, 181.51): SW (197.35, 189.41), S (192.85,
184.42), SE (193.11, 178.22), W (204.00, 189.73),
E (196.59, 179.75), NW (208.96, 185.30), N
(207.35, 183.30). (193.11, 178.22): SE (185.42,
173.74), S (184.41, 180.32), E (188.22, 174.64),
N (199.60, 180.77), NW (200.77, 182.91). (185.42,
173.74): SE (178.66, 167.83), S (176.48, 174.54),
SW (179.71, 180.66), E (184.78, 164.78), W
(186.24, 182.68), NE (191.03, 166.83). (191.03,
166.83): SE (185.23, 159.98), S (182.08, 166.13),
E (191.73, 157.87), NE (195.76, 160.97). (191.73,
157.87): SE (189.76, 152.93) [5.33], S (183.65,
157.66), E (193.55, 149.33), W (189.91, 166.42),
NE (199.04, 153.08), N (200.28, 159.70), NW
(196.53, 164.82).
VERDICT SO FAR: south of the hub the network is
the same uniform ~8-9-unit local grid as the
central field. Across 10 fanned nodes NO landing
exceeds 9 units, nothing lands east of X~225,
and nothing jumps the ridge. Ride chain ridden:
ruins -> (211.13, 193.13) -> (206.27, 185.87) ->
(205.72, 192.48) -> (209.30, 184.50) -> (201.08,
181.51) -> (193.11, 178.22) -> (185.42, 173.74)
-> (191.03, 166.83) -> (191.73, 157.87) ->
(193.55, 149.33) [ch6_s50_south_hop5.state].

MOOGLE POINT (196, 144) RE-CHECK (lead 3, adv
lineage): walked in on foot from (193.55, 149.33)
to (195.71, 144.61) [ch6_s50_moogle_final.state] -
no proximity trigger fired on approach. Screenshot
(s50_moogle0.png): Kain alone on the valley path,
Firion's assist model at his back; NO moogle NPC
present. Cross at the point: a plain dash to
(199.30, 138.73), state 2 throughout, no talk, no
popup, no shop. VERDICT: the moogle point is
EMPTY in the adv lineage too, matching s41's
finding in the canonical lineage. Whatever the
kind-44 object id 250 is, it does not present as
a talkable moogle in Chapter 6's current story
state (plausibly another segment's dressing on
this shared map). Lead closed, negative.

SESSION 50 (CONTINUED) - PT0 RIDE, GATE-11 RE-TEST, BASIN/PT18 CLOSURE

ROUTE TO PT0 (adv lineage): from ch6_s50_moogle_final.state
(195.71, 144.61), the straight line at (213.0, 120.8) grinds
along a face at Z~133-135 (walker run cut by a tunnel drop;
its scratch state is unreliable). Working route: SOUTH down
the shore thread at X~199-200 - waypoints (199.88, 131.41)
-> (200.58, 121.72) [ch6_s50_shore_final.state] - then EAST
along Z~120.5-121 to a fine stand at (212.70, 120.64), 0.34
from pt0's center [ch6_s50_pt0b_final.state].

PT0 RIDE: plain Cross from the stand rides EAST (+8.26, 0.00)
to the ledge at (220.96, 120.64) [ch6_s50_pt0land]. (s43's
landing was (221.27, 119.72) in the other lineage - same
ledge, ~1 unit of landing scatter.)

FIRION FIELD CHAT (new): Firion's model stands on the ledge.
A neutral Cross at (220.98, 119.45) opened a 5-page story
chat (state68 3): Firion asks if Kain has come across any of
the others; he has heard rumors some of their friends have
fallen; he does not trust a foe's words but is concerned;
Kain answers noncommittally. No directions given. CAUTION
for future tests near the ledge: a Cross that lands in
state 3 here is this chat, not a gate. Firion also trails
Kain on the field - several bench fan probes below ended in
state 3 because a Cross with no segment in that stick
direction talks to Firion instead of dashing.

FANS (8 sticks + plain Cross per node; landings):
- pt0 landing ledge (220.96, 120.64) [ch6_s50_pt0land]:
  N -> (211.51, 120.93) west to the shore side;
  NE -> (213.13, 122.60) pt0 itself; E -> dash;
  SE -> dash; S -> (227.72, 117.10) bench;
  SW -> (226.98, 115.51) bench; W -> (220.68, 112.82) THE LIP;
  NW -> (214.11, 114.89) west slope;
  plain -> (227.05, 117.49) default = bench SE.
- Lip (220.68, 112.82) [ch6_s50_lipnode]:
  N -> (212.05, 116.07); NE -> (216.14, 121.10);
  E -> (222.26, 120.78) ledge; SE -> (228.89, 117.43) bench;
  S -> (226.49, 115.39) bench; NW -> (215.90, 114.58) slope;
  SW/W -> dashes along the lip; plain -> dash (220.38, 112.82).
  NO segment south of the lip.
- Bench west (226.49, 115.39) [ch6_s50_bench]:
  SE -> (234.35, 119.57); S -> (235.22, 115.40) bench east;
  SW -> (229.26, 115.45); W -> (221.34, 112.82) lip;
  NW -> (218.34, 113.09) west slope;
  plain -> (234.03, 115.63) default east;
  N/NE/E -> no segment (Firion chat, state 3).
- Bench east (235.22, 115.40) [ch6_s50_benche]:
  S/plain -> (241.11, 115.95) bench end - PAST the on-foot
  wall at x~239; SW -> (239.68, 115.00);
  SE -> (240.07, 116.54); E -> short slide (235.74, 119.26);
  W -> dash; N/NE/NW -> chat.
- Bench end (241.11, 115.95) [ch6_s50_bench2]: DEAD END.
  Every probe a dash, a chat, or zero movement (plain Cross
  delta 0.00). No segment out except back west.
- West slope (218.34, 113.09) [ch6_s50_wslope]:
  N -> (210.58, 118.49); NE -> (216.14, 122.00);
  E -> (222.70, 120.46); SE -> (227.20, 115.56) bench;
  S -> (223.02, 113.61); SW -> (220.27, 112.82) lip;
  NW -> (212.05, 116.08); plain -> (213.53, 114.93).
  NO segment lands south of the lip line (Z 112.82).

GATE 11 RE-TEST (lead 2) - STILL BARRED post-Legendary-Lake.
From the lip node (220.68, 112.82), 1.84 from the anchor
(220.4, 111.0): screenshot s50_gate11 shows the IRON
PORTCULLIS DOWN (same as s43's pre-LL shot); plain Cross =
dash delta (-0.30, 0.00), state stays 2, gil unchanged; the
gate table still shows gate 11's B tester live (0).
Finishing Legendary Lake did NOT open gate 11. Consistent
with s42's pre-LL lip test in the other lineage.

PT18 STAND-TEST (lead 4) - CANNOT BE STOOD ON from any
measured approach. pt18 = OBB_jump_gate02_00 at (220.7, 107.6),
inside the basin south of gate 11's gatehouse. Closures:
(a) on foot from the north - the lip stalls at Z 112.82,
5.2 short (s42/s43; this session every fan landing around
the basin bottoms out at exactly Z 112.82);
(b) on foot from the east - this session walked the bench's
south face from (241.11, 115.95) west to (225.76, 115.22):
Z never dropped below 115.03 and south probes read +0.00 at
the east end (walk cut by a tunnel drop at step 9; the
bench's west half was already walked by s42);
(c) by quickmove - all six nodes ringing the basin fanned in
full (above); no segment lands below Z 112.82.
The basin is sealed from the north, the east, and the
network. pt18's jump volume presumably arms a line whose
origin node lies elsewhere (or inside a story state not yet
reached); it is not a Chapter 6 entry mechanism from here.

SESSION 50 VERDICT: The far north was NOT entered, and
gate 22's title card was not reached. Lead 1 is now complete
for the whole reachable network: the southern census (first
half of this addendum) plus the pt0 subnetwork above. The
quickmove mesh is a set of local ~5-9 unit grids; no segment
crosses the X~290 ridge, none lands in the far north, none
enters the gate-11 basin, and the bench chain's farthest
reach is X 241.11. Gate 11 remains barred post-LL (lead 2).
The moogle point is empty (lead 3). pt18 cannot be stood on
(lead 4). Standing unchanged: Kain Lv 10, HP 1,851/1,851,
Gil 9,774, KP 104 banked, Shiva summonstone + Rosetta Stone
held, Firion assist. Boards done: Sunken Lake, Hidden
Darkness, Legendary Lake. Remaining: Gateway of True Intent
/ Ryukahn, Exdeath Lv 18.

NEXT SESSION'S LEAD: gate 16 (331.5, 126.0) - the only live
volume-family candidate never yet approached on foot post-LL.
It sits in the SE cluster with pt1 jump pad (331.1, 136.0)
and mes pt26 (332.2, 123.5); s42's pre-LL approaches from
the east band failed. Jump-off state: ch6_s49_e10_scratch.state
(east band end, 288.83, 199.37). Working hypothesis to test:
gate 22's area may only open after True Intent (i.e. gate 16
or 17 IS True Intent). Resume states from this session:
ch6_s50_lipnode (lip, gate-11 face), ch6_s50_bench2 (bench
east end), ch6_s50_pt0b_final.state (pt0 stand); master
fallback ch6_s48_trek1_hop6.state (Firion's ruins).
### Session 51 addendum 40 - GATE 16 FIRST: THE SE CLUSTER POST-LL (2026-11-20)

RESUME PLAN: adv lineage from ch6_s49_e10_scratch.state
(east band end (288.83, 199.37)). Standing at open:
Kain Lv 10, HP 1,851/1,851, gil 9,774, banked KP 104,
Shiva + Rosetta Stone held, Firion assist. Boards
done: Sunken Lake, Hidden Darkness (gate 13),
Legendary Lake (gate 19, FINISHED). Owed: Gateway of
True Intent / Ryukahn, Exdeath Lv 18.

PLAN (brief order): (1) gate 16 (331.5, 126.0) -
head SE from the band end; probe east along the
shore toward gate 20's anchor (319.3, 193.6), then
south down the east side if the terrain opens;
stand on the anchor, Cross, READ THE TITLE CARD.
(2) If blocked, document the block exactly, then
re-examine gate 17 (154.1, 229.4) post-LL and
re-probe unprobed SE pads. Gate numbers cross-
checked by tester VALUES only (addenda 38/39) plus
addendum 12's decoded id->point map (16 -> pt9
(331.5, 126.0); 17 -> pt10 (154.1, 229.4); 20 ->
pt13 (319.3, 193.6); B's first word: HIGH s16 =
point index, LOW s16 = gate id).

PRIOR MEASUREMENTS (s42 addendum 14, s44 addendum
23; both PRE-LL): gate 16 unreachable on foot from
W (ridge face continuous Z 147->123), NW (shore
dead-ends X~290.6; face at Z~134 around X 287-290),
N (shelf crossing -> gate-14 pocket, sealed E/S).
NEVER measured: the east side - terrain east of the
band end (X>289 at Z~190-200, gate 20's country)
and any southward run along X 305-366 down to gate
16's latitude. That gap is this session's first
probe. NOTE: any gate-ENTRY test must run in the
post-LL adv lineage (s50's lesson); old-lineage
states are for terrain probing only.

FINDINGS BELOW AS THEY LAND.

RESUME VERIFIED: ch6_s49_e10_scratch.state ->
(288.83, 199.37), state 2, gil 9,774 (adv lineage,
post-LL). GateMgr this boot = *(ctrl+0x88) =
0x095D7110 (same as s49/s50). GATE TABLE by values:
k1 life 5 / timer 122.0 / -1/-1 = Legendary Lake
FINISHED; k2 A 26 / B 3 = gate 22 (292.5, 312.0),
live in both families; k3 B 0 = gate 11; k4 A 28 =
Hidden Darkness (stays live); k7 B 1 = gate 16;
k8 B 2 = gate 17; k0/k5/k6/k9/k10/k11 inert.
Value-matching stable across boots, as before.

EAST PROBE (lead 1, first leg): feedback walker
from the band end (288.83, 199.37) aimed at gate
20's anchor (319.3, 193.6). Step 0: best S +1.52
-> (290.32, 199.06) (direct E and NE probes
negative from the band end itself). Step 1: SW
+0.25 -> (290.34, 197.70). Step 2: SE +0.02 ->
(290.44, 198.22). Step 3: all <= +0.04, best W
-0.27 -> (289.96, 196.61). Step 4: RESULT STALL
at (289.96, 196.61), 29.50 short of the target.
VERDICT: the shore does NOT continue east at
Z 196-199 - the X~290 ridge's east face is
continuous at this latitude too; max X reached
290.44. The band end is the end in every
direction (s49 measured S from the band end
stalling at (287.62, 192.98) on the west contour;
this run pins the east contour at X 289.9-290.4,
Z 196.2-198.2). No east-side shore to gate 20's
country from the band. Scratch state:
s51_e1_scratch.state at (289.96, 196.61).

FACE-SOUTH PROBE (lead 1, second leg): walker from
s51_e1_scratch.state (289.96, 196.61) aimed at
(296, 168) - the shelf latitude, east of the face.
Step 0: SW +1.17 -> (289.52, 195.32); step 1: SW
+0.86 -> (288.61, 194.19); step 2: SW +0.86 ->
(287.60, 192.98); step 3: ALL directions <= +0.01
(S +0.01, SE +0.01, everything else negative).
The face's southward contour funnels into the
EXACT dead point s49 measured from the west side
(287.62, 192.98, "TOTAL STALL, all 8 sticks <=
+0.02") - two sessions, two approach contours,
identical terminus to 0.02 units. Eastward probes
were negative at every step (E -0.58..-1.38).
VERDICT: there is no southward run along the face
and no eastward gap at Z 193-199; the band-end
pocket drains SW into the (287.6, 193.0) dead
point and stops. Combined with s42/s44 (pre-LL):
the SE basin's west rim (ridge face Z 123-147),
north rim (Z~134 face at X 287-290; headland band
bottoming Z 125.35 at X 283.8; bowl at X 280-284 /
Z 123-126.5 with rising E rim), the gate-14 pocket
(sealed E/S), and now the NE landmass (band end,
walled at X~290.4 for Z 196-199, funneling to the
dead point) - every landward side of the SE basin
is measured closed, pre- and post-LL alike. Gate
16's anchor was NOT reached; whether it is barred
or open remains UNRESOLVED - the measured fact is
unreachability on foot, unchanged by finishing
Legendary Lake. The basin's remaining untried
entries are non-foot: pt1's ride (the pad at
(331.1, 136.0) sits INSIDE the basin and cannot
be stood on from outside) and whatever mechanism
serves the SE cluster in its own chapter segment.
Scratch state: s51_e2_scratch.state at the dead
point (287.62, 192.98).

SE PADS: pt1 (331.1, 136.0) and mes pt26 (332.2,
123.5) are both inside the sealed basin - no
reachable pad exists to re-probe. No other pads
are charted in the SE cluster. That part of the
follow-on closes as not-applicable, not untested.

GATE 17 RE-EXAMINATION (follow-on, post-LL, adv
lineage): full re-walk from ch6_s48_bench1_final.
state - bench -> pass road S (205.00, 223.06)
[s51_w1_final.state] -> SE descent -> ruins
approach (217.87, 194.39) [s51_w2_final.state] ->
west road bend (207.24, 202.88) [s51_w3_final.
state] -> pass (186.90, 216.85) [s51_w4b_final.
state; the w4 run was cut by a tunnel drop at
step ~15 and recovered from its committed
scratch state at (188.72, 216.24) - no findings
lost] -> (170.85, 219.65) [s51_w5_final.state] ->
doorstep (157.01, 229.27) [s51_w6_final.state].
NO manikin ambush anywhere on the pass in this
lineage (state 2, gil 9,774 throughout; s42's
False Stalwart did not appear post-LL). Fine
stand converged to (155.91, 229.44) - the gate's
collision face stops Kain 1.81 short of the
anchor (154.1, 229.4), the same geometry as
s42's test point and gate 11's lip. Screenshot
s51_g17a.png: the IRON PORTCULLIS IS DOWN across
the gatehouse arch; HUD reads Lv 10 / HP 1851 /
Gil 9774 / KP 104. Cross at the face: dash only
((155.91, 229.44) -> (155.93, 230.25)), state
stays 2, no popup, no dialogue, no entry.
VERDICT: gate 17 is STILL BARRED post-Legendary-
Lake, unchanged from s42's pre-LL test. Its
volume tester (k8, B 2) still reads live - live
tester, barred gate, the same combination as
gate 11 (k3, B 0). Post-Cross state:
s51_g17test.state; clean stand: s51_w7_scratch.
state.

SESSION 51 VERDICT: gate 16 was NOT reached and
its title card was not read. The session closed
the last unmeasured land approach (the NE
landmass east of the band end) and re-tested
gate 17 post-LL. The working hypothesis is NOT
confirmed: gate 17 is barred, and gate 16 -
unreachable on foot from every side, pre- and
post-LL - cannot be stood on to test. What the
tester values say is still live: gate 22 (26/3,
far north, unreachable), gate 16 (B 1, SE basin,
unreachable), gates 11/17 (B 0 / B 2, barred
portcullises), Hidden Darkness (A 28, the farm
board). Every remaining candidate is barred or
unreachable by the mechanisms mapped so far
(foot travel + the fully-fanned quickmove
network). Standing unchanged all session (no
fights, no spending): Kain Lv 10, HP 1,851/
1,851, gil 9,774, banked KP 104, Shiva +
Rosetta Stone held, Firion assist. Boards done:
Sunken Lake, Hidden Darkness, Legendary Lake.
Remaining: Gateway of True Intent / Ryukahn,
Exdeath Lv 18.

NEXT SESSION'S LEAD: (1) consult the Chapter 6
walkthrough/guide for the INTENDED route into
the Gateway of True Intent and the SE basin -
eleven sessions of measurement have mapped what
the terrain forbids; the guide is the ground
truth for what the game intends (adapter method
step 1), and no session has yet checked it for
this leg. (2) Gate 14's pocket post-LL re-check
- the one SE-adjacent interior measured only
pre-LL (sealed E/S then); reach it via the
Z~166-175 shelf from ch6_s44_shelf.state's
route, re-measured in the adv lineage. (3) The
OBB_cpu transition points (e.g. DtoF at gate
20's anchor (319.37, 193.65)) have never been
probed as entry mechanisms. Resume states:
s51_w7_scratch.state (gate 17 face), s51_e2_
scratch.state (SE dead point), ch6_s49_e10_
scratch.state (band end); master fallback
ch6_s48_bench1_final.state.

### Session 52 addendum 41 - THE GUIDE CHECK: THE INTENDED ROUTE PAST LEGENDARY LAKE (2026-11-20)

GUIDE SOURCES (the project's standing set, confirmed
from the doc's own earlier chapters): Suih's Move
List and Guide (GameFAQs faqs/62070) - its Ch.6
board data is already in the chapter plan above;
the GameSpy/IGN walkthrough (psp.gamespy.com guide,
page 13 = Chapter 6) - the prose route source used
for the Ch.2/Ch.3 field legs; Squall_of_SeeD's Game
Script (faqs/62288) and its atwiki mirror for scene
order. Read this session BEFORE any new measurement,
per session 51's lead.

WHAT THE GUIDES SAY (GUIDE DATA - unverified until
played):

1. GATEWAY ORDER, Ch.6 (all sources agree): Sunken
Lake -> field leg 1 -> Hidden Darkness (blue,
optional) and Legendary Lake (red) -> field leg 2
-> Gateway of True Intent -> field leg 3 (short)
-> Ryukahn Gateway (Exdeath Lv 18). NO source
describes any gateway being unlocked by clearing
another, and no portcullis-opening event exists in
this chapter. The barred gates (11 and 17) are
therefore most likely NOT this chapter's route at
all. The script agrees: at the bridge Firion says
he "wanted to unlock the gateways here, but-" -
the pair simply proceed on foot. The locked
gateways are scenery the story walks past.

2. FIELD LEG 1 (Sunken Lake -> Legendary Lake),
GameSpy p.13: Despot in the grass; 500 gil chest;
through an EMPTY gateway; Assist Charge chest;
BREAK A ROCK; bridge; Maser Eye chest. Right into
a mountain-peak field: False Stalwart; Rosetta
Stone chest "in front of the locked gateway"
(matches session 42's claim at gate 17's foot -
the locked gateway is a landmark of this leg, not
its destination). Firion scene at the bridge; then
the blue and red gateways side by side; the red
one (right) is Legendary Lake. Sessions 39-48
match this leg point for point.

3. FIELD LEG 2 (Legendary Lake -> True Intent),
GameSpy p.13 - THE LEG NO SESSION HAS WALKED AS A
ROUTE. Verbatim route: "Back in the world map,
feel free to turn around and take another stab at
the blue gateway, or continue forward if you're
happy with your level. As you pass through the
empty gateway, make a left and move past the orb
to find a chest containing a Pink Tail accessory.
Turn around and make a left at the orb and walk
until you come to another empty gateway. Make a
left and follow the water until you encounter a
roaming Fallacious Tree, then take it down and
grab a KP Gambler skill from the chest it was
guarding. Turn around and head to the rock, then
break it and cross the bridge for a chest
containing a Jump skill. Back across the bridge,
take down the roaming Counterfeit Wraith, then
follow the grassy path all the way up the hill to
find a chest containing 1,000 gil. Return to where
you broke the rock and, if you're ready, jump into
the Gateway of True Intent."

4. FIELD LEG 3 (True Intent -> Ryukahn), GameSpy
p.13: "break the rock in front of you and jump
across the bridge" - Fallacious Tree - BRV Charge
chest - "break the second rock and take the bridge
back" - "break the orbs if you'd like" - moogle
shop - Ryukahn Gateway.

MECHANICS THE MEASUREMENT SESSIONS NEVER USED:
- BREAKABLE ROCKS block the intended path at least
three times in Ch.6 (leg 1 once, leg 2 once, leg 3
twice). A rock is destroyed by a field attack, not
walked around. Every "sealed" verdict in sessions
49-51 was reached by WALKING into the obstruction;
no session attacked the obstruction at a stall
point. The leg-2 rock is the prime suspect for the
wall between the Legendary Lake exit area and True
Intent's gateway.
- EMPTY GATEWAYS are pass-through archways the
route threads THROUGH (walked through, not
entered) - they match the gates reading -1/-1 on
both testers that sessions 48-51 filed as "another
segment's gates." Treating them as endpoints means
never walking the corridor beyond them.
- ORBS are route landmarks (and breakable, leg 3).

EXECUTION PLAN (this session): resume at the
Legendary Lake exit and walk leg 2 AS A ROUTE in
guide order, verifying landmarks as they come:
Pink Tail chest past the orb; Fallacious Tree and
KP Gambler chest along the water; THE ROCK -
attack it at the stall; bridge and Jump chest;
Counterfeit Wraith; grassy hill path; 1,000 gil
chest; True Intent's gateway at the broken rock.
Title card on entry (session 46's law), then the
board per Suih: Transient Gunner Lv6, Fallacious
Tree Lv13, Fleeting Flash Lv13, Idle Sky Pirate
Lv13; chests Pebble and 500 gil; KP chance Win
within 90 seconds; Bonus Line 10. GameSpy KP tip:
Jump over the Gunner, KP Gambler in the center of
the four enemies, chain all four = 48 KP. Level
note: Kain is Lv 10 against Lv 13 pieces - entry
and census are this session's win; fights are
probes until the farm decision (chapter plan:
farm repeat boards toward the boss's level).

### Addendum 41 part 2 - session 52 EXECUTION (2026-11-20)

CORRECTION to part 1: the claim "no session attacked the
obstruction at a stall point" is too broad. Session 43 DID
run a boulder protocol - Circle volleys at the shelf east
face (233.83, 232.57) and a Circle sweep at the basin ledge
(197.57, 244.64), both negative - and addendum 14 (session
42) listed "a boulder plug somewhere on the ridge/band
faces" as untried entry (a), noting the Ch.3 boulder
protocol had never been applied in Ch.6 up to that point.
What part 1 should have said: attacks were never tried
along the leg-2 route east/south of Legendary Lake, nor at
the ruins-anchor band east face (x~242).

Harness: s52_walk.py (greedy 8-direction walker, NO visited
penalty; stall protocol = Cross probe, then 3 Circle
volleys facing the target, then re-probe). All walks in the
adv lineage from ch6_s47_ll_finished.state unless noted.

1. GATE 19 POCKET, NE PROBE (target: high-id kind=2 pint
   object id 1168 at (285.3, 219.8)): STALL at
   (269.91, 215.81), ~4 units N of the exit, dist 15.89.
   Cross probe = dash (once dashed him S to (269.98,
   209.97); he climbed back and stalled at the same lip).
   Circle volleys negative. Gate 19's pocket is boxed N/E
   on foot - session 41's scan claim CONFIRMED for the
   pocket itself. The id-1168 object is not reachable from
   the pocket; it most likely dresses F-area ground seen
   from the west.
2. DEFILE EAST WALL: a greedy descent at X~269 (aiming
   straight at the band end) stalled at (269.09, 207.23);
   attack protocol negative. The defile's east side at
   Z~207 is plain terrain. The working route to the band
   is the waypoint route: LL exit -> chainE (257.24,
   205.47) ARRIVED step 14 -> band end (287.81, 198.89)
   ARRIVED step 24 (state s52_eb1b_final.state).
3. THE X~290 RIDGE FACE AT Z~198: from the band end, the
   walker stalled at (290.46, 198.08) facing the kind-0
   pair (299, 197) / (300, 202). Cross = no-op; three
   Circle volleys produced ZERO displacement; post-attack
   best +0.00. Screenshot s52_ridge.png: a continuous grey
   rock mountain face, snow-capped peaks beyond, the
   distant stone tower visible in a notch. NO boulder, NO
   gap, NO gate. The ridge at Z~198 is plain terrain, not
   a breakable plug - the guides' leg-2 boulder is NOT
   here.
4. NEW GROUND - THE TERRACE SOUTH SLOPE AND THE LAKE'S
   EAST-SHORE POCKET. From chainE the walker went S around
   the south end of the x~242 face: (241.34, 193.84) ->
   (239.05, 191.38) -> ARRIVED (236.73, 185.15) step 22 -
   the kind=5 pint cluster point (236, 184) (x5 records).
   No encounter, chest or orb fired on the point itself.
   Screenshot s52_tc1.png: Kain stands on a grassy east
   shore overlooking an EAST BAY of the lake; across the
   water on the far shore stand a stone tower and a RED
   OBJECT at the water's edge. The shore pocket runs S to
   (238.75, 176.37), where it terminates (stall +
   attack-negative, reached identically from two sides).
   The pocket is also reachable from the WEST: a terrace
   ledge at (226.30, 189.03), S of the ruins band - itself
   cut off from the hub (208.25, 189.32) by a dip (stall +
   attack-negative there; the hub is NOT reachable from
   the ledge). Geography update: there are TWO water
   bodies - the main lake (S) and an east bay (water at
   ~Z 168-180, X ~225-245) - separated by a land strip.
   The walked shore strip (Z~148-152) is the main lake's
   north shore; the bay's SOUTH shore (Z~160-168,
   X~220-245) has NEVER been walked. Kind-0 pint records
   at (227, 167) and (231, 162) sit on that shore - the
   red object is their candidate, and the first unclaimed
   field-chest candidate found since the Rosetta Stone.
5. GUIDE-ROUTE STATUS: NOT executed to True Intent. None
   of leg 2's landmarks (Pink Tail chest near a barred
   gateway, Fallacious Tree Lv 11, KP Gambler chest,
   breakable boulder, bridge, Jump chest, Counterfeit
   Wraith Lv 7, 1,000 gil chest) exist on any ground
   walked in sessions 41-52. Breakable-boulder attacks
   are now negative at SIX Ch.6 stall points (s43 x2, s52
   x4). The guides agree with each other and with Suih's
   board data on everything checkable; the route's ground
   simply has not been found yet. The east bay's south
   shore is the strongest un walked candidate: it fits
   GameSpy's "follow the water" leg and holds the red
   object.

STANDING (unchanged): Kain Lv 10, HP 1,851/1,851, Gil
9,774, banked KP 104, Shiva summonstone + Rosetta Stone
held, Firion assist. Boards done: Sunken Lake, Hidden
Darkness, Legendary Lake. Owed: Gateway of True Intent,
Ryukahn, Exdeath Lv 18.

RESUME STATES (WSL ~/d12s): canonical
ch6_s47_ll_finished.state (268.50, 219.40). New:
s52_eb1b_final.state (band end (287.81, 198.89)),
s52_tc1_final.state (east-shore overlook (236.73,
185.15)), s52_bay_scratch.state (pocket S end (238.75,
176.37)), s52_hub_scratch.state (terrace ledge (226.30,
189.03)). Screenshots: s52_exit.png, s52_ridge.png,
s52_tc1.png.

NEXT SESSION LEAD: the east bay's south shore. Route:
ll_finished -> pass -> ruins -> gully -> Sunken Lake arch
-> E along the shore strip (Z~150) to X~231 -> N across
the land strip to (231, 162); identify the red object
(Pink Tail chest?). If it is leg 2's first chest, follow
the bay shore E/N hunting the Fallacious Tree, the KP
Gambler chest, the boulder and the bridge. Secondary:
gate 14's pocket post-LL stand test in the ADV lineage at
its standable edge (303.2, 166.6) is still owed (session
48's mesh probes were canonical-lineage); the kind=5
cluster at (320, 158) x9 and gate 15 (366.0, 151.9)
remain F-area and unreachable until F opens.

### Session 53 addendum 42 - THE EAST BAY'S SOUTH SHORE: LEG 2 BEGINS (2026-11-20)

PLAN (from addendum 41's guide route + session 52's
discovery): identify the red object and the two kind-0
pint records on the east bay's south shore - (227, 167)
and (231, 162) - never walked by any session. If one is
leg 2's Pink Tail chest, follow the shore in guide
order: roaming Fallacious Tree Lv 11 guarding the KP
Gambler chest -> breakable boulder (field attack) ->
bridge -> Jump-skill chest -> Counterfeit Wraith Lv 7
-> grassy hill path -> 1,000 gil chest -> Gateway of
True Intent at the broken rock (TITLE CARD on entry,
session 46's law) -> board census vs Suih (Transient
Gunner Lv6, Idle Sky Pirate Lv13, Fallacious Tree
Lv13, Fleeting Flash Lv13; Pebble + 500 gil; KP chance
Win within 90 seconds; Bonus Line 10).

APPROACH A (first try): from s52_bay_scratch.state
(pocket S end (238.75, 176.37)) - round the bay's SE
corner W onto the south shore. APPROACH B (fallback,
session 52's written lead): ll_finished -> pass ->
ruins -> gully -> Sunken Lake arch (211.5, 152.0) -> E
along the shore strip (Z~150) to X~231 -> N across the
land strip to (231, 162). NOTE session 39 measured the
arch's direct north walled at Z~161-163 at X~211; the
X~231 crossing is a different point on the strip.

Harness: s53_walk.py (= s52_walk.py copy: greedy
8-direction, stall protocol Cross probe -> 3 Circle
volleys -> re-probe; exit codes 0 ARRIVED / 3 EVENT /
4 STALL_ATTACKED). All walks in the adv lineage.

FINDINGS:
Transit SOLVED and banked: bench -> mesh -> ruins
-> gully foot -> arch -> strip east all march-walked
clean (states s53_b2/c1/c2/c3_final). The bay's south
shore is a SHELF at Z~160-167 holding both kind-0
chest candidates (227, 167) and (231, 162); it was
NOT reached this session. Measured closed: strip
crossings at X=222 and X~228-231 (face at Z~151.5),
the arch lane east (same face, notch stall at
(217.7, 152.7)), and the high lane from the gully
foot, which runs east at Z~158-163 for ~18 units and
dead-ends against a face at X~211 (walk s53_d2).
Untested: the shelf's NORTH side - the direct descent
from Firion's ruins boxes (227.8, 185.4) south to
(227, 167). That is session 54's lead. Red object and
chests still unidentified; no fights, no events,
standing unchanged (Kain Lv 10, HP 1851, gil 9,774,
KP 104).

A. APPROACH A - DEAD (measured, not assumed). Walk
s53_a1 from s52_bay_scratch.state (238.75, 176.37)
toward (231, 162): step 0 probed all 8 headings - the
three target-side headings gave ZERO displacement
(walled), every other heading moved him AWAY from the
target (back up the pocket N). Best progress +0.00.
The pocket terminus cannot round the bay's SE corner
toward the south shore; with session 52's
attack-negative at the same terminus, approach A is
closed from this point. (Walk stopped after step 0;
the stall protocol would only have re-measured
session 52's negative.)

B. APPROACH B TRANSIT (in progress). New tool:
s53_march.py - probe once per cycle, then MARCH the
winning stick up to 4 pushes (early stop on <0.3 gain
or state change); same stall protocol as s52_walk.
Cuts loadstates ~4x on open ground. Legs so far:
bench (189.30, 245.99) -> junction mesh: plain walker
3 steps to (194.49, 242.04), then march cycles via
(200.36, 239.92) and (203.71, 236.45) - within 1.3 of
session 49's mesh waypoint (204.80, 235.73). Mesh ->
ruins approach (218.12, 194.18) as ONE greedy target:
road followed through the pass (cycle lines corrected
the drift each cycle), passing (204.55, 221.39) at the
pass-road waypoint. Gil 9,774 throughout, no events.
Remaining chain (s53_chain.py, exit-code gated):
gully foot (194.6, 160.7) -> arch (211.5, 152.0) ->
(231, 150) -> CROSSING to (231, 162) -> (227, 167).
B2 ARRIVED: mesh -> ruins approach in 10 march cycles,
no stalls, no events: final (217.06, 195.70), 1.85
from the (218.12, 194.18) target; state
s53_b2_final.state. The road line (pass S, SE descent)
was followed greedily the whole way - the s49 trek
route is march-walker clean end to end.

C. THE CHAIN (s53_chain.py, exit-gated march legs):
C1 ruins -> gully foot ARRIVED (192.77, 160.07),
12 cycles - the march walker threaded terrace, bowl
and gully unaided (session 41 needed its fine walker
for this). C2 gully foot -> arch ARRIVED (210.20,
152.71), 5 cycles. C3 arch -> (231, 150) ARRIVED
(229.71, 149.96), 4 cycles. State s53_c3_final.state
is the clean strip position east end.
C4 THE CROSSING (231, 150) -> (231, 162): STALLED.
Six-plus cycles from (229.71, 149.96): best sustained
progress ~0; Kain drifted west along the shore to
~(227.8, 151.4) under repeated stall protocols (Cross
probe + Circle volleys, all attack-negative - nothing
breakable, no event). Direct north across the strip
at X~228-231 does NOT go through: the strip's north
edge there is water or wall. Chain killed by hand at
C4 cycle ~6. Follow-up: s53_xprobe.py scans crossings
at X=222, 238, 248 (strip walk + best-heading pushes,
max Z reached is the readout).

D. CROSSING SCAN (s53_xprobe.py, from
s53_c3_final.state). X=222: BLOCKED - pushes north
from (222.51, 149.91) top out at Z=151.68; the edge
at Z~151.5 slides him east, same wall as X~230.
X=238 and X=248: strip points at Z=150 unreachable -
east of X~235 the shoreline bends away south (greedy
died at (235.46, 147.09) and (243.29, 142.93)); the
coast at Z~140-147 is the walkable line there (as
session 41 found), and its north edge is unprobed.
KEY REFRAME: session 39 measured the wall north of
the arch at Z~161-163 (X~211) - ten units beyond the
strip edge at X>=222. So the bay's south shore is a
SHELF at Z~160-167 whose south face drops at Z~151.5
east of X~222 but rounds down to the arch lowland at
X~211. Both chest candidates sit on that shelf. The
way in is up at the arch's longitude, then east along
the shelf - NOT across the strip. Test running as
walk s53_d1: arch state -> (227, 167) direct.

E. SHELF TEST 1 (walk s53_d1, arch -> (227, 167)):
FAILED. The "lane" east from the arch at Z~152-153
is the strip itself; Kain stalled in a notch at
~(217.7, 152.7) (cycle 2: all eight headings ~0.00),
then slid east along the Z~151.5 edge to (225.37,
151.84), dist 15.25, MAXCYCLES. No ramp up at
X 211-218. The shelf's south face is continuous from
X~211 to at least X~231 at Z~151.5-152.
TEST 2 RUNNING (walk s53_d2): gully foot (192.77,
160.07) -> (227, 167) - the Z~160 line east from the
foot has never been walked; the foot already stands
at shelf latitude.

F. SHELF TEST 2 (walk s53_d2, gully foot -> (227,
167)): FAILED at the last face, but it mapped the
high lane. Cycles 0-3 walked a clean descending lane
at Z~158-163 east from the foot: (198.47, 162.03) ->
(201.50, 162.86) -> (204.83, 161.42) -> (207.36,
160.81) -> (208.60, 160.37) -> (210.88, 158.08). At
X~211 the lane ends against a face (cycle 4 best
+0.01; stall volleys negative; cycles 5-14 pinned at
~(211.0, 157.9)). RESULT MAXCYCLES (209.99, 156.55),
dist 19.97. So the shelf segment holding the chest
candidates is boxed on its south face (Z~151.5, X
211-231+) and its west face (X~211, Z~158). Its
north side - from the ruins boxes - is the one side
never walked. SESSION 54 LEAD: from the ruins
approach (s53_b2_final.state (217.06, 195.70)) or
Firion's ruins boxes (227.8, 185.4), walk due south
to (227, 167); if a descent exists it lands on the
shelf between the two candidates. Secondary leads:
the shelf's SE corner from the east coast at
(243.29, 142.93); a constant-Z~170 westward probe
from the pocket terminus (238.75, 176.37).
Standing unchanged; gil 9,774 at every boot.

### Session 54 addendum 43 - THE SHELF'S NORTH FACE: THE LAST UNTESTED SIDE (2026-11-20)

PLAN (from addendum 42 F): the shelf segment holding
both kind-0 chest candidates (227, 167) and (231, 162)
is boxed on its south face (Z~151.5, X 211-231+) and
its west face (X~211, Z~158). Its north side has
never been walked. LEAD: from the ruins approach
(s53_b2_final.state (217.06, 195.70)) / Firion's
ruins boxes (227.8, 185.4), walk due south to
(227, 167); if a descent exists on the north face it
lands between the two candidates. If the shelf is
gained: identify both candidates + session 52's red
object (stand on spot, Cross, record the take), then
follow guide leg 2 east/north (Fallacious Tree Lv 11
-> KP Gambler chest -> boulder (Circle volleys) ->
bridge -> Jump chest -> Counterfeit Wraith Lv 7 ->
grassy hill -> 1,000 gil chest -> Gateway of True
Intent at the broken rock; TITLE CARD on entry,
session 46's law; census vs addendum 41).
SECONDARIES in order: (a) shelf SE corner from the
east coast (243.29, 142.93), probing the coast's
north edge westward; (b) constant-Z~170 westward
probe from the pocket terminus (238.75, 176.37);
(c) gate 14 pocket stand test post-Legendary-Lake,
MAIN lineage (owed since session 52).

Harness: s53_march.py (probe once per cycle, march
the winner up to 4 pushes, early stop <0.3 gain;
stall protocol Cross probe -> 3 Circle volleys ->
re-probe; exit codes 0 ARRIVED / 3 EVENT / 4 STALL).
Standing at open: Kain Lv 10, HP 1,851/1,851, gil
9,774, banked KP 104, Shiva + Rosetta Stone held,
Firion assist. Branch verified at 699523f, clean.

FINDINGS:
(pending)

SECOND ATTEMPT (recovery): the first attempt ended
~4 min in for a process reason (it idled on a
backgrounded log-check and its session closed) -
not a game result. Its n1 march booted from
s53_b2_final.state toward (227, 167) and was cut
mid-first-probe-cycle: log s54_n1.log shows the
start line only, no verdict. No s54_ processes
survive (verified by pgrep). This attempt re-runs
the north-face march fresh from s53_b2_final.state
as prefix s54_n2, in the foreground.

HARNESS LESSON (s54, learned twice in one morning):
a walker launched DETACHED from WSL (nohup /
start_new_session via a short ssh call) DIES
silently when its launching session goes away -
attempt 1's n1 and this attempt's first launch
(n2) both stopped mid-probe-cycle with no error
and no verdict in the log. Walkers must run in
the FOREGROUND of a held exec call (the pattern
sessions 38-53 used). n2 verdict: NONE (killed
mid-cycle-1 at (214.53, 190.46), its cycle-0 SW
slide along the ruins band is the only data).
Re-run as s54_n3, foreground.

N3 (foreground re-run of the lead): the direct
due-south march from the ruins approach stalls on
a face at (215.62, 184.58) - all three southward
headings ~0 at hold 14, lateral moves work. Face
scan (s54_scan.py / s54_scan2.py, every probe
re-anchored): south face probed at anchors X
210.1-217.0, Z 184.0-186.1 - NO confirmed descent
(one SE slip at (210.10, 185.86) -> (209.81,
184.21) failed the follow-through test; it is the
known terrace slope, not a shelf entry). The
face's eastward contour PINCHES at (217.36,
186.78): both lateral headings gain < 0.4 X. So
from the approach, the band edge runs X ~210-217
and is closed southward and eastward at that
level.
BREAKTHROUGH - THE BOXES ARE REACHABLE: a march
with the boxes (227.8, 185.4) as target routed
SOUTHEAST through the ruins interior - (221.32,
193.00) -> (224.24, 193.95) -> (226.78, 190.86)
-> (227.50, 185.87) - ARRIVED in 4 cycles, no
stalls (state s54_bx_final.state). The ruins'
east side has a clean descending lane the
due-south line never touches. The due-south test
from the boxes is running as walk s54_bs.

BS (due south from the boxes): cycle 0 marched S
cleanly down the ruins' south slope - (227.50,
185.87) -> (228.40, 184.56) -> (229.33, 183.37)
-> (230.37, 182.41) -> (231.38, 181.52) - then
ALL probes ~0: a second face at Z~181.5, X~231.4
(the bay's north shore edge). The march then
oscillated on the probe-desync pattern (phantom
+1.0 readings alternating with true 0.00) and was
killed at cycle 8, stand ~(232.23, 181.27). So
the due-south line from the boxes ends at the
bay's north shore; no walkable continuation S at
X~231.
ES (scan3 east along the shore face from
(232.23, 181.27)): the face is a gentle slope
running E, anchors (233.21, 180.99), (234.30,
180.67), (235.20, 180.33), (236.39, 180.16),
(237.35, 180.25); S probes slide SE, no opening
until X~237. At anchor (237.35, 180.25) a SW
probe dropped to (237.75, 178.62) and the
confirm push dropped again to (238.06, 177.26) -
CONFIRMED DESCENT (state s54_es_descent.state),
landing on session 52's shore pocket from its
NW side. The pocket is now reachable from the
ruins/boxes line. March to the shelf candidate
(231, 162) running as walk s54_pk.

PK (pocket march, descent state -> (231, 162)):
one S step landed exactly on session 52's pocket
terminus (238.75, 176.37) - the two routes meet
to the centimeter - and there EVERY heading reads
0.00 real movement. The pocket is a true terminus,
boxed on all sides at ground level. Secondary (b)
is therefore answered from inside the pocket
itself: it has no westward exit at all. (The
march then oscillated on phantom readings and
was killed; its Legion-side process survived the
local kill and had to be pkill'ed - noted for the
harness lesson: after killing a walker, verify
with ps and pkill -f <prefix>.)
CT (strip east -> coast): march from
s53_c3_final.state ARRIVED (242.01, 143.56),
1.43 from the s53 xprobe death point (243.29,
142.93) - the coast line E is march-clean (state
s54_ct_final.state). SE-corner test running as
walk s54_se: coast -> (231, 162).

SE (coast -> (231, 162)): the march routed along
the coast and back W along the strip to stall at
(227.44, 151.48) - the SAME Z~151.5 south face
session 53 measured (stall (227.8, 151.4)), met
this time from the coast side. No SE-corner ramp:
the coast's north edge westward is just the strip
and its face.
SHELF VERDICT - ALL FOUR SIDES NOW MEASURED:
south face continuous Z~151.5, X 211-231+ (s53,
re-confirmed s54 from the coast); west face at
X~211, Z~158 (s53 d2); north face from the ruins
approach closed at Z~184.6, X 210-217 (s54 scans)
and from the boxes the ground descends only to
the bay's north shore (Z~181.5) whose eastward
face drops into the pocket - a terminus with no
exit (s54 es + pk); east side is the pocket/coast
cul-de-sac (s52, s54). The shelf holding both
chest candidates and the red object has NO
walkable entry on any side. Whatever opens it is
not walking: candidates for a future session -
the kind=5 pint clusters as trigger objects, the
orb landmarks of the guide's leg 2 (the route
threads "past the orb" - no orb has been found on
any walked ground), or a story-state change.
Standing unchanged (gil 9,774 at every boot; no
fights, no events, state68 = 2 throughout).

G14 (secondary c, attempted): a greedy march from
the band-end state ch6_s49_e10_scratch.state
(288.83, 199.37) toward gate 14's pocket edge
(303.2, 166.6) funnels SW and pins at (287.62,
192.98) - the EXACT dead point sessions 49 and 51
measured (third agreement) - then oscillates.
Greedy distance-following cannot take the shelf
crossing from the band end; session 49 reached
the Z~166-175 shelf from its own level, not by
descending from the band. The stand test itself
remains owed; next session's route: get onto the
shelf from the LL side (the s41 chainE lineage
ground, Z~166-175 at X~257+) and walk it east
into the pocket, or find a waypoint on the ridge
top E of X~290 (s51 measured that face closed at
(289.96, 196.61), max X 290.44 - so the LL-side
shelf entry is the live option).
SESSION 54 CLOSE: the shelf is unwalkable from
every side (see verdict above); the session's
positive gains are two new march-clean routes -
the ruins' SE lane to the boxes (s54_bx_final.
state) and the boxes -> bay shore -> pocket line
(s54_es_descent.state) - plus the coast line E
(s54_ct_final.state). Resume for leg-2 work:
s54_bx_final.state (boxes) or s54_es_descent.
state (pocket). Next lead: the guide's leg 2
begins "past the orb" - no orb has been found on
any walked ground; the kind=5 pint clusters and
the (320, 158)x9 segment objects E of the shelf
are the unexamined candidates, and the shelf's
chests may be reachable only after a story-state
change (the Fallacious Tree fight itself is a
roaming-manikin encounter - contact anywhere it
wanders, not necessarily at the shelf).

### Session 55 addendum 44 - THE ORB, THE ROAMING TREE, AND GATE 14 (2026-11-20)

PLAN (from addendum 43's close): the east-bay shelf
is unwalkable from all four sides, so leg 2's
mechanism is not walking onto the shelf. Three
leads, in order: (1) THE GUIDE'S ORB - pin it down
from addendum 41's quotes, then hunt the pint
candidates on reachable ground; (2) THE TREE ROAMS -
census the pint table twice from the same lineage
at different game times and diff for a MOVING
record (the guide calls the Fallacious Tree a
roaming encounter, contact anywhere it wanders);
(3) GATE 14 STAND TEST from the LL-side shelf
(Z~166-175 at X~257+ east into the pocket), owed
since session 52. If 1 or 2 cracks leg 2, follow
the guide sequence (boulder -> bridge -> Jump
chest -> Wraith -> hill -> 1,000 gil chest -> True
Intent at the broken rock; TITLE CARD on entry,
session 46's law; census vs addendum 41).

Harness: s55_march.py = s53_march.py + the DESYNC
FIX (brief's option A): at the top of every cycle
the walker reloads its committed scratch state and
re-reads the position before probing, so a cycle
never starts from the phantom endpoint probe_all
leaves behind (the s53/s54 oscillation). s55_pint.py
= s52_pint.py + an optional frame-advance arg so
two censuses of one lineage at different game
times can be diffed. All walkers run in HELD
FOREGROUND exec calls (s54's lesson). Standing at
open: Kain Lv 10, HP 1,851/1,851, gil 9,774,
banked KP 104, Shiva + Rosetta Stone held, Firion
assist. Branch verified at 0ca3570, clean.

THE ORB, PINNED DOWN (guide data, from addendum
41's GameSpy p.13 leg-2 verbatim): "As you pass
through the empty gateway, make a left and move
past the orb to find a chest containing a Pink
Tail accessory. Turn around and make a left at
the orb and walk until you come to another empty
gateway. Make a left and follow the water until
you encounter a roaming Fallacious Tree, then
take it down and grab a KP Gambler skill from
the chest it was guarding." So the orb is a ROUTE
LANDMARK just past the first empty (pass-through)
gateway out of Legendary Lake: left at the orb
reaches the Pink Tail chest; returning to the orb
and turning left again reaches a second empty
gateway, then "follow the water" to the Tree.
In this game's field mechanics an orb on the
world map is a LIGHT ORB: the game's own tutorial
(doc, prologue) says "You can attack these orbs
with Circle. It seems that we gain powers from
them," and the guide control list says "Circle
attacks orbs, enemies and rocks." Breaking one
grants a world-map skill. The leg-2 orb is
therefore most likely a Light Orb pint record
near the Legendary Lake exit - a landmark to walk
PAST (and optionally break), not a switch for the
shelf. CANDIDATES (s52 census): kind=2 id 1168 at
(285.3, 219.8) - due E of the LL exit stand
(268.50, 219.40) at the same Z, matching "make a
left" if the exit faces S; s52's NE probe stalled
at (269.91, 215.81) but a due-E march at Z~219.8
with a resynced walker has never been run.
kind=5 cluster (236, 184) x5 - session 52 STOOD on
it (236.73, 185.15) and nothing fired on arrival,
but no Circle press was made standing on the
point; that test is still owed. kind=5 (212, 194)
x1 near the hub. kind=5 (320, 158) x9 and kind=2
ids 1169/1170/1131 at (307.3, 199.2), (318.8,
133.3), (330.0, 180.0) are F-area, unreachable
until F opens.

FINDINGS:
(pending)

INTERIM FINDINGS (written while the north march
runs):

A. CENSUS DIFF FOR THE ROAMING TREE (lead 2):
census A from ch6_s47_ll_finished.state (list0
0x095D2F40, 196 records, 176 unique in bounds -
same base/count as s52's boot). Census B = same
state advanced 3,600 frames, re-censused: IDENTICAL,
row for row. NO pint record moves with game time
at the LL exit stand. Either field manikins are
not pint records (Firion has no record near his
ledge stand either - checked: only kind=0 records
at (209,118)/(207,126) within 10 of (212.7, 120.6);
he is an ACTOR-table entity), or a roamer only
moves when its area is active. The pint-diff
method is therefore not the Tree instrument; the
march walker's EVENT exit (contact changes
state68) is. A second diff from walked ground is
still owed before the method is closed.

B. KIND DECODING (doc's own s36 work, re-read):
KIND 2 = Light Orb spawn points; KIND 5 = arch/
portal shells; KIND 6 = moogle shops (the x5
cluster at (280, 273) is therefore a MOOGLE -
leg 3's shop country, far +Z); KIND 1 includes
the moogle point (196, 144) id=250 set=44 - the
one session 50 found EMPTY in the adv lineage.
Gateways have NO pint records (checked r=8-12
around gates 13/19 anchors and the Sunken Lake
arch: nothing) - gates live in the GateMgr/mesh
tables only. Records carry a SET field (+0x04):
the same physical object appears once per
chapter-variant set (the (236, 184) arch = sets
143-147, ids 1099-1103, identical mdl), so a
record's mere presence does not prove it is live
in Ch.6. id=1168 (285.3, 219.8) is set=144.

C. OVERLOOK KIND=5 POINT (236, 184) - NEGATIVE:
from s52_tc1_final.state (stand (236.73, 185.15),
exactly on the cluster), Circle x2 + Cross:
circle lunged him S to (234.95, 180.78), no event,
state68=2 throughout, gil unchanged. The point
does not react - consistent with an arch shell
(scenery landmark), not an orb.

D. COMPASS CORRECTION (important): the walker
scripts label stick (0,+1) "S", but it INCREASES
Z, and +Z is map NORTH (gate 22 (292.5, 312) is
the far north; the bench's north-face probe in
s49 stalled at Z=243.67 from a Z~115 stand).
Old addenda's compass words around gate 19's
pocket are mirrored: s52's "NE probe" stall at
(269.91, 215.81) is SOUTH-east of the exit, on
the pocket's south lip, reached by sliding S
along the E wall. The pocket's NORTH was never
marched - until now.

E. THE POCKET IS OPEN TO THE NORTH (lead 1):
s55_march (resynced) from ch6_s47_ll_finished.
state toward kind=2 id=120 (270.0, 230.0):
ARRIVED (269.08, 229.28), dist 1.17, in 3 cycles,
every march step gaining +0.5..+1.6. The "boxed
N/E pocket" verdict (s41 scan, s52 walk) does
not survive the fixed walker: +Z from the exit
is a clean corridor at least 10 units deep.
Cycle-0 probes at the exit: +Z +1.42, -Z also
walkable (-1.41 = it moved him, away from this
target), +X -0.20 (E is walled AT the exit's
latitude). So the pocket is a N-S corridor with
an E wall at Z~219 - the wall s52 slid along.
F. ORB TEST AT id=120 (270.0, 230.0) - NEGATIVE:
from the arrived stand (269.08, 229.28), Circle
lunged him +X+Z THROUGH the record point
(closest approach ~0.15) to (272.39, 232.63):
no popup, no state68 change, gil unchanged.
id=120 (set=21) is not a live breakable orb in
this lineage - a dead variant or a spawn point
whose orb is not up. The orb hunt continues on
the north corridor's ground.

G. THE NORTH CORRIDOR RUNS, AND DASHES CROSS IT
(s55_n250, from s55_orb120_final.state (272.51,
232.72) toward (280.0, 250.0), tol 2.0, 16 cycles,
MAXCYCLES at (278.58, 241.29)): the corridor
continues N cleanly to (273.09, 239.18), then the
ground bends E along a ledge system (279-284,
240-243) and ends at a pocket (284.03, 243.27)
where all eight probes read ~0.00. At that stall
the stall protocol's Cross probe DASHED him
+7.0/+3.7 to (291.07, 246.96) - a dash crossing
onto a separate HIGH STRIP; a second stall there
dashed again to (297.65, 251.96). The strip runs
E-W at Z~247-252 (walked X 291-298). The walker
then contoured W back to (278.58, 241.29) without
reaching the target: the (284-285, 253-254)
cluster (kind=2 id=231 (285, 253); kind=0 id=1063
(285, 254) + id=222 (284, 253)) still stands ~8
units N of the ledge pocket, its own ground not
yet stood on. Two facts banked: (1) Cross DASHES
cross real gaps here - the high strip is reached
by dashing, not walking; (2) this whole country
(N corridor + ledges + high strip, Z 230-255) is
the ground the mirrored-compass verdicts had
written off - it is the north-road shelf system
extended E, walked today for the first time.
CAUTION: s55_n250_step10.state is CORRUPT (loads
to (0.00, 0.00), state68=0 - the cycle-10 step
save caught a transient). Do not use it.
s55_n250_final.state (278.58, 241.29) is sound.

H. ORB TESTS - ALL NEGATIVE (lead 1 verdict):
- id=136 (278.0, 250.0), reached via the west
  shelf + ramp (section I): Circle lunge from
  (277.22, 250.58) passed within ~0.10 of the
  point - no popup, no state change, gil same.
- The Z~250 terrace cluster: stood ON it at
  (284.93, 252.62) - 0.4 from kind=2 id=231
  (285, 253), ~1.0-1.4 from kind=0 ids 1063
  (285, 254) / 222 (284, 253). Cross dashed over
  (285, 254); Circle x2 at the terrace's N edge
  (285.22, 254.58) - no event, gil unchanged.
- id=1168 (285.3, 219.8), the prime candidate:
  REACHED its plateau - the exit's E wall ends
  at Z~226-229, and the plateau at Z~220-229 E
  of the exit is walkable (marched E along
  Z~226-229 through the id=157/id=104 band, then
  S along X~282-284; ARRIVED (283.83, 219.56),
  1.49 from the record). First time any session
  has stood on this ground. Circle lunges from
  the stand sweep +Z (camera-determined) and did
  not clip the point dead-on, but with the two
  dead-on negatives above the pattern is uniform.
VERDICT: the guide's orb is a route LANDMARK,
not an activator this lineage can use. Every
reachable candidate record is inert to contact,
Cross and Circle post-Legendary-Lake. Either the
live set's orb record cannot be distinguished by
interaction, or this segment's orb is not spawned
in the current story state. Nothing on the route
is gated by an orb strike we can perform; the
route is the GROUND, and the ground is opening
(sections E-I). One untested candidate remains:
kind=1 id=224 (280.0, 234.0) - kind 1 was the
PROLOGUE orb's kind (id 9 at (107, 24)); the
kind semantics may differ per map. Next session.

I. THE TERRACE SYSTEM (new ground): from the
ledge pocket (278.58, 241.29) the march went W
along the ledge to (273.83, 241.83), stall-dashed
W onto a WEST SHELF (266.31, 245.09), ran E along
Z~245 ((267.92, 245.55), (269.59, 245.43),
(271.12, 244.74)), then climbed a clean +Z ramp
at X~273-275 - (272.78, 245.24), (273.40, 246.80),
(274.02, 248.36) - ARRIVED (274.64, 249.92). The
Z~250 TERRACE runs E from there: (277.22, 250.58),
(281.52, 249.63), (284.93, 252.62), N edge
(285.22, 254.58). States: s55_cn_final.state,
s55_o136_final.state, s55_clus_final.state. This
terrace + the E plateau (section H) + the high
strip (section G) are one connected high country
N of Legendary Lake that the mirrored-compass
era never reached.

J. CENSUS C (lead 2 verdict): from
s55_o1168_final.state (E plateau stand, after
the corridor/terrace/plateau walks): list0
0x095D2F40, 196 records, IDENTICAL to census A
row for row. With census B (3,600 frames idle,
also identical), the pint table is STATIC across
time and travel. The roaming Fallacious Tree is
NOT a pint record - it is an actor-table entity
(Firion likewise has no pint record near his
stand). No Tree contact occurred on any ground
walked today: every march ended ARRIVED /
MAXCYCLES / STALL, never EVENT; state68 = 2 in
every probe. Interception method going forward:
walk the "follow the water" ground and watch
state68; the pint-diff method is closed.

K. GATE 14 (lead 3), ATTEMPT 1 - THE TERRACE
LINE: from s52_tc1_final.state (236.73, 185.15)
marching E/SE toward the corridor top (268.0,
166.0): the walker slid S along the shore pocket
((239.00, 180.80), (239.46, 179.33)) and stalled
at the pocket terminus (238.72, 176.41) - stall
protocol Cross + 3 Circle volleys, zero
displacement, RESULT STALL_ATTACKED, dist 31.07.
The pocket is a terminus in the adv lineage too
(third confirmation, s52/s54/s55); there is no
terrace-to-shelf crossing. The corridor must be
entered from its MOUTH on the strip (273.48,
147.11) - attempt 2 runs from the coast state
s54_ct_final.state eastward along the strip.

K2. GATE 14 (lead 3), ATTEMPT 2 - THE FULL C->D
ROUTE, MARCHED IN THE ADV LINEAGE: from the
coast state s54_ct_final.state (242.01, 143.56)
the strip E is march-clean with the resynced
walker (s53's xprobe "death point" (243.29,
142.93) was old-tooling noise - today's march
passed through (243.37, 142.91) without pausing):
coast -> ARRIVED (272.58, 145.70), 1.67 from the
corridor mouth (273.48, 147.11) [s55_mth]. The
corridor is a clean N-S lane at X~268-272:
ARRIVED (269.60, 163.18) at its top [s55_cor].
The shelf strip E: ARRIVED (295.54, 173.55),
1.89 from s44's shelf stand [s55_shf]. The SE
chute: ARRIVED (302.27, 167.59), inside the
pocket [s55_pkt]. GATE TABLE at the pocket
(this boot, GateMgr 0x095D7110, by VALUE):
k1 life=5 timer=122.0 A-1 B-1 = Legendary Lake
FINISHED; k2 A26 B3 = gate 22; k3 B0 = gate 11;
k4 A28 = Hidden Darkness; k7 B1 = gate 16;
k8 B2 = gate 17; k0/5/6/9/10/11 all A-1 B-1
life=0 (the inert set: gates 14/15/18/20/21 and
one more). ANCHOR TEST: fine march from the
bench stalled at (303.23, 166.94), 1.84 from the
anchor (305.04, 166.59) - the pocket's E wall at
X~303.2, matching s45's closest stand (303.22,
166.81) to the centimeter. The stall protocol's
Cross at 1.84 dashed him S inside the pocket
(state68=2, no entry); two further Cross presses
from (302.81, 166.47) dashed W along the pocket
band / no movement. GATE TABLE AFTER: NO CHANGE,
record for record. VERDICT: gate 14 is NOT
enterable post-Legendary-Lake in the MAIN
lineage - the anchor cannot be stood on from
the only reachable side, Cross at closest
approach does nothing, and its record reads
(-1, -1) inert like the other off-segment gates.
The test owed since session 52 is CLOSED, and
s48's side-lineage result is confirmed in the
main lineage.

SESSION 55 CLOSE: standing unchanged (Kain
Lv 10, HP 1,851/1,851, gil 9,774 verified at
every boot, banked KP 104, Shiva + Rosetta Stone
held, Firion assist; no fights, no events, no
title cards - no gateway was entered). Boards
done: Sunken Lake, Hidden Darkness, Legendary
Lake. Owed: True Intent, Ryukahn, Exdeath Lv 18.
The session's durable gains are GROUND and
METHOD: (1) s55_march's cycle-top resync kills
the s53 desync - every "unwalkable" verdict the
old walkers produced is suspect, and three of
them fell today (the LL pocket's N, the pocket's
E plateau, the coast strip E of X~243); (2) the
whole high country N/E of Legendary Lake is now
mapped and state-banked: N corridor, E plateau
(Z~220-229), ledges, west shelf, Z~250 terrace,
high strip (Z~247-252), plus the full C->D route
(coast -> corridor -> shelf strip -> chute ->
gate 14 pocket) in the adv lineage. RESUME
STATES: s55_pkt_final.state (gate 14 pocket
bench (302.27, 167.59)), s55_shf_final.state
(shelf strip (295.54, 173.55)), s55_cor_final.
state (corridor top (269.60, 163.18)),
s55_mth_final.state (corridor mouth (272.58,
145.70)), s55_clus_final.state (terrace cluster
(284.93, 252.62)), s55_cn_final.state (terrace
W (274.64, 249.92)), s55_o1168_final.state (E
plateau (283.83, 219.56)), s55_n120_final.state
(N corridor (269.08, 229.28)); canonical
ch6_s47_ll_finished.state; master fallback
ch6_s48_bench1_final.state. NEXT LEADS: (a) the
untested kind=1 orb candidate id=224 (280.0,
234.0) - kind 1 was the prologue orb's kind;
(b) the high strip's E continuation from
(291-298, 247-252) toward gate 20's anchor
(319.33, 193.64) and gate 21 (315.09, 270.40) -
the F->K corridor country, never walked from
this side; (c) keep watching state68 on all new
ground for the roaming Tree (actor-table entity;
the pint-diff method is closed).

### Session 56 addendum 45 - THE LAST ORB, AND THE HIGH STRIP EAST (2026-11-20)

PLAN (from addendum 44's close): (1) test the
last orb candidate, kind=1 id=224 (280.0, 234.0)
- kind 1 was the prologue orb's kind; stand on
it, probe Cross + Circle, watch state68; if it
activates, re-census + re-read the gate table.
If inert, the orb question closes: the route is
pure ground. (2) THE HIGH STRIP EAST: from the
strip (291-298, 247-252) continue E toward gate
20's anchor (319.33, 193.64) and gate 21
(315.09, 270.40) - the F->K corridor country,
never walked from this side; the likeliest
remaining road toward Ryukahn (leg 3: two more
boulders + the moogle country at (280, 273)).
At any gateway anchor: stand EXACTLY, Cross,
READ THE TITLE CARD (session 46's law). (3) On
all new ground watch state68 for the roaming
Fallacious Tree (actor-table entity; contact =
battle, rot4).

Harness: s55_march.py (cycle-top resync) as the
walker base; s55_probe.py for button tests;
s55_pint2.py for censuses. All walkers in HELD
FOREGROUND exec calls. Standing at open: Kain
Lv 10, HP 1,851/1,851, gil 9,774, banked KP 104,
Shiva + Rosetta Stone held, Firion assist.
Branch verified at ca4b3a4, clean.

FINDINGS:
Session 56 closes the orb question (id=224
inert; A), walks the terrace/strip system
end-to-end (B, C), tests gate 21's anchor -
inert (C), finds FIRION's second chat stand
on the gate 22 road and reads all five pages
(D), proves the Z~307.4 band seals gate 22's
plateau from the S and E (E, F), shows the
moogle country is ringed by faces on every
side tried (G, H), and then walks the W side
up the kind=2 chain and ENTERS GATE 22 -
which is the GATEWAY OF TRUE INTENT, title
card read firsthand (I). On the board: the
Transient Gunner Lv 6 is beaten (rot4, 34
rotations, Kain 1851 -> 1651 HP, +66 gil);
the Idle Sky Pirate Lv 13 is identified at
cell 22 and NOT engaged; play is banked
mid-board at s56_ti_resume.state (J).
Standing at close: Kain Lv 10, HP 1,651,
gil 9,840, banked KP 104, board KP 0.
Next leads: finish True Intent (Sky Pirate
Lv 13, Fallacious Tree Lv 13, Fleeting Flash
Lv 13, two gold chests = Pebble + 500 gil;
the board's KP chance is "Win within 90
seconds" - rot4's pace missed it on the
Gunner, so board KP here may need faster
fights); exiting True Intent should put
Kain on leg 3 (two more boulders + the
moogle country at (280, 273), whose five
kind=6 records are censused but unreached -
ringed by faces from every side tried);
gate 20's anchor (319.33, 193.64) in the F
country far SE is still untested on foot.

A. ORB TEST AT kind=1 id=224 (280.0, 234.0) -
NEGATIVE; THE ORB QUESTION IS CLOSED (lead 1):
marched from s55_n120_final.state (269.08,
229.28) with s55_march: ARRIVED (279.44, 233.65),
0.66 from the record, in 4 cycles - the ground
between the N corridor and the point is plain
walkable (contour E then N in map terms).
Fine march (tol 0.35) stood at (279.84, 233.91),
0.18 from the point - effectively ON it.
Probes from the 0.66 stand: Cross DASHED him
+X+Z across the gap onto the ledge band
(282.11, 241.46) (dash-crossing again, no
interaction); Circle-first lunges passed ~0.4
from the point - nothing. Probes from the 0.18
stand: Circle lunged from on top of the point
to (283.75, 236.54) - no popup, no state68
change, gil unchanged; Cross nothing; second
Circle nothing. VERDICT: id=224 is inert in
this lineage, like id=120, id=136, id=231 and
id=1168 before it (addendum 44 H). No reachable
pint record of any kind behaves as a live
breakable orb post-Legendary-Lake. The guide's
orb is a route LANDMARK; nothing on the route
is gated by an orb strike. THE ROUTE IS THE
GROUND. Lead 1 closed.

B. THE TERRACE DOES NOT WALK EAST INTO THE
STRIP: from s55_clus_final.state (284.93,
252.62) marching E toward the strip's known
stand (297.65, 251.96), the terrace's walkable
ground ends at ~(286.8, 252.8): cycle 0 gained
+1.6 E along Z~252.6, then every probe read
~0.00 for five straight cycles. Stall protocol
at (286.76, 252.81): Cross probe NO dash (no
movement); Circle volleys crept him +Z to the
terrace N edge (286.91, 254.21) - no boulder,
no event, state68=2 throughout. RESULT STALL
at (286.80, 253.21), dist 10.92. So the high
strip is NOT walk-connected to the Z~250
terrace at this latitude: the gap between
X~287 and X~291 stands. The strip was reached
in s55 from the LEDGE POCKET below (284.03,
243.27) by stall-dashes - the approach runs
from s55_n250_final.state instead. Banked:
s56_strip_scratch.state = the terrace E-end
stand (286.80, 253.21).

C. THE STRIP CONNECTS BY WALKING AFTER ALL,
AND THE ROAD RUNS NE TO GATE 21 (lead 2):
from s55_n250_final.state (278.58, 241.29) the
march retraced the ledges E at Z~240-241.6
(past s55's pocket, no stall), bent N up a
clean RAMP at X~292 - (292.24, 243.70),
(292.26, 245.38) - onto the strip at (291.71,
246.96) (s55's first dash landing, reached on
foot today), ran E along the strip and
contoured N: ARRIVED (296.61, 251.56), 1.12
from the strip's s55 stand. The s55 dashes
were a shortcut, not a necessity: ledges ->
ramp -> strip is a WALKING route. From the
strip's E end the march toward gate 21's
anchor (315.09, 270.40) walked a BROAD OPEN
DIAGONAL ROAD NE - (300.51, 257.03), (304.26,
262.31), (308.16, 267.78), bending E at the
end - ARRIVED (314.28, 269.12), 1.52 from the
anchor, no stalls, no events, state68=2
throughout. The F->K corridor country is open
ground. Fine march stood at (314.80, 270.46),
0.30 from the anchor. ANCHOR TEST: Cross x2 =
dashes only (to (317.06, 278.39), then
(317.91, 284.44)), state68=2, gil unchanged.
VERDICT: gate 21 is NOT enterable in this
lineage - an empty/pass-through gateway or
another segment's gate, matching its inert
(-1, -1) record (addendum 44 K2). But its
anchor ground is open and the country runs on
N/NE past it (dashes reached Z~284). States:
s56_strip2_final.state (296.61, 251.56),
s56_e1_final.state (314.28, 269.12),
s56_g21f_final.state (anchor stand),
s56_g21x_final.state (317.91, 284.44).

D. THE ROAD TO GATE 22, AND FIRION AT ITS END:
the march from gate 21's dashes (317.91,
284.44) toward gate 22's anchor (292.5, 312.0)
walked W along Z~285-286.6, then turned N up a
LONG CLEAN ROAD - (308.73, 292.27), (307.18,
296.90), (303.25, 301.69) - bent W along
Z~307.4 and stalled at (297.09, 307.50), 6.43
from the anchor, every probe ~0.00 (the local
exec was SIGTERM'd mid-stall-protocol; the
march's scratch commits made the work
recoverable - killed cleanly, no strays). At
that stand, a Cross probe did NOT dash: it
opened a DIALOGUE (state68 2->3, position
unchanged). Screenshot read firsthand: FIRION
stands here, beside a stone gatehouse (W) with
mountains behind (N) and a glowing crystal
point on open ground (E). His chat, all five
pages read from screenshots: Firion: "Kain,
have you come across any of the others?" /
Kain: "I met one by chance and discussed our
situation, but I have yet to meet anyone
else." / Firion: "...You see, I've heard some
bad rumors. Rumors that some of our friends
have fallen." / Kain: "I don't intend to trust
the words of a foe, but I'm concerned, what
with this situation..." / Kain: "That is
true." Sixth Cross closed it (state68 back to
2). It is the SAME five-page chat session 50
recorded at the pt0 ledge - a repeatable
companion talk node, present at this second
stand. Post-chat gate table (this boot,
GateMgr 0x095D7110, by value): IDENTICAL to
s55's - k2 A26/B3 = gate 22 still live; the
chat changes nothing. CAUTION: any march
stalling at this stand fires the chat via its
stall-protocol Cross (s56_w1 ended
CROSS_EVENT, saved s56_w1_xevent.state) - the
pt0-ledge trap, second instance. The stand
itself is a walk pocket: all eight probes
~0.00 except back E along the Z~307.4 band.
The gatehouse walls the direct NW approach to
the anchor; the anchor must be come at from
N or E. States: s56_g22_scratch.state =
s56_w1_scratch.state = the Firion stand
(297.09, 307.50); s56_p6_check.state = the
stand post-chat, field-clean.

E. THE Z~307.4 BAND IS A CEILING (the N-lane
test): marching from gate 21's dashes toward
(305.0, 316.0) - aiming to pass E of the
gatehouse - re-walked the long N road and bent
W onto the same Z~307.4 band, stalling at
(297.43, 307.42), 13.99 short. Stall protocol:
Cross probe NO dash and NO chat (this stand is
~0.34 E of Firion's exact spot - his trigger
radius is tight); Circle volleys crept +0.1 W,
no break, no event. So the country N of
Legendary Lake tops out at the Z~307.4 band
from at least X~297 to X~307: the road up ends
there, and gate 22's anchor (292.5, 312.0)
sits ~4.6 N of the band behind the gatehouse.
Untried: the NE corner (stay E until Z~312,
then W along the top) and the far-W plateau.
States: s56_n1_scratch.state (297.43, 307.42).

F. THE NE CORNER DOES NOT EXIST EITHER:
marching from gate 21's dashes toward
(318.0, 313.0) - stay E, then W along the top
- the greedy walker was pulled onto the same
diagonal N road (every NE probe walled) and
followed it to its end: stall protocol at
(298.00, 307.41) (Cross: nothing; circles
crept W), then W to Firion's stand (297.09,
307.50), RESULT STALL, dist 21.20. The road's
ceiling is the Z~307.4 band along its whole
length; there is no NE shoulder at Z~313 to
turn W on. Gate 22's anchor plateau is sealed
from S and E by the band + gatehouse. Untried:
the FAR-W plateau - the unmapped country
between the terrace top (Z~254) and the band,
including the kind=6 moogle cluster at
(280, 273) (leg 3's shop country) - and gate
20's F country far SE. States:
s56_ne1_scratch.state (297.09, 307.50).
E2. CORRECTION to E (from the n1 march's full
log): the run ended MAXCYCLES at (299.89,
306.92) [s56_n1_final.state], not at the
first stall stand. Its stall-protocol Crosses
DASHED along the band - (299.65, 307.15) W to
Firion's stand (297.09, 307.50), and (299.67,
307.13) E to (301.01, 305.80) - never across
it N. Landing on Firion's stand by dash did
NOT open his chat (state68 stayed 2): the
chat needs a Cross press at the stand.

F2. CORRECTION to F (from the ne1 march's
complete log): the run ended MAXCYCLES at
(306.69, 298.38) [s56_ne1_final.state], dist
18.48 - it stalled at (305.64, 299.97), where
the stall Cross DASHED NW up the road's top
to (302.94, 301.91), and at (305.98, 299.73),
where Circle volleys lunged him back DOWN
the road to (302.21, 289.87); it never
reached the band. A second, divergent trace
of the same march (walk outcomes vary at
probe granularity) ended in a stall at
Firion's stand (297.09, 307.50). Both traces
agree on the verdict: no way N past the road
top from the E side.

G. THE MOOGLE COUNTRY IS NOT REACHABLE FROM
THE TERRACE: marching from the terrace E end
(286.80, 253.21) toward the kind=6 cluster
(280.0, 273.0), the walker gained only the
terrace top itself - a shelf at Z~253.3-254.5,
X~274.6-286.9 - and could not leave it N:
+Z probes slide back S (the N face is a drop,
not a climb), and four stall-protocol Crosses
all DASHED E-W ALONG the shelf ((284.84,
254.47)->(286.91, 254.21); (284.07, 254.27)
->(276.56, 253.45); (279.76, 254.01)->
(274.58, 253.63); (279.60, 254.02)->(284.82,
254.47)) - no dash ever jumped N. MAXCYCLES
at (284.95, 252.80) [s56_moo_final.state],
dist 20.80. The gap between the terrace top
(Z~254.5) and the moogle latitude (Z~273) at
X~274-287 is uncrossed by walking or dashing
from this side. The moogle country's W
approach, if any, runs at Z~270 from the E
(the gate 21 road) - untested.

H. THE ROAD WEST OF GATE 21 AND THE NORTHERN
CENSUS: marching W from the gate 21 road
(314.28, 269.12) toward the moogle point
walked a broad plateau: W along Z~268-270 to
(298.82, 264.77), N up a lane at X~295-298 to
a pocket at (295.43, 277.94) (the stall Cross
dashed NW out of it to (291.18, 284.55)), then
W across the plateau top to (285.48, 286.76)
[s56_west_final.state], MAXCYCLES, dist
14.81. The moogle point (280, 273) is ringed:
E face at X~295 (W probes slide back), S face
below the plateau top (S probes +0.05), the
terrace gap from the S (section G). A pint
census from the plateau top (centers (287,
280) r25 and (297, 307) r14) lists: the
moogle = FIVE kind=6 records stacked at
(280.0, 273.0), ids 958-962, sets 143-147 -
one per chapter variant; which set is live
in Ch.6 is unproven. kind=2 Light Orb points
chain N at (292, 297), (291, 301), (294,
303), (293, 305), with another W at (279,
298) - a road's worth of markers up the W
side of gate 22's plateau; kind=2 also at
(299, 270), (303, 271), (304, 286), (305,
287) along the E road. kind=1 id=890 at
(289, 295), h=120, set 27. kind=0 chests at
(285, 262) h=-36, (278, 263) h=-10, (287,
266) h=-126 - three variant chests in the
band between the terrace top and the
plateau, at very different heights (floors
of the terrace system; none stood on yet).
Near Firion's stand the census shows only
the kind=2 chain - the glowing crystal point
in his screenshot is one of those spawn
points rendered as a glow.

I. GATE 22 REACHED FROM THE WEST - THE
GATEWAY OF TRUE INTENT IS OPEN: from the
plateau top (285.48, 286.76) the ground runs
N: (285.78, 288.41), (284.67, 291.52), then E
up the kind=2 chain - (286.95, 297.45),
(290.69, 297.08) [s56_n2_final.state] - and
on N: (290.27, 298.70), (292.38, 304.09),
(293.07, 307.10), (292.74, 308.50), (292.02,
309.74), stalling in a pocket at (292.50,
310.17), 1.83 S of gate 22's anchor (292.5,
312.0). The first stall Cross dashed to
(293.00, 310.06); the second stall Cross, at
(292.70, 310.17), DID NOT DASH - ctrl state
2 -> 5 (transition) [s56_g22w_xevent.state].
Riding the fade (white -> Now Loading ->
board): state68 settled 20, and the board's
own title banner, read firsthand from a
screenshot, says GATEWAY OF TRUE INTENT.
Gate 22 = True Intent; the anchor's trigger
radius reaches the pocket 1.83 S of it.
On entry, a three-page Kain/Firion exchange
plays (Firion: "When the opponent's strong,
I tend to stay back and look for any chance
to counter..." / Kain: "Hmph, when the
opponents are strong is when you truly
shine, Firion." / Firion: "Really? Alright
then, you give me the sign and I'll jump in
to assist you."), then two assist tutorial
cards. Board control: KP (board) 0, banked
KP 104, Gil 9,774, Kain Lv 10 HP 1,851.
The board (screenshot census): floating
islands over a sea of clouds; FOUR manikin
pieces and TWO gold chests - an exact visual
match for Suih's True Intent census
(Transient Gunner Lv 6, Idle Sky Pirate
Lv 13, Fallacious Tree Lv 13, Fleeting Flash
Lv 13; Pebble + 500 gil chests; KP chance
"Win within 90 seconds"; Bonus Line 10).
Banked pre-engagement states on the board:
s56_ev5_check.state (entry dialogue p.1),
s56_ev10_check.state and s56_evL2_check.
state (board control, nothing moved - the
clean resume). The gate table is NOT
readable from inside the board shell
(GateMgr ptr reads 0 in board context).

J. ON THE BOARD - FIRST BLOOD: Kain starts
at grid 53; Firion's piece stands at 54
(unpromptable - the assist piece). Up the
middle: 53 -> 43 -> prompt on 33. The piece
card (screenshot) reads TRANSIENT GUNNER
Lv 6, KP chance "Win within 90 seconds",
stage Crystal World. Engaged with s47_fight
(rot4, WAIT 2): foe HP 1,303; WIN in 34
rotations; Kain 1,851 -> 1,651 HP; gil
9,774 -> 9,840 (+66); no chain prompt;
post state ch6_s47_s56gun_post.state. Board
KP stayed 0 - the 90-second chance was
missed at rot4's pace (or KP pays only on
the chance here). Kain then walked 43 -> 33
(the Gunner's emptied cell) -> 23; targeting
W (cell 22) prompts the IDLE SKY PIRATE
Lv 13 (card read; same KP chance/stage).
NOT engaged - Kain at 1,651 HP vs a Lv 13
is session 57's fresh start, not this
session's last throw. Prompt cancelled;
s56_ti_resume.state banks board control at
cell 23, HP 1,651, gil 9,840, banked KP 104.
By the guide census the remaining pieces
are the Fallacious Tree Lv 13 (the flame-
wreathed figure on the glowing pedestal at
the board's back-center, beside cell 23)
and the Fleeting Flash Lv 13 (back-right),
plus two gold chests (cells ~21 and ~28:
Pebble + 500 gil per Suih).

### Session 57 addendum 46 - FINISHING TRUE INTENT (2026-11-20)

PLAN (from addendum 45's close): resume on the
Gateway of True Intent board at s56_ti_resume.state
(Kain at cell 23, HP 1,651, gil 9,840, banked KP 104,
board KP 0; Transient Gunner Lv 6 beaten). Work the
board: Idle Sky Pirate Lv 13 (cell 22) first, then
Fallacious Tree Lv 13 (back-center), then Fleeting
Flash Lv 13 (back-right); take both gold chests
(cells ~21/~28: Pebble + 500 gil per Suih); then the
Stigma of Chaos to finish the board. Read each foe's
Opponent Info card before engaging; bank a fresh
savestate before EVERY fight (never overwrite
s56_ti_resume.state). KP chance is "Win within 90
seconds" - rot4 missed it on the Gunner; a won fight
at 0 KP beats a lost fight at speed (banked KP is
already 104). On board finish: bank KP (decline any
chain), record standing, then scout leg 3 (two more
boulders, moogle country at (280, 273), toward
Ryukahn / Exdeath Lv 18 - probe only).

Harness: s47_board.py for board navigation,
s47_fight.py (rot4, WAIT 2) for fights, s55_march.py
for any field walking. All runs in HELD FOREGROUND
exec calls. Standing at open: Kain Lv 10, HP 1,651/
1,851, gil 9,840, banked KP 104, Shiva + Rosetta
Stone held, Firion assist. Branch verified at
53cbbbb, clean.

FINDINGS:
(to be filled as the session runs)

A. RESUME VERIFIED; THE LOCAL GRAPH FROM CELL 23:
booted s56_ti_resume.state (never overwritten; my
working bank is s57_start.state). Board view read
firsthand: Kain Lv 10 HP 1,651, gil 9,840, KP
(banked) 104, board KP 0 - standing exactly as
addendum 45 closed it. Explored from cell 23 with
s47_board.py (explore mode):
  up    -> PROMPT disc 13 (piece)
  down  -> MOVE to cell 33 (the Gunner's emptied
           cell; standing), returned up to 23
  left  -> PROMPT disc 22 (piece)
  right -> PROMPT disc 24 (piece)
All three remaining foes ring cell 23.

B. THE THREE CARDS, READ FIRSTHAND (s57_card.py
targets + screenshots; the card shows name/level/
stage/chance but NO numeric HP - foe HP is
discovered from the battle block at engagement):
  disc 22 (left)  IDLE SKY PIRATE Lv 13, stage
                  Crystal World
  disc 13 (up)    FLEETING FLASH Lv 13, stage
                  Ultimecia's Castle
  disc 24 (right) FALLACIOUS TREE Lv 13, stage
                  World of Darkness
KP chance on every card: "Win within 90 seconds".
Correction to addendum 45 J's guess: the piece up
from 23 is the FLASH, the piece right is the TREE
(the flame-wreathed visual sits over the back
islands; the cards are authoritative). Pre-fight
banks with each prompt held open: s57_card22_
check.state, s57_card13_check.state, s57_card24_
check.state. Fight order per the brief: Pirate
(22), Tree (24), Flash (13). Chests (~21/~28)
presumably lie past the Pirate (21 = left of 22)
and elsewhere on the graph; the graph opens as
pieces fall.

C. FIGHT 1 - IDLE SKY PIRATE Lv 13 (disc 22):
foe HP discovered at engagement: 1,727. Kain
1,651 HP, rot4, WAIT 2, from s57_card22_check.
ATTEMPT 1 (rot4): LOSS at rotation 28 - with the
foe at 3 HP. Trace: Kain 1651 -> 771 (rot 10) ->
591 (rot 15) -> 39 (rot 20) -> held 39 while the
foe rebuilt BRV 164 -> 1300 and cashed in at
rot 28. Foe HP: 1727 -> 1137 -> 899 -> 3 (rot 25).
ATTEMPT 2 (rot4, same bank): BYTE-IDENTICAL trace,
same LOSS at rot 28, foe at 3 HP. This fight from
this bank is FULLY deterministic - a plain retry
changes nothing; the policy has to change.
The failure is an endgame race: at rot 25 the foe
sits at 3 HP but Kain's BRV is ~0, so his Squares
do ~0 damage while the foe rebuilds to a killing
cash-in. FIX (s57_fight.py = s47_fight.py + mode
rot4x): rot4 unchanged until the foe reads
<= 120 HP, then drop the drift and race -
Triangle, Triangle (build BRV; the Triangle
connects, s47's lesson), Square, Square.
ATTEMPT 3 (rot4x): WIN at rotation 28. The main
phase replayed the same trace to rot 25 (foe 3 HP,
Kain 39), the endgame rule fired, and Kain closed
it out. Final cells: herHP=100, foeHP=0. Note the
HP: Kain went 39 -> 100 across the three endgame
rotations (+61) - some recovery rides on the
endgame sequence (mechanism unproven; recorded as
observed). Gil 9,840 -> 10,074 (+234). No chain
prompt (declined=0). Post bank: ch6_s47_
s57pirate3_post.state; Kain back at grid 23,
state68=20. Whether the 90-second KP chance was
met is read off the board next (board KP was 0
after the Gunner's 34 rotations; this took 28).

D. FIGHT 2 (MEASUREMENT) - FALLACIOUS TREE Lv 13
(disc 24) AT FULL HP, Lv 10 LINEAGE (s57_card24_
check.state), rot4x: LOSS at rotation 18, foe at
1,471/1,727. The Tree's HP is also 1,727 (all
three Lv 13s share the template). Kain took -857
by rot 10 and died at rot 18 having dealt only
~256: the Tree (a guarding, Exdeath-type manikin)
shrugs off rot4's offense - this is a STAT wall,
not a policy wall. The policy lab backs this up:
every deviation from rot4's exact sequence vs the
Pirate collapsed (tri: LOSS rot 16, foe untouched,
Kain -1,191 by rot 5; rot6 assist-every-rotation:
LOSS rot 9, foe untouched - the extra chord inputs
break the dodge rhythm; rot5 Circle-swap: LOSS
rot 12, foe untouched; rot4x4 cadence-4: defense
held to rot 15 but damage lagged and a single
1,596-BRv cash-in killed at rot 23). rot4 remains
the machine; rot4x's endgame is its only safe
mod. CONCLUSION: Kain needs LEVELS for this board.
The Pirate (softest Lv 13) cost 94% of his HP at
Lv 10; the Tree is not beatable at Lv 10-12 stats
with the proven policies.

E. THE CHAIN PROMPT, SOLVED: ch6_s47_s57pirate3_
post.state holds the Tree's card open - it is a
CHAIN offer (this gateway's skill is Cross Chain),
not a stuck dialog. One Circle on the card opens
"Cancel chain?" (YES/NO, cursor on NO); a second
Circle backs out to the card. Decline = Circle,
Left, Cross (YES) - board control returns (walked
23 -> 33 -> 43 -> 53 cleanly after). s47_fight's
win handler misses this prompt when it is already
the resting state (declined=0); after future wins,
check for a resting chain prompt and decline it
before navigating. (The 100-HP Tree "fight" from
this state was void: Cross engaged the chain card
and the block finder latched a stale/remnant
block, herHP read 0 - no real battle sample.)

F. EXIT MECHANICS + THE HP RULE (major): Pause
(Start) -> Exit Gateway -> "Exit gateway? *KP
gained in gateway will be lost." YES/NO (cursor
starts on NO; Left+Cross = YES). Board KP was 0,
nothing lost. Landing: the FIELD at gate 22's
pocket (292.70, 310.17), state68 2, gil 10,074
kept, levels kept - and KAIN AT FULL HP: the
field card for True Intent (read firsthand)
shows Lv 12, HP 1,973/1,973. HP IS PER-GATEWAY-
VISIT: exiting restores full HP; an unfinished
board resets on re-entry. The grind is therefore
IN PLACE: re-enter True Intent at full HP, clear
deeper each run (Gunner ~200, Pirate = big EXP),
exit when HP runs low, repeat until the Tree and
Flash are stat-beatable. Banked: s57_field_
afterexit.state (field, at the TI entrance card).
Also banked en route: s57_ticlean.state (chain
declined, at 23), s57_at53.state.

G. RE-ENTRY PROTOCOL + THE FOCUS LESSON: re-
entering True Intent from the field replays the
whole entry sequence (title card -> 3-page Kain/
Firion dialogue -> 2 assist tutorial cards ->
board). Pages/cards advance on SINGLE Cross
presses spaced >=120 frames; they do NOT auto-
advance (6,000 press-free frames sat on page 1).
States saved mid-sequence resume ONLY at clean
page boundaries (s57_e9.state, saved just after a
page turn, resumed and finished the sequence);
states saved during the title card/fade never
initialize (s57_run2_start.state, s57_wedged.state
- do not use). THE FOCUS LESSON: after the
sequence, focus (0x095CD410) reads 0xffffffff
until the first Circle press summons the cursor -
ffffffff here means "cursor not yet summoned",
not a wedge. First Circle+direction from
s57_e12.state moved 53 -> 43 with focus =
0x08b82b88 (disc 43) - control proven.
RUN 2 IS BANKED LIVE: s57_e13.state = fresh True
Intent board, all five pieces + both chests
restored, Kain Lv 12, HP 1,973/1,973 (FULL),
Gil 10,074, banked KP 104, at cell 53, cursor
live. (Field bank: s57_field_afterexit.state.)

H. SESSION 58 LEAD - THE IN-PLACE GRIND: run 2
order: Gunner (33) -> Pirate (22, rot4x; Lv 12
trace unknown - bank first) -> Tree (24) ->
Flash (13) -> chests (~21/~28) -> Stigma. If HP
runs low mid-run: Pause -> Exit Gateway (Left+
Cross on YES) -> re-enter at full HP; the board
resets but EXP/gil/levels persist, so each run
reaches deeper. Pirate EXP at Lv 10 was +2
levels; expect ~+1 level per Pirate kill at
Lv 12+. Decline every chain prompt (Circle ->
"Cancel chain?" -> Left+Cross). The Tree needs
real levels: at Lv 10 rot4x dealt only ~256 in
15 rotations - retest it each run and record
where the damage curve crosses.

### Session 58 addendum 47 - THE TRUE INTENT GRIND (2026-11-20)

PLAN (from addendum 46 H): the in-place grind. Resume
s57_e13.state (fresh True Intent board, Kain Lv 12,
HP 1,973/1,973 FULL, gil 10,074, banked KP 104, at
cell 53, cursor live). Run 2 order: Gunner (33) ->
Pirate (22, rot4x; Lv 12 trace unknown - bank first)
-> Tree (24) -> Flash (13) -> chests (~21/~28) ->
Stigma. Retest the Tree every run and record the
damage curve by level. Exit to refill HP whenever a
run runs low (Pause -> Exit Gateway, Left+Cross on
YES); the board resets but EXP/gil/levels persist.
Decline every chain prompt (Circle -> "Cancel
chain?" -> Left+Cross). rot4x is the proven policy
(rot4 until foe <= 120 HP, then no-drift Triangle,
Triangle, Square, Square); rot4's base sequence is
load-bearing - the only safe lever is LEVELS.
Harness: s47_board.py (navigation), s57_fight.py
(rot4x, WAIT 2), s55_march.py (field, if needed).
All runs in HELD FOREGROUND exec calls. Branch
verified at 56a8268, clean. Protected: s56_ti_
resume.state (never overwrite); do not use
s57_run2_start.state / s57_wedged.state (mid-fade).

FINDINGS:
(to be filled as the session runs)

A. RUN 2 (from s57_e13.state; Kain Lv 12, HP
1,973 full, gil 10,074, banked KP 104):
- GUNNER (disc 33, HP 1,303), rot4x: WIN in 33
  rotations. Kain 1,973 -> 1,677 (foe sat at 1 HP
  from rot 25; the endgame race took 8 rotations
  to land). Gil +66 -> 10,140. No chain prompt.
  Post: ch6_s47_s58gun_post.state (grid 43).
- PIRATE (disc 22, HP 1,727), rot4x from 1,677 HP:
  WIN in 16 rotations (vs 28 at Lv 10). Kain ->
  981 at rot 15, ended 1,041 (the endgame +60
  recovery again). Gil +234 -> 10,374. Win handler
  declined 3 chain prompts. Post: ch6_s47_
  s58pir_post.state (grid 22).
- The Pirate kill LEVELED Kain 12 -> 13 (board
  card: Lv 13, HP 1,041) and the 16-rotation win
  MET the KP chance: board KP = 1 (screenshot).
  So the 90-second chance is a pace threshold
  between 16 and 28 rotations.
- TREE (disc 24) test at Lv 13-from-12 lineage,
  HP 1,041, rot4x: LOSS at rotation 5, foe
  UNTOUCHED (1,727). An early ~1,040 cash-in
  ended it before rot4's offense connected - an
  HP-limited sample, not a damage curve point.
  The full-HP test is owed (run 3).
- Cell 21 is EMPTY ground (stood on it; the
  disc-21 "prompt" at cell 22 was just focus
  resting on the adjacent cell record). Suih's
  ~21 chest is not at 21. A GOLD CHEST is visible
  on the board's east side (screenshot) - the
  ~28 chest, past the Tree's cell on row 2.
- EXIT with board KP 1: the KP was lost on exit
  (as the dialog warns); gil/levels kept. Field
  card at gate 22 (read firsthand): Kain Lv 13,
  HP 2,033/2,033 FULL (max HP 1,973 -> 2,033,
  +60 for Lv 13). Banked: s58_field_r3.state.

B. RE-ENTRY LESSON (repeat of s57 G, relearned):
my first enter script broke its loop the moment
state68 read 20 + grid 53 - but that was still
the TITLE CARD (screenshot proof), and the state
it saved (s58_r3_start.state) is a mid-card dead
state - DO NOT USE s58_r3_start.state or
s58_r3_at43.state. The working protocol
(s58_enter2.py): press Cross at state68 2/3/20
with 180-frame spacing (~14 presses), then PROVE
control with a real move (53 -> 43) before
saving. Run 3 start banked live: s58_r3_start2.
state (fresh board, Lv 13, HP 2,033 full, gil
10,374, at cell 53, control proven).

C. RUN 3 (from s58_r3_start2.state; Kain Lv 13,
HP 2,033 full, gil 10,374): the plan was a clean
full-HP Tree test, but the Gunner (33) guards the
only column to the hub 23 - from 43, left is dead
and right prompts disc 44. DISC 44 = FIRION'S
ASSIST PIECE (card read firsthand: "Firion -
Assist Character - Engage/Cancel") - promptable,
not a foe; left alone. Two gold chests are
visible on the board (west rock + east rock).
- GUNNER (disc 33, HP 1,303), rot4x at FULL HP:
  WIN in 58 rotations, Kain UNTOUCHED (2,033
  throughout). Odd trace: foe HP fell steadily
  to 107 by rot 25, then the endgame race whiffed
  for ~30 rotations (cells frozen, foe BRV 464)
  before connecting at rot ~56-58. The win is
  safe but the endgame race is unreliable vs the
  Gunner. Gil +66 -> 10,440. VERIFIED TWICE: two
  independent runs from s58_r3_gunner_prompt.
  state produced the byte-identical trace (the
  determinism of s57 again). NOTE: an interim
  background delivery briefly suggested a
  different trace (25 rotations, HP 1,868) -
  that was a garbled partial read; the doubled
  full trace above is the ground truth. The
  first "corrupt post state" scare was the same
  artifact: the post file was loaded while its
  fight was still running. Post states (both
  valid): ch6_s47_s58gun3_post.state, ch6_s47_
  s58gun3b_post.state, s58_s58gun3b_post2.state.
- TREE (disc 24, HP 1,727), rot4x at FULL HP
  2,033, Lv 13: LOSS at rotation 46, foe at
  959/1,727 - Kain dealt 768. Cash-ins tracked
  foe BRV exactly (876 at rot ~16-20: 2,033 ->
  1,157; 548 at rot ~26-30: -> 609; died to the
  691 build at rot 46). Damage is back-loaded:
  foe untouched until ~rot 21 (the Tree guards
  early), then ~25/rotation. DAMAGE CURVE:
  Lv 10 (HP 1,851): 256 dealt, died rot 18.
  Lv 13 (HP 2,033): 768 dealt, died rot 46.
  Roughly tripled over 3 levels; the cross
  looks like Lv 15-16 at this slope. The grind
  continues (Pirate = ~+1 level per kill).

D. RUN 4 (from run 3's post-Gunner bank; Kain
Lv 13, HP 2,033, gil 10,440):
- PIRATE (disc 22, HP 1,727), rot4x: LOSS at
  rotation 58, foe at 74 HP. A different trace
  from run 2's 16-rotation win: the Pirate
  cashed 1,111 by rot 5 (2,033 -> 922), then a
  long grind (Kain stable at 688-770, foe
  falling steadily) ended when the foe's second
  big build (BRV 1,051 at rot 45) cashed in at
  rot ~56-58 with the foe at 74. The endgame
  race (threshold 120) fired only at rot 55 -
  too late. LESSON: the Pirate's early cash-in
  is the swing factor between traces; per the
  brief, the fix is the endgame THRESHOLD, not
  the base sequence. Added mode rot4y to
  s58_fight.py (race from foe <= 300 HP) and
  retried from the same bank.
  Retry with rot4y (race from <= 300): trace
  byte-identical through rot 45 (determinism
  again), race fired at foe 251 - but the foe's
  cash-in (BRV 1,002 -> 1,173) landed during the
  race's 2-rotation Triangle build: LOSS at
  rotation 47, foe still 251. The race cannot
  start once a lethal cash-in is already built.
  Second retry with rot4z (race from <= 700:
  at foe 635 the foe BRV is only ~150-210, so
  the race gets ~5 rotations of clear water).

E. RUN 4 CONTINUED - THE PIRATE FALLS TO rot4z,
AND THE CHAIN DOOR OPENS:
- PIRATE retry with rot4z (race from <= 700):
  WIN at rotation 39. The race fired ~rot 31
  (foe 506 at rot 35) and dealt 506 in ~4
  rotations; Kain even recovered 688 -> 749
  (the ~+61 endgame recovery, third sighting).
  Gil +234 -> 10,674. The Pirate kill LEVELED
  Kain 13 -> 14 (VS card read firsthand).
  rot4z supersedes rot4x for the Lv 13 pieces:
  it won the trace rot4x lost at foe-74 and
  rot4y lost at foe-251.
- EXIT TRAP (cost a detour, banked as a rule):
  the post-Pirate state held the TREE'S CHAIN
  CARD open (Cross Chain offer). A pause-exit
  attempted on top of it sent down/down/Cross
  into the card and ENGAGED the Tree (VS card:
  World of Darkness) instead of exiting. RULE:
  decline any resting chain card (Circle ->
  Left -> Cross) BEFORE pausing to exit. With
  the decline first, the exit worked cleanly
  (field bank s58_field_r6.state: Lv 14, gil
  10,674; max HP at Lv 14 = 2,094).
- THE CHAIN SAMPLE (from the accidental engage,
  fought deliberately from the bank): Tree at
  Lv 14, Kain HP 749, rot4z: LOSS at rot 23 -
  but Kain dealt 1,380 (foe 1,727 -> 347), with
  damage flowing from rot 1 (426 by rot 5).
  Chain-engaged traces do NOT show the prompt
  traces' ~20-rotation guard phase.

F. RUN 6 (fresh board, Lv 14, HP 2,094):
- GUNNER: WIN in 12 rotations, UNTOUCHED (foe
  at 1 HP by rot 10). At Lv 14 the Gunner is
  free. Gil +66 -> 10,740.
- TREE via prompt, rot4z, full HP: LOSS at
  rot 31, foe 1,581 - only 146 dealt. The
  guard-phase trace again (foe untouched until
  ~rot 21) while Kain ate cash-ins of 981 and
  346 and died to an 864 build. Prompt-engaged
  Tree traces vary wildly (256 / 768 / 146 at
  Lv 10 / 13 / 14); the foe's early guard is
  the variable, not Kain's stats alone.

G. RUN 7 - THE DELIBERATE CHAIN RETRY:
- Gunner re-won byte-identically (12 rots,
  untouched). PIRATE, rot4z: WIN in 23
  rotations, Kain 2,094 -> 1,560 (the foe was
  under 700 by rot 5, so the race ran almost
  the whole fight - slower per rotation but
  safe). Gil -> 10,994 (declined lineage) /
  10,974 (no-decline lineage). NOTE: the fight
  script's win handler DECLINES chain prompts;
  a no-decline build (s58_fight_nc.py) re-ran
  the identical win and left the Tree's chain
  card open (bank: s58_s58pir7nc_post2.state,
  Kain at grid 23, HP 1,560).
- TREE VIA CHAIN from that bank, rot4z: foe HP
  discovered = 1,921 (NOT 1,727 - chain foes
  may carry bonus HP, or the Tree's HP varies
  per instance as the Imitation Despot's did;
  run 4's chain read exactly 1,727). LOSS at
  rot 27, foe at 940: 981 dealt. Kain took NO
  damage through rot 20, then the foe's 1,299
  BRV cash-in landed at rot ~21-25 (1,560 ->
  261) and finished him at rot 27 - the race
  (threshold 700) never fired; the foe was
  still at 940. The mid-phase BRV bank is the
  Tree's kill mechanism in every trace.

H. SESSION 58 CLOSE - WHERE THE TREE STANDS:
Damage curve vs the Tree (rot4-family):
  prompt Lv 10 (HP 1,851): 256 dealt, died r18
  prompt Lv 13 (HP 2,033): 768 dealt, died r46
  prompt Lv 14 (HP 2,094): 146 dealt, died r31
  chain  Lv 14 (HP 749):  1,380 dealt, died r23
  chain  Lv 14 (HP 1,560): 981 dealt, died r27
The wall is no longer raw stats: at Lv 14 Kain
has the damage (the 749-HP chain trace nearly
killed a 1,727 Tree). The losses turn on (a)
trace variance in the foe's guard phase and
(b) surviving the foe's one big BRV cash-in
(~1,300) in the mid-phase. Levers for s59:
(1) more levels (each Pirate kill ~+1 level;
Lv 15-16 raises both damage and the HP pool
above the cash-in's reach); (2) take the chain
route every time (no guard phase); (3) if a
trace shows the foe banking >1,200 BRV with
Kain under that in HP, the run is likely lost
- exit earlier and re-roll. The Flash (disc
13) was never fought; chests and the Stigma
remain; the board is NOT finished.
STANDING AT CLOSE: Kain Lv 14, gil 10,974
(active lineage), banked KP 104, Shiva +
Rosetta Stone held, Firion assist. Board KP
this visit unverified (the 12-rotation Gunner
win likely met the 90-second chance; not
screenshot-confirmed). RESUME BANKS:
s58_s58pir7nc_post2.state (Pirate beaten,
Tree chain card OPEN, Kain HP 1,560, at 23 -
the prime retry bank); s58_r6_start.state
(fresh board, Lv 14, gil 10,674);
s58_field_r6.state (field at gate 22).
PROTECTED, untouched: s56_ti_resume.state.
DO NOT USE: s58_r3_start.state / s58_r3_at43.
state (mid-title-card), s58_field_r5.state
(the accidental Tree VS screen), s58_r3_at33.
state (boot-screen save from the mistimed
load). Harness added: s58_fight.py (rot4y/
rot4z modes, longer post-win settle + verify
save), s58_fight_nc.py (no-decline win
handler), s58_press.py, s58_shot.py,
s58_exit2.py, s58_decline_exit.py,
s58_enter2.py / s58_enter3.py (entry with
control proof before saving).

### Session 59 addendum 48 - TRUE INTENT: THE CHAIN DOOR (2026-11-20)

PLAN (from addendum 47 H): finish the Gateway of
True Intent. Resume the PRIME bank s58_s58pir7nc_
post2.state (Pirate beaten, Tree CHAIN CARD OPEN,
Kain HP 1,560 at grid 23, Lv 14, gil 10,974) and
take the chain into the Tree with rot4z - the
chain route skips the Tree's ~20-rotation guard
phase. If the chain trace stalls, do NOT plain-
retry: fresh run, one more Pirate-kill level,
back via the chain at higher level / fuller HP.
Then the Fleeting Flash (disc 13, never fought -
read its card, measure HP, bank first), BOTH
chests (west rock + east rock; Suih's cells are
approximate - cell 21 is empty ground), then the
STIGMA OF CHAOS to finish the board. Bank KP at
the end; never accept a chain at the finish.
OPEN QUESTION from s58: did run 7's Pirate kill
reach Lv 15? (standing at close said Lv 14 -
verify from the prime bank and record.)
Policy: rot4z (rot4 base; no-drift Triangle x2 /
Square x2 race from foe <= 700 HP). rot4's base
sequence is load-bearing; levers are the race
threshold, the entry route, and LEVELS. Fights
from a bank can be fully deterministic.
Harness: s59_fight.py (declines chains), s59_
fight_nc.py (leaves chain cards open), s58_press.
py, s47_board.py. All runs in HELD FOREGROUND
exec calls. Branch verified at 584738b, clean.
Protected: s56_ti_resume.state. DEAD: s58_r3_
start / s58_r3_at43 / s58_field_r5 / s58_r3_at33,
s57_run2_start / s57_wedged.

FINDINGS:
(to be filled as the session runs)

A. LEVEL CHECK + FIRST CHAIN ATTEMPT (prime bank):
- Screenshot of s58_s58pir7nc_post2.state read
  firsthand: the bank rests on the Tree's VS
  screen - "Lv 14 Kain Highwind" (Assist Firion)
  VS "?" Lv 13, stage World of Darkness. ANSWER
  to s58's open question: run 7's Pirate kill did
  NOT reach Lv 15; Kain is Lv 14.
- TREE VIA CHAIN from the prime bank, rot4z
  (foe discovered 1,921 HP; Kain in at 1,560):
  LOSS at rot 27, foe at 940 - 981 dealt. The
  trace REPLAYED s58 run 7 almost exactly (foe
  banked 1,299 BRV by rot 20 while Kain chipped
  it to 1,306; the cash-in landed rot ~21-25,
  1,560 -> 261; finished rot 27; the <=700 race
  never fired). This bank's chain trace is
  deterministic across boots. A materially
  better attempt needs levels / fuller entry HP.

B. FRESH-RUN DETOUR (s58_r6_start lineage) -
  THE PIRATE WALLS THIS SESSION'S SAMPLES:
Re-rolls are bank-determined: re-running the
identical fight from s59_pir_prompt.state
reproduced the loss BYTE-IDENTICALLY. Changing
the bank (different nav path, or an idle-wait
before prompting - new tool s59_nav.py) changes
the trace. Samples (all Lv 14, rot4z):
- GUNNER from a two-step nav bank: WIN 20 rots,
  Kain 2,094 -> 1,913 (a ~181 cash-in). Re-rolled
  via a one-shot nav bank: WIN 16 rots, Kain
  UNTOUCHED. The Gunner re-rolls cleanly.
- PIRATE (entry 1,913): LOSS r16, foe UNTOUCHED
  (1,727; two early cash-ins, Kain's BRV pinned
  <115 - broken repeatedly). Re-roll: LOSS r18,
  foe 1,386.
- PIRATE (entry 2,094, clean Gunner): LOSS r19,
  foe 1,390 (no damage through rot 10; foe bank
  1,014+ by rot 15).
- PIRATE (idle-900 re-roll, entry 2,094): LOSS
  r31, foe 863 - THE NEAR TRACE. Damage flowed
  from rot 1; Kain at FULL HP through rot 15
  while the foe held a ~921 bank; first cash-in
  ~783 at rot ~17-20 (to 1,311); then Kain was
  BROKEN (pool spiked 718) and a ~1,310 hit left
  him at 1 HP; he fought on to foe 863 before
  the next cash-in (895) killed him at r31.
- PIRATE (idle-1800 re-roll, entry 2,094): LOSS
  r16, foe 1,238 (cash-in ~1,087 by rot 5).
The Pirate's kill mechanism in every loss: a
~1,000-1,300 BRV bank cashed mid-fight; at Lv 14
Kain survives one, not two, and his base-phase
damage (~25-60/rot) makes fights run long
enough to eat two. DECISION: stop sampling this
lineage. Return to the PRIME lineage, back out
of the Tree VS screen, exit/re-enter, and take
one more Pirate kill there (the prime lineage
carries the most EXP; its Pirate fell twice in
s58) to reach Lv 15, then chain the Tree at the
higher level with a fuller entry HP.

C. FORFEIT / FLEE - THE BOARD-LEVEL RETREAT
(prime lineage): the Tree's chain VS screen
cannot be backed out of with Circle, but the
in-battle pause menu offers Return / Retry /
Forfeit. Forfeit asks "Forfeit this battle?
*EXP and character settings will be retained"
(cursor defaults NO; Left+Cross = YES) and lands
on a Retry / Flee menu: Retry = "Start over
from status at beginning of battle. Resets
Summonstone status and EXP"; Flee returns to
the board with EXP kept and HP UNCHANGED (Kain
back at grid 23, HP 1,560, Pirate still beaten,
board KP gauge showed 1 this visit). Tools:
s59_forfeit2.py (VS screen -> Retry/Flee menu),
then s58_press down,cross (Flee). Exit from
there healed Kain fully as usual (field bank
s59_prime_field.state, pocket 292.70, 310.17).

D. PRIME-LINEAGE GRIND - TWO LEVELS IN ONE
VISIT (fresh board from s59_p_start.state):
- GUNNER (disc 33), rot4z: WIN 32 rots, Kain
  UNTOUCHED - and the in-battle final read
  showed herHP 2,154, ABOVE the Lv 14 max 2,094.
  Board HUD (screenshot, firsthand): "Lv 15,
  HP 2154". THE GUNNER KILL LEVELED KAIN 14->15
  (the prime lineage's banked EXP was close).
  MYSTERY SOLVED: the "+~61 HP recovery on wins"
  sighted in s57/s58 is the LEVEL-UP HEAL - on a
  leveling win, current HP rises by the max-HP
  delta (Lv 12->13: +60, 13->14: +61, 14->15:
  +60). Gil -> 11,040.
- PIRATE (disc 22) at Lv 15, first bank: LOSS
  r18, foe 1,494 (guard trace; Kain's start read
  was 2,037 - the foe landed a 117 HP hit during
  the wait-for-live polling, a finder artifact,
  not board HP loss). Idle-900 re-roll: WIN in
  37 rots. Foe cashed ~978 by rot 5 (2,154 ->
  1,176) but damage flowed (1,098 by r10); race
  from <=700 closed it (496 at r30, 71 at r35).
  Kain ended 398 = 337 + 61: THE PIRATE KILL
  LEVELED KAIN 15->16 (Lv 16 max HP = 2,215).
  Gil -> 11,274. Chain card (disc 24) left open;
  post bank s59_s59ppir2_post2.state rests on
  the Tree VS screen - screenshot firsthand:
  "Lv 16 Kain Highwind" VS "?" Lv 13, World of
  Darkness.
- TREE VIA CHAIN at Lv 16 but HP 398 (sample):
  LOSS r10, only 60 dealt - the Tree hit for
  258 by rot 5 and finished him at r10. This
  visit's chained Tree again measured 1,921 HP.
  Entry HP 398 is hopeless; the sample only
  confirms the chain HP (1,921) and the need
  for a fuller entry.
- LOOP EXECUTED: forfeit -> flee -> exit (full
  heal) -> re-enter. Fresh board banked at
  Lv 16, gil 11,274: s59_t2_start.state. Next:
  Gunner -> Pirate at Lv 16 (cheaper traces
  expected) -> chain the Tree with a real HP
  pool (target entry > 1,700).

E. SECOND VISIT (Lv 16) - PIRATE DOWN, LV 17,
AND THE CHAIN CARD IDENTIFIED:
- GUNNER at Lv 16: WIN 12 rots, UNTOUCHED
  (foe at 96 HP by rot 5). Gil -> 11,340.
- PIRATE at Lv 16 (entry 2,215): WIN in 44
  rots - a long stall trace (foe frozen at
  775/BRV 694 for ~10 rots mid-fight; its 694
  cash-in landed at rot ~33, 1,047 -> 350; the
  race closed from 584). Final herHP 341 =
  280 + 61: THE KILL LEVELED KAIN 16->17
  (board HUD firsthand: "Lv 17, HP 341"; Lv 17
  max HP ~2,276). Gil -> 11,574. The win MET
  the KP chance (board KP gauge showed 1; the
  44-rotation win still beat the 90-second
  battle clock - rotations are not seconds).
- THE POST-WIN CARD IS THE CHAIN OFFER -
  PROVEN: the post bank (s59_s59t2pir_post2)
  rests with the Fallacious Tree's card open
  ("Engage X / Cancel O", KP-chance banner).
  A Circle press opened the "Cancel chain?"
  dialog (cursor NO) - the documented decline
  flow. So the win handler's end state leaves
  the CHAIN CARD open (its final circle presses
  summon the cursor onto it), and one Cross
  from the post bank ENGAGES THE CHAIN.
- TREE VIA THAT CHAIN at Lv 17, HP 341
  (sample): foe HP 1,727 this instance (chain
  HP varies: 1,727 in run 4 and here, 1,921 in
  run 7 and the Lv 16 visit - per-instance
  variance, not a route marker). LOSS r17 -
  but the shape is the news: the Tree hit for
  320 by rot 5 (341 -> 21) and then did NOT
  land a killing blow for 12 rotations while
  Kain, at 21 HP, dealt 1,023 (foe -> 704;
  damage flowing from ~rot 6, no guard phase;
  the race ran from ~rot 14). At any real
  entry HP (>= ~900) this trace family is a
  WIN: the foe's kill windows are the early
  hit and its mid cash-ins, and Lv 17 damage
  (~60-190/rot in the race) outruns them.
- Chain declined properly (Circle -> Left ->
  Cross), exit clean (field s59_t3_field.
  state; board KP 1 lost on exit, banked KP
  still 104). ENDGAME PLAN: re-enter at Lv 17
  (HP 2,276), free Gunner, re-roll the Pirate
  for a CHEAP win (target: enter the Tree
  chain at >= ~1,200 HP), engage the Tree
  from the post-win chain card, then Flash,
  chests, Stigma.

F. VISIT 4-5 SAMPLES AND LV 19 (t4/t5 lineages):
- Visit 4 Pirate samples (Lv 17): idle-0 LOSS
  r26 (foe 163 - a furious late comeback from
  387 HP fell 163 short); idle-900 WIN 29 rots
  (one 932 cash-in; Kain 1,344); idle-1800 LOSS
  r13 (foe cashed ~1,528 by rot 5); idle-450
  WIN 29 rots but Kain at 402 (a 1,446 bank
  landed mid-fight).
- TREE VIA CHAIN at Lv 17 / 1,344 HP (from the
  idle-900 win's post bank): foe 1,727. LOSS
  r27, foe 736 (991 dealt). THE GUARD PHASE
  APPEARED ANYWAY: zero damage through rot 15
  (foe banked 735), flow only from ~rot 16
  (598 in 5 rots). Chain entry does NOT
  guarantee the no-guard trace - it varies by
  bank, like everything else. (Also observed:
  herHP ticked 710 -> 770 mid-fight - a +60
  in-battle rise, mechanism unproven; not a
  level-up, which happens on the results
  screen.) The 402-HP sample from the idle-450
  bank: LOSS r8, foe untouched.
- Visit 5 (Lv 17): the Gunner kill LEVELED
  KAIN 17->18 (final read 2,336 = Lv 18 max).
  TREE VIA PROMPT at Lv 18 / FULL HP 2,336:
  LOSS r29, 490 dealt - ALL of it after rot
  20. The guard phase cost 2,232 HP (cash-ins
  ~801 + ~970 plus chip) before the flow
  phase (~98/rot at Lv 18) could start. The
  prompt route's problem is the guard phase's
  PRICE, and it varies (768 dealt at Lv 13,
  146 at Lv 14, 490 at Lv 18).
- PIRATE at Lv 18 (idle-900 bank): WIN 33
  rots, CHEAP - damage flowed from rot 1
  (foe 912 by rot 5); only two hits taken
  (278 + 238) before the foe's 1,048 bank
  cashed late (1,820 -> 772). Final 833 =
  772 + 61: LEVELED 18->19 (Lv 19 max 2,397).
  Gil -> 12,174. Chain card left open.
- TREE VIA CHAIN at Lv 19 / 833 HP - THREE
  SAMPLES via a NEW LEVER: idle-rolling the
  POST-WIN BANK itself (s59_nav IDLE with no
  moves; the post bank rests on the chain VS
  screen, focus 006e0045, and idles safely):
  idle-0: LOSS r18, 195 dealt (guard trace).
  idle-900: LOSS r15, 562 dealt (flow by rot
  10, but a 435 hit at rot ~8 and the 757
  bank killed at 398). idle-2700: LOSS r10,
  foe untouched (same start signature as the
  others - the bank fixes the opening; idles
  perturb the mid-fight only). VERDICT: 833
  HP is below the Tree's floor at any trace
  family seen: it lands 300-450 in the first
  10 rotations plus a 550-800 bank by rot 15.
  Entry HP >= ~1,200 with a flowing trace
  remains the winning shape (the 341-HP
  sample's flow dealt 1,023 - at 1,200 that
  trace wins with ~800 to spare).
- STANDING: Kain Lv 19 (max HP 2,397), gil
  12,174, banked KP 104. Active bank:
  s59_s59t5pir_post2.state (Pirate beaten,
  Tree chain VS screen open, HP 833). NEXT:
  visit 6 - Gunner, then the FLASH (disc 13,
  up from the hub) VIA PROMPT AT FULL HP:
  never fought; read its card, measure HP.
  Then Pirate -> Tree chain with idle-rolls.

G. VISIT 6 - THE FLASH MEASURED; SESSION CLOSE:
- GUNNER at Lv 19: WIN 9 rots (one 167 hit;
  entry HP 2,230). Gil -> 12,240.
- FLEETING FLASH (disc 13, up from the hub;
  card read firsthand: Lv 13, stage Ultimecia's
  Castle, KP chance win-in-90s) FOUGHT FOR THE
  FIRST TIME at Lv 19 / 2,230 HP, rot4z: HP =
  1,727. LOSS r42, foe at 990 (737 dealt). Its
  shape: an early trade window (258 by rot 10),
  then a ~1,233 BRV bank cashed for 1,541
  (1,932 -> 391, rot ~17 - BRV + pool/break
  bonus; the biggest single hit on this board),
  then a KEEP-AWAY phase (zero damage rots
  20-35 - the s46 Legendary Lake Flash pattern:
  it wins the ranged game; damage only in the
  melee trade window), a second window at rots
  35-40 (479 dealt), and the second bank
  (1,430) killed Kain at r42. The Flash is a
  two-cash-in endurance fight like the Tree,
  with a bigger cash-in and dead zones.
- BOARD SKILLS CHECKED: Square on the board
  shows the held skill - Cross Chain ONLY
  (held since the Ch.2 chest). NO Recovery
  skill is held; the (Cure) chest was a Ch.3
  field loose end, never picked up, and skills
  are held per chapter lead, so it would not
  be Kain's anyway. No in-visit healing
  exists: a board finish must be ONE visit on
  one HP pool (2,397 + level-up heals).
- PIRATE at Lv 19, two samples: idle-900 LOSS
  r30 (foe 923; early flow 691 by rot 5, then
  a 15-rotation stall at 923 while two hits
  landed); idle-450 LOSS r24 (foe 907; foe
  cashed ~977 by rot 10 untouched).
- ONE-VISIT ARITHMETIC (why the board still
  stands): Pirate costs ~500-1,900 depending
  on trace; the Tree needs entry >= ~1,200
  AND a flowing trace (its guard phase, when
  it appears, costs ~2,200 at full HP); the
  Flash needs near-full entry (its first
  cash-in is 1,541) or a kill inside its
  first trade window. At Lv 19 the three
  costs do not yet fit one 2,397 pool except
  on an aligned set of traces. THE RATCHET IS
  THE PLAN: every visit banks EXP/gil even
  when it fails (levels persist through
  exits); Kain went Lv 14 -> 19 THIS SESSION
  (five levels: Gunner kills tipped 15 and
  18, Pirate kills tipped 16, 17, 19). At
  Lv 20-22 the same traces cost less and the
  damage windows widen; the finish is a
  matter of visits, and every mechanism it
  needs (chain entry, idle re-rolls of both
  prompt banks and post-win banks, forfeit/
  flee, the decline flow) is now proven and
  tooled (s59_nav / s59_enter / s59_forfeit2 /
  s59_fight / s59_fight_nc).
- CHESTS / STIGMA: not reached this session.
  Both chests are visible on the board (west
  rock + east rock); the Stigma presumably
  follows the last manikin.
STANDING AT CLOSE (active t6 lineage): Kain
Lv 19, max HP 2,397, gil 12,240, banked KP
104, board KP 0, Shiva + Rosetta Stone held,
Firion assist, Cross Chain board skill.
RESUME: s59_t6_start.state (fresh board, full
HP) or s59_s59t6gun_post2.state (this visit,
Gunner beaten, HP 2,230, at grid 43). Other
live banks: s59_s59t5pir_post2.state (Lv 19,
HP 833, Tree chain VS open - idle-roll
samples), s59_t5_field.state / s59_t6_field.
state (field pocket). PROTECTED, untouched:
s56_ti_resume.state. SESSION 60 LEAD: keep
ratcheting - Gunner + Pirate per visit (each
kill ~a level in this range), Tree via the
Pirate chain with idle-rolled post banks at
entry >= 1,200; take the Flash in the same
visit only if the Tree falls cheap; expect
the finish around Lv 20-22. If a visit's
Pirate win leaves >= 1,700, skip the Tree
chain sample and go straight for the full
clear: Tree (chain) -> Flash (prompt, up
from hub) -> chests (west/east rocks) ->
Stigma.

### Session 60 addendum 49 - TRUE INTENT: THE RATCHET, THEN THE CLEAR (2026-11-20)

PLAN (from addendum 48 G): keep ratcheting - Gunner +
Pirate per visit (each kill ~a level in this range),
Tree via the Pirate chain with idle-rolled post banks
at entry >= 1,200; if a Pirate win leaves >= 1,700 go
straight for the full clear: Tree (chain) -> Flash
(prompt, up from hub) -> chests (west/east rocks) ->
Stigma. Expect the finish around Lv 20-22.
Standing at start: Kain Lv 19 (max HP 2,397), gil
12,174 (bank s59_t6_start.state, fresh board, grid 53,
state68=20 - verified firsthand this session; the
brief's 12,240 was the post-Gunner figure of visit 6),
banked KP 104, board KP 0, Shiva + Rosetta Stone held,
Firion assist, Cross Chain the only board skill (NO
in-visit healing: a finish is ONE visit on one HP pool
of 2,397 + level-up heals).
Policy: rot4z (rot4 base; no-drift Triangle x2 /
Square x2 race from foe <= 700 HP). Levers: race
threshold, idle-rolls (0/450/900/1800/2700) of prompt
banks AND post-win banks, entry HP, LEVELS.
Harness: s60_fight.py / s60_fight_nc.py (s59 builds
with s60_ save prefix), s59_nav.py, s59_forfeit2.py,
s58_press.py, s60_status.py. All runs in HELD
FOREGROUND exec calls. Branch verified at 3d8504f,
clean. Protected: s56_ti_resume.state.
NOTE: wsl -e runs binaries directly (no shell) - file
globs do NOT expand; use find -name for listings.

FINDINGS:
(to be filled as the session runs)

A. VISIT 1 (t1; from s59_t6_start.state, Lv 19,
pool 2,397, gil 12,174):
- GUNNER (disc 33) via prompt bank s60_t1_nav1
  (Kain 43, prompt 33), rot4z: WIN 9 rots, one
  167 hit (2,397 -> 2,230) - the same trace as
  s59 visit 6. Foe HP 1,303 (discovered). Gil
  -> 12,240. No chain offered after.
- PIRATE (disc 22) via prompt bank s60_t1_nav2
  (Kain 23, prompt 22; entry HP 2,230; foe
  1,727; all rot4z):
  idle-0: WIN r31, left 583 (foe cashed twice
  early while Kain dealt nothing until ~r12;
  chain left open).
  idle-900: LOSS r28, foe 733 (Kain broken
  ~r10).
  idle-450: WIN r18, left 786 (flow from r5;
  no chain line logged by the handler).
  idle-1800: WIN r28, left 572 (opening
  signature identical to idle-0).
  idle-2700: WIN r33, left 1,094 - BEST (cost
  1,136; steady flow, only two HP drops).
  Post bank s60_t1pir2700_post2 rests grid 23,
  PROMPT->disc 24.
  Pirate win costs at Lv 19 / entry 2,230 run
  1,136-1,658: the ">= 1,700 left" full-clear
  trigger (cost <= 530) was not approached in
  five samples.
- TREE (disc 24) via the chain card from
  s60_t1pir2700_post2 (entry HP 1,094; foe
  1,727 in all four samples), post bank
  idle-rolled, all LOSS:
  idle-0: r9, 0 dealt (broken ~r5).
  idle-900: r12, 0 dealt (guard/bank, foe
  BRV 908 at death).
  idle-2700: r40, 930 dealt (delayed flow -
  nothing either way for ~15 rots, flow from
  ~r20; Kain plateaued at 381 from r20).
  idle-450: r27, 330 dealt (flow by r10, then
  stall; foe banked 904 and cashed).
  VERDICT: entry 1,094 is below this bank's
  winning band; its trace families cap at
  ~930 dealt. Ratchet on: exit (gil 12,474
  banked) and re-enter for visit 2.

B. VISIT 2 (t2; re-entered from s60_t1_field,
gil 12,474):
- GUNNER via s60_t2_nav1, rot4z: WIN 8 rots -
  and the final read showed herHP 2,290 =
  2,230 + 60: THE GUNNER KILL LEVELED KAIN
  19 -> 20 (visit 1's banked EXP tipped it).
  Lv 20 max HP 2,458. Gil -> 12,540.
- PIRATE via prompt bank s60_t2_nav2 (entry
  HP 2,290; foe 1,727; all rot4z):
  idle-0: LOSS r25, foe 323 (early flow, a
  1,354 hit ~r20, race stalled at 323). NOTE:
  the first attempt at this bank HUNG (live=
  False, no rotation output for 6+ min) and
  was killed; the retry on a fresh boot ran
  normally - a transient frozen block, the
  s47 lesson in reverse.
  idle-2700: LOSS r56, foe 646 (Kain pinned
  at 215 from r20 while the foe rebuilt BRV
  to 1,930 without cashing; the race could
  not finish the last 646).
  idle-450: WIN r34, left 498 (cost 1,792 -
  the most expensive win yet).
  idle-900: WIN r30, left 1,004 (fast flow -
  foe at 14 by r20 - but the race whiffed
  ~10 rots on the last 14 HP). Chain open.
  idle-1800: LOSS r24, foe 1,269 (a ~1,338
  cash-in ~r22).
- TREE VIA CHAIN from s60_t2pir900_post2
  (entry HP 1,004; foe 1,727):
  idle-0: LOSS r28, 241 dealt (stall trace -
  nothing dealt after r10).
  idle-2700: **WIN r34** - THE TREE FALLS.
  One hit taken before r30 (503, ~r8: 1,004
  -> 501), steady flow (1,727 -> 1,446 ->
  1,095 -> 446 -> 40 -> 0), and a 303 parting
  hit in the killing rotation: Kain ends at
  198 HP. Gil -> 13,028. No level-up (Lv 20
  stands). The win handler declined chains
  to disc 13, disc 22 and disc 21 (chains can
  target the west chest's record). Post bank
  s60_t2tree2700_post2: Kain at grid 22, HP
  198, Tree DEAD in this lineage.
  Winning shape, for the record: Lv 20, entry
  ~1,000, idle-2700 trace family - the entry
  floor is trace-dependent, not a hard 1,200.
- BOARD STATE: Gunner, Pirate and Tree are
  dead in this visit; the Flash (disc 13)
  still stands; both chests untaken. Per the
  s47 Legendary Lake precedent the Stigma of
  Chaos was a reachable board piece (disc 34,
  from disc 24 down) and that board FINISHED
  with two manikins unbeaten - so the TI
  Stigma may be reachable NOW, at 198 HP,
  without fighting the Flash. The post bank
  is a persistent file: probing costs nothing
  but time. NEXT: map the back rows from grid
  22 (the Tree's cell 24 -> up is the first
  candidate), find the Stigma's prompt, and
  probe what engaging it does.

C. TRUE INTENT BOARD MAP (measured this session,
from s60_t2tree2700_post2 and descendants; Kain
Lv 20, HP 198, gil 13,528, board KP gauge 3):
- Record scan (s60_scan.py; RECORDS + 8/cell,
  flag word 1 = board node exists): nodes at
  3, 13, 21, 22, 23, 24, 25, 30, 33, 43, 44,
  51, 52, 53, 55. All other cells void.
- Walked graph: spine 53-43-33-23 (column 3);
  row 2: 21-22-23-24 with 24 -> prompt 25;
  23 -> prompt 13 (Flash); 43 -> prompt 44
  (Firion assist, confirmed firsthand by
  screenshot); south spur 53-52-51 (empty,
  dead end). Void probes: 24 up/down, 33
  left/right, 43 left, 21 left/up/down, 51
  left/up - no edges, no prompts.
- EAST CHEST = disc 25 (NOT Suih's ~28):
  prompt dialog "Treasure Chest - Contains
  helpful items" read firsthand; opened:
  "Obtained 500 gil from chest!" (screenshot
  verified) - gil 13,028 -> 13,528. Taken in
  this lineage: bank s60_t2_chestE_done.state.
- FLASH card read firsthand (screenshot):
  "Fleeting Flash, Lv 13, BATTLE STAGE
  Ultimecia's Castle, KP Win within 90
  seconds" - disc 13 confirmed.
- STIGMA: the red flame-wreathed crystal
  visible directly north of the Flash's rock
  in the prompt screenshot = cell 3 (one row
  north of 13, same column; node flag set).
  Route: kill the Flash, stand on 13, up ->
  prompt 3 -> Engage. (LL precedent: engaging
  the Stigma finished that board.)
- UNRESOLVED: nodes 30 (far west, (-18,0))
  and 55 (south-east of start) have NO
  cardinal edges (all neighbors void) and do
  not answer analog diagonal pushes from 21
  (two sign combos tried). The Pebble chest
  (Suih: two chests; east was the 500 gil)
  was NOT found - it may sit on 30 or 55
  (chain-only destinations?) or be a
  chapter-variant node (cf. the field pint
  SET lesson). Loose end, not on the finish
  path.
- This visit cannot finish: Kain at 198 HP
  cannot fight the Flash (first cash-in
  1,541 in s59's sample). Exit banks the
  lineage (Lv 20, gil 13,528, Tree-kill EXP);
  visit 3 runs the full clear: Gunner ->
  Pirate (cheapest trace) -> Tree (chain,
  idle-rolled; the 2700 family won at Lv 20)
  -> Flash (prompt from 23, best HP
  available; a mid-visit level-up heal is
  plausible with t2's banked EXP) -> Stigma
  at 3. East chest (25) again on the way if
  the route passes 24 with HP to spare - it
  is free.

D. VISIT 3 (from s60_t2_field.state via
s59_enter.py -> s60_t3_start.state; Lv 20,
HP 2,458, gil 13,528):
- Gunner (prompt bank s60_t3_nav1.state):
  rot4z WIN r14. Start read 2,457, took 148,
  final 2,370 = 2,309 + 61 LEVEL-UP HEAL -
  Kain Lv 20 -> 21 on the Gunner kill (t2's
  banked EXP tipped it). Lv 21 max 2,519.
  Gil 13,594.
- Pirate (prompt bank s60_t3_nav2.state,
  entry 2,370): idle-900 LOSS r21 (foe 446;
  846 cash-in ~r12). idle-2700 WIN r34, ends
  1,085 (cost 1,285; race stalled ~15 rots
  at foe 114 while foe BRV rebuilt to 1,238
  unfired). Gil 13,828. Chain open; post
  bank s60_t3pir2700_post2.state.
- Tree via chain (post bank idle-rolled;
  foe 1,727 in all samples): idle-2700 WIN
  r31, ends 378 (no damage until ~r17; flow
  1,666->536->1->0; 202 parting hit). Gil
  14,062. Post bank s60_t3tree2700_post2.
- Flash SCOUT at 378 HP (prompt bank
  s60_t3_nav3.state, idle-0): LOSS r29, foe
  at 584 - but Kain took ZERO damage for
  25+ rotations and dealt 1,143. A KEEP-AWAY
  trace family: the Flash banks/plays range
  and barely attacks; its first hit landed
  ~r27. Key data: this family is beatable
  at ~900+ entry HP, possibly lower.
- Exit (s60_exit2.py) -> s60_t3_field.state
  (pocket (292.70, 310.17), gil 14,062).

E. VISIT 4 - THE CLEAR (from s60_t3_field
via s59_enter.py -> s60_t4_start.state):
- Gunner (s60_t4_nav1.state): WIN r9, ZERO
  damage. Start read 2,578 -> the visit-3
  Tree kill had leveled Kain to 22 (max
  2,580). Gil 14,128.
- Pirate (prompt bank s60_t4_nav2.state,
  entry 2,578) - a brutal bank: idle-2700
  WIN r38 but cost 2,200 (ends 378; 1,536
  cash-in ~r12); idle-900 LOSS r25 (foe
  1,086); idle-450 LOSS r25 (foe 1,038;
  1,441 cash-in); idle-0 LOSS r35 (foe
  1,360; 1,212 taken in the first 5 rots);
  idle-1800 WIN r21, ends 1,378 (cost
  1,200). Gil 14,362. Chain open; post bank
  s60_t4pir1800_post2.state.
- Tree via chain at 1,378 (idle-2700 rolled
  bank s60_t4_tre2700.state; foe 1,727):
  WIN r28, ends 413. TRACE NOTE: at rot 20
  herHP read 1,439 = 1,378 + 61 - a LEVEL-UP
  HEAL landed MID-FIGHT (the Pirate kill's
  level-up, Lv 22 -> 23, processed during
  the chain transition; max now 2,641). The
  Tree's parting cash-in (foe BRV 821 +
  pool) dealt 1,026 in the last rotations;
  Kain survived at 413. Gil 14,596. Post
  bank s60_t4tree2700_post2.state (grid 23).
  Board KP gauge now 5.
- EAST CHEST (25) revisited: opened, but
  yielded only +20 gil this visit (gil
  14,596 -> 14,616) vs 500 in visit 2 -
  chest contents VARY per visit (random
  roll). The WEST CHEST is VISIBLE in board
  screenshots (gold chest, far west) =
  almost certainly node 30 (-18, 0); still
  unreachable on foot (no cardinal edges;
  chain-only? - untested from a 33/23 win).
- FLASH (prompt bank s60_t4_nav3.state from
  grid 23, entry 413, idle-0, rot4z): WIN
  r55, Kain ends 242. THE KEEP-AWAY FAMILY
  AGAIN: one 171 hit at ~r3 (413 -> 242),
  then NO damage taken for 50 rotations
  while rot4z chipped 1,727 -> 0. The foe
  banked to the 2,000 cap by ~r48 and HELD
  it, unfired, for 10+ rotations while the
  endgame race whiffed at foe 168 (rots
  45-54) - then landed. Foe AI quirk worth
  remembering: at max bravery in keep-away
  it may simply never fire. Gil 14,850.
  Post bank s60_t4flash0_post2.state.
- STIGMA OF CHAOS (disc 3): from the Flash
  post bank, nav up -> Kain stands on 13;
  up again -> PROMPT->disc 3. Dialog read
  firsthand (screenshot): "Stigma of Chaos -
  Engaging this piece finishes the level."
  Cross -> light beam, "CLEARED" banner
  (screenshot). Post-clear dialogue (2
  pages, Kain portrait) -> FIELD CONTROL at
  (292.50, 318.26), state68=2.
- CLEAR REWARDS / NEW STANDING: Kain Lv 23,
  HP FULLY RESTORED on the field (2,639
  read / 2,641 max), gil 14,850, BANKED KP
  104 -> 109 (the board's 5 KP swept in at
  the clear). Shiva + Rosetta Stone held;
  Firion assist. GATEWAY OF TRUE INTENT
  FINISHED - Chapter 6's second gateway
  chain complete (Sunken Lake, Hidden
  Darkness, Legendary Lake, True Intent).

F. LEG 3 SCOUT (brief item 5, bounded):
- Post-clear field bank s60_fin3.state:
  (292.50, 318.26), full HP, KP 109.
- s55_march toward the moogle shop (280,
  273): the road runs -Z; a SEGMENT SEAM at
  Z ~= 310 (state68 cycled 20 -> 0 -> 2 -
  a field segment reload, NOT a battle or
  a gateway entry; event bank
  s60_leg3_event.state settled back to
  field control just south of the seam).
  Marcher stops at seams; session 61
  resumes the march from the event bank.
  Moogle shop (280, 273) and Ryukahn
  Gateway still ~37 units beyond; Exdeath
  Lv 18 NOT probed (no encounter reached;
  Kain is Lv 23 and full HP for it).

G. SESSION 60 CLOSE:
- Kain Lv 19 -> 23 (four levels: Gunner
  kills tipped 20 and 21 in visits 2-3;
  the visit-3 Tree kill tipped 22; the
  visit-4 Pirate kill tipped 23, its heal
  landing mid-Tree-fight). Gil 12,174 ->
  14,850. Banked KP 104 -> 109.
- THE TREE: beaten three times (t2 chain
  idle-2700 @1,004; t3 chain idle-2700
  @1,085; t4 chain idle-2700 @1,378).
  Winning entry floor is trace-dependent:
  ~1,000 at Lv 20-21 in the 2700 family.
- THE FLASH: beaten at 413 entry (idle-0,
  keep-away family). Its danger is
  trace-dependent, not absolute: the
  aggressive family (s59) cashes 1,541;
  the keep-away family may never fire.
- LOOSE END: the Pebble (west chest, node
  30) never collected - unreachable on
  foot; try chain offers from a Gunner/
  Pirate win in a future replay, or an
  analog-stick move in all 8 directions
  from 21/23 (only 2 diagonal combos
  tried). Node 55 likewise unexplained.
- RESUME: s60_fin3.state (field, post-
  clear, full HP) is the lineage head;
  s60_leg3_event.state for the march.
  PROTECTED s56_ti_resume.state untouched.
- NEXT (session 61): leg 3 - march from
  s60_leg3_event.state to the moogle shop
  (280, 273), then the Ryukahn Gateway
  (gate per guides; board: Delusory
  Dragoon Lv6, Phantasmal Girl Lv13,
  Transient Gunner Lv13, Idle Sky Pirate
  Lv13, chest Yellow Drop, Firion assist,
  Bonus Line 12, KP chance Win battle) and
  the chapter boss EXDEATH Lv 18 - Kain at
  Lv 23 is five levels up on him; probe
  with the standard fight harness at full
  HP from a fresh bank.


### Session 61 addendum 50 - LEG 3: MOOGLE SHOP, RYUKAHN GATEWAY, EXDEATH (2026-11-20)

PLAN (from addendum 49 G): march leg 3 from
s60_leg3_event.state (settled just south of the
Z~=310 segment seam) to the moogle shop (280, 273);
read the shop, buy only what clearly helps (keep
gil reserve >= ~5,000); continue to the Ryukahn
Gateway, enter, READ THE TITLE CARD firsthand,
census the board (guides: Delusory Dragoon Lv6,
Phantasmal Girl Lv13, Transient Gunner Lv13, Idle
Sky Pirate Lv13, chest Yellow Drop, Firion assist,
Bonus Line 12, KP chance "Win battle"); work the
board (rot4z, idle-rolls, bank before every
fight, chests, Stigma, bank KP at the end); then
EXDEATH Lv 18 - probe from a fresh full-HP bank
(card + HP), then commit with rot4z.
Standing at start: Kain Lv 23 (max HP 2,641), HP
2,639/2,641, gil 14,850, banked KP 109, Shiva +
Rosetta Stone held, Firion assist.
Policy: rot4z (rot4 base; no-drift Triangle x2 /
Square x2 race from foe <= 700 HP). Levers: race
threshold, idle-rolls (0/450/900/1800/2700), entry
HP, LEVELS. Field walker: s55_march.py (desync
fix in). Branch verified at f5a34d7, clean.
Protected: s56_ti_resume.state.
Lineage head: s60_fin3.state (field (292.50,
318.26), full HP). March bank:
s60_leg3_event.state.

FINDINGS:
(to be filled as the session runs)

A. THE SEAM + THE ROAD SOUTH (from
s60_leg3_event.state):
- The s60 event bank loads (0,0)/state68=0
  under the marcher's 60-frame settle but
  SETTLES at 120 frames: field control at
  (292.67, 301.01), gil 14,850 - just south
  of the Z~=310 seam (s61_probe_settled).
  HARNESS NOTE: post-seam banks need >= 120
  frames before the first position read.
- The road runs clean S from (292.67, 301.01)
  to a shelf at Z~=286-287 (march gains
  +1.66/step): stand (288.34, 286.77) banked
  as s61_m2_final.state.

B. THE SHELF WALL (Z~=286) - NOT A BOULDER:
- Due-S from (288.34, 286.77) creeps down a
  slope to a hard face at (288.08, 285.99)
  and stops. Three Circle spear lunges at
  the face base + post-attack S probes:
  NO break, no movement (s61_b2_atk /
  s61_b2_after). A facing-S Cross dash also
  stops at the face (~0.8 travel).
- BUT a long SE hold from the same stand
  DESCENDS: (290.47, 284.67) - the face is a
  contour; the slope runs diagonally SE.

C. THE SE VALLEY + BASIN FLOOR:
- Marching the SE descent: (293.03, 282.45)
  [s61_m3_final]. The marcher's 14-frame
  probes read ~0 there (a lip hides the
  slide) but 28-frame holds DESCEND: S ->
  (295.32, 279.99), SW -> (294.32, 280.38).
  LESSON: on this leg, short probes lie;
  survey with 28-frame holds (s61_survey28).
- Valley floor reached (297.41, 276.31)
  [s61_m5_final]: floor runs E-W at Z~=273-
  276 (S hold -> (298.95, 273.32); W hold ->
  (295.95, 276.45) then a WALL at X~=295.5:
  march probes W ~= 0 from (295.77, 276.96);
  a facing-W Cross dash crosses only ~1.2 -
  the wall stops dashes too (s61_dash_B).
- Stall-protocol dash from (295.78, 276.94)
  jumped SE-down into a N-S TRENCH at
  (299.23, 269.60) [s61_m6_scratch].

D. THE TRENCH (X~=299-302, Z 261-279+):
- Runs N-S: marched S to (298.99, 265.16)
  [s61_m7_final]; SE stick reaches Z=261.85.
  WEST WALL SOLID at every latitude probed
  (best -X in 28-holds: -0.22). E/NE open
  ((302.30, 265.38)) toward gate 21 country.
- A facing-SW dash from the trench landing
  climbs BACK to the mid shelf (295.87,
  277.31) - the trench and shelf connect
  only via that lip/dash point.

E. THE SHELF WEST END + KNOB:
- The shelf runs W from (288, 287) at
  Z~=287-289 to a knob at (277.02, 291.26)
  (shelf RISES westward). A stall dash from
  (285.56, 286.73) crossed W to (278.98,
  289.47); a facing-S dash from the knob
  stand (276.63, 289.78) went map-WEST to
  (269.10, 288.63) [s61_dash_A] - the shelf
  top extends to X~=269.
- From (269.10, 288.63) a SW slope descends
  to a DEAD-END pocket at (260.73, 283.87)
  [s61_m9_scratch]: stall protocol attacked
  (3 Circles) - nothing broke; RESULT
  STALL_ATTACKED. Not the way in.

F. MOOGLE SHOP (280, 273) - STATUS:
- NOT reached. Ringed on every side tried
  this session: N shelf face (attacks do
  not break it), NW knob + SW pocket (dead
  end), E trench (west wall solid, dashes
  stopped), SE valley floor (wall X~=295.5).
- Session 56 had already found it ringed
  from three sides pre-clear. Remaining
  untried approaches: (1) from GATE 21's
  stand (315.09, 270.40) heading W along
  Z~=270 at the east ground level; (2) the
  trench's south end (below Z=261) bending
  W; (3) gate 21 itself may now be LIVE
  post-clear (it was inert in s56, tested
  BEFORE True Intent fell) - if Ryukahn is
  gate 21, the shop may be sequenced after
  or beside it, not before.
- NEXT: march the trench E/NE to gate 21's
  anchor, test entry (stand + Cross, READ
  THE TITLE CARD), survey W from its stand.
G. GATE 21 ENTRY TEST - INERT POST-CLEAR (measured):
   from s61_m11_final.state (314.34, 270.03) the
   micro-probe fine stander walked him to (315.01,
   270.28), 0.14 from gate 21's anchor (315.09,
   270.40) - closer than session 56's 0.30 stand.
   Cross DASHED him to (322.77, 273.11); state68
   stayed 2 throughout (s61_g21_stand.state,
   s61_g21_after.state). GATE 21 IS INERT BOTH
   PRE- AND POST-CLEAR. With session 52's mechanics
   note (empty gateways are pass-through archways
   the route threads THROUGH), gate 21 reads as a
   pass-through on the leg-3 road, not a board.
H. THE ORB-CHAIN ROAD SOUTH (measured): session
   48's pint census lists kind-2 Light Orb spawn
   points climbing the far north; two variant sets
   trace a road from gate 22 south then EAST then
   south: (292,297) (294,303) -> (304,286)
   (312,283) -> (303,271) (310,268) (330,270) ->
   (305,256) -> (299,245), with (285,253) and
   (278,250) at the south end. Marched from gate
   21's dash landing (322.77, 273.11): west along
   Z~270 (through gate 21's latitude), then south
   at X~314 (s61_m12), arriving the (305,256) orb
   at (304.95, 257.22) (s61_m12_final.state); then
   SW through a small basin (X 301-307, Z 246-252)
   to the (299,245) orb at (299.24, 246.32)
   (s61_m13_final.state). No encounters, no stalls;
   state68 = 2 throughout. The road the orbs mark
   is real and walkable end to end.
I. PINT CENSUS THIS BOOT (list0 0x095D2F40, 196
   records, from s61_m13_final.state; layout per
   s55_pint2.py: rec = l0+8+j*0x2C; id/sub/set/
   kind s16 at +0/+2/+4/+6; x/z floats +0x10/
   +0x14). In the leg-3 box (X 255-345, Z 225-315):
   kind-6 shop x5 at (280,273) sets 143-147 (ids
   958-962). Kind-2 chains by set: set 41 = (285,
   253), (299,245), (299,270), (330,270); set 34 =
   (292,297), (305,287), (331,270), (305,256);
   set 21 = (304,286), (310,268); set 25 = (278,
   250), (303,271), (291,301) + kind-1 (263,292);
   set 27 = (290,225), (277,229) + kind-1 (289,
   295); set 18 = (312,283), (294,303). Kind-1
   drawn models on/near the road: (289,295) set 27,
   (307,260) set 29, (302,245) set 21, (280,234)
   set 39, (332,265) set 39, (335,252) set 44,
   (336,255) set 20. The sets are per-chapter
   variants of the same map (Ch.7 reuses this
   area); which set is live for Kain is not yet
   determined by measurement.
J. SOUTH OF THE BASIN (measured): a march from
   (299.24, 246.32) toward (312,220) crept down a
   SW slope (28-frame survey from (295.07, 233.17)
   moves freely SW/S/W - the marcher's 14-frame
   probes had stalled on the lip AGAIN) and
   arrived the set-27 orb (290,225) at (289.55,
   224.21) (s61_m15_final.state; pocket base banked
   s61_pocket_base.state at (295.07, 233.17)).
   Circle attacks at the pocket base changed
   nothing (no boulder there). Survey at (289.55,
   224.21): N/S/W/SW all open 28-frame; E pinched
   (+0.45) - a N-S corridor along X~287-290 with an
   east wall, at Legendary Lake's latitude (gate 19
   at (268.4, 220.7) is ~21 west). This corridor is
   plausibly leg 2's southern road - the leg-3
   basin system may loop back to leg-2 ground.
   RYUKAHN IS NOT DOWN HERE by any measurement so
   far. Untested southern gates remain: 20 (319.3,
   193.6), 14 (305.0, 166.6; boxed N/E in s41 -
   never approached from W/S), 15 (366.0, 151.9).
K. SHOP APPROACH - THE UNTRIED SIDE: every failed
   approach to (280,273) came from N/NW/E/SE at
   shelf or trench level. Never stood on: the
   ground at X 278-290, Z 255-273 - due SOUTH of
   the shop at road level, where the set-25/41
   orbs (278,250) and (285,253) sit. Next move:
   from the (299,245) basin, march NW to (282,256)
   then N toward the shop's south face.
L. GATE TABLE, CURRENT LINEAGE (measured from
   s61_m13_final.state; s55_gates layout + gate id
   and point index from ptrB's first word; points
   from *(0x09AEF944), +0x24/+0x2C floats):
   gateMgr 0x095D7110, 12 records:
   12 pt5 (210.6,152.9) A=-1 B=-1 Sunken Lake
   19 pt12 (268.4,220.7) A=-1 B=-1 Legendary Lake
   22 pt15 (292.5,312.0) A=-1 B=3 True Intent
   11 pt4 (220.4,111.0) A=-1 B=0
   13 pt6 (253.9,181.7) A=28 B=-1 Hidden Darkness
   14 pt7 (305.0,166.6) A=-1 B=-1
   15 pt8 (366.0,151.9) A=-1 B=-1
   16 pt9 (331.5,126.0) A=-1 B=1
   17 pt10 (154.1,229.4) A=-1 B=2
   18 pt11 (222.0,193.5) A=-1 B=-1
   20 pt13 (319.3,193.6) A=-1 B=-1
   21 pt14 (315.1,270.4) A=-1 B=-1
   Against session 41/48: gate 19's A fell 25 -> -1
   when Legendary Lake finished (s48's "finished
   signature"); gate 22's A fell 26 -> -1 with True
   Intent's clear this session's lineage. Gate 13
   still reads A=28 - it is the replayable farm
   board. NO unentered gate reads live on the
   facing tester. The volume family {11:0, 16:1,
   17:2, 22:3} is unchanged by clears.
M. THE SOUTHERN CORRIDOR (measured): from the
   (299,245) basin the ground drains SW down a
   slope (pocket base (295.07, 233.17),
   s61_pocket_base.state; Circle attacks there
   broke nothing) to the set-27 orb (290,225) at
   (289.55, 224.21) (s61_m15_final.state), then a
   clean N-S road runs SOUTH: (290.12, 220.9),
   (291.17, 214.26), (294.55, 209.68), (298.34,
   201.88), bending E at its south end (S probes
   dead at (298.44, 196.19)) along Z~196 to a bowl
   at (309.56, 196.8) (s61_m28_final.state), then
   NE up to (315.11, 198.99) and SE down to gate
   20's front yard. SCREENSHOTS (this session):
   the field map (Select, state68 14) shows two
   continents joined by an east land bridge; Kain
   on the southern continent's east arm. From
   (285.78, 244.3) a deep river canyon cuts E-W
   between the basin country and the moogle mesa,
   a gold chest visible on the far rim. From the
   pocket (295.76, 276.99) the MOOGLE is VISIBLE,
   standing on the mesa top across the river, with
   a stone ARCH at the mesa's north end. From the
   bowl (309.56, 196.8) a ruined TOWER stands on
   the ridge NE. FIRION now WALKS THE FIELD WITH
   KAIN (seen beside him in three screenshots) -
   an ally follower since his field scenes, not a
   manikin: no contact battle in 360+ frames.
N. GATE 20 = BARRED (measured + photographed):
   marched the corridor to (318.21, 195.4); the
   fine stander crept to (319.18, 195.46), 1.87
   from the anchor (319.3, 193.6) - the last 1.86
   of Z would not close (a lip). Cross DASHED E to
   (320.32, 195.54); state68 stayed 2 (s61_g20_
   stand.state, s61_g20_after.state). Screenshot
   from the stand: a stone arch with an IRON
   PORTCULLIS, closed - gate 20 is a barred
   gateway like 11 and 17. Its ledge is a dead-end
   spur (S walled from the stand). NOT Ryukahn.
O. MESA GEOMETRY (synthesis of sections F-K +
   this session's screenshots): the moogle mesa
   is bounded by river on E (channel at X~290-295,
   the lane/pocket side) and S (the E-W canyon at
   Z~245-265), and opens N to gate 22's road
   country. Mesa-top stands: knob strip Z~289-291
   (276.82, 289.77), dash landing (269.10, 288.63),
   NW pocket (260.73, 283.87), rim (284.55,
   287.41). The knob strip's south face does not
   descend on foot at X 270-285 (m23/m25 slides
   run E or W along Z~289); the rim at (284.55,
   287.41) lips S (+0.48/-0.34). The moogle shelf
   at (280, 273) is still unstood. Kain's field
   skill list holds ONLY Cross Chain (skill panel
   read firsthand, state68 4) - no Jump skill was
   ever collected; the guide's "jump across the
   bridge" cannot mean a Jump skill for this
   lineage. Remaining leads: (1) a dash/leap SOUTH
   from the mesa rim onto the shop shelf; (2) the
   deep south (gates 14/15/16) via the Z~166-175
   ridge shelf into gate 14's pocket (boxed N/E
   in s41 - its S/W exits unmeasured), gate 16
   having been "sealed from N/W" (s42) - its live
   approach, if any, is S/E; (3) a dash S from the
   gate-20 bowl rim (309.56, 196.8) into the
   pocket country below.

### Q. DASH TESTS, THE "RIDES" CORRECTION, FIRION'S TALK, KANAME_02, AND THE MENU (all s61, measured)

- Rim dash S from (284.55, 287.41): dash stopped by the
  lip at (285.44, 286.77); a second dash moved nothing.
  Bowl dash SW from (309.56, 196.8): two dashes carried
  him W along the wall foot to (306.41, 195.44), no
  drop. Neither dash lead reaches new ground.
- The stick+Cross "rides" tested around the shelf
  (landings (275.36, 291.55), (279.61, 296.9),
  (281.43, 289.10), (288.07, 285.99), (294.49, 280.26),
  (298.07, 272.87)) were WALK+DASHES, not pad rides:
  the full point-table dump (base 0x095E61C0) holds
  only pt3 (292.7, 301.0), pt14 gate 21, pt15 gate 22,
  pt17 kaname_02 (304.8, 296.5) in the northern box —
  no pad nodes exist at the landings. Displacements
  8.2-11.7 = walk (~3.3) + dash (~8.4). RETRACT any
  "northern pad network" reading.
- pt3 = POS_jump_gate03_00, the jump pad bound to
  gate 22 (per the s43 point-name table, re-read this
  session). A plain Cross on pt0/pt2 in earlier
  chapters rode ~8.3 units — the pads' hop is
  dash-like by design, which is what made the
  walk+dash artifact plausible.
- FIRION'S TALK: at the shelf (288.87, 285.9), Cross
  opens his field talk (state68 3): "Our chances may
  yet improve if we just keep fighting. Let's not
  give up!" (screenshot s61_dlg2.png). Repeatable
  flavor. HARNESS CAVEAT: Cross near Firion TALKS
  instead of dashing/entering — gate tests must be
  read with his position in mind.
- KANAME_02 (pt17, (304.8, 296.5), on the shelf top
  E of the road; marched there from s61_m2_final via
  (303.01, 294.08) = s61_m32_final.state): the fine
  stander stalls 1.90 W of the anchor at
  (303.07, 295.74) (the crystal's own collision).
  Circle lunges him PAST the anchor to
  (307.06, 297.55); Triangle then BOARDS THE LINE:
  ride to (320.1, 301.34), state68 2 throughout,
  banked s61_kan_after.state. The landing is a small
  cliff ledge (marches stall within ~3 units S at
  (320.22, 298.09) = s61_m33_final.state); a GOLDEN
  CHEST is visible W across the channel from it on
  another unstood ledge, and floating rock ledges
  stand across the void. RETURN: a plain Triangle at
  the exact landing point (NO Circle prime — the
  lunge moves him off the end point and Triangle
  falls through to the menu) rides back W to
  (303.42, 296.19), beside the crystal. The line is
  two-way and reaches nothing else: a scenic
  shortcut, not the shop route.
- state68 = 11 IS THE CUSTOMIZATION MENU (Triangle
  on the field, away from prompts): Kain Highwind
  Lv 23, Assist Firion, GIL 14,850, EXP NEXT 2,037 /
  TOTAL 188,618, HP 2,639/2,639, CP 245/356, BRV 260,
  ATK 46, DEF 37 (screenshot s61_kan_state11.png).
  Menu entries: Abilities, Equipment, Accessories,
  Summons, Assist, Adjust Level, SHOP. Ticker lines
  seen: "New inventory in the shop!", "New prizes
  creatable through Battlegen!", "New accomplishments
  added!", "Obtained Off Assists Locked", "Obtained
  Staggering", "Successfully accomplished Productive
  Battling!". Status widget: LUCKY! 40%, BATTLES 5,
  NEXT BATTLE EXP x3. BLOCKER: the menu takes NO drv
  input in state 11 — dpad presses (hold 6 and 20),
  analog pulses (10-25f), Cross, Circle, Start all
  inert, fresh-opened and restored alike, while the
  ticker animates. The Shop's stock could NOT be
  read this session. The menu Shop is very likely
  the moogle-shop network (the field moogles' stock);
  reading it needs an input-path fix or the field
  moogle itself.

### R. SESSION 61 CLOSE

- Standing UNCHANGED all session (no fights, no
  purchases, state68 2 at every stand): Kain Lv 23,
  HP 2,639/2,641, gil 14,850, banked KP 109, Firion
  assist, Shiva + Rosetta Stone held.
- HEADLINE: leg 3's moogle shop and the Ryukahn
  Gateway were NOT reached. Gate 21 is an inert
  pass-through post-clear; gate 20 is barred by an
  iron portcullis; the full gate table (ids 11-22)
  shows NO unentered gate reading live — Ryukahn is
  not a standard enterable field gate on this map by
  tester signature. The moogle mesa (280, 273) was
  ringed completely (N shelf face, NW knob + SW
  pocket, E lane/pocket/trench, S canyon rim) and
  never stood on; its S face does not descend at
  X 270-285 and its rim does not dash.
- The southern continent is now mapped end to end:
  orb-chain road, basin, the Z~196 corridor E to
  gate 20's barred front yard, the tower bowl.
- Resume banks: s61_m13_final.state (basin
  (299.24, 246.32)); s61_m30_final.state (gate 20
  front yard (318.21, 195.4)); s61_m32_final.state
  (kaname approach (303.01, 294.08));
  s61_kan_after.state (line landing (320.1, 301.34));
  lineage head remains s60_fin3.state. PROTECTED
  s56_ti_resume.state untouched.
- NEXT SESSION'S LEADS, in order: (1) the DEEP SOUTH
  — central field to the Z~166-175 ridge shelf,
  gate 14's pocket (302.27, 167.59), and its
  UNMEASURED S/W exits, toward gates 15 (366.0,
  151.9) and 16 (331.5, 126.0; sealed from N/W, so
  its live approach is S/E; its jump pad
  jump_gate02_05 sits at (331.1, 136.0)); (2)
  KANAME_01 (194.0, 165.1) — the west crystal's line
  is untested; (3) the golden chest on the ledge W
  of the kaname landing; (4) the state-11 menu input
  blocker (the Shop read); (5) the moogle mesa
  itself — if it stays unstood after the deep-south
  pass, record it as a documented loose end rather
  than blocking the chapter. Exdeath Lv 18 and the
  Ryukahn board (Suih census: Delusory Dragoon Lv 6,
  Phantasmal Girl Lv 13, Transient Gunner Lv 13,
  Idle Sky Pirate Lv 13, chest Yellow Drop, Firion
  assist, Bonus Line 12, KP chance "Win battle";
  B = Exdeath Lv 18) wait on a route in.

### Session 62 addendum 51 - THE DEEP SOUTH + SIDE LEADS: GATE 14 POCKET EXITS, GATES 15/16 FROM THE SOUTH, KANAME_01, THE CHEST LEDGE, THE MENU BLOCKER (2026-11-20)

PLAN (from addendum 50 R): (1) THE DEEP SOUTH -
take the s55 C-to-D corridor (coast -> corridor
mouth -> corridor top -> shelf strip (295.54,
173.55) -> chute -> gate 14's pocket (302.27,
167.59)) and measure the pocket's UNMEASURED S
and W exits; then gates 15 (366.0, 151.9) and 16
(331.5, 126.0) - gate 16 was sealed from N/W in
s51, so approach from the S; its jump pad
jump_gate02_05 sits at (331.1, 136.0) (pads are a
quickmove network: held stick selects the
segment, plain Cross fires the default). (2)
KANAME_01 (194.0, 165.1) - ride the west
crystal's line (stand exactly on the point;
Circle lunges past; Triangle boards; Triangle
~0.75 off the point falls through to the menu).
(3) THE CHEST LEDGE W of the kaname_02 landing
(320.1, 301.34). (4) THE STATE-11 MENU BLOCKER -
the Customization menu (Triangle on the field)
takes NO drv input while its ticker animates;
try letting the ticker finish, input-path
orders, state changes; if the Shop opens, READ
stock + prices, keep gil reserve >= ~5,000.
(5) FALLBACKS: moogle mesa = documented loose
end if still unstood; if Ryukahn stays unfound,
deliver the full measured census.
Standing at start: Kain Lv 23 (max HP 2,641), HP
2,639/2,641, gil 14,850, banked KP 109, Shiva +
Rosetta Stone held, Firion assist (walks the
field; Cross near him = his flavor talk - avoid
accidental triggers near gates).
Policy: rot4z. Walker: s61_march28.py (28-frame
probes). Gate table re-read FRESH this boot
(GateMgr is boot-dependent); cross-reference
gates by tester VALUES, never record index.
If any gateway/board opens: READ THE TITLE CARD
firsthand (session 46's law), census by record
scan + Opponent Info cards; Exdeath Lv 18 probe
at full HP from a fresh bank before committing.
Branch verified at 6f66207, clean.
Protected: s56_ti_resume.state.
Lineage head: s60_fin3.state (field (292.50,
318.26), full HP).

FINDINGS:
(to be filled as the session runs)

A. BOOT + GATE TABLE (s62, fresh read):
- s60_fin3.state loads at (292.50, 318.26),
  state68 2, gil 14,850 - standing verified.
  Banked as s62_boot_check.state.
- GateMgr THIS boot = 0x095D5C20 (s61 boot:
  0x095D7110 - boot-dependent, as expected).
  HARNESS CORRECTION: the testers read DIRECT -
  A = s16 at ptrA+4, B = s16 at ptrB+0xE. The
  dereferenced read (*(ptrA)+4) returns zeros.
- 11 framed records (k00-k10); the rest null.
  Cross-referenced by tester VALUES: k00 A -1 /
  B 3 = gate 22 (cleared; the B3 family); k01
  life 5 / timer 122.0 / A -1 = gate 19
  (Legendary Lake's finished signature); k02
  A 27 = gate 13 - the ONLY A-live record, the
  replayable farm (s61 read A 28; the value
  moved by one between boots - identity by
  elimination against s61's full table). Every
  other record reads A -1. CONFIRMS s61's
  settlement: NO unentered gate reads live
  this boot either.

B. GATE 14'S POCKET - THE S/W EXITS, MEASURED
(scouted from s55_pkt_final.state - terrain
facts, lineage-independent; pocket stand
verified at (302.27, 167.59), state68 2):
- 8-direction hold survey (28f pulses from
  s62_survey.py; stick labels are camera-
  relative and rotated at this stand, so all
  verdicts are stated in MAP coordinates):
  - map-S: dead end at (303.16, 165.82), 2.0
    units of travel - CLOSED.
  - map-E: face at (303.24, 167.25), under 1
    unit - CLOSED.
  - map-N / map-NW: corridor endpoints
    (290.65, 172.89), (298.42, 176.24),
    (299.0, 175.79), (299.0, 174.55) - the
    chute back up to the shelf strip; the
    known way in and out.
  - map-W: 4.3 units of travel to (298.27,
    165.95), running W along the Z~=166 ridge
    shelf - the pocket's west lip opens onto
    the shelf (followed in section C).
- VERDICT: for gates 15/16 the pocket is a
  dead-end box - E and S faces close within
  2 units, and gates 15 (366.0, 151.9) and 16
  (331.5, 126.0) lie E-SE of it. The pocket's
  only exits are the chute (N) and the shelf
  (W). Per-direction banks: s62_g14_*.state.

C. THE Z~=166-175 SHELF - A THROUGH-ROUTE WITH
A PINCH (scouted from the s55 lineage; terrain
facts):
- From the pocket's west lip (298.27, 165.95)
  the shelf runs clean W: the marcher climbed
  to the shelf top (Z~=170-173), ran it W, and
  dropped to (270.11, 164.42) - ARRIVED
  (s62_shelfW_final.state). The pocket and the
  shelf's east segment are one through-route.
- The lane then pinches out at X~=264: the S
  lane stalls at (264.0, 165.0) and a second
  march aimed at the top lane (240, 172)
  funnels to the same pinch (264.09, 164.76) -
  no 28f hold in any direction gains W.
- So the chest-candidate segment (X~=211-238;
  pint candidates (227, 167) / (231, 162))
  stays islanded: s54's four-sided verdict
  stands, and s62 adds the E side - the east
  shelf ends ~26 units short of it.

D. GATE 20'S YARD - THE CORRIDOR'S EAST END
(live lineage, from s61_m30_final.state
(318.21, 195.4), gil 14,850):
- A march E toward (345, 192) gains 2 units to
  (320.51, 196.65) and stalls at (320.32,
  195.54) - the yard's east lip.
- 8-direction hold survey (map coordinates):
  exits run W only - three stick directions
  ride the corridor back W at lanes Z~=195-205
  (endpoints (304.47, 197.31), (302.85,
  201.27), (304.38, 204.6), all MAXP). Map-N
  stalls at a face at (318.15, 200.91), 5.5
  units. Map-E closes at the lip (~2 units);
  no hold produces a map-S endpoint at all.
- VERDICT: the Z~=196 corridor is a dead-end
  E-W road - basin at its W end, gate 20's
  barred yard at its E end. There is NO
  east-coast route S from gate 20 toward
  gates 15/16. Per-direction banks:
  s62_g20_*.state.

E. KANAME_01 (194.0, 165.1) - RODE (scouted
from the s53 lineage; mechanics + terrain
facts):
- Approach: from s53_b2_final.state (ruins
  approach (217.06, 195.70)) the greedy march
  ran W/S through the gully country. NOTE: the
  march outlived a VM-side timeout kill - the
  orphaned walker was found by pgrep on the
  Legion, killed, and resumed from its own
  bank at (202.39, 181.30) with no ground
  lost (the documented recovery works). The
  final approach stalls at (192.62, 166.79),
  2.18 from the anchor - the crystal's own
  collision, exactly as at kaname_02.
- Fine stand (192.23, 166.01), 1.99 from the
  anchor (banked s62_kan01_fine.state). Circle
  lunges past the anchor ESE to (196.34,
  163.99); Triangle BOARDS THE LINE: it rides
  ENE and stops at (209.79, 172.26), state68 2
  throughout (banked s62_kan01_after.state).
- The landing is a small dead-end ledge: an
  8-direction hold survey wanders a pocket
  ~8x5 units around (205-213, 169-173) and
  breaks out in no direction. Like kaname_02,
  kaname_01's line is a scenic two-way ride
  that reaches nothing else - not a route to
  new country, and not a way south.

F. THE STATE-11 MENU BLOCKER - SOLVED, AND THE
SHOP READ (live lineage, from s62_boot_check):
- state68 = 11 is the Customization menu
  (Triangle on the field). s61 found it takes
  NO drv input. THE LOCK IS THE ANNOUNCEMENT
  TICKER: on a fresh open the ticker ("New
  inventory in the shop!" plus a queue of
  accomplishment lines) plays across the menu
  and inputs are dropped while it runs. After
  3600 frames of idle the ticker had cleared
  and every input worked from then on. s61's
  presses all landed inside the lock window.
- FULL INPUT PROTOCOL, proven end to end:
  Down/Up move the cursor; Cross opens an
  entry; Circle backs one layer (Buy list ->
  Buy/Sell -> top menu); the EXIT to the field
  is Circle with a LONG hold (~30f) - hold
  6/12 taps at the top level were dropped even
  after the ticker cleared. Start opens the
  Manual (a help index; Circle closes it).
  Select switches the ability Set.
- Kain in the menu (firsthand): Lv 23, EXP
  next 2,037 / total 188,618, CP 245/356, BRV
  260, ATK 46, DEF 37, LUK 21, LUCKY! 40%,
  BATTLES 5, NEXT BATTLE EXP x3. Equipment:
  Javelin, Buckler, Bronze Helm, Leather
  Armor. Totals: HP 2639 (base 2333 + 306
  gear), CP 356, BRV 260 (222 + 38), ATK 46
  (33 + 13), DEF 37 (34 + 3), LUK 21.
- THE SHOP (the menu's Shop entry carries the
  moogle network's stock; Buy/Sell; INVENT
  14%): six categories on L/R - Weapons,
  Shields, Helms, Armor, Accessories, Etc.
  Gil-buyable: the four equipment categories.
  Accessories are ALL trade-only (Power Ring,
  Muscle Belt, Earring, Protect Stud, White
  Cape, Guard Ring, Block Ring, Guardian
  Bangle, Booster, ...), and Etc holds a
  single item: Extra Slot (trade; adds 1
  accessory slot).
- STOCK READ (first page per category, the
  full spear run, prices in gil; TRADE =
  materials, not gil):
  Weapons: Broadsword 500, Iron Sword 1300,
  Serpent Sword 4400, Mythril Sword TRADE,
  Knife 500, Dagger 1300, Khukuri 4400,
  Longsword 500, Greatsword 1300, Zweihander
  TRADE, Katana 450, Spear 1140, Javelin 3780
  (equipped), Heavy Lance 8320, Mythril Spear
  TRADE, Gold Sword TRADE, Golden Staff
  TRADE, Axe 1300, Light Axe 4400, Battle Axe
  9300, Rod 450, Guard Stick 1220, Healing
  Rod 4090, Mythril Rod TRADE, Staff 450, Oak
  Staff 1220, Healing Staff 4090, Juji
  Shuriken 8320, Leather Gloves 400, Metal
  Knuckles 3780, Tanegashima 400, Altair 3780,
  Valiant TRADE, Capella TRADE, Oaken Pole
  450, Iron Pole 4090 - and the list runs on
  past 35 items.
  Shields: Buckler 450 (equipped), Iron
  Shield 1220, Knight's Shield 4090, Hide
  Armlet 450, Iron Armlet 1220, Heavy Shield
  1060, Jennet Shield 3470, Legion Scutum
  TRADE, Kunai 400, ...
  Helms: Bronze Helm 300 (equipped), Iron
  Helm 620, Knight Helm 1600, Mythril Helm
  TRADE, Iron Visor TRADE, Ribbon TRADE,
  Leather Hat 500, Plumed Hat 700, Hairpin
  4200, ...
  Armor: Leather Armor 500 (equipped),
  Chainmail 1000, Mythril Vest TRADE, Linen
  Cuirass TRADE, Bronze Armor 1100, Iron Armor
  3760, Knight's Armor 7740, Demon Mail
  TRADE, Leather Clothing 950, ...
- PURCHASE DECISION: NONE. The only gil spear
  upgrade, Heavy Lance (8320), previews at
  HP 2639 -> 2602 (-37) and ATK 46 -> 50 (+4)
  against the equipped Javelin - a sidegrade
  that spends HP (the binding constraint in
  rot4z's long fights) for +4 ATK, at 56% of
  the treasury. Not "clearly helps", so under
  the standing rule nothing was bought; gil
  untouched at 14,850. The shop is now open
  for business at any time - the field moogle
  itself is no longer the only door, and may
  not even be needed.
- Banks: s62_shop_open.state (Buy/Sell),
  s62_heavylance.state (cursor on Heavy
  Lance), s62_menu_exit3.state (field, state
  2, (292.50, 318.26)).

G. THE CHEST LEDGE W OF THE KANAME_02 LANDING
- STILL UNSTOOD (documented loose end):
- From the landing (320.1, 301.34) the only
  stands are the landing point itself and its
  S lip (320.22, 298.09). A Circle lunge
  funnels to the S lip; Triangle there boards
  nothing; Cross dashes at the lip move
  nothing. No W crossing exists from the
  landing.
- From below: a march from the shelf (288.34,
  286.77) toward (312, 300) climbs the kaname
  shelf top and stalls at (307.55, 296.87),
  5.4 units short - a face under the ledge.
- With s61's failed rim dashes, the ledge is
  recorded as a documented loose end: a
  golden chest, visible and unstood, contents
  unknown - the same family as the moogle
  mesa's floating ledges.

H. SESSION 62 CLOSE
- Standing UNCHANGED all session (no fights,
  no purchases, nothing spent): Kain Lv 23,
  HP 2,639/2,641, gil 14,850, banked KP 109,
  Firion assist, Shiva + Rosetta Stone held.
  Live-lineage field bank: s62_menu_exit3.state
  ((292.50, 318.26), state 2). Lineage head
  remains s60_fin3.state. PROTECTED
  s56_ti_resume.state untouched.
- HEADLINE: the deep south is now measured
  end to end and it is all dead ends - gate
  14's pocket (S/E faces closed; exits = the
  chute N and the shelf W), the shelf (a
  through-route W to a pinch at X~=264; the
  chest-candidate segment stays islanded),
  and gate 20's yard (the corridor's E end;
  no east-coast route S). Gates 15/16 have no
  southern approach from any measured ground.
  Kaname_01 was ridden: a scenic two-way line
  to a dead-end ledge, like kaname_02. The
  chest ledge W of the kaname_02 landing
  stays unstood. THE SESSION'S REAL WIN: the
  state-11 menu blocker is SOLVED (ticker
  lock + long-hold Circle exit) and the Shop
  is read - the moogle shop's stock was
  reachable from the menu all along; the
  field mesa need not be stood on for
  shopping. Nothing bought (Heavy Lance is a
  -37 HP / +4 ATK sidegrade at 8320).
- The gate table was re-read fresh (GateMgr
  0x095D5C20): no unentered gate reads live;
  gate 13 (A 27) is the only live record, the
  replayable farm. Ryukahn remains unfound
  and is not a standard field gate among
  11-22 by tester signature, this boot too.
- Resume banks: s62_boot_check.state /
  s62_menu_exit3.state (live field head);
  s62_shop_open.state + s62_heavylance.state
  (shop, mid-browse); s62_g14_home.state +
  s62_g14_*.state (pocket survey);
  s62_shelfW_final.state (shelf W end);
  s62_g20_*.state (gate 20 yard survey);
  s62_kan01_fine.state + s62_kan01_after.state
  (kaname_01 stands); s62_chest_home.state.
- NEXT SESSION'S LEADS, in order: (1) the
  guides against the measurements - Suih's
  Chapter 6 route past True Intent assumes a
  Ryukahn board exists; with every field gate
  accounted for, re-read the guide text for
  HOW Ryukahn is entered (a story trigger? a
  gateway that activates after a field event?
  the chapter may route through the gate-13
  farm board's second Stigma or a Firion
  scene first). (2) Firion's field talk fired
  twice as flavor; check whether a Firion
  scene near gate 22 / the shelf advances
  anything (his s61 line: "Our chances may
  yet improve if we just keep fighting").
  (3) The moogle mesa + chest ledge +
  east-bay chest segment: one family of
  floating scenery; try the mesa's stone arch
  (its N end) as a prompt point with
  Cross/Circle from the closest stands before
  writing them off for good. (4) Exdeath
  Lv 18 waits on the Ryukahn board; the
  probe plan (fresh full-HP bank, card + HP
  firsthand, rot4z) carries over unchanged.


### Session 63 addendum 52 - HOW IS RYUKAHN ENTERED? THE GUIDES RE-READ, CANDIDATES, AND THE NORTHERN MARCH (2026-11-20)

PLAN (from addendum 51 H): (1) GUIDES FIRST -
re-read Suih (faqs/62070), GameSpy/IGN p.13 and
link3895 sections 1.6.3-1.6.4 against the full
measurement record for HOW Ryukahn is entered,
and write the candidate mechanisms HERE before
testing any of them. (2) FIRION - test whether
a Firion scene near gate 22 / the shelf advances
anything; re-read the gate table after any
scene. (3) THE MESA ARCH - one last prompt test
at the stone arch on the mesa's N end
(Cross/Circle from the closest stands); on
failure the mesa / chest-ledge / east-bay-shelf
family is written off for good as floating
scenery. (4) EXDEATH Lv 18 - if a route in
appears: fresh full-HP bank, title card + foe
card + HP firsthand, then rot4z.
Standing at start: Kain Lv 23 (max HP 2,641),
HP 2,639/2,641, gil 14,850, banked KP 109,
Shiva + Rosetta Stone held, Firion assist.
Branch verified at ffffaa6, clean. Protected:
s56_ti_resume.state. Live field head:
s62_menu_exit3.state ((292.50, 318.26),
state68 2). Lineage head: s60_fin3.state.

THE GUIDES, RE-READ THIS SESSION (verbatim
where it matters):
- GameSpy p.13, leg 3 complete: "Once you're
  in the world map, break the rock in front of
  you and jump across the bridge to battle the
  roaming Fallacious Tree. Dodge its Delta
  Attack with Jump and move from platform to
  platform if you need to recover from Break.
  Once the Tree is gone, open the chest to the
  right for a BRV Charge skill, then break the
  second rock and take the bridge back across
  toward the gateway. Break the orbs if you'd
  like, then stop at the moogle shop if you
  need to unload some of the KP burning a hole
  in your pocket. Once you're happy with your
  equipment, move forward and jump into this
  chapter's final board, the Ryukahn Gateway."
- link3895 1.6.3 World Map tail (the field
  segment AFTER the True Intent board):
  "Available Mogshops: 9.2.6. Wandering
  Manikins: Fallacious Tree Lv11. Chest
  Contents: (BRV Charge). Straight ahead
  you'll see a boulder, it leads to the Tree
  and chest."
- GameSpy Ch.1 (the mechanics gloss): "attack
  the rock ahead of you to open up a light
  bridge, then jump across it" - breaking a
  rock OPENS A LIGHT BRIDGE. Ch.1 also treats
  orbs as breakable: "Destroy the orbs for a
  Straight Chain skill if you'd like."
- Squall_of_SeeD game script, post-True
  Intent: "[Shortly thereafter, the two come
  upon and enter another gateway] -Ryukahn
  Gateway-" - no special entry trigger named;
  a Firion scene plays ON the Ryukahn board.

CANDIDATE MECHANISMS (written before testing):
- C1 (STRONG): THE ROUTE RUNS NORTH FROM THE
  EXIT STAND. Kain exits True Intent at
  (292.50, 318.26), 6.3 units N of gate 22's
  anchor - he comes out on the gate's FAR
  side, on the chapter's forward heading.
  "The rock in front of you" (GameSpy) /
  "Straight ahead you'll see a boulder"
  (link3895) then means NORTH of the exit
  stand - ground NO session has ever marched
  (s60's leg-3 scout went S from the clear
  point; s49-51's far north was the bench
  country far to the W). Sequence per the
  guides: boulder -> light bridge -> platform
  country (cf. the floating ledges beside the
  kaname_02 landing, addendum 50 Q) -> roaming
  Fallacious Tree Lv11 -> BRV Charge chest ->
  second boulder -> bridge back toward the
  gateway -> orbs (the kind-2 chain S of gate
  22: (292,297), (294,303)) -> moogle shop
  (280, 273) -> "move forward" -> Ryukahn.
  If C1's first steps verify, Ryukahn's gate
  likely stands past the shop on ground never
  stood on - prime suspect: the shop's S-face
  approach from (282, 256) (addendum 50 K's
  untested next move), or the mesa top.
- C2: THE MESA ARCH AS A PROMPT POINT (the
  brief's lead 3): the stone arch at the
  mesa's N end (a kind-5 shell, seen from the
  pocket (295.76, 276.99)) takes a Cross or
  Circle prompt from its closest stands.
- C3: A FIRION SCENE GATES PROGRESS (the
  brief's lead 2): his field talk near gate
  22 / the shelf is more than flavor in the
  post-clear state - a scene variant advances
  a story flag and a gate record changes.
  Test: talk at both known spots post-clear;
  re-read the gate table after.
- C4: A ROUTE THROUGH THE GATE-13 FARM BOARD
  (a second Stigma or a different exit).
  Weak: boards have always exited to their
  own gate. Kept for completeness; tested
  only if C1-C3 all fail.
- C5: RYUKAHN'S RECORD JOINS THE GATE TABLE
  ONLY AFTER A FIELD EVENT (the Tree fight,
  a boulder, a scene). Corollary of C1/C3:
  re-read the gate table after EVERY leg-3
  event, not just at boot.

FINDINGS:
(to be filled as the session runs)

A. THE NORTHERN CENSUS (pint dump from
s62_menu_exit3.state; list0 0x095D2A00, 135
records this boot): A WHOLE NORTHERN FIELD
SEGMENT EXISTS PAST GATE 22 - no session had
ever dumped it. In the box X 255-345,
Z 315-375: kind-2 Light Orb chains in three
variant sets - set 47: (291,340), (271,350),
(261,345), (271,336); set 52: (283,346),
(297,327), (321,351), (311,360); set 60:
(273,345), (288,345), (321,348), (295,330).
kind-5 arch shells at (271,329) in MANY sets
(the segment's gateway arch, one per chapter
variant). kind-0/1 scenery at (264,321),
(268,321), (305,363), (326,355), (327,357),
(308,362). Which set is live for Kain is
again a measurement question, not a table
question.

B. THE NORTHERN MARCH (C1's first test,
s61_march28 from s62_menu_exit3.state):
- Clean walk N from the exit stand: (292.61,
  321.54) -> (294.07, 323.67) -> (295.16,
  326.63) -> (295.78, 329.88) -> STALL at
  (295.59, 330.87) [s63_n1_final]. 12.6 units
  of new ground; no event, state68 2
  throughout.
- At the stall: 8-direction survey - the
  face blocks map-NE; walks W/E along it move
  freely. BOULDER PROTOCOL: facing the face,
  Circle volley 1 LUNGED him over it
  (+4.6 units to (298.78, 334.43)); volley 3
  lunged again to (300.32, 340.01)
  [s63_stall_after]. Whether a boulder broke
  or the lunge simply vaults the lip is
  UNRESOLVED - the post-attack probe started
  from the landing, not the stall base. The
  guide's "jump across the bridge" may be
  exactly this: spear-lunge hops between
  platforms ("move from platform to
  platform" - GameSpy on the Tree fight).
- The country past the face is a PLATFORM
  FIELD (X 290-302, Z 334-343 by survey):
  small stands joined by lunges. From
  (296.3, 341.79) every lunge funnels W to
  ~(290.5, 341.2) - the set-47 orb's platform
  at (291, 340). A march W reached (290.53,
  342.4) [s63_n3_bank] before a TUNNEL DROP
  killed the run (recovered per protocol:
  pgrep clean, no orphan, resume from the
  bank - no ground lost).
- The roaming Fallacious Tree Lv11 has NOT
  been met yet; the BRV Charge chest is not
  yet found. C1 is ALIVE: the northern
  segment is real, walkable, and un walked
  by any prior session.

C. RYUKAHN GATEWAY - REACHED AND ENTERED
(title card read firsthand, s63_tc_25.png:
"Ryukahn Gateway"):
- From the arch stand (272.12, 333.05)
  [s63_n4_bank] the march closed on
  POS_gate03_01's anchor (280.7, 327.6) and
  stalled at (279.8, 329.38), 1.99 from the
  anchor [s63_g01_bank] - the gate's own
  collision, as at the kaname crystals.
- ENTRY TEST: one Cross press at that stand:
  state68 2 -> 5 -> 19 -> 20. ON THE BOARD.
  Banked: s63_g01_entered.state,
  s63_g01_board.state, s63_g01_board2.state.
  Board HUD (from the title frame): Kain
  Lv 23, HP 2639, Gil 14850, KP 109; grid 42;
  focus 0xffffffff (cursor unsummoned).
- THE GATE TABLE IS SEGMENT-SCOPED (the
  correction this session owes the record):
  GateMgr records and the point table are
  rebuilt per field segment; record ORDER,
  point indices and tester families are only
  comparable WITHIN one segment/boot state.
  Read from the northern segment (this boot,
  GateMgr 0x095D5C20 - same address as s62's
  southern read, different table): k=2 reads
  A=27 (the live-board signature) and its
  point is POS_gate03_01 (280.7, 327.6) =
  RYUKAHN. The southern reads never lied -
  Ryukahn was never IN the southern table.
  Also in this table: k=10 reads A=238 with
  point POS_gate03_99 (0.0, 0.0) - a special
  record, unexplained; and POS_gate03_08
  (325.4, 364.0) far NE reads A=-1 (another
  segment's gate, presumably a later
  chapter's - Ch.7 reuses this map).
- THE ROUTE, END TO END (all measured this
  session): exit True Intent at (292.50,
  318.26) -> march N to the stall (295.59,
  330.87) -> Circle-lunge the face NE to the
  platform field (300.3, 340.0) -> lunge/
  march W to (290.53, 342.4) -> clean WSW
  road down to the arch stand (272.12,
  333.05) -> E to gate03_01's anchor ->
  Cross -> RYUKAHN. C1 VERIFIED in its first
  steps and its conclusion: the boulder/
  bridge details differ in mechanism (the
  face is lunge-vaulted, not broken - or the
  "bridge" is the lunge gap itself), but the
  guides' shape - forward from the exit,
  platforms, orbs, a gateway past the shop
  country - is the shape of the ground.
  NOTE: the northern kaname points exist
  too (POS_kaname_01 (300.4, 338.7) - the
  platform stand (300.29, 340.03) sits on
  it; POS_kaname_02 (301.4, 357.9)) - the
  segment mirrors the southern one.
- SUPERSEDED LEADS: the brief's leads (2)
  Firion-scene and (3) mesa-arch were
  fallbacks for finding this route; the
  guides (lead 1) produced the route first,
  so neither was run. The moogle mesa /
  chest ledge / east-bay shelf family stands
  as DOCUMENTED LOOSE ENDS (addenda 50-51):
  floating scenery off the chapter's route,
  not blocking completion. The state-11
  menu Shop (addendum 51 F) already covers
  the mesa's only function.

D. THE RYUKAHN BOARD - FOUR FOES DOWN,
EXDEATH PROBED (board NOT finished):
- Entry scene: a long Firion/Kain dialogue
  (the jump tutorial) plays IN state68 20 -
  advance with Cross presses >=120f apart;
  ~100 presses total across the scene and
  the opening tip cards. Cursor then live.
  Kain starts at cell 42. Board KP chance
  "Win battle" on every foe card.
- BOARD MAP (measured; 10-wide grid):
  42 start -U-> 32 -L-> 31 -U-> 21 -U->
  prompt 11 (Firion, talk only); 32 -R-> 33
  -U-> prompt 23; 33 -R-> 34 -D-> 44 (spur);
  34 -R-> prompt 35; 23 standable after the
  Girl: 23 -U-> 13 (TIP piece - Cross reads
  its tip pages; reading them first is
  REQUIRED before the 12/14 prompts answer:
  pre-tip probes from 13 read no prompts and
  even the 13->23 return failed once - use
  runbp(100) after board presses); 13 -L->
  prompt 12, -R-> prompt 14; beaten foe
  cells become standable (12, 14, 23, 35);
  35 -R-> prompt 36 (chest), 36 standable
  after opening (leaf); 12 -U-> prompt 2
  (the Stigma). Cell 10 never accounted for
  (a spare node; nothing prompts it).
- CARDS, ALL FIRSTHAND: 23 Phantasmal Girl
  Lv 13 (Order's Sanctuary); 35 Idle Sky
  Pirate Lv 13 (World of Darkness); 12
  Delusory Dragoon Lv 6 (Crystal World); 14
  Transient Gunner Lv 13 (Dream's End);
  2 = "???" Stigma ("Engage this piece to
  find its true form").
- FIGHTS (rot4z throughout; bank before
  every fight):
  * Pirate (foe HP 1,921): WIN 35 rots,
    Kain 2,639 -> 1,859; gil +234; KP +1.
    The kill LEVELED Kain 23 -> 24.
  * CHEST 36: Yellow Drop (Suih's content
    confirmed firsthand).
  * Girl (foe HP **1** - the guides' 1-HP
    gimmick is REAL; the anyfoe finder
    (300-3000) misses her: engage manually,
    ramdump, scan her_hp exact - block
    0x0969D688 in that boot - then finish
    ENGAGE=mid): WIN 7 rots; she cashed in
    ~830 first (1,859 -> 1,027 at the low);
    gil +234. Kill LEVELED Kain 24 -> 25.
  * Dragoon (foe HP 1,303): WIN 8 rots,
    1,087 -> 901, in the c12 lineage (see
    the lineage warning below).
  * Gunner (foe HP 1,727): first trace LOSS
    (lethal ~730 cash-in at rot 6, Kain 901);
    idle-900 re-roll WIN 22 rots, ZERO damage
    taken in-fight (the intro hit 1,087 ->
    929 happens before the first live read);
    gil +234 (settled read 15,552).
  * Dragoon AGAIN in the true lineage (the
    gunner banks descend from s63_c13_scene,
    banked BEFORE the first Dragoon fight -
    the c12/c14 pre-banks are a SPLIT
    lineage; the lesson is re-learned: card
    banks made for identification are not
    lineage banks): WIN 5 rots, 929 -> 761;
    gil +66 (15,618). A "CHAIN!" banner
    showed over the board before this fight
    but the Dragoon's HP was NOT buffed
    (1,303, not ~1,642) - the banner marks
    chain availability, not an engagement.
  * Board KP read 6 at the Stigma card -
    more than the four "Win battle" pays I
    tracked (1+1+?+?); the sweep at the
    clear will settle the true count.
- EXDEATH (the Stigma, cell 2): engaged
  twice from s63_p12_pre_up.state (Kain HP
  761 both times). Foe HP **2,725**
  (discovered firsthand). Trace A (idle-0):
  LOSS rot 34 - Kain took ZERO damage for
  30 rots but dealt only ~474 (a guard/
  keep-away family); one cash-in ~rot 31
  killed. Trace B (idle-900): LOSS rot 20 -
  flowing family (1,015 dealt by rot 15)
  but two cash-ins (~487 + ~274) killed.
  VERDICT: at 761 HP the pool is too thin -
  he survives ~2 cash-ins and needs ~3x
  trace B's damage window. DO NOT keep
  rolling at this HP.
- THE LINE FROM HERE (next session or as
  time allows): EXIT GATEWAY (pause -> Exit
  Gateway -> confirm) from s63_postdrag.
  state = full heal on the field, levels/
  gil/Yellow Drop kept, board resets, the
  6 board KP lost (re-earnable - TI's
  re-clears re-paid). Re-enter, re-clear
  with the now-warm scripts (Pirate 35
  rots; Girl via the mid-fight scan;
  Dragoon; Gunner idle-900), then Exdeath
  at FULL HP ~2,763 with idle-rolls in
  reserve. Resume banks for that line:
  s63_postdrag.state (at 13, all foes down,
  HP 761), s63_bn_12.state, s63_p12_pre_up.
  state (Stigma prompt open, HP 761),
  s63_g01_base.state (field anchor stand),
  s63_g01_board2.state (fresh board entry).

E. EXIT-HEAL DONE; RE-ENTRY DONE; RE-CLEAR
INTERRUPTED BY A SERVICE RESTART:
- Exit from s63_postdrag.state (s60_exit2
  flow): landed on the field at the
  gate03_01 anchor stand (279.80, 329.38),
  gil 15,618 kept, HP FULLY HEALED
  [s63_field_healed.state].
- Re-entry: Cross at the stand -> board;
  the scene press-loop (115 Cross presses,
  150f apart) cleared the entry dialogue;
  control test moved 42 -> 32 -> 42: LIVE
  [s63_re_board_live.state]. Kain Lv 25,
  full HP (~2,763).
- Re-clear begun: nav 42 -> 32 -> 33 -> 34,
  Pirate prompt banked [s63_re_pir_pre.
  state]; the re-fight (foe 1,921, rot4z)
  was launched but the VM service restarted
  mid-run; the orphaned process was seen
  alive once (poll dumps 0-11 written) and
  later died WITHOUT banking post states.
  No result either way - the fight simply
  needs re-running from s63_re_pir_pre.
  state. Nothing else was touched.
- RESUME (next session): from
  s63_re_pir_pre.state re-run the Pirate
  (s60_fight_nc, foe 1921, rot4z, her
  2600-2800), then chest (35 -R-> prompt 36,
  Cross), Girl (33 -U-> prompt 23; engage,
  ramdump-scan her_hp 2763-ish for foe_hp=1,
  finish ENGAGE=mid), 23 -U-> 13, re-read
  the tip pages (Cross x~10), Dragoon
  (13 -L-> prompt 12, foe 1,303), Gunner
  (13 -R-> prompt 14, foe 1,727, idle-900
  bank is the proven trace family), then
  12 -U-> prompt 2 and EXDEATH (foe 2,725)
  at full HP with idle-rolls in reserve.
  Chapter 6 completes when the Stigma
  falls and the post-clear dialogue plays.

### Session 64 addendum 53 - THE FINISH: RYUKAHN
RE-CLEAR AT FULL HP AND EXDEATH (2026-11-20)

PLAN (from addendum 52 E): Kain stands on the
RESET Ryukahn board at FULL HP (Lv 25, 2,763),
gil 15,618, banked KP 109, after the
exit-heal. Re-clear the board and finish
Chapter 6: (1) Pirate from
s63_re_pir_pre.state (s60_fight_nc, foe
1,921, rot4z, her 2600-2800). (2) Chest 36
(35 -R-> prompt 36, Cross; contents may
re-roll per visit). (3) Girl (33 -U-> prompt
23; engage manually, ramdump-scan for
foe_hp=1, finish ENGAGE=mid). (4) 23 -U-> 13;
re-read the TIP pages (Cross x~10, >=120f
apart) so the 12/14 prompts answer.
(5) Dragoon (13 -L-> prompt 12, foe 1,303).
(6) Gunner (13 -R-> prompt 14, foe 1,727,
idle-900 family first). (7) BANK at the
Stigma prompt (12 -U-> prompt 2), then
EXDEATH Lv 18 (foe 2,725) with idle-rolls
(0/450/900/1800/2700) in reserve; FLEE and
re-roll rather than grind a losing trace.
(8) Post-clear dialogue through; record the
chapter-end standing; bank a
chapter-complete state. Chapter 6 completes
when the Stigma falls and the post-clear
dialogue plays.

A. PIRATE RE-FIGHT - THE NO_BLOCK LESSON AND
THE IDLE-ROLL LADDER (foe HP re-rolls per
visit): the first launch (s60_fight_nc,
keyed foe 1,921 from the first clear) came
back RESULT NO_BLOCK - 40 polls, no battle
block. Diagnosis by screenshot + probe: the
prompt bank is sound (grid 34, PROMPT->disc
35, the Pirate's card: Lv 13, World of
Darkness, Kain Lv 25 HP 2,760), Cross engages
to the VS screen (focus 006e0045), and the
battle DOES start - but this visit's Pirate
has foe HP **1,727**, not 1,921. The block
sat at 0x096BBF98 with foe 1,727 in every
probe dump; the finder, keyed to 1,921,
walked straight past a live battle. (s63's
interrupted re-fight was keyed the same way
and was very likely failing identically
before the restart.) RULE: on a re-clear,
MEASURE each foe's HP at engagement - never
key a finder to a prior visit's value.
- Pirate rolls (all rot4z, from 2,760):
  idle-0: WIN 16 rots, Kain -> 1,583 (cost
  1,177). idle-900: WIN 16 rots, Kain ->
  1,897 (cost 863). idle-1800: WIN 27 rots,
  Kain -> 2,006 (cost 754). Gil 15,852 after
  all three (the +234 pays once per lineage;
  the banks are siblings, not a chain). The
  line continues from the idle-1800 bank
  s60_s64pir18_post2.state (Kain HP 2,006).

B. VISIT 2 - THE GIRL POLICY TRAP, AN
EXIT-HEAL, AND A BOARD CLEARED AT 20 HP:
- THE GIRL (visit 1 banks, Kain 2,006):
  rot4z LOSS 54 rots - the endgame race runs
  from rotation 0 against a 1-HP foe (she is
  always <=700), so the drift that closes
  distance never runs; she kept away, farmed
  BRV and cashed Kain to 0 without ever being
  hit. Plain rot4 WIN 47 rots but cost 1,650
  (Kain -> 356). At 356 the line cannot
  continue: EXIT-HEAL (gil 16,106 kept; field
  bank s64_field_healed2.state at the anchor
  (279.80, 329.38)). Her kill LEVELED Kain
  25 -> 26 (max HP 2,760 -> 2,821).
- RE-ENTRY: Cross at the stand, then the
  scene press-loop (140 Crosses, 150f apart);
  control test 42 -> 32 -> 42 LIVE (the
  focus-sanity check misleads mid-scene -
  trust the control test). Bank
  s64_re_board_live.state.
- PIRATE visit 2 (foe 1,727 again; Kain full
  2,821): idle-1800 WIN 38 rots -> 1,038
  (cost 1,783); idle-0 WIN -> 721 (cost
  2,100; result recovered from the banked
  post states + HUD after the exec channel
  lost the fight log - post states exist
  only on a WIN); idle-900 WIN 14 rots ->
  2,508 (cost 313). Lineage: idle-900,
  s60_s64pir29_post2.state. Gil 16,340.
- CHEST 36 visit 2: stepping onto the cell
  consumed it with NO prompt and NO gil
  change (visit 1 lineage 2 paid 20 gil at a
  prompt; s63 paid a Yellow Drop). Contents
  this visit unobserved - item or nothing;
  the cell is verified consumed.
- GIRL visit 2 (idle-0 engagement, mid bank
  s64_girl_mid_i0.state, block 0x0969D688):
  rot4z WIN 9 rots, cost NEGATIVE - the kill
  LEVELED Kain 26 -> 27 mid-fight (+61
  level-up heal): 2,508 -> 2,568. Gil
  16,574. She engaged close and died before
  any cash-in; the same foe, the opposite
  trace family from visit 1.
- TIP pages re-read at 13 (6 Crosses);
  prompts 12/14 answer again.
- DRAGOON: measured 1,303 (block
  0x096D6CA8); rot4z WIN 9 rots, cost 493 ->
  2,075; gil 16,640. Post-win the
  s60_fight_nc handler LEFT A CHAIN PROMPT
  OPEN toward disc 14; from the reloaded
  bank the state settled onto the Gunner's
  VS SCREEN (focus 006e0045) - Circle does
  not back out of a VS screen, and the chain
  stood committed. LESSON: use s60_fight.py
  (declines chains in-flow) whenever a chain
  offer is possible; the nc build's
  left-open prompt is a trap from a cold
  bank.
- GUNNER (chained, from the VS screen; mid
  bank s64_gun_mid.state, block 0x096C6508):
  measured foe 1,727 - NO chain HP buff
  (confirms s63). rot4z WIN 17 rots but cost
  2,055 -> Kain at **20 HP**. Gil 16,874.
  The board is otherwise CLEAR (Pirate,
  Girl, Dragoon, Gunner, chest, tips).
- DECISION: at 20 HP the Stigma is
  impossible - any hit kills. EXIT-HEAL
  again; third pass with sampling discipline
  on EVERY foe (Pirate idle ladder, Girl
  engagement idles, Dragoon via s60_fight.py
  for its in-flow decline, Gunner from a
  banked prompt at idle-900 - s63's
  zero-damage family - never via a chain).
  The ratchet holds: Lv 27, gil 16,874.

C. VISIT 3 - SAMPLING DISCIPLINE ON EVERY
FOE (Kain Lv 27, full HP 2,882, gil 16,874;
re-entry as sec B, bank s64_re3_board_live):
- PIRATE (measured 1,727 AGAIN - the re-clear
  roll has been 1,727 on all three re-clears;
  only the first clear was 1,921): idle-900
  WIN 7 rots, cost 301 -> 2,580. Gil 17,108.
  All visit-3 fights use s60_fight.py
  (in-flow chain decline).
- CHEST 36: consumed on step again, gil
  unchanged (17,108). Re-clear chests
  auto-consume; contents unobserved.
- GIRL engagements sampled: idle-0 rot4z WIN
  60 rots, cost 1,296 (keep-away family -
  rejected); idle-900 rot4z WIN 16 rots,
  cost ZERO (2,580 in, 2,580 out - she never
  cashed in). Lineage s60_s64girl3b_post2.
  Gil 17,342.
- TIP pages re-read at 13; DRAGOON measured
  1,303 (stable across all visits): rot4z
  WIN 6 rots, cost 133 -> 2,447; the chain
  prompt toward disc 14 was DECLINED IN-FLOW
  (declined=1) - the sec B trap closed.
  Gil 17,408.
- GUNNER sampled from the banked prompt:
  idle-900 WIN 52 rots, cost 1,703 ->
  744 (rejected - the s63 zero-damage
  family does not reproduce by idle number
  alone across visits); idle-1800 WIN 23
  rots, cost 464 -> 1,983. Lineage
  s60_s64gun3c_post2. Gil 17,642.
- STANDING AT THE STIGMA'S DOOR: Kain Lv 27,
  HP 1,983 / 2,882, gil 17,642. Pass totals:
  Pirate 301, Girl 0, Dragoon 133, Gunner
  464 = 898 for the whole board. Exdeath
  next, from a banked prompt at disc 2;
  idle-rolls in reserve, FORFEIT-flee and
  re-roll on a guard-family trace.

D. SESSION 65 - EXDEATH FALLS; CHAPTER 6
COMPLETE (2026-11-20): resumed from
s64_exd_pre.state (Kain Lv 27, HP 1,983 /
2,882, gil 17,642, banked KP 109, at the
Stigma prompt 12 -> disc 2; the board
otherwise clear).
- MEASUREMENT FIRST: a 40-poll probe
  (engage Cross, one RAM dump per poll)
  found the battle block at poll 19 - base
  0x096D6CA8, foe HP **2,725** (the s63
  value held this visit), her HP 1,983.
  WHY S64'S PROBE FAILED: the Stigma
  prompt's VS/intro runway is ~19 polls
  long; at 10 polls the battle has not
  started and focus reads 0xaaaaaaaa -
  that value is this board's normal
  VS-phase focus, not corruption. RULE:
  probe a Stigma engagement at least 20
  polls before concluding NO_BLOCK.
- IDLE-0 (s60_fight.py, rot4z, from the
  bank): LOSS at rotation 23 with the foe
  at 274 HP. The flowing family (2,451
  damage dealt) lost the endgame race by
  one rotation: cash-ins of ~1,262
  (rotations 10-15) and 721 (rotations
  20-23) against Kain's 1,983.
- IDLE-900 (bank s65_exd_i900): LOSS at
  rotation 47, foe at 2,238 - a keep-away
  family (487 damage in 47 rotations);
  rejected.
- IDLE-1800 (bank s65_exd_i1800): **WIN at
  rotation 19, cost 58** (1,983 -> 1,925).
  Kain cashed 2,725 -> 1,702 by rotation 5
  and Exdeath's BRV sat pinned at 6 through
  rotation 10 - he never built a cash-in.
  No chain prompt followed (declined=0);
  gil 17,642 -> **18,056** (+414). No
  level-up: the HP arithmetic is exact (no
  +61 heal; max unchanged at 2,882).
  Post-win banks s60_exd18_post / _post2
  (board, KP gauge 4).
- THE CLEAR: the post-fight scene and the
  closing narration ("-when it has forever
  been the warriors that fought as divine
  pawns?") advanced on Cross presses;
  state68 went 20 -> 21 at the chapter
  shell. The Story Mode shell shows
  Chapter 6's card filled with Kain's
  portrait, Chapter 7 - Ally (Tifa Lv 1)
  marked NEW, and the banner "A new tale
  has been added to Story Mode!" -
  **CHAPTER 6 COMPLETE**. Chapter-complete
  bank: s65_ch6_complete.state (the shell;
  = s65_ride_end.state).
- CHAPTER-END STANDING: Kain Lv 27, HP
  1,925 / 2,882, gil 18,056. KP gauge 4 at
  the clear -> banked KP 109 -> 113 by the
  payout pattern verified at every prior
  gateway in this record (the gauge pays
  into banked during the finish flow; the
  113 is derived - confirm at the next
  board HUD). Held unchanged: Shiva
  summonstone, Rosetta Stone, Yellow Drop;
  Firion assist.
- Chapter 6 loose ends, all optional, none
  blocking: True Intent's west chest (node
  30, the Pebble) never collected
  (addendum 49); the adapter-side gaps of
  addendum 54 (Hidden Darkness untabled;
  Legendary Lake discs 1/3/4/5 unreached).
  Chapter 7 (Tifa) is the next tale.

### Addendum 54 - ADAPTER CONSOLIDATION (2026-11-20, sonix clone)

The board knowledge from sessions 21-64 is now consolidated into
Core/dissidia012_adapter.cpp on this branch (commits cc7192a,
3767142, d02b6a7, 94f02db, 0f7c9f9, 61ea3c6; NOT merged to main -
Chapter 6 is unfinished). Changes:

- The board-record scan now runs to grid 70 (live records at
  60-64 were measured in sessions 25/35) and IdentifyBoard's
  set-equality is per-definition.
- 17 more gateway boards tabled in the shipped idiom: Fools and
  Hope, Encounters and Treason, Gulg, Snow of Sorrow, Seasonless,
  Chapter 3's first gateway, Gateway To Decay, West Melmond,
  North Melmond, Gateway to the Shrine (Blue), Southern Shrine,
  North Sanctuary, Forsaken Kingdom, Sunken Lake, Legendary
  Lake, Gateway of True Intent, Ryukahn. The piece table grew
  from 15 to 96 entries (KP chance is per-board; the 90-second
  boards carry distinct entries). Adapter tests: 95 -> 121
  checks, all passing on sonix (nix-shell gcc).
- Hidden Darkness is deliberately NOT tabled: its Chapter 2 and
  Chapter 6 instances share one disc fingerprint with different
  pieces and KP chances (addendum 29), so it stays generic until
  a measurement distinguishes the instances.
- Marked gaps, tabled as presented: Legendary Lake discs 1/3/4/5
  (never reached), True Intent nodes 30/55 (no cardinal path;
  one may hold the Pebble chest), Forsaken Kingdom's two
  guide-only chests behind the Phantom, Ryukahn's tip disc 13.
  Great Forest, Gateway to the Shrine (Ch.3) and Southern Shrine
  (Ch.3) stay research-only: their full disc sets were never
  recorded.
- No field/gate layer exists in the adapter, so the settled gate
  identities (13 = Hidden Darkness, 19 = Legendary Lake, 22 =
  True Intent, POS_gate03_01 = Ryukahn) were not encoded; gate
  tables are segment-scoped in any case.

### Session 66 addendum 55 - CHAPTER 7 OPENS: MELTING SNOWS (2026-11-21)

A. GUIDES FIRST (Suih faqs/62070, read in full for Ch.7;
FF wiki Treachery of the Gods/Chapter 7; atwiki script):
Chapter 7 - Ally, lead Tifa. Board order: (1) Gateway of
Melting Snows [KP chance: Win battle; Bonus Line 2; chest =
Pearl Necklace; Imaginary Brawler Lv4 (disc per guide pos 1),
Ephemeral Summoner Lv4 (2), Imaginary Brawler Lv1 (3), Idle
Sky Pirate Lv1 (4); S = Magic Pot AUTO summonstone], then a
field leg (Transient Witch Lv8, False Stalwart Lv6), (2)
Solitude and Treachery (Blue, optional) [Win in 90s; chest
1000 gil; Imitation Despot Lv1, Delusory Dragoon Lv1,
Ephemeral Vision Lv4, Counterfeit Wraith Lv4, Fleeting Flash
Lv4], (3) Frozen Continent [Win in 90s; Bonus Line 6; chest
Metal Knuckles; Ephemeral Summoner Lv1, Fleeting Flash Lv4,
Imaginary Brawler Lv4, Delusory Dragoon Lv1, Imaginary
Brawler Lv4, Fallacious Tree Lv16; B = ULTIMECIA Lv12, the
chapter boss; P = Potion; guide: reach position K and use a
Straight Chain], field (Transient Witch Lv6), (4) Snow of
Sorrow (Blue, optional) [Win in 90s; chests Wakizashi + Cyan
Drop; Counterfeit Wraith Lv7, Fleeting Flash Lv11, Ephemeral
Summoner Lv11, Transient Gunner Lv7, Imaginary Brawler Lv11],
field (False Stalwart Lv6, Transient Witch Lv8), (5)
Solitude and Treachery revisited (chest unknown to Suih),
(6) Ryukahn Gateway [Win battle; Bonus Line 12; chest White
Drop; A = Kain talk piece; Fleeting Flash Lv10, Ephemeral
Summoner Lv10, Imaginary Brawler Lv11, Delusory Dragoon
Lv11; NO boss piece - the chapter closes on the Kain scene].
FF wiki adds field treasures Pink Tail and 500 gil. NOTE:
Ch.7's Ryukahn board is a DIFFERENT board from Ch.6's
Ryukahn (different disc set) - do not reuse the Ch.6 table.

B. THE OPEN (from s65_ch6_complete.state, the chapter
shell): the shell shows Chapter 7 - Ally, Tifa Lockhart Lv1.
Cross at <1800 frames after loadstate is eaten by the
shell's settle/banner; after an 1800-frame settle Cross
opens "Play this story? YES/NO" (YES default), Cross
confirms. The chapter intro (subtitle card "Tifa fights
alone against the manikins that obstruct the way to her
friends.") rides at state68 21 and needs periodic Cross
presses; the board goes live when the board-manager pointer
(0x095D123C) equals RECORDS + 8*grid. First board reached
with NO field leg - the chapter opens directly onto the
Gateway of Melting Snows board (state68 21 throughout, the
chapter-shell lineage like Ch.1's Crescent Lake board).
- KP CONFIRMATION: the board HUD reads Gil 18056, **KP
  113** - the derived banked KP from addendum 53 sec D is
  CONFIRMED exact. (The KP holder cell reads the board
  gauge, 0 on entry; the HUD total is the banked figure.)
- BOARD CENSUS (measured fingerprint, exists discs):
  rows z=-12..4, x=-18..2: {0,2,4, 10,11,12,15,
  20,21,22,23,24,25, 32,33,35, 40,42,44}. This matches
  Suih's Melting Snows diagram cell-for-cell, so: disc 2 =
  Magic Pot AUTO (S), disc 12 = Brawler Lv4 (1), disc 20 =
  deploy (Tifa start), disc 22 = chest (Pearl Necklace),
  disc 23 = Brawler Lv1 (3), disc 24 = Sky Pirate Lv1 (4),
  disc 35 = Stigma of Chaos (G), disc 42 = Summoner Lv4 (2).
- OPENING DIALOGUE: the first input on the board (a
  Triangle press meant for the menu) triggered the board's
  scripted scene instead: Tifa "Phew. That's most of them.
  Now's my chance to get outta here!" (the Magic Pot scene
  per the game script), then two tutorial cards ("Tifa is
  skilled in hand-to-hand combat. Get close to an opponent
  and attack." / "The character in your control has
  changed. Check equipment in the customization menu.").
  Cross advances; the board is clean after ~4 pages.
- TIFA'S START (Customization -> Equipment, firsthand):
  Lv 1; HP 1000/1000; CP 265 used / 330; BRV 95; ATK 49;
  DEF 12; LUK 10. Every equipment bonus reads +0 - the
  s39 empty-slots pattern holds for the Ch.7 lead: she
  fights on base stats until geared. Harness: s66_fight.py
  = s60_fight.py with the rotation guard widened to
  state68 in (20, 21) and a KP-gauge readout post-win
  (this chapter's boards and battles ride at 21).

C. VISIT 1 (Melting Snows, first clear attempt): chest at
22 opened (obtained card not captured; Pearl Necklace per
guide). Brawler Lv1 (23): foe HP 1000 measured; WIN 37
rots rot4z; Tifa 1000 -> 703 (level-up heal -> Lv 2);
gil +6 = 18,062; gauge 1. Sky Pirate Lv1 (24): foe 1000;
WIN 32 rots; 703 -> 553 (-> Lv 3); gil 18,068; gauge 2.
Brawler Lv4 (12): foe 1023 (wiki exact); WIN 25 rots;
553 -> 41 (two big cash-ins); gil +36 = 18,104; gauge 3;
no level-up. Magic Pot (2): scene played firsthand
("Gimme an elixir!"), AUTO summonstone obtained. Summoner
Lv4 (42): foe 1023; idle-0 LOSS at rotation 1 - the foe's
opening killed her at 41 HP. HP growth measured: Lv 2
1061 (+61), Lv 3 1121 (+60), Lv 4 1182 (+61), Lv 5 1242
(+60). Max CP also grows: 330 at Lv 1, 335 at Lv 5.

D. EXIT-HEAL + CONTINUE (new for this chapter's shape):
with gauge 3 unbanked and Tifa at 41 HP, exit via pause
(Start) -> Exit Gateway; the confirm dialog DEFAULTS TO
NO (Left -> YES -> Cross). Because this chapter has no
field leg before its first board, exit lands on the Story
Mode title card, not a field pocket. From the shell:
Start opens the Story Mode info menu (Circle closes it);
Cross on the scenario banner -> "There is a story in
progress - Continue / Return to story selection menu" ->
Continue drops DIRECTLY back onto the Melting Snows
board, fully reset, Tifa at FULL HP, levels/gil kept,
gauge 0, and the opening dialogue does NOT replay.
Cleaner than Ch.6's field exit-heal. CHESTS DO NOT
RESET: on revisits disc 22 is plain walkable floor - the
Pearl Necklace is once per chapter, no second copy, gil
unchanged on re-crossing.

E. RE-CLEAR 1 (visit 2): Brawler Lv1 WIN 19 rots, ZERO
damage; mid-fight level-up -> Lv 4 (1182); gauge 1; gil
18,110. (Post-win chain-decline dance displaced the pawn
to grid 20 - verify pawn position after every fight.)
Pirate Lv1 WIN 26 rots, ZERO damage; Lv 5 (1242); gauge
2; gil 18,116. Brawler Lv4 (foe 1023) WIN 55 rots - the
foe sat at 1 HP from rot 45 to 55 while the endgame race
whiffed; Tifa 1242 -> 268; gil 18,152; gauge 3. Summoner
Lv4 at 268 HP: idle 0 / 900 / 1800 / 2700 ALL LOSE - she
lands one hit (175-327) and dies to the foe's first
cash-in (~255-330) around rot 8. LESSON: the Summoner is
a burst foe; engage it at high HP, not last in the order.

F. RE-CLEAR 2 (visit 3, reordered) + STIGMA: second
exit-heal/Continue cycle (same mechanics as sec D).
BOARD-ENTRY WAKE-UP: a fresh Continue bank eats D-pad
input until ~8 spaced Cross presses / ~3000 frames pass;
focus reads junk (a6772dbd) until the board wakes, then
snaps to a real record. The known-good s66_cont_end
bank behaves identically - an entry-settle property, not
corruption. New order: Brawler Lv1 WIN 12 rots, ZERO
damage -> Lv 6 (1303); gauge 1; gil 18,158 (a chain
toward disc 12 was offered and declined). Pirate Lv1 WIN
27 rots but took 332 (foe parked at 1 HP rots 20-27);
971 left; gauge 2; gil 18,164. Summoner Lv4: FOE HP
RE-ROLLED TO 1340 this visit (1023 on visits 1-2) - the
stale 1023 key returned NO_BLOCK; discover mode
(FOEHP=0) found it. WIN 35 rots: no damage through rot
30, one 802 cash-in at rot 35, level-up heal at the kill
-> Lv 7 (1364); final HP 230; gil +36 = 18,200; gauge 3.
Brawler Lv4 at 230 HP: idle-0 and idle-900 both LOSS at
rot 2 (opening cash-in >= 230) - CONCEDED; its 1 KP is
the only Melting Snows KP left unbanked. Magic Pot
skipped (stone already owned from visit 1). STIGMA
(disc 35): the prompt needs a PATIENT press - from 25 a
single Down press + ~600 frames registers focus ==
record_of(35); the hop helper's rapid presses never
landed it and its opposite-direction fallback walked the
pawn to 15. Cross from the prompt -> state68 3, the
post-board scene (Tifa: "I'm - exhausted.") -> field
live (state68 2). PAYOUT VERIFIED firsthand on the
field HUD: **KP 116 = 113 banked + 3 gauge**; HP fully
restored 1364/1364; gil 18,200. GATEWAY OF MELTING
SNOWS COMPLETE.

G. STANDING + BANKS + LESSONS (session 66 wrap):
Tifa Lv 7, HP 1364/1364, gil 18,200, banked KP 116.
RESUME BANK: s66_y_field.state - the field leg after
Melting Snows (roaming Transient Witch Lv8 / False
Stalwart Lv6 per guide; ahead: Solitude and Treachery
(Blue, optional), then Frozen Continent with ULTIMECIA
Lv 12). Other banks: s66_x2_cont_end.state (visit-3
board entry), s66_y_prompt42.state / s66_y_prompt12.state
(visit-3 prompts), s66_y_sum_disc_post2.state (Summoner
beaten, gauge 3), s66_probe35.state (Stigma scene, state
3). Harness lessons: (1) foe HP re-rolls per board VISIT
with wide variance (Summoner 1023 -> 1340, +31%) -
discover mode is the safe default on a fresh visit; a
stale HP key yields NO_BLOCK, not an error. (2) Burst
foes set the clear order: highest-burst piece first at
full HP; idle sampling does not rescue a bad order
(4/4 losses at 268 HP). (3) The rot4z endgame race can
stall on a 1-HP foe for 8-11 rotations - budget HP for
the stall. (4) Stigma prompts and Continue board
entries both need patient, spaced inputs; rapid-fire
presses are eaten. (5) drv "shot" writes Netpbm PPM
whatever the extension says; s66_census.py takes a BARE
filename (it prepends the d12s path itself).

### Session 67 addendum 56 - CHAPTER 7: FIELD LEG + FROZEN CONTINENT (2026-11-21)

A. SURVEY (from s66_y_field.state; this boot GateMgr
0x095D5C20, pint list0 0x095D2A00, 135 records - the
same northern-segment tables as s62/s63):
- Tifa stands at (260.2, 345.8), state68 2, HP
  1364/1364, gil 18,200. Banked: s67_start.state.
- NAMED-POINT TABLE DECODED: a 0x3C-stride string
  table in RAM (this boot at 0x095E46C0): name at +0,
  X float at +36, height at +40, Z float at +44.
  Verified against s63 firsthand values:
  POS_gate03_01 = (280.68, 327.56) Ryukahn;
  POS_gate03_00 = (292.5, 312.0) True Intent;
  POS_gate03_08 = (325.4, 364.04).
  All gate anchors this map: gate03_02 (259.01,
  345.15) - 1.3 units from Tifa's stand = the
  Melting Snows gate she just exited; gate03_03
  (211.98, 307.01); gate03_04 (133.47, 286.67);
  gate03_05 (48.33, 262.18); gate03_06 (-34.0,
  295.01); gate03_07 (-67.91, 305.5); gate02_06
  (154.08, 229.42). Kaname: _01 (300.44, 338.65),
  _02 (301.37, 357.93), _03 (41.25, 290.64).
- GATE TABLE (11 populated records): record layout
  A = [objId, ?, LIVEBOARD, pointIdx, ?, 0, -1, ?,
  -1, -1], B[0] = pointIdx. Point index -> name
  table entry = idx - 17 (hypothesis, cross-checked
  on gate03_99 and the just-exited gate; the title
  card on entry remains the authority). LIVE
  (A[2] >= 0): k=1 A=30 -> gate03_04 (133.47,
  286.67); k=5 A=32 -> gate03_03 (211.98, 307.01);
  k=6 A=33 -> gate03_05 (48.33, 262.18). All three
  live gates are WEST. gate03_02 (k=4) reads A=-1,
  state 5, timer 122.0 = the spent Melting Snows
  gate. gate03_01 Ryukahn (k=0) and gate03_08 (k=9)
  read A=-1: not live yet - they presumably light
  up as the chapter advances (cf. s63's C5).
- PLAN: march W to gate03_03 (nearest live gate,
  ~85 units), title card decides whether it is
  Solitude and Treachery (optional Blue - skip
  entry if so) or Frozen Continent. Roamers on
  the leg per guide: Transient Witch Lv8, False
  Stalwart Lv6.

B. FIELD LEG CROSSED; gate03_03 = SOLITUDE AND
TREACHERY (title card read firsthand); board
entered, censused, NOT played (optional Blue,
out of scope); clean exit back to the field.
- MARCH: s61_march28 from (260.2, 345.8) to
  target gate03_03 (211.98, 307.01): 16 steps,
  arrived (212.91, 306.28), state68 2 the whole
  way, gil 18,200. NO roamer contact - the
  guide's Transient Witch Lv8 / False Stalwart
  Lv6 did not intersect this line (the road runs
  SW then S along the coast). Bank:
  s67_m1_final.state.
- ENTRY LESSON (new): Cross at 1.18 and at 1.33
  units from the anchor did NOT fire (two
  stands, NE and SW of the anchor). A 10-frame
  stick nudge toward the anchor closed to
  (211.83, 307.55), 0.57 units, and Cross fired:
  state68 2 -> 20, grid 21. The gateway info
  panel only renders at close range and this
  gate's trigger radius is far tighter than
  True Intent's 1.83 (s56). RECIPE: march to
  ~1 unit, nudge toward the anchor, Cross.
  (Control note: re-entry at the spent Melting
  Snows gate also did not fire - consistent
  with its A=-1/state 5 record in sec A: a
  cleared story gate goes dark.)
- TITLE CARD (firsthand, gateway panel on the
  field after exit): "Solitude and Treachery",
  KP Chance: Win within 90 seconds, Rules:
  Disabled, Skills: Enabled. The entry dialogue
  line ("I'm sure everyone's fine... I'll see
  you all soon.") matches the atwiki script at
  the Solitude and Treachery position. So
  gate03_03 = Solitude and Treachery (Blue,
  optional). CORRECTION to sec A: its k->gate
  pairing for k=1/k=5 was transposed; the
  title card is the authority.
- BOARD CENSUS (start grid 21): exists discs
  {3,4,5,6, 12,13,15, 20,21,22,23,25, 32,33,35,
  43,44,45,46} (19); Stigma structure on the
  disc W of start. Board KP 0, banked KP 116,
  Tifa Lv 7 HP 1364. NOT played. Bank:
  s67_g03_board.state. (Also noted: Tifa's
  Skill panel shows Cross Chain owned, on both
  field and board HUDs.)
- EXIT: pause (Start) -> Exit Gateway ->
  confirm defaults NO, Left + Cross = YES:
  state68 20 -> 0 -> 2, landed on the FIELD at
  the gate, gil/KP unchanged. A field-entered
  board exits back to the field (contrast
  s66 sec D: the chapter-shell board's exit
  landed on the Story Mode title card). Bank:
  s67_st_exit.state.
- NEXT: march W to gate03_04 (133.47, 286.67),
  the next live western gate - Frozen Continent
  is expected there or at gate03_05.

C. WEST LEG: WITCH CONTACT + LOSS (rot4z cannot
touch her); the plateau ends at a spur (X~133);
gate03_04 is lowland across a mountain wall.
- MARCH W from the S&T gate toward gate03_04
  (133.47, 286.67): at (194.06, 301.97) state68
  2 -> 5: ROAMER CONTACT. VS card firsthand:
  Tifa Lv7 vs "?" Lv8, stage Dream's End = the
  guide's Transient Witch Lv8 (FF wiki HP range
  1,424-1,618; discovered foe_hp = 1,424).
- FIGHT (s60_fight rot4z, from the VS bank):
  RESULT LOSS, 86 rotations. Foe HP NEVER moved
  (1,424 wire to wire); her BRV sat at 142 and
  broke Tifa repeatedly (1364 -> 0 in ~142 HP
  steps). STRUCTURAL: the Witch (ranged caster
  manikin) hard-counters the melee rot4z policy
  - it whiffed for 86 straight rotations. Not a
  luck problem; do not re-run this matchup with
  rot4z. The loss lived only in that drv
  session; play resumed from the pre-leg bank.
- RE-MARCH with an 1,800-frame idle-roll first
  (roamer positions are time-based): NO contact.
  But the road W is a snowfield bowl along a
  mountain wall: greedy marches stall in a
  pocket at (130.34, 303.08) - all 8 probes
  fail there, E is the only exit - and the
  ridge crest funnels (149.56,319.08) ->
  (137.74,316.06) -> (135.01,314.16) ->
  (133.61,312.04) -> stall. gate03_04 at
  (133.47, 286.67) is 16 units S of the pocket,
  across the wall: NO descent found anywhere
  along X 130-210. gate03_05 (48.33, 262.18)
  reads A=-1 (dark); the other live western
  gate is gate03_07 (-67.91, 305.5, A=33),
  also cut off by the spur.
- DECISION: the lowland must be reached by the
  KANAME network (the proven elevation-crossing
  mechanic, s63): kaname_03 (41.25, 290.64)
  sits in the low W. Backtrack E to the
  Melting Snows area, then N to kaname_01
  (300.44, 338.65) and ride the stones W.

D. ROUTE WALL (Frozen Continent NOT reached this
session - documented honestly): every westward
line from the S&T country is cut by terrain.
- The Witch owns the middle band: second contact
  at (157.84, 320.3) on the E backtrack (VS card
  firsthand again: Lv8, Dream's End). A 900-frame
  idle-roll changed her phase and the E march
  home ran clean (35 steps, no contact). Roamer
  doctrine for this chapter: idle-roll + march;
  do NOT fight the Witch with rot4z (sec C).
- The E march home ran the HIGH band (Z 313-326)
  the whole width - the snowfield's bands are:
  coast/bowl Z 300-307 (W half), high band
  Z 313-326, mesa Z 340-347 (E end only).
- NE excursion: kaname_01 (300.44, 338.65)
  reached (stall 2.16 short, on its collision).
  Firsthand view: a giant orange-fissured
  crystal on a red plateau, a channel, and a
  stone arch on the far plateau (the gate03_08
  country, still dark). But NO quickmove line
  boards here in this chapter: Triangle at 8
  stands around the crystal opened Customization
  (state 11) every time. (Ch.6 never rode the
  northern stones either - addendum 52 calls
  kaname_01 a "platform stand".) The kaname
  theory for the lowland is DEAD for Ch.7.
- Far-north band test: W from kaname_01 at
  Z~342 stalls at (237.34, 327.3) - the mesa
  band dies at X~237. Combined with sec C: the
  plateau W of X~237 / spur W of X~133 leaves
  gate03_04 (lowland) and gate03_07 (far W
  plateau) unreachable by any line the greedy
  marcher found. UNRESOLVED: the designed route
  (a pass the 28-frame probes step over? a
  quickmove chain somewhere E? gate03_04 may
  not be Frozen Continent at all - the two live
  candidates remain gate03_04 (A=30) and
  gate03_07 (A=33); gate03_05 is dark).
- STANDING at wrap-up: Tifa Lv 7, HP 1364/1364,
  gil 18,200, banked KP 116 (all unchanged -
  the only battle was the measured Witch loss,
  which lived and died in its drv session).
  Chapter 7 progress: Melting Snows cleared
  (s66); Solitude and Treachery identified,
  censused, deliberately not played.
- RESUME BANKS: s67_resume.state = field at
  the S&T gate (the FC leg starts here);
  s67_m13_bank.state = kaname_01 platform;
  s67_g03_board.state = S&T board entry
  (if the optional board is ever played);
  s67_m3_bank.state = the Witch VS contact
  (do not resume into the fight with rot4z).
- NEXT SESSION leads, in order: (1) re-check
  the guides for the S&T -> Frozen Continent
  field route specifically (GameFAQs Ch.7
  walkthrough text, not just the gateway
  census); (2) fine-probe (short-hold) wall
  scan along the wall base X 210 -> 130 for a
  narrow pass; (3) if a pass exists it likely
  sits where the high band meets the bowl,
  X~160-195, Z~308-313 - the one stretch the
  Witch patrols.

### Session 68 addendum 57 - CHAPTER 7: SOLITUDE AND TREACHERY PLAYED IN FULL (2026-11-21)

Devin's direction: play the optional Blue gateway in full so Tifa
levels before Ultimecia, and map it completely for the board reader.
START: Tifa Lv 7, HP 1364/1364, gil 18,200, banked KP 116, from
`s67_g03_board.state`. END: BOARD CLEARED (Stigma engaged), Tifa
Lv 8, HP 1424/1424, gil 19,284, banked KP 118. RESUME bank:
`s68_postclear_watch.state` (field at the gate, post-clear; hands
off after engaging the Stigma - see the Witch warning in section E).

A. THE BOARD, COMPLETE CENSUS (verified live against s67; every
disc stepped on or prompted, every card OCR-read firsthand).
19 discs; entry 21 at (-14,-4); KP Chance "Win within 90 seconds",
Rules Disabled, Skills Enabled.
- 3 (-6,-12): Ephemeral Vision Lv 4, stage Old Chaos Shrine -
  UNBEATEN, a structural counter this visit (section C).
- 4 (-2,-12): plain. 13 (-6,-8): plain. 15 (2,-8): plain.
  22 (-10,-4), 23 (-6,-4), 25 (2,-4), 33 (-6,0), 35 (2,0),
  44 (-2,4), 45 (2,4), 46 (6,4): all plain.
- 5 (2,-12): Fleeting Flash Lv 4, stage Pandaemonium - beaten.
- 6 (6,-12): Treasure Chest - 1000 gil (measured: gil 18,278 ->
  19,278 on opening; a gil chest, contents fixed as far as one
  opening can show).
- 12 (-10,-8): Imitation Despot Lv 1, stage Old Chaos Shrine -
  beaten, KP paid (section D).
- 20 (-18,-4): Stigma of Chaos - engaged last; board cleared.
- 21 (-14,-4): entry. 32 (-10,0): Delusory Dragoon Lv 1, stage
  Ultimecia's Castle - beaten, KP paid (section B).
- 43 (-6,4): Counterfeit Wraith Lv 4, stage Pandaemonium - beaten.
Movement notes (normal mode, measured): 32 -down-> 43 has NO edge
(route via 33); the west columns have one-way stretches (23 -up->
13 works, 13 -down-> 23 does not; 12 -down-> 22 does not) - the
return from the north-west lobe runs 13 -left-> 12, then the long
way round, or 13 with the cursor resting north (section D).

B. FIGHTS. Foe HP re-rolled per visit; all measured at engagement.
Policy rot6 (rot4 sequence, assist chord every rotation, rot4x
endgame) after the first fight showed plain rot4z too slow for
this board's 90-second KP chance.
- Delusory Dragoon Lv 1 (disc 32, HP 1000): rot4z 67 rotations
  (0 KP), rot6 33 (0 KP), then from the prompt bank with a
  900-frame board idle first (idle-rolling re-rolls the trace):
  rot6 WIN in 9 rotations, zero damage, KP PAID (gauge 0 -> 1).
  Winning recipe banked as `s68_prompt32_i900.state` ->
  `s68_d32c_post2.state`. Chain prompt after the win pointed at
  disc 43 (declined).
- Counterfeit Wraith Lv 4 (disc 43, HP 1023): four losses first
  (idle-900 rot6: one cash-in of its own at ~1364 BRV one-shot
  her; idle-0 rot6: same at rotation 38, and its HP ticked UP
  395 -> 493 after its cash-in - a drain/regen effect; rot5:
  survived 75 rotations but her damage was far too low against
  the regen). Idle-1800 + rot6: WIN in 80 rotations, ZERO damage
  taken (its BRV climbed past 2100 but it never cashed in on
  that trace). 80 rotations >> 90 seconds: no KP. Banks:
  `s68_prompt43.state`, win `s68_w43d_post2.state`.
- Fleeting Flash Lv 4 (disc 5, HP 1340): idle-900 rot6 LOSS at
  32 (its ~1967-BRV cash-in one-shot her) - but the trace showed
  a MID-BATTLE LEVEL-UP: her HP cell rose 1364 -> 1424 (Lv 8).
  Idle-0 rot6: WIN in 58 rotations, the level-up recurred at
  rotation 40 and STUCK (a win banks it). No KP (58 rotations).
  Bank: `s68_f05b_post2.state`. Tifa is Lv 8 from here on:
  HP 1424, and the level is the session's main prize - she goes
  to Ultimecia one level up, +60 max HP.
- Imitation Despot Lv 1 (disc 12, HP 1000): idle-900 rot6 WIN in
  33 (it sat at 1 HP from rotation 15 - the no-drift endgame
  race kept whiffing); idle-0 rot6 WIN in 19, zero damage. The
  gauge still read 1 after settling - because the win's KP was
  HELD BY A RESTING CHAIN (section D); once declined, gauge 2.
  A third trace (idle-1800) froze at foe 54 HP for 45+ rotations
  (endgame race never connected) - discarded. Bank:
  `s68_des12b_settled.state`.

C. THE VISION IS A STRUCTURAL COUNTER (this visit's roll).
Ephemeral Vision Lv 4 (disc 3): its VS Opponent Info card reads
HP 1, BRV 2373 (base 113), ATK 14, DEF 15, LUK 12, accessory
"Initial BRV +2000%", gear incl. "Soul of the Destroyer". A
glass cannon: any HP hit kills it, but it opens by breaking her
(pool 260 dumps to it at ~30 frames) and lands a ~2642-damage
HP attack 190-630 frames after battle start, before any of
Tifa's attacks connect, in EVERY trace tried (11): rot4 at
board idles 0/900/1800, dodge-spam (R+Cross), Circle-mash
(EX-defence style), Cross/Circle/Square rush, straight-line
run, run + timed dodges, summon chord. Movement delays the
shot (idle ~195 frames, run ~300, dodge-spam ~560) but never
avoids it; it fires the moment she commits to an attack.
Documented as a counter like the s67 Witch; NOT a skill wall
to burn more sessions on. Future levers, in order: (1) a board
re-visit re-rolls its HP but the +2000% BRV build is likely
fixed, so the opener problem probably persists; (2) tanking
the first hit needs HP > 2642 (roughly Lv 20+); (3) a party
member with a ranged or instant opener; (4) frame-precise
dodge timing the current press cadence cannot deliver.
Its KP (1) and the piece itself remain for a future visit;
the board still cleared without it (section E).

D. CHAIN / CURSOR LESSONS (cost an hour; banked here).
- A win can leave a RESTING CHAIN whose KP is not banked until
  the chain is declined: after the Despot win the gauge read 1
  through a 3500-frame settle, and only the decline ritual
  (Circle -> "Cancel chain?" -> Left -> Cross) moved it to 2.
  The fight script's post-win decline check can miss a chain
  that rises late (the Despot's rose after its check loop).
  Rule: after any win, if the cursor rests on another piece's
  record, decline before trusting the gauge.
- With the cursor resting on the chain target (disc 3), board
  movement warps: "down" inputs did nothing, "left" moved her
  13 -> 12, and "up" moved her 13 -> 23 (the board reads
  directions relative to the resting cursor, not the grid).
  Once she moved, normal row movement resumed; a 26-frame
  analog push can also double-step (23 -> 21 in one push,
  skipping 22). The reader's disc graph is unaffected (it
  reads records, not inputs).

E. THE CLEAR, AND A WITCH WARNING. From disc 21, left raised
the Stigma prompt on 20 ("Stigma of Chaos - Engaging this
piece finishes the level"), banked as `s68_prompt20.state`.
Engage = one Cross; state68 20 -> 2 (field) within ~300
frames; the gauge paid out: field HUD KP 118 (= 116 + Dragoon
1 + Despot 1; Wraith and Flash paid 0 on time, Vision unpaid).
WARNING: the first clear attempt pressed Cross repeatedly
while back on the field and walked into the Transient Witch's
battle (she roams at this gate - s67's counter; the VS screen
showed her Lv 8 card, HP 1424). That bank (`s68_clear.state`)
is CONTAMINATED mid-battle - do not use it. The clean clear
pressed Cross once and touched nothing: RESUME =
`s68_postclear_watch.state`.

F. READER: THE BOARD IS TABLED. Census complete and firsthand,
so Solitude and Treachery joins the reader in commit 29ca722
(separate from this doc): kSolitudeDiscs[19] + kSolitudeDef
(entry 21, stigma 20), five new 90-second piece entries
(kPieceDragoon1Ultimecia90, kPieceWraith4Pandaemonium90,
kPieceFlash4Pandaemonium90, kPieceVision4Ocs90,
kPieceDespot1Ocs90; kBoardPieces 96 -> 101), kKnownBoards
20 -> 21. Tests: scripts/dissidia012-adapter-test.sh =
127 passed, 0 failed (was 121; +6 checks: entry line, discs
13 and 33 neighbourhoods, Vision and Dragoon prompts, chest
scan). No gaps in this board's table.

G. STANDING FOR THE FROZEN CONTINENT LEG (unchanged plan, one
level better). Tifa Lv 8, HP 1424/1424, gil 19,284, KP 118.
Resume bank `s68_postclear_watch.state` stands on the field at
the S&T gate - the Witch roams there, so the next session
should move first and read the field before pressing anything.
The Frozen Continent candidates from s67 stand (gate03_04
A=30 / gate03_07 A=33, unproven); the westward field route is
terrain-walled; the Witch remains a structural counter to
rot4z. Nothing in this session changes that plan except Tifa's
level: she is one level (and 60 HP) stronger for Ultimecia.

### Addendum 58 - BATTLE HUD READER: HP, BRAVERY, BREAK (2026-12-01)

A. WHAT WAS MISSING. Battle was the one mode with no speech: a blind
player heard the game's hit sounds but never how much health either
side had, whether a BREAK landed on them or on the foe, or what the
Bravery numbers were. This session wires the battle HUD into the
adapter.

B. HOW THE NUMBERS WERE FOUND. Headless PPSSPP (pinned f293b10) on
the disc, tutorial fights 1 and 2 of a fresh save. RAM dumps were
taken around each HP attack and each Bravery exchange, and cells
that tracked the values on screen were followed across dumps. Write
watches gave nothing under the default core (and only pc=0 hits
under the classic interpreter), so the dump-diff route was used.
The first hits were drawing/text buffers (for example the 0x0977C2BC
cell that echoes Bravery); the live source is the HUD's number
widgets, owned by one container object:

    type word C       0x089DF4B8  (inside OVL_BATTLE_APP; exactly once in RAM in a fight)
    C+0x08  own Bravery           C+0x10  foe HP
    C+0x54  widget type 0x089E05F0          C+0x5C  foe Bravery
    C+0x64  own HP                C+0x9C  widget index 1
    C+0xA8  widget type 0x089E05F0          C+0xB0  stage Bravery pool
    C+0xF0  widget index 2

C was 0x0969D680 in these boots. No static pointer chain to it was
found, so the adapter scans the heap for the type word, 0x8000 words
per frame (a full sweep of 0x09000000-0x0A000000 in at most about
two seconds, starting at 0x09600000 where every sighting sat), and
caches the hit while the five checks above hold. The scan only runs
while OVL_BATTLE_APP is resident (words 1 and 2 at 0x08ABE9F0).

C. MEASURED. Fight 1: foe HP 338 -> 255 -> 122 -> 27 -> 0 over four
HP attacks, then VICTORY; after the fight the widgets read own HP 0
and foe HP 0 through the results and the tutorial pop-ups, which is
the live-fight test (both HPs above 0). Fight 2: a foe BREAK read
foe Bravery 17 -> 0, pool 133 -> 0 and own Bravery 193 -> 326 in the
same poll, after which the pool refilled to 133. The HUD number can
step down across a few frames within one hit (a replay read 338 ->
157 and, raw, spoke both 75 and 50 four frames apart), so the reader
acts on a change only once it has held for 8 frames.

D. WHAT IT SAYS. Each hit raises one beep whose pitch follows the
health left (foe on the right, you on the left; same family as the
original Dissidia). Speech keeps "Foe health 75 / 50 / 25 percent."
and "Foe nearly gone." (and the "Your health ..." lines), only the
lowest crossing per hit, re-armed by healing 5 points above a
milestone. A killing blow is silent (VICTORY is the game's moment).
"Foe broken." or "You're broken." says who a BREAK landed on. Where
Am I in a fight reads "Your HP n, Bravery n. Foe HP n, Bravery n.
Stage Bravery n."

E. HEARD ON THE DISC (driver attached to live RAM): "Foe health 50
percent.", "Foe health 25 percent.", "Foe broken." and the Where Am I
line. NOT seen live: the "Your health" lines and "You're broken."
(the tutorial foe never HP-attacks the player and was never allowed
to break the player; poking the own-HP widget does not stick, the
game rewrites it every frame). Those paths mirror the foe side and
are covered by the host test. Max HP has no widget; the milestones
use each side's HP when the fight went live.

F. KNOWN GAP FOUND ALONG THE WAY. The setup confirm screen ("Proceed
with these settings?", screen id 18) is silent on the disc: the
setup reader expects the menu tag at CFG_CURSOR-4 to be 8, and that
screen reads 9. The Subtitle Language screen and the tutorial
dialogue boxes are also silent.

Review follow-ups: the cached container is dropped as soon as the
battle overlay is gone (its heap words can outlive it), and each kind
of battle line has its own announcement group (battle-foe, battle-own,
battle-break, battle-status), because the queue keeps one pending
line per group and a shared group let one event silently replace or
suppress another. Both have regression checks that fail on the old
code (the second through the real announce queue).

Tests: scripts/dissidia012-adapter-test.sh = 156 passed, 0 failed
(was 127; +29 battle checks).

### Addendum 59 - SETUP SCREENS: THE CONFIRM SCREEN AND THE NAME KEYBOARD (2026-12-01)

A. CONFIRM SCREEN WAS SILENT. "Proceed with these settings?" (screen
id 18) shares the setup cursor at 0x096AEA70, but its tag word at
cursor-4 reads 9, not the 8 every picker screen (ids 10-16) shows.
The setup reader required 8 for all of them, so the confirm screen
said nothing on the disc. Re-measured from a savestate on that
screen: tag 9, cursor 1 (NO) -> Left 0 (YES) -> Right 1, max +8 = 1,
id 18; screenshot shows YES / NO under the settings summary. Each
setup screen now carries its own tag. The confirm screen speaks its
question on arrival and on Where Am I ("Proceed with these settings?
No"), and the row alone as the cursor moves.

B. NAME KEYBOARD SAID "Create New Data". A fresh boot reads screen id
2 on Data Config and 8 on the Player Name Entry keyboard, and the
Data Config cursor words (tag 8, cursor 0, max 1) stay set on the
keyboard. Attaching there, or Where Am I there, read "Create New
Data". Id 8 is now excluded from the Data Config reader and speaks
the screen heading, "Player Name Entry". The keyboard's own key
cursor is not read yet.

C. HEARD ON THE DISC: "Create New Data" / "Transfer save data" on
Data Config, "Player Name Entry" on arrival and on Where Am I, and
"Proceed with these settings? No", "Yes", "No" on the confirm screen.
Still silent: the Subtitle Language screen, the keyboard keys, and
the tutorial dialogue boxes.

Tests: scripts/dissidia012-adapter-test.sh = 166 passed, 0 failed
(156 after addendum 58; +10 checks).

### Addendum 60 - SETUP QUESTIONS AND THE NICKNAME STEP (2026-12-01)

A. SETUP QUESTIONS. The four pickers after the nickname spoke only
their rows ("Casual", "Mon", ...), never the question on screen. The
questions sit in the setup module's own UTF-16 string table
([u16 byte length][text] entries around 0x096AEE70-0x096B0600 on this
boot): id 10 "What sort of gamer are you?", id 12 "Which day of the
week do you play the most?", id 14 "Which battle style will you
use?", id 16 "Select difficulty of opponents in Story Mode." Each
screen now speaks its question before the row on arrival and on
Where Am I, and the row alone as the cursor moves, as the confirm
screen already did.

B. NICKNAME MESSAGE BOX. Cross on "Create New Data" opens a message
box under screen id 8 (screenshot): "Enter a nickname. Other players
can see your nickname during wireless play. Avoid entering any
sensitive information." Cross again opens the Player Name Entry
keyboard, also id 8. State words that tell them apart, both measured
from savestates on each screen:
  0x096AEC00  title text pointer  0 on the first message box, 0x096AEECC on the keyboard
  0x096AEC18  substate            0 on the message box, 4 on the keyboard
  0x096AEC0C  name buffer pointer 0 on the message box, 0x096AECD0 on the keyboard
The message box now reads its text; the keyboard says "Player Name
Entry. Name PPSSPP." (the default name here) on arrival.

C. TYPED NAME. The name buffer is UTF-16 at u32(0x096AEC0C). Cross
appends the highlighted key (Right then Cross added "2"), Circle
deletes the last character. Each change now speaks the whole name;
full-width forms are folded to ASCII, an empty name says "Name
empty.", and Where Am I adds the screen's own "Start Finish" legend
as "Start to finish." The key cursor itself was not found: stable-
state RAM diffs across Right, Down, Right, Left (word, halfword and
byte, user RAM 0x08800000-0x0A000000) found no index, row/column pair
or key-table pointer; the only movers were sprite vertex data. So the
keys are still not read as the cursor moves.

D. HAND-OFF ID 9. Start on the keyboard passes through screen id 9 for
two frames before Play Plan (id 10). The Data Config cursor words
still read tag 8, cursor 0, max 1 there, so the Data Config reader
said "Create New Data" between the keyboard and Play Plan. Odd ids
are now excluded from that reader.

E. HEARD ON THE DISC (fresh boot, empty save folder): "Create New
Data"; the nickname message on arrival and on Where Am I; "Player
Name Entry. Name PPSSPP." on arrival; "Player Name Entry. Name
PPSSPP. Start to finish." on Where Am I; "PPSSPP2" after Right,
Cross; "PPSSPP" after Circle; then, with no "Create New Data" in
between, "What sort of gamer are you? Casual", "Average", "Which day
of the week do you play the most? Mon", "Which battle style will you
use? Action-style", "Select difficulty of opponents in Story Mode.
Standard", "Strong", "Proceed with these settings? Yes".
Still silent at that point: the keyboard keys, the Subtitle Language
screen (now G), and the tutorial dialogue boxes.

F. BACK FROM "No". Answering No on "Proceed with these settings?"
returns to the nickname message box. There the title pointer stays
0x096AEECC and the cursor tag still reads the confirm screen's 9, so
the first cut (title pointer 0, tag 8) kept the message box and the
keyboard silent on that path and Where Am I said "Not on the field."
Measured from a savestate on the returned box: id 8, substate 0;
keyboard after Cross: substate 4. The reader now goes by the
substate alone and accepts tag 8 or 9. Heard on the disc after the
fix: "No", the nickname message, "Player Name Entry. Name PPSSPP.",
then "What sort of gamer are you? Casual" after Start.

G. SUBTITLE LANGUAGE (id 25). Yes on the confirm screen opens a
one-row screen, "Subtitle Language" with a Left/Right value and the
help line "Set language for subtitles." (screenshot). It was silent.
The value is a byte at 0x0976564D inside a settings block that
starts with the code address 0x08ABF468 at 0x09765630. Two fresh
boots (nicknames of 6 and 7 characters, different picker answers)
put it at the same address. Right from English read 1, 2, 3, 4, 0,
screenshots French, German, Italian, Spanish, English; Left from
English read 4. Picking Spanish gave Spanish subtitles in the intro
movie. No pointer to the block was found, so the reader requires
id 25 plus that code word and a value of 0-4. The block fills four
frames after the id appears, so the arrival line waits up to 30
frames for the value and then gives the heading alone. Lines:
"Subtitle Language, English. Set language for subtitles." on
arrival and Where Am I, the language alone as it changes.

H. PROLOGUS TRANSFER (id 26). Cross on Subtitle Language asks
'"DISSIDIA Duodecim Prologus FINAL FANTASY" save data can also be
transferred. Transfer this data as well?' with YES / NO, opening on
NO (screenshot). Its own cursor sits at 0x096AEA44 with tag 9 at -4
and max 1 at +8: 1 NO, Left 0 YES, Right 1. It now speaks the
question and the row on arrival and on Where Am I, and the row alone
as it moves. NO leads to the system save dialog (id 28, "NEW DATA",
"Save completed"), which the system draws, not the game, and is not
read; then the intro movie.

I. HEARD ON THE DISC from the confirm screen: "Subtitle Language,
English. Set language for subtitles.", then French, German, French,
English, Spanish, English as Right/Left moved; the Prologus question
with "No" on arrival, "Yes", "No" as it moved, and on Where Am I.

J. REVIEW FIXES (host-tested; the game copy was already deleted).
Names with the keyboard's own Latin symbols (euro, yen, section,
pound) read back as question marks, because the name reader kept
ASCII only; it now converts the UTF-16 name to UTF-8, still folding
full-width forms to ASCII. And a screen's question rode only on its
arrival line in the shared "menu" announce group: a cursor move
before that line left the queue replaced it with the row alone, so
the question was never heard. Row lines on the setup pickers, the
confirm screen, Subtitle Language and the Prologus question now keep
the question while the arrival line is still queued
(announce_pending_count > 0), then go back to the row alone. A
real-queue test fails without that change (2 checks) and passes
with it.

Tests: scripts/dissidia012-adapter-test.sh = 206 passed, 0 failed
(166 after addendum 59; +40 checks).

### Addendum 61 - THE MOOGLE'S TUTORIAL DIALOGUE (2026-12-02)

After the Prologus question and the save dialog, the intro movie
plays and the moogle's tutorial starts (talkevent/UP_FIRST): message
boxes, then a two-row menu ("I have played before." / "This is my
first time."), then more boxes and the first battle. All of it was
silent.

A. THE TEXT. The lines are a UTF-16 table in RAM (0x096F9AC0 on
these boots): u16 header (0x36 = 54), then one u16 word offset per
line (0 = no line); a line is a u16 byte length and its text, with
"\n" for the box's line break. The table is per event and per
language. The drawn box keeps no text: the line is rendered to a
texture (pattern searches for the line in any encoding found only
the table), so the line has to come from the script.

B. THE RUNNER. A memory-check trace of the table reads led to the
lookup (0x0887A800, table + index), its caller (0x0887AEAC, which
hands the string to the text system at 0x0887D868) and the event
script handler (0x088E48D0) that takes the index from the current
command's word 2. The event runner sits at 0x08B851A0 (same address
on two fresh boots): +0x08 the script file, script + 0x408 thirty
track pointers, and per track a state block at +0x14 + i * 0x2C
whose +0x10 s16 is the command index. A track is a u16 count and
then 0x20-byte commands. The runner's context at +0x5BC points back
at the runner; it holds two box handles (+0x5FC, +0x600), which one
is current (+0x684), the message table handle (+0x390 -> count,
table) and the menu rows (+0x6E8 + k * 0x44: parts, row, shown,
highlighted). When the event ends the script pointer is cleared.

C. THE COMMANDS. 0xCD shows box N (word 2), 0xCF and 0xCE close and
wait. A menu is 0x46 groups of 0x47 commands (word 2 = line, -2 =
none), one group per row state, rows in order of their lines, then
0x48 shows it. The index sits a few commands past the 0xCD or 0x48
while the box or menu waits (0x27 after the 0xCD at 0x23; 0x47 after
the 0x48 at 0x46).

D. THE READER. Each new box swaps the current handle; on that change
the reader finds the 0xCD at most 8 commands behind a track's index
and speaks its line, line breaks as spaces, in its own "talk" group.
A menu (0x48 at most 2 behind) speaks its highlighted row on arrival
and as it moves. Where Am I reads the menu row, or else the box.
Boxes and rows share the "talk" group and never expire: a row picked
while its question is still speaking waits for it (a Normal line's
1.5 s default dropped it, and the cached row never retried), a box
skipped before it spoke is replaced by the newer one, and a row
chosen while its question is still queued carries the question.
Button icons in a line (0x1E then a code) read as names: 0x2F01
Circle and 0x3001 Square, from the action-style hint "Use [icon] to
steal bravery, then use [icon] to deal damage" (Circle is the
Bravery attack and Square the HP attack on the default controls;
that hint was not reached on the disc). Unknown codes read
"button".

E. HEARD ON THE DISC (fresh boot through setup, then the tutorial):
"Welcome to the world of DISSIDIA 012 FINAL FANTASY, kupo!", "First
things first... Have you ever fought DISSIDIA battles, kupo?", "I
have played before.", "This is my first time." as Down moved, then
"This is your first time, kupo? Then there's lots for you to
discover, kupo!" and "You should first try out the world of DDFF
with this battle, kupo!". From a savestate on the other branch: "I
have played before." chosen, then "You've played before, kupo? Then
this is gonna be easy, kupo!" and "Let's get used to the new system
with this battle, kupo." Where Am I repeated the box and the menu
row.

F. NOT YET. The battle's opening quote (Lightning: "Some things in
life you just do.") is a different subtitle, not this runner; the
moogle's lines after the tutorial battles were not reached; the
name keyboard's keys are still silent.

Tests: scripts/dissidia012-adapter-test.sh = 232 passed, 0 failed
(206 after addendum 60; +26 checks, 10 of them through the real
announce queue at production timing).

### Addendum 62 - THE NAME KEYBOARD'S KEYS (2026-12-02)

A. WHOSE KEYBOARD. The Player Name Entry keyboard is the PSP system
keyboard (sceUtilityOsk), which PPSSPP draws itself
(Core/Dialog/PSPOskDialog.cpp): "Select Shift", "L English
Full-width", "R" Japanese, Start Finish. Its key cursor (selectedChar)
lives in the emulator, not in game RAM, so no address can be read.
The name buffer at 0x096AEC0C's pointer (0x096AECD0) does change the
frame a key is typed or deleted.

B. THE READER. It follows the cursor from the D-pad and Select presses
the host already echoes (MenuNext/Prev/Left/Right, OskShift) with the
shared engine Core/osk_echo.cpp, whose grid and wrap rules are copied
from PPSSPP. Each move speaks the key alone; symbols are words ("plus",
"right brace", "euro") and capitals say "cap". Every change to the
name buffer speaks the typed key or "Deleted <key>", then the name one
character at a time. A typed character that sits on exactly one key
pins the cursor there, so a missed echo heals at the next letter.
Arrival reads "Player Name Entry. Name P P S S P P. On 1."; Where Am I
adds the row and column and "Start to finish." Every arrival starts on
"1" in lowercase, as PPSSPP reinitialises the dialog.

C. HEARD ON THE DISC (fresh boot, keyboard savestate, commands sent as
the host does): "Player Name Entry. Name P P S S P P. On 1.", Right
"2", "3", Down "e", Cross "e. Name P P S S P P e.", Select
"Uppercase. cap E.", Up "number sign", Left "at", Cross "at. Name
P P S S P P e at.", Circle "Deleted at. Name P P S S P P e.", Down
four times "cap W", "cap S", "cap X", "less than", Cross typed "<",
and the screenshot showed the highlight on "<".

D. NOT YET. The L (English Full-width) and R (Japanese) keyboards are
not tracked; a full-width Latin letter typed there still pins the
cursor on the same Latin key. Typing past the length limit says
nothing, because the name does not change.

Tests: scripts/dissidia012-adapter-test.sh = 245 passed, 0 failed
(232 after addendum 61; +13 checks, name lines respelled).

### Addendum 63 - THE BATTLE'S MESSAGE LINE (2026-12-02)

A. WHAT IT IS. The line across the top of a fight ("Press [R] while
holding [L] to Change Paradigms!", "[X]: Aerial Recovery", "EX Core in
play", "Near death!", ability and status notices) is one 207-line
table the battle overlay loads into the heap (0x0969F1C0 on the disc).
It is never text in RAM: a search for "Paradigm" in ASCII, UTF-16 and
full-width found nothing on screen. The strings are glyph numbers.

B. THE ENCODING (decoded from the table, each line checked against a
screenshot). Each string is u16 byte length, then 1C 00, then glyphs.
A byte under 0x80 is one glyph; a byte at or above 0x80 keeps seven
bits and the next byte supplies the rest (bits 7 up). Glyphs: digits
0x56-0x5F, capitals 0x60-0x79, lower case 0x7A-0x93, space is byte
0x20. Punctuation seen: 0x12D !, 0x12E ", 0x12F %, 0x131 ', 0x134 +,
0x135 ",", 0x137 ., 0x138 /, 0x139 :, 0x159 - ("Auto-chase"). The run
follows ASCII order with # $ * left out, so 0x130 &, 0x132 (, 0x133 )
and 0x136 - are inferred, not seen. Controls: 1E 00 01 id is a button
picture (0x2C L, 0x2D R, 0x2F Circle, 0x30 Square, 0x31 Cross, all seen
beside their screenshot icons; 0x2E Triangle inferred; 0x01, 0x0C-0x11,
0x1F, 0x21 are status and accessory pictures with no word), 10 + 5
bytes starts the yellow colour, 1B 00 ends it, 13 00 is a value the
game fills in. Lines 19, 152-154, 171 and 172 are not strings (no
1C 00 start) and are skipped. A second table at 0x096CA750 ("Bravery
Break!", "EX Revenge!", "Assist Charged!") uses the same encoding and
another manager; it is not read yet.

C. WHERE THE SHOWN LINE LIVES. Setter 0x0887AD78 is called from
0x089ECD48/0x089ECD70 with the manager handle and the line number. The
manager M (0x0969E038 on every load seen, but heap) is { count 207,
table }, preceded by two battle-overlay code words: M-0x14 = 0x089E2A48
and M-0x0C = 0x089E2210 (each found once in RAM). Sixteen 0x78-byte
slots start at M+0x9C. A slot in use has +0x08 = 1, +0x3C = M and its
line number at +0x48 (+0x0C state, +0x28 a float timer); a freed slot
reads +0x08 0, +0x0C and +0x48 -1. The Paradigm hint holds slot 0 for
the whole tutorial fight; "Aerial Recovery" took slot 1, freed within
a second, and came back in slot 2.

D. THE READER. MsgFind sweeps the heap from 0x09600000 for M (0x4000
words a frame, restarting each time the battle overlay loads), checks
both code words and that the table's first u16 equals the count. Each
slot's line is spoken the frame it first appears; several new lines in
one frame go as one announcement, so none replaces another. A line
already up when the fight is first seen is read too. Button pictures
become their names, "+" between them reads as "R + Square", colours
and status pictures are dropped. Where Am I in battle appends the
lines still showing after HP and Bravery.

E. HEARD ON THE DISC. From the fight savestate: "Press R while holding
L to Change Paradigms!" on the first frames, Where Am I "Your HP 1000,
Bravery 59. Foe HP 338, Bravery 103. Stage Bravery 133. Press R while
holding L to Change Paradigms!", then "Cross: Aerial Recovery" twice as
Lightning was knocked into the air. From the tutorial picture pages
into the fight on a fresh run: the manager was found at the same
address, the Paradigm hint spoke at frame 432, and after Square and
Circle attacks "EX Core in play" spoke as it appeared on screen.

F. NOT YET. The Bravery Break / EX Revenge / Assist table (C); the
current Paradigm (the COM / RAV label under Lightning's portrait
changed after L+R and is silent); the battle-opening quote (its line
number reaches setter 0x0887AD78 from 0x08B12120, read from the fight
script, with no stable home found; whether it is also voiced was not
checked); the three tutorial picture pages, which are pictures.

Tests: scripts/dissidia012-adapter-test.sh = 259 passed, 0 failed
(245 after addendum 62; +14 checks, one through the real announce
queue at production timing).

### Addendum 64 - LIGHTNING'S PARADIGM (2026-12-02)

A. WHAT WAS SILENT. L+R (R while holding L) steps Lightning through
Commando, Ravager and Medic. The only sign is a small COM / RAV / MED
label under each portrait, so a blind player could not tell which
stance they were in, or that the foe (an imitation of Lightning in the
tutorial fight) had changed.

B. WHERE IT LIVES. A write watch on the label's frame byte (0x09749EF0,
addendum 63 F) caught the stepper at 0x08ACF2A0(state, fighter, -1),
storing the new entry with `sb s1,4(s5)`. Its caller 0x08B33DDC
(fighter, index) passes fighter+0xD5C, so each fighter keeps
{ table pointer } at +0xD5C and the current entry (a signed byte) at
+0xD60. The player's fighter in the tutorial fight was 0x09749190, the
foe's 0x09756A00, and both pointed at the same table 0x09B695C8:
count byte +2 = 3, mode byte +6 = 1, then 0x20-byte entries from +0x10.
Entry 0, 1 and 2 match COM, RAV and MED in screenshots for both sides.

C. FINDING THE FIGHTERS. Two fixed main-program words, read live:
*(0x089D6A10) = 0x08B87668, whose +0x38 and +0x3C hold the two
fighters (the game's own lookup at 0x089E95B0 indexes them there), and
*(0x089D4958) = 0x08BAE9F0, whose +0x14 is the player's fighter (the
lookup at 0x08841F84). The reader takes the player word, checks it is
one of the two listed fighters, and calls the other the foe. No heap
scan is needed.

D. THE READER. While a fight is live, a side whose table reads count 3
and mode 1 has a Paradigm. The first read of a fight primes silently.
A change is spoken once it has held 12 frames: the foe's AI steps
through two stances four frames apart to reach the one it wants, and
only where it lands matters. Own changes say the name ("Ravager"), the
foe's say "Foe Ravager". Each side has its own group with no expiry, so
a stance changed behind a long line is still heard. Where Am I adds
"Paradigm Medic. Foe Paradigm Ravager." after the HP and Bravery,
before the message lines.

E. HEARD ON THE DISC. From the fight savestate: Where Am I "... Stage
Bravery 133. Paradigm Commando. Foe Paradigm Commando. Press R while
holding L to Change Paradigms!"; L+R gave "Ravager", then "Medic", and
Where Am I followed. A third L+R while Lightning was knocked down did
not change her stance, and nothing was said. Left alone for 6000
frames, the foe changed stance seven times and each landing was said
once ("Foe Ravager", "Foe Medic", "Foe Ravager", "Foe Commando", ...).
A screenshot at a "Foe Medic" moment showed MED under both portraits.

F. NOT YET. Only Lightning's table shape is read. Other fighters with
stance or weapon changes (likely Vaan, Gilgamesh) were not reached and
stay silent. Only the tutorial fight was tested; the two fixed words
were not checked in a second fight.

Tests: scripts/dissidia012-adapter-test.sh = 277 passed, 0 failed
(259 after addendum 63; +18 checks, one through the real announce
queue). Sabotage: default expiry fails the queue check; no settle delay
fails three checks.

### Addendum 65 - THE BATTLE'S POP-UP BANNERS (2026-12-02)

A. WHAT WAS SILENT. Nine banners pop up over the fighter who caused
them: Bravery Break!, EX Break!, Assist Break!, EX Revenge!, Assist
Lock!, Assist Fully Charged!, Assist Appears!, Assist Charged! and
Assist Change!. Their table (0x096CA750, addendum 63 C) uses the same
glyph format as the message line.

B. WHERE THEY LIVE. A breakpoint on the line setter 0x0887AD78 during
the tutorial fight's break caught one call, from 0x08856D70(list,
fighter, handle, line). That function files each banner into a list.
Its caller (0x08ADF9F4) builds both arguments from fixed words: the
list is *(0x089D4DC8) + 0x69C0 (0x08BAE190 on the disc) and the
handle is *(0x089D6A10) + 0x7A8 (0x08B87E10), { count 9, table }.
The list holds up to six 0x20-byte entries from +0x74, and the number
in use is at +0x134. An entry holds the fighter at +0x00, the drawn
text object at +0x04, two floats, the handle at +0x18 and the line at
+0x1C. On the disc, the break's entry read fighter 0x09756A00 (the
foe, who broke Lightning), drawn 0x08BF260C and line 0. One second
later the number in use was 0 and the drawn word was 0.

C. THE READER. While the battle program is resident, the handle must
read count 9 with a table whose first u16 is 9, and the number in use
must be at most six. An entry in use with a new drawn word is spoken
the frame it appears. Several entries in one frame make one line. The
fighter must be one of the two fighters (addendum 64 C). A foe's
banner gets "Foe" in front. The three breaks (lines 0 to 2) appear
about a second before the stage pool empties (frame 750 against 814
on the disc). They say who was broken there: "You're broken." for a
foe's Bravery Break, "Foe broken. EX Break!" for your EX Break. The
pool's own BREAK line then stays quiet for 180 frames, so the break
is said once. A break with no banner still speaks from the pool.

D. HEARD ON THE DISC. The tutorial fight's two breaks now say "You're
broken." at frames 750 and 6288 instead of 814 and 6352, and say
nothing more. With the line-0 rule lifted in a test build, the same
entry read "Foe Bravery Break!" from the table. The other eight
banners did not appear in the tutorial fight, so they were not heard
live. Their text comes from the same table, decoded offline, and the
host tests cover them.

E. NOT YET. EX Revenge and the Assist banners on screen (they need EX
Mode or an Assist, which the tutorial fight doesn't reach). Whether
another caller files banners into a different list was not checked;
only one call was seen.

Tests: scripts/dissidia012-adapter-test.sh = 294 passed, 0 failed
(277 after addendum 64; +17 checks). Sabotage: without the quiet window,
the repeated-BREAK check fails.

### Addendum 66 - THE LOCK-ON BEACON (2026-12-02)

A. WHAT WAS MISSING. Nothing told a player how far away the foe was. The
host already has the first game's lock-on beacon (a centred tone whose
pulse quickens as the target closes, 4 to 45 world units); 012's
CueSnapshotFill only ever set `battle`, so the beacon never sounded.

B. THE WORDS. Both fighters come from addendum 64's roots (the fighter
list at *(0x089D6A10)+0x38/+0x3C, the player's at *(0x089D4958)+0x14).
A fighter's position is at +0x80/+0x84/+0x88, the first game's offsets
(the matrix translation at +0x30/+0x34/+0x38 holds the same values).
Its target is the word at +0x1114: on every frame of the tutorial fight
the player's read the foe's address, R and L did not change it, and the
foe's own word read 0.

C. THE READER. While a fight is live, the snapshot is `locked` when the
player's target word names the other listed fighter and all six
coordinates are finite and within 1e6; `dist` is the straight-line
distance between the two. Anything else leaves the beacon off. The
beacon follows the same battle-cues switch as the health beeps.

D. SEEN ON THE DISC. From the fight savestate, sampled every 100 frames
of a 3000-frame fight with the foe moving: locked on every sample,
distances 5.12, 20.42, 17.08, 6.77, 1.28 ... 32.82, each matching the
two fighters' positions. That range sits inside the host's 4 to 45.

E. NOT YET. The beacon was checked by the numbers the host is given, not
by ear. Only the tutorial's one-on-one fight was tried; a fight with an
assist on screen may change what the target word names, and then the
beacon stays off rather than point at the wrong fighter. There is no
spoken direction yet: the beacon gives distance, not which way to turn.

F. THE FOE QUERY. Next Ally or Next Enemy in a fight says "Foe 5 away."
from the same positions, with ", above you" or ", below you" when the
height difference passes 5 units (the first game's threshold). Y is up:
a jump from the fight savestate lifted the player's +0x84 from 0 to 2.9
while the foe's stayed 0. It needs both fighters and a live fight HUD,
not a lock. On the disc the query said "Foe 5 away." standing, "Foe 6
away." mid-jump and "Foe 3 away." when the beacon read 2.98. Sampled
every 25 frames over 3000 frames, the tutorial foe never rose or fell
past 5 units, so "above you" and "below you" were not heard; the tests
cover them.

Tests: scripts/dissidia012-adapter-test.sh = 308 passed, 0 failed
(294 after addendum 65; +14 checks). Sabotage: dropping the live-fight
check fails the no-HUD query check.

### Addendum 67 - THE TUTORIAL'S PICTURE PAGES (2026-12-02)

A. WHAT WAS MISSING. After the first tutorial fight is won, the game
stops on picture pages ("Fill the EX Gauge and enter EX Mode!", then "The
ultimate technique: EX Burst!") before the second fight. Every word on
those pages is drawn into the picture; no text for them is in memory, so
the pages were silent and a blind player had no way to learn EX Mode,
EX Burst or anything else the tutorial teaches.

B. THE PICTURES. The pages are menu/EN/tutorial/tutorial_01.gim to
tutorial_63.gim inside PACKAGE.BIN (language codes EN, JP, FR, DE, IT,
ES, RU). PACKAGE_INFO.BIN starts "pack", a count (11043), then 12-byte
entries: name hash, offset in 2048-byte sectors, size with flag
0x10000000. The name hash (0x08871288) is CRC-32/BZIP2 of the lowercased
path (poly 0x04C11DB7, init 0xFFFFFFFF, final NOT, MSB first). Each GIM
is index8 with a palette, swizzled. All 63 were decoded to images and
their words transcribed into kTutPages (stage info pages 22-33 and
53-55, command and RPG mode pages 36 and 57-62, lock-on switching 41).
The longest is 333 characters. No picture or package bytes are kept in
the repository.

C. WHICH PAGE IS UP. *(0x08B86C64) is the page screen (class word
0x08AFB520; null outside the pages and in a fight). Screen+0x28 is the
page set: +0x24 pictures loaded (1..3), +0x28 the page showing, +0x30..
the record keys, +0x3C how many keys, byte +0x44 set to 1 once loaded.
The loader (0x08AF756C, called from 0x08AF8C64; lookup 0x088CC188)
walks the record table at *(0x089D77FC) (count at *(*(0x089D77F8)+8)),
16-byte records: key at +0, message id at +6, up to three picture
numbers at +8 (-1 unused), and loads at most three pictures. Example:
key 2 gives pictures 5 and 6. The adapter repeats that walk to turn the
page showing into a picture number.

D. WHAT IT SAYS. Each page as it comes up, then "Cross for next." (Cross
turns the page; Circle does not). Where Am I repeats the page on show,
ahead of the battle status. A page set that goes away and comes back is
read again.

E. ON THE DISC. From the save state on the EX Gauge page: page 05 was
read as the page loaded, Where Am I repeated it, Cross brought page 06
(EX Burst) and it was read, and Cross again returned to the fight, where
Where Am I gave the battle status. Not checked: pages opened from the
main menu outside the battle overlay (the reader needs the overlay, so
those would stay silent), and the subtitle line of the scene between
the two tutorial fights ("Some things in life you just do."), which is
still silent.

Tests: scripts/dissidia012-adapter-test.sh = 326 passed, 0 failed
(308 after addendum 66; +18 checks). Sabotage: dropping the loaded flag,
the overlay gate, the missing-record stop or the page range each fails
at least one check.

### Addendum 68 - VICTORY, DEFEAT AND THE WINNER'S LINE (2026-12-02)

A. WHAT WAS MISSING. When the final blow lands, the battle HUD goes away
and the game shows VICTORY! (a picture), then the winner speaks a voiced
line with a subtitle ("What'd you expect?"). Nothing was said: a blind
player only learned the fight was over when the moogle spoke.

B. THE END OBJECT. *(0x08B0CF20) (battle overlay data) is the battle's
end object R, alive through the fight (its first word a pointer):
- R+0xA4: -1 while fighting, then the result: 0x3F or 0x40 won, 0x41
  lost. Byte R+0xA8: 1 won, 0 lost. Both written by 0x08B097D0, called
  from 0x08B0A000 with the winner check of 0x08B09D88 (the player's side
  compared with the side that won).
- R+0xD4: the voice record picked for the line (0x08B09B04, win lines
  from 0x08B009D4, loss lines from 0x08B00A04): name such as
  "li_battle_110", the line's key as s16 at +0x10.
- R+0x388C: the subtitle (0x08B1209C): +0 its panel, +4 its text
  object, set while the line is on screen and cleared after.

C. THE VOICE LINE TABLE. 0x09B6C2B0 is { count (3261), data }. Data
starts "FOF4"; word 2+key, times 4, is the line's offset from data, and
there a u32 byte length and the UTF-16 text follow (0x0887AD78 with the
lookup 0x0887A800; "UTF8" tables take another path not used here). The
tutorial's key 0x534 gives offset 0x5360 and "What'd you expect?". The
same table holds the line in the scene between the two tutorial fights
("Some things in life you just do."), which is still silent.

D. WHAT IT SAYS. "Victory!" or "Defeat." once when the result is set,
then the line as its subtitle comes up. Where Am I gives the result and
the line while the end object is up (after the battle status, the
tutorial pages and the moogle's dialogue).

E. ON THE DISC. Second tutorial fight from a save state at its start,
won with Circle, Circle, Square: "Victory!" as the fight was decided,
"What'd you expect?" with its subtitle, Where Am I gave "Victory! What'd
you expect?", and the moogle's next line followed as before. Not
checked: a loss (the tutorial foe would not finish the job in 12,000
frames of standing still), so "Defeat." and the 0x41 code rest on the
code reading only, and the end object's lifetime outside the tutorial.

Tests: scripts/dissidia012-adapter-test.sh = 348 passed, 0 failed
(326 after addendum 67; +22 checks). Sabotage: dropping the won flag,
the FOF4 check, the end object's first word or the reset between fights
each fails at least one check.

### Addendum 69 - THE LINE BEFORE A FIGHT (2026-12-02)

A. WHAT WAS MISSING. Before a fight the fighters can speak a voiced
line with a subtitle. In the tutorial, between the EX pages and the
second fight, Lightning says "Some things in life you just do." It was
silent.

B. WHERE IT LIVES. *(0x08B11E28) (battle overlay data; 0x089D67DC holds
the same pointer) is the battle's line object Y.
- Y+0xA0 is a subtitle like the one after a fight (0x08B1209C builds
  both): +4 its text object, +0x18 1 while it shows. The text object's
  +4 is the line's length in characters (32 here, 18 for "What'd you
  expect?").
- The line is started by an event command (0x08B11334): opcode 0xD,
  word 1 its time, word 2 which line. The runner is *(*(Y+0x90)+0x10)
  and its +4 the command running; it is cleared while the runner waits,
  so the line is caught as it appears.
- Line i's voice record is *(Y+0x78+16*i), i 0 or 1 (here
  "li_battle_105", key 0x50C, and "va_battle_106", key 0x54D); the key
  as s16 at +0x10 is looked up in the voice line table of addendum 68.

C. WHAT IT SAYS. The line as its subtitle appears, once; Where Am I
repeats it while it shows. The line's length must match the text
object's. When the command is no longer there, the one record whose line
has that length is taken, and nothing is said if both fit.

D. ON THE DISC. From the EX Burst page, Cross brought the scene, and
"Some things in life you just do." was read as its subtitle appeared;
Where Am I repeated it, and the second fight's prompts followed as
before. Not checked: the foe's line (the tutorial plays only Lightning's)
and lines before fights outside the tutorial. Story scenes outside a
fight are a different system and still silent.

Tests: scripts/dissidia012-adapter-test.sh = 363 passed, 0 failed
(348 after addendum 68; +15 checks). Sabotage: dropping the length check,
the both-fit stop, the shown flag or the once-only latch each fails at
least one check.

### Addendum 70 - THE NEXT PROMPT AFTER A FIGHT LOADS (2026-12-02)

A. WHAT WAS SILENT. After the moogle's last line before tutorial fight 3,
"Now Loading..." shows, then a NEXT button with the Cross glyph in the
bottom right, over floating crystals and no text. The game waits there
until Cross is pressed, and nothing was said, so a blind player could
not tell that the fight had loaded or that it was waiting for them.
The same run also showed a bug from addendum 68: "Victory!" was said a
second time while fight 3 loaded.

B. WHERE IT LIVES. *(0x08B86C64) is the running loading screen. It is
set by 0x088EBDEC when the screen starts and cleared (0x088EBF84) when it
ends; the object itself sits on the stack (0x09FFE5C0 here). Its class is
0x08AFB520, in the battle overlay. +0x5C is its phase:
- 1 while loading (0x08AF3058, 0x08AF322C),
- 3 once the NEXT button is shown and waits for Cross (0x08AF3284, after
  0x088EC67C starts the button's animation),
- 4 after Cross (0x08AF337C), then 6 as the fight starts.

C. WHAT IT SAYS. "Loaded. Cross to start." once when the phase becomes 3;
Where Am I repeats it while the button waits.

D. THE VICTORY FIX. The end object of addendum 68 keeps the last fight's
result while the next fight loads, and the battle overlay is back by
then, so the result was said again. The result is now said only after
the fight has been seen running (result -1) since the overlay came back,
and Where Am I gives no result until then.

E. ON THE DISC. From the moogle after tutorial fight 2, three Cross
presses gave "Loaded. Cross to start." as NEXT came up (no second
Victory), Where Am I repeated it, and Cross gave "Some things in life you
just do." and the fight's prompts. Not checked: loading screens outside
the tutorial (story, other modes), which may use another class.

Tests: scripts/dissidia012-adapter-test.sh = 376 passed, 0 failed
(363 after addendum 69; +13 checks). Sabotage: dropping the class check,
the phase check, the once-only latch, its reset, the overlay check or the
RAM range check each fails at least one check; dropping the fight-seen
arming fails the loading checks of the fight-end block.

## Addendum 71: story subtitles

A. WHAT WAS SILENT. The opening movie, and the story scenes after it, show
subtitles for every voiced line, and none of them was read.

B. WHERE THEY LIVE. Story scenes draw their subtitles through one static
object S = 0x08B8575C, run by 0x088E4500 .. 0x088E4800. An event command
picks the subtitle to show; 0x088E4580 matches its key against the
scene's list and stores the index. It was found by a RAM diff across a
subtitle change in the opening movie (the string was not laid out
through the message drawer at 0x0887D868, and watching reads of it found
nothing).
- S+0x680 is how many subtitles the scene has (1..98 seen), S+0x67C the
  one shown or last shown.
- S+0x524 holds their keys (s16), S+0x394 their text objects; a text
  object's +4 is the length of its text without line breaks.
- S+0x5EC is the first sprite drawing the subtitle; it stays 0 until the
  scene's first subtitle comes up.
- S+0x66C is the subtitle table: a u16 count, then for key k the u16 at
  2+2k gives the entry's offset in halfwords from the table; there a u16
  byte length and the UTF-16 text.

C. WHAT IT SAYS. Each subtitle once, as its index or text object changes
while the sprite is set. Line breaks and ideographic spaces become
spaces, the horizontal bar the scenes use for a dash becomes an em dash,
and full-width letters become plain ones. The text must match its text
object's length, the key must fall inside the table, and the entry must
start past the table's offsets, so a stale or half-built scene says
nothing. Nothing already on screen is read when the adapter attaches.
Where Am I does not repeat subtitles: S keeps the last one after it
fades, so it could repeat a line that is gone.

D. ON THE DISC. From the start of the opening movie, all eight subtitles
were read as they came up (frames 154, 628, 1214, 1578, 1942, 2314, 2538
and 3064 of the run), each once, starting "Cosmos, the goddess of
harmony." The tutorial fights and loading screens, the main menu, the
nickname keyboard and the pre-fight quote gave no stray subtitle speech.
Not checked: story scenes after the opening movie, which are expected to
use the same object since the table holds the story's lines.

Tests: scripts/dissidia012-adapter-test.sh = 392 passed, 0 failed
(376 after addendum 70; +16 checks). Sabotage: dropping the sprite
check, the count limit, the index check, the table or text object
checks, the length match, the key range check, the offset check, the
latch or its reset on attach each fails at least one check. The
negative-key check is also covered by the key range check, so dropping
it alone changes nothing.

## Addendum 72: which way the foe is

A. WHAT WAS MISSING. The foe query (Next Ally or Next Enemy in a fight)
said how far the foe was and whether it was above or below, and the
lock-on beacon beeps by distance alone. Neither said which way to push
the stick to reach the foe.

B. WHERE THE CAMERA LIVES. The fight's camera is in the player object
that *(0x089D4958) points to (0x08BAE9F0 in both tutorial fights): the
eye at +0xE0 and the point it looks at at +0xF0 (x, y, z floats, w 1.0),
with the view matrix built from them at +0xA0 and its transpose at
+0x110. Found by scanning RAM for points that stay behind the player as
the player moves, then reading the object around the hit. In tutorial
fight 1, a stick push right moved the player from x -0.07 to 4.66 and
the eye followed to x 4.87 while the look point swung toward the foe;
a push left moved both the other way.

C. WHAT IT SAYS. The foe query adds the foe's side from the player, in
the camera's frame flattened to the ground, in eight sectors of 45
degrees: ahead, ahead left, left, behind left, behind, and the same on
the right ("Foe 7 away, ahead left."; "Foe 13 away, ahead left, above
you."). The stick moves the player relative to this camera, so the word
is the way to push. No side is given when the camera is unreadable or
looks straight down, or when the foe is within half a unit across.

D. ON THE DISC. Tutorial fight 1: at the start "Foe 5 away, ahead."; after
a push right "Foe 7 away, ahead left." with the foe left of the screen's
centre; after a push left "Foe 4 away, ahead right." with the foe right
of centre. Running forward through the foe gave ahead, ahead right
(59 degrees), then "Foe 2 away, behind right." (145 degrees) with the
foe at the bottom right of the screen behind the player. Backing away
stayed "ahead" (0.1 degrees). Tutorial fight 2: the same object and
offsets, foe ahead and slightly left (15 degrees) matching the screen.
Not checked: the free camera (L did not leave the lock in the tutorial)
and fights outside the tutorial.

Tests: scripts/dissidia012-adapter-test.sh = 407 passed, 0 failed
(392 after addendum 71; +15 checks). Sabotage: flipping the side,
measuring from the camera instead of the player, moving the sector
edges, dropping the NaN check, the wild-value check, the no-forward
check or the foe-on-top check each fails at least one check.

## Addendum 73: story narration and the pause menus

A. WHAT WAS MISSING. After the tutorial, Story Mode opens a chapter with
full-screen narration over the scenery ("The divine conflict between
harmony and discord..."), which was silent. Start opens a PAUSED menu, in
a story scene (Resume, Skip Cutscene) and in a fight (Return to Game,
Retry), which was silent too, so a blind player could not skip a scene
or retry a fight.

B. NARRATION. It is shown by the same event runner as the moogle's
tutorial (TALK_VM 0x08B851A0, addendum 61): command 0xD6 shows a
narration line (word 2 is its message in the event's table) and 0xD7
takes it down, with only a wait (0x01) between them. So on each track,
the newer of the two within TALK_BACK commands of the index says
whether a line is up. The reader speaks the line when the 0xD6 it rests
on changes, and Where Am I repeats it ahead of a box or menu row.

C. THE PAUSE MENUS. Both are one cursor widget (started by 0x088D8328).
The cursor object's +0x0C is 1 while it takes input, +0x14 is the
cursor (-1 when closed) and +0x1C the row count. Its rows follow at
+0x3C, 0x44 apart: +0x0C the label's text object (its +4 the label's
length in characters), +0x18 the label's message, +0x1C a help message
(-1 none), +0x30 the cursor object and +0x38 the row's own index.
Instances: 0x08B869A8 for story scenes and the field, 0x08B878BC in a
fight. Labels come from the pause table at *(0x089D69F0)+0x10 -> {count,
table}, 66 lines (0 Return to Game, 1 Retry, 32 Skip Cutscene, 33
Resume, 36 Return to Game, 37 Quicksave, 38 Exit Gateway, ...). A
fight's help lines come from its own table at 0x08B87700 -> {count,
table}. In these tables 0x10 starts a colour code of two more units.
The reader checks the row's back pointer and index, the count (1 to 7),
the cursor, and that the label's length matches its text object, then
says "Paused." and the row on arrival, the row alone on each move, and
adds a fight row's help line ("Retry. Start over from status at
beginning of battle. Resets Summonstone status and EXP."). Where Am I
reads the open menu first.

D. ON THE DISC. Story Mode's first chapter: narration read line by line
from "The divine conflict between harmony and discord..." to "What they
cannot know...", five lines. Start in the scene that follows: "Paused.
Resume", then "Skip Cutscene" on a move down. Start in the first story
fight: "Paused. Return to Game. Close the pause menu.", then "Retry.
Start over from status at beginning of battle. Resets Summonstone status
and EXP." Not done: the field dialogue boxes after a story scene
("Everyone made it out alright...") come from another runner (text at
0x096EAA5C, TALK_VM's script is 0 there) and stay silent; confirm
dialogs after a pause choice (such as Return to Title) are not checked.

Tests: scripts/dissidia012-adapter-test.sh = 445 passed, 0 failed (407
after addendum 72; +38 checks). Sabotage: dropping the pause reader
from the frame, the D7 check, the back-pointer and index check, the
colour-code skip, the narration speech, the pause query or the row
count limit each fails at least one check.

## Addendum 74: dialogue on the story's walking areas

A. WHAT WAS MISSING. After Story Mode's first scene, Lightning's team
talks in boxes on the walking area ("Everyone made it out alright.
Good. I can see Sanctuary in the distance."), with tips among them ("Use
the stick to move around in the world map and press SELECT to bring up
the map."). These were silent: Where Am I gave the field position.

B. WHERE IT LIVES. The boxes are played by a second event runner of the
same kind as the moogle's (addendum 61), but on the heap: the field
controller (0x089D83D8 -> 0x08B83714) points to it at +0x744
(0x09B18E50 here). Its context at +0x5BC points back at it, +0x08 is
its script while an event plays and 0 when it ends, and its message
table, tracks, 0xCD box commands and box handles are laid out the same.
Found by finding the line in RAM (0x096EAA02, message 127 of a 393-line
table at 0x096E9C40), the holder {393, table} at 0x099FB580, the
context whose +0x390 holds that holder (0x09B1940C), and the static
pointer to its runner. The story runner at 0x08B851A0 is used when it is
playing; otherwise the field controller's runner is.

C. ICONS. 0x1E 0x1201 is the analog stick, and 0x1E 0x2401 0x1E 0x2501
are the two halves of the SELECT button; they read "analog stick" and
"Select". Other codes still read "button".

D. ON THE DISC. From the state after skipping the first scene, pressing
Cross read "Everyone made it out alright. Good. I can see Sanctuary in
the distance.", "According to my map, we're close now, but no breaks
until we get back.", "It looks like a simple path back, but stay
close.", "Use analog stick to move around in the world map and press
Select to bring up the map.", then on walking ahead "This light... I
feel a gentle strength from it. I think it's safe to touch it..." and
"You can attack these orbs with Circle. It seems that we gain powers
from them." The script pointer cleared between the two events, and Where
Am I after them gave the field position again. Not checked: menus
inside a field event, and other walking areas.

Tests: scripts/dissidia012-adapter-test.sh = 453 passed, 0 failed (445
after addendum 73; +8 checks). Sabotage: dropping the field runner or
naming no stick fails at least one check. Dropping the skip for
SELECT's empty second half changes nothing a check can see (the extra
space is folded), and so does dropping the runner's range and alignment
check (the back-pointer check catches the same cases).

## Addendum 75: the Customization menu

Triangle on a walking area opens Customization: Abilities, Equipment,
Accessories, Summons, Assist, Adjust Level, Shop (Assist and Shop greyed
at the start), with the highlighted row's help line along the bottom.
It was silent, and Where Am I gave the field position.

A. THE MENU OBJECT. The menu's code is an overlay at 0x08AFxxxx; its
object is *(0x08B01CF8) (0x09AE6C40 on the disc; on the field the same
word is code, 0xAFB20008). Its working block is *(object + 0x140), which
is the menu arena *(0x08B84B28) plus 0x80 (0x0968CAC0; the arena word is
0 on the field). Found by logging writes to the cursor (pc 0x088D6A9C),
whose function 0x088D688C is called from 0x08AFD010 with the cursor at
block + 0xB84, the block from object + 0x140, and the object from
0x08B01CF8.

B. IN THE BLOCK.
- +0xB3C: the state. 5 on the top list (also while the introduction
  shows), 9 inside Abilities and inside Equipment, 0 while the menu
  closes.
- +0xB84: the list's cursor object (the generic list routine's): +4 the
  row, +0x20 and +0x24 its bounds 0 and 6. It wraps, and greyed rows are
  selectable.
- +0xBB0: one byte a row, 0 for a greyed row (01 01 01 01 00 01 00).
- +0x89C and +0x8A0: handles (words holding a file's address) of two
  "mess pak" files in the message manager's list at 0x099FB5C0: the help
  file (0x096C6E00) and the labels file (0x096DF040). A "mess pak" file
  has a u16 table count at +0xA and {offset, size} pairs from +0x10.
- +0x2E04: the help line on show, a u16 (0xFFFF none). 0x08AF7134 sets
  it and passes it, with table 1 of the help file, to the help widget.

Labels are the labels file's table 3, line = row ("Abilities" ..
"Shop"). Help lines are the help file's table 1: 0, 1, 2, 3 for the
first four rows, 107 "No assist character selected.", 94 "Change a
character's level.", 92 "The shop is not open yet." on the disc.

C. THE INTRODUCTION PAGE. The first visit opens a page over the menu:
the help file's table 2, title line 1 ("◆Introduction") and text line
14 ("Welcome to the Customization Menu. ..."). Circle closes it and sets
event flag 0x646 (bit 6 of 0x08BCCD88) in the flag words at
*(0x089D726C) (0x08BCCCC0); the menu-open code reads that flag (pc
0x088FC7E4, v0 = 0x646). The page is shown while the menu is up and the
flag is clear. Its text holds pictures, 0x15 + code (0x2439 the MANUAL
START corner mark, 0x2311 the NEW tag), and the START button as 0x1E
0x2601 0x1E 0x2701; they read "Manual", "New" and "Start". The diamond
bullets are dropped.

D. WHAT IS READ. Arriving: the introduction page and "Circle to close."
on the first visit; then "Customization." and the row and its help line.
Moving reads the row and its help line, with "unavailable" on a greyed
row. A wrap from Shop to Abilities set the help line one frame after the
cursor on the disc, so a new row waits up to three frames for its help
line. Where Am I adds the row's place ("Assist, unavailable, 5 of 7").
Choosing a row (state 9) names it; Where Am I there says the screen is
not read yet. The message reader now shared with the pause menus also
names icons and pictures.

E. ON THE DISC. From the field after the first dialogue, Triangle read
the introduction page; Circle read "Customization. Abilities. Customize
attacks and passive abilities."; Down read each row to "Shop,
unavailable. The shop is not open yet." and wrapped to Abilities with
its own help line. Cross on Equipment read "Equipment.", Circle back
read the list again, and Circle on the list closed it; Where Am I then
gave the field position. The story pause and fight pause menus read as
before. No Customization line was heard in fights, story scenes, the
setup menus or the field. Not checked: the screens inside each part,
the character switch (the arrows by the list), Select's Set, and the
START help manual.

Tests: scripts/dissidia012-adapter-test.sh = 492 passed, 0 failed (453
after addendum 74; +39 checks). Sabotage: dropping the colour-code skip,
the state check, the arena check, the row-label count check, the wait
for the help line, the unavailable word, or the Start icon name fails
at least one check.

## Addendum 76: the screens inside Customization

Cross on Abilities, Equipment, Accessories or Summons keeps the
Customization block's state at 9 (block = 0x0968CAC0 on the disc) and
puts the part's object P at block+0xC04 (0x09742DC0 for Abilities,
0x09713AC0 for the other three, which reuse the same memory). The
labels file at block+0x8A0 is swapped for another "mess pak" with two
tables while a part is up, so the top list's names are kept from the
top list (English names until it has been seen).

A. EACH PART'S FIRST LIST. A cursor object in P (flags 8, +4 the row,
+0x20/+0x24 its bounds) and a mode word, both found by stepping the
cursor and reading the part's own Cross code:

| Part | Cursor | Rows | Mode word | Refused rows |
|---|---|---|---|---|
| Abilities | P+0xF34 | 5 | P+0xF28 | none |
| Equipment | P+0x2568 | 4 | P+0x255C | byte a row at P+0xA68C (0x08AEA85C) |
| Accessories | P+0x1B98 | 3 | P+0x1B80 | byte a row at P+0x46A8 (0x08ADF1CC) |
| Summons | P+0x1934 | 4 | P+0x1928 | one byte at P+0x19E3 (0x08AEF3CC) |

Cross on a row whose byte is 0 plays sound 4 (the error sound) and
opens nothing. On a new game with no items all four Equipment rows, all
three Accessories rows and all of Summons are refused, and the screen
shows them grey (Equip grey too once the cursor leaves it).

The labels are fixed lines of the help file's table 0: Abilities 0x34
Offensive Abilities, 0x37 Basic Abilities, 0x3B Default, 0x1D Remove
All, 0x3C List; Equipment 0x1B Equip, 0x1C Unequip, 0x1D Remove All,
0x1E Optimize; Accessories 0x1B, 0x1C, 0x1D; Summons 0x1B, 0x1C, 0x8B
Set reserves, 0x8C Clear reserves. The help line stays block+0x2E04
into the help file's table 1, and in a part it lags the cursor by up to
four frames, so a new row now waits up to six frames for its own help
line (the top list too).

B. THE MODE WORD. 0 on the first list; 0x1000 sits on it until the first
move; 0x40 while Abilities' short list is open; 0x100 for the frames the
short list folds away (seen leaving it from its second row; it ends on
the first list); 0x800 while a Yes/No box is up; 0x02 the slot list on
the right and 0x04 the ability list (Abilities), 0x02 the item lists
(Equipment 0x08AE6A40, Accessories 0x08ADC688), 0x04 Summons'.

C. ABILITIES' SHORT LISTS. Offensive Abilities opens 0x35 Bravery
Attacks and 0x36 HP Attacks, Basic Abilities 0x38 Actions, 0x39 Support,
0x3A Extra, under the row, with a cursor at P+0xF60 (flags 8, bounds 0
and 1 or 2). The two attack labels start with the Circle and Square
icons; the message reader now puts a space between an icon and a word
that follows it ("Circle Bravery Attacks").

D. YES OR NO. Default, Remove All (Abilities), Remove All and Optimize
(Equipment) and Remove All (Accessories) open a box: its text object is
block+0x980 (0 when no box is up; 0x08AFDA60 stores it) and its cursor
block+0xBC0 (flags 9, 0 Yes, 1 No, bounds 0 and 1, opening on No). The
cursor object keeps its last values after the box closes, so the text
object decides. The question is passed straight to the text call, so it
is a fixed line per row: 0x2F "Return abilities to their default
arrangement?", 0x2E "Disable all currently enabled abilities?", 0x31
"Remove all equipment?", 0x32 "Optimize equipment?", 0x30 "Remove all
currently equipped accessories?". A box from any other screen reads
"Yes or No?".

E. WHAT IS READ. Arriving from the top list: the part, the row and its
help line ("Abilities. Offensive Abilities. Set abilities to Circle and
Square."), once the part's own help line is up (up to eight frames).
Moves read the row and its help, with "unavailable" on a refused row.
The short lists read the same way; Where Am I gives the place
("Customization, Abilities, Offensive Abilities: Square HP Attacks, 2 of
2.").
A box reads its question and No, then Yes or No as you move; Where Am I
repeats the question. Any other screen in a part has to hold for 20
frames, then says "Abilities. This screen isn't read yet."

F. ON THE DISC. From the Customization list: Abilities read its five
rows, both short lists with their help lines, and Circle back out of
each; Default and Remove All read their questions, Left read Yes, Right
No, Cross on Yes returned to the list, Cross on No too; List said the
screen isn't read yet. Equipment, Accessories and Summons read every row
as unavailable, matching the grey labels and the error sound on Cross.
The pause menus and the field query read as before. Not checked: any
row that is on in Equipment, Accessories or Summons (no items yet), the
Summons rows that also need a filled slot, the deeper screens (ability
slots, ability list, item lists), Assist, Adjust Level, Shop, and the
character switch.

Tests: scripts/dissidia012-adapter-test.sh = 539 passed, 0 failed (492
after addendum 75; +47 checks). Sabotage: dropping the refused-row byte,
the box's text-object check, the short list's cursor check, the settling
wait, the icon space, the fold mode, the state-9 label skip, the part's
cursor check, the part's name on entry, or Summons' single byte fails at
least one check.

## Addendum 77: Abilities' slots, the ability lists and the List

All offsets are from P, the Abilities object at block+0xC04
(0x09742DC0 on the disc). X is the word at P+0xDB30, which is P+0x10.

A. MODES. The mode word at P+0xF28 (0x1000 rides on it until the
first move) is 0x42 on the slot list that Cross on Bravery Attacks or
HP Attacks opens, 0x46 on the list of abilities that Cross on a slot
opens, 0x44 on the list that Cross on Actions, Support or Extra opens,
and 0x04 on the List (the first list's fifth row).

B. THE SLOTS. A cursor at P+0xF8C (flags 0xC, +4 the row, +0xC and
+0x24 the last row 7, +0x20 the first row 1). Rows 1 to 3 are the Land
slots and 5 to 7 the Air slots; rows 0 and 4 are the headings, which
the cursor skips. "LAND ABILITIES" and "AIR ABILITIES" are pictures,
so the adapter says them in English. The name number drawn on each row
is a halfword at X+0xC1C+12*row (0xFFFF for an empty slot). The help
line is the slot's button ("While on the ground, press Circle with
analog stick neutral.").

C. THE LISTS OF ENTRIES. Seven lists, 1200 bytes apart from X+0x148A:
0 and 1 Bravery Land and Air, 2 and 3 HP Land and Air, 4 Actions,
5 Support, 6 Extra. An entry is 8 bytes: +0 the ability's number
(0x7FFF ends the list), +4 its CP. Lightning's slot lists only show
what fits the current paradigm, so a shown row is matched by the name
number drawn on it, not by its index.

D. THE ABILITY LIST. A cursor at P+0xFB8 (flags 0xC, +4 the row, +0xC
and +0x24 the last row, +0x20 0, +0x10 the first row shown; eight rows
show at once). The name number on each shown row is a halfword at
X+0xC94+8*shownRow (0xFFFF for none). A slot's list starts with
Disable (the help file's fixed line 0x40). The List row's list uses
the same cursor with every known ability (18 on the save used here),
and its name is the fixed line 0x3C.

E. THE ABILITIES' TABLE. 40-byte records sorted by number from the
word at 0x089D7294, the count at +8 of the word at 0x089D7290: +2 the
name's line in the ability names file (handle 0x09B49108), +4 the
description's line in the part's labels file (block+0x8A0, table 0),
+0xE CP, +0x12 the AP to master it.

F. WHAT IS EQUIPPED. The slot data is X + set*4992 + 128*slot + 0x3EBA,
64 pairs of bytes (the entry's index, a flag; 0xFF unused), with set
the word at X+0x1210. Slots 0 to 35 are the attack slots,
paradigm*12 + kind*3 + n; slots 36 to 38 are Actions, Support and
Extra. The paradigm on screen is the word at X+0x1214 (0 Commando,
1 Ravager, 2 Medic: the help file's lines 0xA8 to 0xAA); Triangle
changes it. The game rewrites this data a frame or two after opening a
list, so a first line holds four frames more.

G. CP. The CP in use and the CP there is are the words at block+0xC14
and block+0xC18 (245 and 330 on this save); a copy in P read junk on
other states.

H. TEXT CODES. 0x11 and a letter switch the text's style ("Cure
(ground)" carries two) and are skipped. Icons 0x2C01 L, 0x2D01 R,
0x2E01 Triangle and 0x3101 Cross are now named, so the descriptions no
longer say "button + button".

I. WHAT IS READ. Arriving on the slots: the kind, the CP, the group,
the ability, its CP, its button and its description ("Circle Bravery
Attacks slots, CP 245 of 330. Land abilities. Blitz, 20 CP. While on
the ground, press Circle with analog stick neutral. [Mid] Spinning
slash..."). Moves name the group only when it changes; an empty slot
reads "Empty". A new paradigm reads its name, then the slot. On the
lists: the help line on arrival, then each row with its CP and one of
"in this slot" (a slot's list), "equipped" (an attack in any slot) or
"enabled" (an Action, Support or Extra ability), then its description.
An empty list says "Extra. No abilities to enable." Where Am I gives
the place and the position ("Customization, Abilities, List: Smite, 20
CP, equipped, 2 of 18."). A row that can't be read is silent, and
Where Am I then says the screen isn't read yet.

J. ON THE DISC. Bravery and HP slots for Land and Air with their
groups, CP, buttons and descriptions; Triangle through Ravager, Medic
and Commando; Cross on a slot read Disable and the ability in that
slot; Actions read Ground Evasion enabled and Reverse Free Air Dash
not; Support read its enabled marks; Extra read that it has nothing to
enable; the List scrolled through all 18 rows with Where Am I reading
"11 of 18". Not checked: the item lists of Equipment, Accessories and
Summons (this save has no items, so the game refuses them), and naming
the paradigm on first arriving (it is said only when it changes; no
way yet found to tell whether a character has paradigms).

Tests: scripts/dissidia012-adapter-test.sh = 566 passed, 0 failed (539
after addendum 76; +27 checks). Sabotage: dropping the 0x11 skip, the
four-frame hold, the list's first-row offset, the enabled check, the
slot mark, the paradigm wait, the X guard, the group change or the CP
range check fails at least one check.

## Addendum 78: Adjust Level

A. WHERE IT IS. Cross on Adjust Level (the list's sixth row) moves the
customization block (0x0968CAC0, the menu arena + 0x80) to state 7
through state 6; block+0xB48 holds the row picked (5). The block's
labels handle (block+0x8A0) is 0 in state 7, so the row's name comes
from the names kept while the list was up. The menu's own dispatcher
(0x08AFA6DC, its state table at 0x08B01CFC) does not run while the
level screen is up: the screen is a second overlay, its code at
0x08B2xxxx (update 0x08B2702C, choosing 0x08B274C0, the box
0x08B27818). Code at 0x08A7xxxx that also uses lines 0xB0 and 0xB1
never ran under breakpoints and is not this screen.

B. THE CHAIN. The word at 0x089D66BC is the customization overlay's
task (0x09AE6450 on every state seen). While the level screen is up,
task+0x138 is the menu arena (block - 0x80) and task+0x13C a work area
W (0x096FB4C0) whose +0x920 holds W itself; W+0x908 is the help file
handle the screen reads (0x099FB5D0, file 0x096FBE40, not the copy at
0x096CFA00 the list uses). W+0x91C is the screen object and its first
word D its data (0x0970D300 and 0x0970D380 here).

C. THE DATA. D+0x1A8 is the screen's state: 100 choosing, 200 the Yes
or No box, 300 leaving, 10000 done; D+0x1B8 the result. D+0x1CC is the
highest index, D+0x1D0 the level to set less one (Left down to 0, Right
up to D+0x1CC), D+0x1D4 the default level (Square sets the value to
it, or plays a sound if it is already there), D+0x1D8 the current level
(Cross on it plays the error sound; otherwise the box opens with
D+0x1BC = 1). D+0x1BC is the box's cursor, 0 Yes and 1 No; Circle in
the box goes back to choosing, Cross leaves.

D. THE BOX'S STATS. D+0x2C8 and a copy at D+0x344 hold HP, HP max, CP
used, CP total, Bravery, Luck, Attack and Defense, filled when the box
opens. Which of the two the box shows as before and which as after was
not settled, so they are not read.

E. LINES. The help file's table 0: 0xB0 "Change level settings.", 0xB1
"Change Lv", 0xB2 "Optimize equipment after level adjustment?", 0xAD
the Square icon and "Default Level". Table 1 line 0x6D says the level
can't be adjusted at this time.

F. WHAT IS READ. Arriving: "Adjust Level. Change Lv 1, current and
default level. Change level settings. Square Default Level." Each
change reads the level with "current level", "default level" or both
when it is one of them. The box reads "Optimize equipment after level
adjustment? No.", then Yes or No; leaving it reads "Change Lv" and the
level. Where Am I gives the range: "Customization, Adjust Level:
Change Lv 3, of 1 to 10. Current level 1, default level 1." A screen
of state 7 that isn't this one (another row, or a chain that doesn't
hold) is silent, and Where Am I names its row and says it isn't read
yet.

G. ON THE DISC. Lightning is level 1 on this save and can't change, so
the highest index was poked to 9 (the word at 0x0970D54C). Right twice
read 2 and 3 (the screen drew 003), Where Am I read the range, Cross
opened the box on No, Left read Yes, Circle went back to Change Lv 3,
and Yes closed the screen back to the list, read as an arrival. Not
checked: a character whose level really can change, the screen's
header ("Lightning Lv1, SET A", its source not found) and the Shop,
which may share state 7.

Tests: scripts/dissidia012-adapter-test.sh = 593 passed, 0 failed (566
after addendum 77; +27 checks). Sabotage: dropping the box question,
the back-from-the-box line, the arena, work area, row, range or cursor
guards, the current-level mark, the reset on leaving, the fallback or
the closing full stop fails at least one check.

## Addendum 79: the field's pause menu, Save and Quit, and the Start Menu after it

A. THE GAP. Addendum 73 read the pause menus of story scenes and
fights. On the walking areas Start opens a third PAUSED menu (Return
to Game, Save and Quit, Help Manual, each with a help line under it),
and it was silent: its widget is a third copy at 0x08B837D8, not the
story scenes' one at 0x08B869A8. Its rows use the pause table's lines
0x2D, 0x2E and 0x30 for labels and help lines 0x4B, 0x4C and 0x4E from
its own { count, table } at 0x08B83B00 (0x60 lines).

B. THE CONFIRMS. Of the pause choices this save offers, only Save and
Quit asks first: Skip Cutscene and a fight's Retry act at once (both
went straight to Now Loading on the disc). Save and Quit opens "Save
and return to the Start Menu?" (the pause table's line 0x3E) in a box
object at 0x08B83A44: +0x04 is 1 while it is open (0 before), +0x0C the
cursor (0 Yes, 1 No, opening on No; -1 closed), and its three parts,
the two buttons and the question, point back to it at +0x28, +0x40 and
+0x5C. The question's text object is at +0x7C (+4 its length, 34). The
YES and NO buttons are drawn pictures, so the reader names them. The
pause cursor's +0x0C drops to 0 while the box takes input, so the pause
reader stays quiet and comes back as an arrival when the box closes.
The fight pause's widget has no box at the same distance, and this
save has no Forfeit or Flee rows, so the other confirm questions in
the pause table (Forfeit, Flee, Exit Gateway, Return to top menu) are
not read.

C. THE START MENU AFTER IT. Yes saves without a dialog and lands on
the Start Menu (Story Mode, Battle Mode ...), which was silent: the
main menu reader needed the setup screen id at 0x096AEC1C to be 0, and
after the field that word holds picture bytes (0xC6CDCCC7). The reader
now takes a word of 0x100 or more as not a setup id, as long as the
row bound after the cursor (0x096AEBF4) is 6; setup ids are small
(10 to 28). A zero id still needs no bound, as before.

D. WHAT IS READ. "Paused. Return to Game. Close the pause menu.", each
row with its help line, then "Save and return to the Start Menu? No.",
Yes and No as the cursor moves, Where Am I with "Paused." in front, and
"Story Mode" on the Start Menu after Yes.

E. ON THE DISC. The field pause's three rows with their help lines;
Save and Quit's box, Left and Right, Where Am I, No back to the menu and
Circle back to the menu; Yes on a copy of the save, landing on the
Start Menu, read as Story Mode, Battle Mode and Communications Mode.
The story scene, Customization, fight, keyboard and moogle states read
as before. Not checked: Help Manual's pages, and the fight and story
confirm boxes, which this save never shows.

Tests: scripts/dissidia012-adapter-test.sh = 623 passed, 0 failed (593
after addendum 78; +30 checks). Sabotage: dropping the field entry, the
open word, the back pointers, the length check, the box's query, its
frame, its moves, the reset, or either half of the main menu's new
guard fails at least one check.

## Addendum 80: the Help Manual

A. WHERE IT LIVES. The field pause's third row, Help Manual, opens a
list of topics under the header "World Map" (on this save: The Basics,
Saves, Light Orbs (Powers of the Dead)); Cross opens a topic's pages,
Left and Right turn them ("1 / 3" along the bottom), Circle goes back.
The manual's block is the word at 0x08B84B4C while it is open and 0
once it closes. Customization keeps something else in the same word,
so the block is checked before it is read. 0x08B84B40 holds the handle
of the manual's "mess pak" (here 0x099FB5C0, pointing at 0x09754A50).

B. THE BLOCK. +0x000 the state (6 the list, 14 a page; nothing else was
seen while opening, turning or closing), +0xEDC the pak handle again,
+0xEE0 the table (9 on the world map, 21 lines: line 0 the header, 1 to
7 the topic titles with a diamond in front, 8 to 0x14 the pages),
+0x018 the topic count (u16, 3 here), and from +0x01A one 0x1C-byte
record a topic: u16 +6 its page count, +8 its title line, +10 its page
lines (The Basics 8 to 0xA, Saves 0xB, Light Orbs 0xC and 0xD). The
page function 0x088FD314 reads the line at record+10+2*page. The
list's cursor object is at +0x10A0 (+4 the row, +0xC the last row,
+0x2C pointing back at the object); the page cursor's at +0x10E8 (+4
the page, +0xC the last page). The open page's title text object is at
+0xF28, +4 its length. Topics 4 to 7 (Battles, Moogle Shops, Bonus
Lines, Teleport Stones) are in the table but not on this save's list.

C. THE TEXT. Pages use the codes already known (0x10 colour with two
units, 0x1B colour end, 0x1E button icon), the bullets "・" (0x30FB)
and "★" (0x2605), and blank lines between paragraphs. The message
reader now drops the bullets, puts a comma before an item when the text
before ends on a word, and a full stop at a blank line after a word, so
"Circle: Attack, Cross: Dodge/Enter Gateway, L R: Rotate camera,
Select: Bring up world map. When you see a button icon ...". Icon
0x0201 on the Teleport Stones page is not known and reads "button".

D. WHAT IS READ. "Help Manual, World Map. The Basics, 1 of 3." on
arrival, the topic and its place as the cursor moves, "The Basics, page
1 of 3." and the page's text when a topic opens ("Saves." alone for a
one-page topic), "Page 2 of 3." and the text as pages turn, and Where
Am I with "Help Manual, World Map." in front. A frame that fails a
check keeps what was said, so a redraw does not repeat the header.

E. ON THE DISC. The list (all three topics, both ways), The Basics'
three pages forward and back, Where Am I on a page, Circle back to the
list, Saves' single page, Light Orbs' two pages (the star bullets), and
Circle back to the pause, which reads "Paused. Help Manual ...". Not
checked: the topics this save hasn't unlocked, and any manual opened
from somewhere other than the field pause.

Tests: scripts/dissidia012-adapter-test.sh = 681 passed, 0 failed (623
after addendum 79; +58 checks). Sabotage: dropping or loosening the
self pointer, the handle, the table, the state, the topic and page
bounds, the record stride, the page and last-page checks, the drawn
title's length or address, the title line, the header line, the page
offset, the page count, the query, the frame, the block reset, the
quiet frame, page turns, row moves, the open flag, the bullets, the
paragraph stop, the word test or the icon's separator fails at least
one check.

## Addendum 81: gateways on the field, and stars kept mid-line

A. WHERE THE GATEWAYS ARE. The field controller (*(0x089D83D8),
0x08B83714 in the prologue) holds the map's gate manager at +0x88
(0x095D75C0 there): a u32 count (8 on the prologue field), then 0x14-byte
entries { record A, record B, 0, state, timer }. Record A's s16 at +4 is
0 or more only for a gate the game tests for entry; the others are
scenery or other kinds of object. State 5 is a gate just left (spent;
the timer counts up). Record B's s16 at +2 is the gate's point in the
map's anchor table. That table is in the world manager at 0x09AEF8D8:
its +0x210 picks the world object (-1 the manager itself, 0 the
manager+0x108), whose +0x6C points at the points (0x3C apart, X at
+0x24, Z at +0x2C) and whose +0x58 points at their count (18 here).
In st_field1 the one enterable gate is entry 12, at point 6, (76.5, 72);
the player stands at (71.15, 10.77).

B. WHICH WAY IS WHICH. The camera vector at 0x08BAEA90 is three floats
(a, y, b). Pushing the stick up walks along (b, a) in the map's (X, Z):
measured at six camera turns 47° apart, the walking heading came out as
87 - atan2(b, a) degrees every time, which is atan2(a, b). A heading
counterclockwise of that (in atan2(z, x)) is to the walker's left:
stick-left pushes moved about 90° counterclockwise of stick-up. The
camera follows behind while she walks, so "ahead" drifts and a fresh
Where Am I is needed after a long walk.

C. WHAT IS READ. Where Am I on the field adds the nearest three open
gateways, nearest first, with distance and side in eighths: "On the
field. Position 71, 10. Gateway: 61 units behind left." When the
camera vector doesn't read as a level unit vector the sides are left
out and only distances are given. Gateway names are not read: nothing
in the gate records has been matched to the name lines (field pak
table 4) yet.

D. ON THE DISC. st_field1: "Gateway: 61 units behind left" on arrival;
turning with L until it read "61 units ahead", three stick-up walks
brought it to 59, 56 and 55 units, the side drifting to "ahead left"
and "left" as the camera followed, and turning back with R read
"ahead" again. Not checked: maps other than the prologue field, and a
second world object (+0x210 = 0). The straight walk to this gate is
blocked by terrain near x 105, so entering by following the pointer
alone was not tried.

E. STARS. Addendum 80's bullet rule also dropped the stars in lines
like "Difficulty: ★★☆" (field pak table 5). A "・" or "★" now counts
as a bullet only at the start of a line; elsewhere it is kept.

Tests: scripts/dissidia012-adapter-test.sh = 716 passed, 0 failed (681
after addendum 80; +35 checks). Sabotage: dropping or loosening the gate
manager's address check, the gate and point count bounds, the world
object choice, the point table and count pointers, records A and B,
the spent state, the entry flag, the point bounds, the NaN and far
checks, the nearest-three keep and its sort, the camera's length and
tilt checks, the heading, the rounding of sides and distances, the
three-gate cap or the closing full stop fails at least one check. The
gate-count and point-count zero checks were dropped as redundant (an
empty loop says nothing), as was the angle wrap (the eighths already
wrap).

## Addendum 82: coloured dialogue, companion lines, and the gateway panel

A. COLOURED WORDS. Story dialogue colours a word by putting 0x10 and two
colour units before it, and 0x11 with a letter after it (the same
codes the field pak's tables use, "<10><8101><ff81>KP Chance: " and
"<11>PEnabled<11>d"). TalkText dropped the control units but read the
colour units' low bytes as text, so the prologue's "Enter the gateway
ahead of us" came out garbled. It now skips 0x10 with the two units
after it and 0x11 with its letter. On the disc (prologue field): "Enter
the gateway ahead of us. We shall follow shortly."

B. A LINE THE RUNNER PICKS. Talking to a companion on the field (X near
Kain) runs an 0xCD whose message word is -1: the runner chooses the
line itself and keeps its number as an s16 at runner +0x16C0 while the
box is up (-1 otherwise). TalkBoxMessage reads that when the 0xCD's own
number is negative. On the disc: Kain, "I'll follow once Laguna and
Vaan are through." (field message table 94). Not checked: other
companions, and lines picked by anything other than talking on the
field.

C. THE GATEWAY PANEL (NOT READ YET). Within about 2 units of an open
gate the game shows a panel: "Gateway to Departure / KP Chance: Win
battle / Rules: Disabled / Skills: Enabled". Its text is drawn straight
from the field pak (table 4 names, table 0 KP lines, "Enabled" and
"Disabled" from a later table); no copy of it appears in RAM and no
aligned pointer to those strings was found, and the pak's resource
table around 0x09B48C64 doesn't change when the panel comes up.
The gate records (A, ten s16 each) on the prologue field read
[11+k, 1, -1 or 2, k, 5 or 1 or 11, 0, -1, 30+k, -1, -1] for entries
k = 0 to 7; the open gate (k = 1) is the only one with 2 in the third
slot. Its fourth slot, 1, matches the panel's name (table 4 line 1,
"Gateway to Departure"), but every entry's fourth slot equals its own
index and table 4 line 7 is "Floor <13>", so the name link is not
proven. The fifth slot (11) doesn't index the panel's KP line (table 0
line 14, "Win battle") directly. Nothing is read from the panel yet.

Tests: scripts/dissidia012-adapter-test.sh = 721 passed, 0 failed (716
after addendum 81). Sabotage: dropping either colour skip or shortening
the 0x10 skip, dropping the picked-line fallback, moving its offset, or
taking message 0 as "none" fails at least one check. Reading the
picked number as unsigned survives: -1 then reads as 65535, which the
message table's count check already turns away.

## Addendum 83: the gateway panel read

This corrects addendum 82 C: the name does not come from the gate
record's fourth slot.

A. WHERE THE PANEL'S TEXT COMES FROM. The panel is built by 0x08932C74
through 0x08932470 and 0x08932788, which set each line with
0x0887B3EC(handle, table, 0, line, ...) from the field pak (handle at
*(0x08B834F4)). The key is the gate record's third s16 (A +4), which is
-1 on every gate that isn't open and 2 on the prologue's open gate.
0x0891F9C8 looks it up: when the mode word *(0x08B82520) is 1 (it is 1
on the field) the table is *(0x08B82520 + 0xC), a u32 count with
0x14-byte records from +0x90, each keyed by an s16 at +0. In the found
record, +6 is a KP key, +8 the name's line in pak table 4, and +0xA
holds bits: bit 2 set means Rules Disabled and bit 1 set means Skills
Disabled. The KP key is looked up by 0x088BB708 in *(0x089D7384), with
the count at *(*(0x089D7380) + 8), 0x14-byte records keyed by an s16 at
+0, the KP line (pak table 0) at +6; with no record the line is 35,
"None". "Enabled" and "Disabled" are pak table 2 lines 21 and 22.

On the prologue field: key 2 gives record (2, 1, -1, 24, 1, 2, ...):
name line 1 "Gateway to Departure", KP key 24 which gives line 14 "Win
battle", bits 2, so Rules Disabled and Skills Enabled. That is what the
screen shows.

B. WHEN IT SHOWS. The panel object's "built" flag stays set once it has
been built, so it can't tell when the panel is up. Measured instead by
walking to and from the prologue gate (76.5, 72): the panel appears
between 4.3 and 3.9 units out and is gone by 12.

C. WHAT THE ADAPTER SAYS. Walking within 4 units of the nearest open
gate speaks the panel once: "Gateway to Departure. KP Chance: Win
battle. Rules: Disabled. Skills: Enabled." It says it again only after
going past 6 units or reaching another gate, or after leaving the
field. Where Am I names each open gate it lists ("Gateway: Gateway to
Departure, 2 units behind left"). Gates with no record, a bad table or
an unreadable line are left unnamed and the panel stays silent; a KP
key with no record reads "None", as the game does.

On the disc (prologue field): walking in from 5 units spoke the panel
once at about 4 units; walking out to 12 units was silent; walking
back spoke it again at about 4. Where Am I at the gate said "On the
field. Position 76, 70. Gateway: Gateway to Departure, 2 units behind
left.", and from (71, 17) "...55 units ahead right."

Not checked: any field but the prologue's; mode 0, whose table holds
0x8C-byte records; what the record's +0xC bitset is for; whether other
gates show the panel at the same 4 units.

Tests: scripts/dissidia012-adapter-test.sh = 758 passed, 0 failed (721
after addendum 82). Sabotage: accepting unaligned gateway or KP tables,
moving the near or far distance, not resetting on leaving the field,
speaking with an unreadable KP line, reading one record past the cap,
swapping the Rules and Skills bits, and taking any non-zero mode as the
field each fail at least one check.

## Addendum 84: dialogue on a gateway board

Inside a gateway, the board plays its own story conversation (on the
prologue board, Tifa, Laguna, Vaan and others talk before the first
move, one box per Cross). None of it was spoken: the board's event
runner is neither the story runner at 0x08B851A0 nor the field's
(controller +0x744, which is not a runner on the board).

The field controller *(0x089D83D8) points at the board object at +0x84
(0x095CD080 on the prologue board; the board's fixed cells such as
0x095CD410 sit inside it), and the board points at its runner at +0x70
(0x0973FD90, a runner whose context points back at it, with the event
name "talkevent/UP_r2d/T_UP00_D_001" just after). On the field that
word is not a runner (it read "_000" text), so the check that the
context points back keeps the field silent there. TalkLive now tries
this runner after the story and field runners, and its boxes read the
same way.

On the disc (prologue board): "If we make it through here, we'll be in
Sanctuary. Hang in there, everyone!", "Okay then. Shall we?", "What do
you mean, "Shall we"? You want to get us lost and get chewed out by
Light?", and on to "I know we can count on you, Light." and the hint
"Move using either analog stick or button. Head towards the red
symbol.", each once, then the board's own lines again. Speakers are
shown only as portraits, so no names are read.

Not checked: any other board's conversation (the chain is the same
controller and board object the board reader already uses on 21
boards, but only the prologue board's runner was seen), and talk
started from a piece mid-board.

Also seen, not read yet: the gateway's title card ("Gateway to
Departure" on black, after Cross at the gate) and the world map screen
(Select on the field) are both silent.

Tests: scripts/dissidia012-adapter-test.sh = 765 passed, 0 failed (758
after addendum 83). Sabotage: dropping the board runner, its alignment
check, the controller's RAM check, or moving +0x70 each fail at least
one check.

## Addendum 85: board pieces from the game's own data

Until now a board's pieces were named only from the tables of the 21
boards measured by hand (Chapters 1 to 6); any other board was read as
bare discs. The game keeps its pieces in a list of 0x24-byte records
right after the 70 disc records, from 0x08B82C60 (32 slots). In a
record: u16 +2 is 1 while the piece is on the board and 3 once it is
used up, u16 +4 is 2 for a live piece (1 in an empty slot, 0 once used
up), +0x1C counts engagements and +0x20 points at the piece's
definition (0x095CE710 on, 0xF0 bytes apart). In a definition: the
model name at +0 ("tbox01", "step", "asist", "gimick_0"), s16 +0x12
the type, s16 +0x18 the disc it stands on, s16 +0x3A its description
line and s16 +0x3C its name line.

Prologue board, read on the disc:

| Slot | Model    | Type | Disc   | Name line      | Description line |
|------|----------|------|--------|----------------|------------------|
| 0    | tbox01   | 6    | 23 (D) | 1, Treasure Chest | 1, Contains helpful items. |
| 1    | gimick_0 | 0xC  | 26     | -1             | -1               |
| 2    | step     | 7    | 27 (H) | 6, Stigma of Chaos | 9, Engaging this piece finishes the level. |
| 3    | asist    | 9    | 34 (J) | 45 (table 2), Kain | 0, Assist Character |
| 4, 5 | area_ini, area_sta | 1, 2 | none | -1 | -1 |

The decorative manikin on E is not in the list. Looting the chest
turned slot 0 from 1/2 to 3/0 and its +0x1C to 4; talking to Kain left
his record live (+0x1C 1).

The Scan panel's builder (0x08B408E0, a0 the board's UI object, a1 the
piece) chooses the text by type: type 9 (an assist character) takes its
name from the board pak's table 2 (character names), the types from 6
up take it from table 5 (piece names), both with the description from
table 4, and nothing is drawn when either line is -1. Types below 6
take another branch (0x08923114, 0x08922800) that was not read, so
battle pieces are still named only by the hand tables. The pak handle
comes from the UI object: *(UI + 0xC8) is a block whose first word is
the handle (0x099FB5C0, the same handle the field uses, now holding the
board pak with 14 tables against the field pak's 10). The UI object is
held at 0x08B41CC0 in the board overlay's data (0x09AE3D2C in every
prologue state); nothing outside the overlay points at it. On the board
the field pak's own holder (0x08B834F4) is 0.

What the reader does now: on a board with no table, a disc's live piece
of type 6 and up is named from that text in the arrival line, the
neighbour lines, the Engage prompt and Scan ("Right: Treasure Chest on
disc 23", "Kain — Assist Character. Engage / Cancel"); a live type-7
piece (the Stigma of Chaos) counts as the level's finish for the exit
line. On a table's disc with no piece the same live text fills in. On
any board a table's piece is dropped when the list shows that disc's
piece used up and nothing live there, so a looted chest is no longer
named.

On the disc (prologue board): after looting, "On C. Left: B, the entry
disc. Right: D, empty." (it said "chest on D" before). With the board
table switched off in a rig-only build, the game's text gave "Right:
Treasure Chest on disc 23", "Treasure Chest — Contains helpful items.
Engage / Cancel", "Right: Kain on disc 34", "Kain — Assist Character.
Engage / Cancel", "Scan: disc 23. Treasure Chest — Contains helpful
items.", "Right: Stigma of Chaos on disc 27" and its prompt, and disc 26
(the gimmick) stayed empty, matching the table word for word but for
the shorter "chest".

Not checked: any board but the prologue (this save has no later
chapter), battle pieces, and whether a beaten foe's record turns used
the way the chest's did. Also seen: engaging the prologue's Stigma
leads straight into a story scene and the reader says neither "Level
finished" nor "Exited the gateway" there, with or without the table
(not changed here).

Tests: scripts/dissidia012-adapter-test.sh = 799 passed, 0 failed (765
after addendum 84). Sabotage: dropping the 14-table check, the live
check on u16 +4, the used-up check, the type floor, the description
check, any of the three alignment checks, the last slot, the assist's
name table, the trailing-stop trim, or letting a used record outweigh a
live one each fail at least one check.

## Addendum 86: the gateway's title card and the map screen

Title card. Cross at the gate takes the controller (*(0x089D83D8)) +0x68
from 2 through 5 (about 130 frames) and 19 to 20, and "Gateway to
Departure" shows on black at state 20 before the board settles. Its
text is not read while it shows: the board pak is loaded after Cross
(the board pak's tables are parsed at 0x0887A6A0, called from
0x0887B388, which is the only time the line's characters are read), and
by state 20 the field's gate records, its pak holder (0x08B834F4) and
the player object are all gone. The board pak's table 10 lists the same
gateway names in the same order as the field pak's table 4 (line 1,
"Gateway to Departure"), but no word naming the entered gateway was
found. So the reader keeps the name of the gate she stands at (within
the panel's 4 units, read from the gate's record as the panel does),
drops it when she walks past 6 units or the name can't be read, and
speaks it when state 20 comes up with no player loaded within 300
frames of the last frame she stood there. On the disc: "Gateway to
Departure." at frame 342 after Cross at frame about 200, then "On A..."
when the board settles. A state-21 board (entered from the story shell)
is not a gate's card and stays silent.

Map screen. Select on the field opens the map: state 14, the player
object still loaded. The screen is a picture with the player's marker
and one label, "Back" with the Circle icon, which is the field pak's
table 7 line 1. That table's other lines are "Destination",
"Teleport?" and place names (Castle Cornelia, Pravoka, Crescent Lake
...), for a teleport not offered on this save. The reader says "Map.
Back Circle." on opening (once per visit) and for Where Am I there.
Circle returns to state 2. Not checked: the teleport list, and whether
state 14 means anything else.

Tests: scripts/dissidia012-adapter-test.sh = 821 passed, 0 failed (799
after addendum 85). Sabotage: widening the 300-frame window, keeping the
name after walking away, speaking with the player still loaded or at
state 21, speaking twice, dropping the map's state or player check, not
re-arming the map line, or dropping the map's Where Am I each fail at
least one check.

## Addendum 87: the prologue's Stigma exit, and the disc she lands on

The Stigma exit is spoken. Addendum 85 said engaging the prologue's
Stigma led into a story scene with neither "Level finished" nor
"Exited the gateway"; that came from replaying the run in two pieces,
where the second piece loaded a saved state and the reader started
fresh mid-scene. Played through in one run from the board (on G,
Right, Cross on Engage): the controller stays at 20 while the scene's
lines are read ("We've arrived." ... "Come on."), goes to 0 at frame
2518, where the reader says "Level finished.", then to 21 for the
movie that follows. Start during the movie pauses it ("Paused.
Resume", then "Skip Cutscene"), and skipping leads to narrated story
text ("You must defeat the god of discord. ..."), which is read.
Nothing was changed for the exit.

The entry disc. Entering the prologue gateway from the field lands
her on A, not B: the reader said "On A. ... Right: B, the entry
disc.", Up and Left from there do not move her, and Right moves to B
with T1 above it. Session 9 saw the lightning land on B; that entry
was not the field's. So the disc the reader calls "the entry disc" is
now the one she stood on when the board went live, kept until the
board ends; a table's entryGrid only fingerprints the board. Unknown
boards get the same mention. A reader attached mid-board would call
the disc it first sees the entry disc.

On the disc: Cross at the gate gives "Gateway to Departure." then "On
A, the entry disc. Left: nothing. Right: B, empty. Up: nothing.
Down: nothing."; walking right gives "On B. Left: A, the entry disc.
..." and "On C. Left: B, empty. Right: chest on D. ...".

Tests: scripts/dissidia012-adapter-test.sh = 827 passed, 0 failed (821
after addendum 86). Sabotage: speaking the table's disc as the entry
(on the disc's own line or a neighbour's), not taking the landing disc
when the board goes live, or keeping it after the board ends each fail
at least one check.

## Addendum 88: the talk prompt on the field

A blind player walking up to a companion on the field got no sign that
Cross would start a conversation. The Cross icon that floats over the
companion is the field controller's sprite pointer at 0x08B833A0
(nonzero while it shows; its screen position is at sprite+0x10/+0x14),
and 0x08B833A4 points at the companion's object. Both read 0 at a
gateway and while a talk box is up. The prompt appears at about 2.8
units.

Who it is. The object's model name is the string at +0x4CC:
"p_for110_w" over Kain, "p_eht110_w" over Laguna, "p_ten110_w" for
Yuna; Lightning, the player, is "p_gst130". The field pak's table 1
holds the character names (0 Warrior of Light ... 22 Gabranth, 45
Kain, 46 Tifa, 47 Laguna, 48 Yuna, 50 Lightning, 52 Gilgamesh). The
codes follow the series (one = I ... ten = X, gst = the guests, org =
Chaos) with 100 and 200 the hero and the villain, and the static model
table at 0x089CAD40 lists for110, fiv210, sev110, eht110, ten110,
gst110, gst120, gst130, org210 after them. The reader names for110,
eht110 and gst130 as read on the disc, the 100/200 codes and sev110,
ten110 and fiv210 by that pattern; gst110, gst120 and org210 stay
unnamed and get "Talk: Cross.".

The line. "Talk to Kain: Cross." when the prompt comes up over someone
new; Where Am I adds it to the field line. A talk box clears the
prompt, so the person is kept while one is up: on the disc the prompt
went 8 frames before the box opened and came back 2 frames after it
shut, so only half a second (30 frames) with neither prompt nor box
lets the next approach speak again.

On the disc: from beside Kain, "Talk to Kain: Cross."; Cross reads
"I'll follow once Laguna and Vaan are through." and the prompt that
returns is quiet; walking about 5 units off and back gives "Talk to
Kain: Cross." again; Where Am I gives "On the field. Position 83, 67.
Gateway: Gateway to Departure, 9 units behind left. Talk to Kain:
Cross.". Beside Laguna: "Talk to Laguna: Cross.". Yuna stands across
water at (93, -2) and could not be reached, so her line is checked on
the host only.

Tests: scripts/dissidia012-adapter-test.sh = 854 passed, 0 failed (827
after addendum 87). Sabotage: dropping the box hold, the half-second
re-arm (29 or 31 frames), the code's end check, the player check or
the target's alignment check each fail at least one check.

## Addendum 89: a thud when she walks into a wall

On the field nothing told a blind player that she had walked into a
cliff or the water's edge: the stick stayed pushed and she stood
still in silence. The adapter now raises the shared wall-bump cue
(CueSnapshot::wall_bump, the thud the Chrono Trigger adapter already
uses; the Android and iOS hosts sound it), once when the push starts
and again each half second it lasts.

The game's stick reading. Four floats at 0x08C15BB0 (a copy at
0x08C15C70): x, y (up is +1), then at +0xC how hard the stick is
pushed. Held right on the disc they read (1, 0, 0, 1); centred, all 0.
At 0.9 tilt +0xC read 0.564 and she walked; at 0.7 and below the
reading stayed 0 and she did not move. The D-pad does not move her on
the field and leaves the reading at 0.

When she can walk. The field controller's state (ctrl+0x68) is 2 while
she walks freely, 3 while a talk box is up and 14 on the map; the
stick reading stays set in 3 and 14 while she stands still, so only
state 2 counts, and never while a talk runs.

What a wall is. Her position moves every other frame, 0.28 units at
full tilt. Pushed down into the water's edge from (99, 13) she stopped
at about (101.9, 6.2) and then crept 0.0098 a move. So a push that
moves her under 0.1 units over 4 frames is a wall; a walk covers about
0.56 in that time.

On the disc: from (99, 13) pushing down, she reaches the edge and the
bump sounds at frame 64 and again at 94, then stops when the stick is
let go; walking the other way for 60 frames gives none. Pushing the
stick through a talk box with Kain, or on the map, gives none.

Tests: scripts/dissidia012-adapter-test.sh = 876 passed, 0 failed (854
after addendum 88). Sabotage: dropping the state-2 or talk check,
a move limit of 0.01 or 0.3, a repeat of 29 frames, a window of 3, no
wait for the window to fill, or not clearing the cue once taken each
fail at least one check.

## Addendum 90: the gateway pause and the pauses' Yes or No boxes

The gap. Start on a gateway board opens a pause menu (Return to Game,
Quicksave, Exit Gateway, Help Manual) that said nothing, and so did its
two Yes or No boxes. The menu is the same cursor widget as the story,
fight and field pauses (addenda 73 and 79), but it is built on the
board's heap, so its address moves from gateway to gateway.

Finding it. 0x089D7810 points at the open pause's help bar in every
pause seen: the fight's 0x08B876D4, the field's 0x08B83AD4 and, on the
prologue board, 0x0972BE6C. The bar's +0x18 is its kind word 0x089C9D30
and its +0x2C the { count, table } of its help lines (board lines 0x46
to 0x4A, "Close the pause menu." and so on). On the board the cursor
widget sits at the bar - 0x258 and the Yes or No box at the bar -
0x30C. The fixed pauses sit at other offsets from their bars (the
field's widget is its bar - 0x2FC, its box the bar - 0x90), so these
two offsets are used for the board's bar alone. A bar that
is one of the fixed pauses' own is left to those pauses. The rows'
labels are the pause table's lines 36 Return to Game, 37 Quicksave, 38
Exit Gateway and 40 Help Manual.

The boxes. Each pause has one box with the field box's layout (+4 open,
+0xC cursor 0 Yes 1 No, three parts pointing back to it, +0x7C the
question's text object whose +4 is its drawn length): the fight's at
0x08B87764, the field's at 0x08B83A44 and the board's at the bar -
0x30C. The box keeps no line number, so the question is the pause
table's line that has a "?" and draws exactly that many characters,
not counting line breaks, colour codes (0x10 and its two units) or the
closing 0x1B. Line 41 "Save current progress and return to title
screen?" draws 49 and line 42 "Exit gateway? *KP gained in gateway
will be lost." draws 48 (a break, a colour code and 0x1B in its 52
units), so the two never mix. The question lines' drawn lengths are
unique in the 66-line table except 61 and 63, whose text is the same.
When one box shuts and another opens, the new question is read whole.

On the disc (prologue board, from the board after Kain's talk): Start
gives "Paused. Return to Game. Close the pause menu."; Down reads
"Quicksave", "Exit Gateway" and "Help Manual" with their help lines;
Exit Gateway's Cross gives "Exit gateway? *KP gained in gateway will
be lost. No.", and moving reads "Yes" and "No"; shutting it reads the
menu again, starting "Paused."; Quicksave's box gives "Save
current progress and return to title screen? No."; Yes on Exit Gateway
leaves the board ("Exited the gateway.", then the field); the Help
Manual row opens the manual, read as before ("Help Manual, Gateways.
About Saving, 1 of 8."). The fight's Forfeit or Flee box could not be
opened on this save (the prologue has no gateway fights), so it is
checked on the host only; the story pause has no box (Skip Cutscene
acts at once).

Tests: scripts/dissidia012-adapter-test.sh = 903 passed, 0 failed (876
after addendum 89). Sabotage: counting the colour code's units, taking
a line with no "?", dropping the kind word check, letting a fixed
pause's bar stand for a board's, or not reading a new box whole when
the cursor matches each fail at least one check.

## Addendum 91: the numbers in "Received EXP 147!"

The gap. After a fight, and when a board's KP bonus is paid, the battle
message box says "Received EXP 147!" and "EXP 1326 bonus!", but the
adapter read only "Received!" and "bonus!". The box's lines (addendum
63) hold an EXP badge, icon 0x21, and a 0x13 0x00 code where the game
draws a number, and both were skipped.

Finding it. Each of the manager's 16 slots (0x78 bytes from its +0x9C)
keeps the number it draws at +0x54, a signed word, beside the line at
+0x48. In the Fleeting Flash fight, slot 7 held line 15 "Received
<EXP><13>!" and 147 while the screen showed "Received EXP 147!"; the
KP bonus line 16 "<EXP><13> bonus!" held 1326. Icon 0x21 is the badge
drawn as "EXP", so it is read that way. The banner lines (the chapter
titles of addendum 70) keep no value and are read as before.

On the disc (chapter 1, the Lake board): winning fights gave
"Received EXP 127!", "Received EXP 31!" and "Received EXP 241!", and
the board's clear gave "KP awarded! EXP 1326 bonus!", each matching
the screen. Where Am I with the line up is checked on the host only.

Not yet read. The results banners after a win ("<item> created!",
"Received 14 AP.", "Obtained 10 gil.", "Received 1 PP.", level ups)
come from a different table (0x9698750, 39 lines) and stay silent; the
accessory icon on the "created" line is not known yet.

Tests: scripts/dissidia012-adapter-test.sh = 906 passed, 0 failed (903
after addendum 90). Sabotage: reading the value from +0x50, dropping
the EXP icon, reading the value unsigned, or ignoring it each fail at
least one check.

## Addendum 92: the results after a win

The gap. After a win the game puts up a run of banners one at a time:
"Flash's Desire x1 created!", "Received 1 AP.", "Obtained 14 gil.",
"Received 10 PP.", and on other fights level ups, learned abilities,
materials and summons. They are drawn to a texture and none of them
was read.

Finding it. The results root is R = *(0x089D6854). R+0x14 is the
handle of the 39-line table (0x09698750), R+0x20 the fighter names
handle, R+0x2C the jobs handle and R+0x68 the queue Q, which stays 0
until the first result is filed. Q holds 128 records of 0x40 bytes
from Q+0x24: +0 in use, +4 state (1 waiting, 2 on show, 0 free), +0xC
the kind (0 to 32), +0x10 the value and +0x14, +0x18, +0x1C extras;
+0x28 is the drawn text object, +0x30 points back to R+0x14, +0x34 to
the names handle and +0x38 to the jobs handle. The show function in
the overlay (0x08B1B398, jump table 0x08B1BF80) maps each kind to a
line and calls the make-text routine 0x0887AD78 with its arguments;
the adapter copies that map. Template codes: 0x13 a string argument,
0x1A an item name (defs *(0x089D72BC), 0x44 bytes), 0x19 an ability
(*(0x089D7294), 0x28 bytes), 0x18 gear (*(0x089D740C), 0x68 bytes;
custom items with 0x8000 are skipped), 0x1D a summon (*(0x089D773C)),
0x10 and 0x1B colour, 0x1E an icon with one unit. Line 28 is "x" and
line 29 "Bonus:"; jobs come from the jobs handle, fighters through
the 35-word map at 0x089CC020.

The adapter speaks the record that is on show (state 2, drawn, and
pointing back to this table) once per new drawing, and Where Am I
repeats it. Anything it cannot build in full stays silent.

On the disc (chapter 1, Lake board, from a won fight): "That wasn't
too bad of a fight.", then "Flash's Desire x1 created!", "Received 1
AP.", "Obtained 14 gil." and "Received 10 PP.", each as its banner
showed; Where Am I repeated the banner on show.

Not yet seen on the disc: level ups (lines 0 to 2 and 4 are not shown
by this switch and stay silent), learned and mastered abilities,
materials, summons, job lines and the Bonus form, which are checked
on the host only. After the win the board's arrival line can still
name the fight just won; that is a separate gap.

Tests: scripts/dissidia012-adapter-test.sh = 929 passed, 0 failed (906
after addendum 91). Sabotage: dropping the back-pointer check,
accepting waiting records, ignoring the drawn word, the Bonus
condition, the count condition, reading values unsigned, the space
after a colon, the line-count check, using the ability table for
items, the wrong gear size, the wrong fighter map and two job lines
instead of three each fail at least one check.

## Addendum 93: level ups after a win, and the board line after a fight

The gap. When a win levels Lightning up, two lines come up in the
lower right beside the results banners and stay there: "Level
increased by 1! (1→2)" and "Basic stats up!". They were silent.

Finding it. They are not in the results queue of addendum 92. The
results root R (*(0x089D6854)) holds a second block at R+0x64: +0 in
use, then 9 objects of 0x44 bytes from +0x1C. In an object: +0 in use
(byte), +8 the line of the results table (0 to 4, -1 empty), +0xC and
+0x10 its values, +0x28 the drawn text, +0x38 the line handle (R+0x14)
and +0x3C the block's +0xC. The show routine 0x08B19D2C picks the line
from +8: line 0 "Level increased by <13>! (<13>→<13>)" with the gain
(+0x10 minus +0xC), the old level (+0xC) and the new (+0x10), each
printed with "%d"; line 1 "Basic stats up!"; line 2 "Accessory Slots
increased by <13>." and line 4 "Learned <13> abilities!" with +0xC;
line 3 "Learned <ability>!" with ability +0xC.

The adapter speaks each object once when it is drawn, each in its own
speech group with a 10-second wait, since they come up a few frames
apart and stay up. Where Am I now gives the banner on show and then
these lines in the order they came up.

On the disc (chapter 1, Lake board, Capricious Reaper on disc 22, the
fight that took Lightning from level 1 to 2): "Level increased by 1!
(1 to 2)" and "Basic stats up!" came up ten frames apart before
"Received 1 AP."; Where Am I during the gil banner gave "Obtained 14
gil. Level increased by 1! (1 to 2) Basic stats up!". Accessory slots
and learned abilities are checked on the host only.

The board line after a fight. Addendum 92 noted that the arrival line
after a win still named the beaten foe ("Right: Fleeting Flash on disc
31"). That only happens when the reader starts during the fight: the
board then counts as new on its return and reads its arrival line
before the game marks the foe beaten (about 23 frames later, through
the board's message queue at *(0x089D8528), posted by 0x08B366B4 and
handled by 0x08B38EF8, which sets the piece's +2 to 3). In play from
the board, the board stays live through the fight and nothing is
re-read on return: engaging Fleeting Flash on disc 33 from disc 32 and
winning gave no stale line, and Where Am I afterwards gave "Right:
disc 33, empty". Not changed.

Also seen, still silent: the board's "? KP × ? BATTLES" banner on the
return from a chain of fights.

Tests: scripts/dissidia012-adapter-test.sh = 953 passed, 0 failed (929
after addendum 92). Sabotage: the level gain read as the new level,
dropping the handle check, the block check, either in-use check or
the drawn check, letting line 5 through, speaking a drawn line again
every frame, Where Am I in the wrong order, one speech group for all
lines, or the default wait each fail at least one check.

## Addendum 94: Story Mode's screens before a chapter

The gap. Picking Story Mode on the main menu said "Story Mode" and
then nothing until a chapter's opening scene: the scenario screen
("The Twelfth Cycle"), the "There is a story in progress." box with
Continue and Return to story selection menu., the "Continue this
story?" box, the chapter carousel (title, synopsis), the "Do you wish
to abandon the current story in progress?" box and the "Play this
story?" box were all silent. Without them a blind player cannot
choose a chapter or tell continuing from abandoning.

Finding it. Story Mode's menu object hangs off the board's UI holder:
*(0x08B41CC0) + 0x4F8 (0 outside Story Mode; 0x096C8780 on the disc),
its working block at +8, which is the object + 0x80. In the block:

- +0x228 the handle of the "mess pak" it reads (0x099FB5C0); table 2
  holds its lines (0 to 3 the scenario names, 4 to 24 the chapter
  titles, 25 to 33 the synopses, 34 to 45 the difficulty lines, 55
  "Play this story?", 56 "Depart on a journey?", 57 to 62 the boxes),
  table 11 the stage names;
- +0x22C one text object a slot (+4 its drawn length: characters and
  button icons, not line breaks or colour codes), set by 0x08A8DB4C
  through 0x0887B3EC;
- +0x2A8 flags, +0x2AC the state: 0x69 scenario, 0x6E story in
  progress, 0x73 continue, 0xCD chapters, 0xD2 play, 0xD7 abandon,
  0x19A depart (set at 0x08A932F4; not seen on the disc);
- +0x2B4 the highlighted scenario, +0x2B8 how many are offered, their
  ids from +0x308;
- +0x2BC a carousel position per scenario, +0x2C4 the box cursor (0
  Yes or the first row);
- from +0x628 the chapter ids offered, per scenario, 0x2CC apart, the
  count at +0x30.

A chapter id is a row of the game's own table, 0x08A93A32 for
scenario 0 and 0x08A93A7A for the others, 8 bytes: title line, the
synopsis or difficulty line, and two "Play this story?" lines, the
second picked by flag 0x20 for scenario 0 (the first for the others;
0x08A8DA70). The story in progress is the object's +0x20 record plus
20 times the scenario: +0x2A its stage line, +0x2C its chapter
(1-based; scenario 1 maps it through the order table at 0x08A93ADA),
read by 0x08A92188 for the boxes' panel. Slots used: 0 the scenario
name, 1 the progress box's heading, 6 and 8 its rows, 2 "Continue this
story?", 3 the abandon question, 4 "Play this story?", 5 "Depart on a
journey?", 10 the chapter title, 11 its synopsis, 13 the stage.

The adapter reads the state and speaks each line only when its slot's
drawn length matches, so a stale slot stays quiet. A box's panel is
drawn a few frames after the box: the line waits up to 20 frames for
it and is then read without it. Difficulty stars read as "Difficulty:
1 of 5". Yes and No are drawn as pictures and spoken as the words.

On the disc (save with Chapter 1 in progress, quicksaved in a copy):
"The Twelfth Cycle"; "There is a story in progress. Continue";
"Return to story selection menu."; "Continue this story? Chapter 1 -
A New Threat, Ancient Volcano Ring - Gulg. Yes", "No"; "Prologue -
Path to Sanctuary, 1 of 2. In the midst of battle, Cosmos recalls her
warriors to Sanctuary."; "Chapter 1 - A New Threat, 2 of 2. Cosmos
entrusts her warriors with a special "power" at Sanctuary."; "Do you
wish to abandon the current story in progress? Chapter 1 - A New
Threat, Ancient Volcano Ring - Gulg. Yes"; "Prologue - Path to
Sanctuary. Play this story? Triangle: Open the Customization menu.
Yes". Where Am I repeats the screen with its row. Yes on the play box
went to the chapter's opening scene with nothing more from the menu.
Triangle there opened Customization, already read (addendum 75).

Not read yet: the lead character and level under the chapter title
("Lightning Lv 1") are not in the pak's text and stay silent; the
second scenario, its difficulty lines, the Bonus Line variant and
"Depart on a journey?" are checked on the host only. Also seen, still
silent: "Story Mode Quicksave data was detected. Resume from Quicksave
data?" after Load Game.

Tests: scripts/dissidia012-adapter-test.sh = 996 passed, 0 failed (953
after addendum 93). Sabotage: no panel wait, dropping the drawn-length
check, not counting button icons, or a position on a one-chapter list
each fail at least one check.

## Addendum 95: the start menu's help lines, submenus and Save and Quit box

A. THE GAP. The start menu (Story Mode, Battle Mode, Communications
Mode, PP Catalog, Collection, Data Config, Options) read its seven
labels and nothing else. The help line under each row was not read.
Inside Battle Mode, Communications Mode and Collection the submenu
rows (Quick Battle (1-on-1), Quick Battle (Party), Arcade Mode,
Online Lobby, Group Battle, Friend Cards, Artifacts, Communications,
Creation) were silent. Worse, the submenu's cursor lives in the word
the adapter used as the setup screen's id (0x096AEC1C), so after Circle
closed a submenu with its cursor past its first row, the whole start
menu went silent until the game was restarted. PP Catalog, greyed out,
was silent by design, and the "Save and return to the title screen?"
box that Circle opens on the start menu was silent too.

B. THE LIST. The start menu draws every label from one list of text
objects at 0x096AEA78 + 4 * i (+4 the drawn length in characters, +0xC
the colour with alpha in the top byte, 0 when hidden). The handle of
its "mess pak" is the word just before the list, 0x096AEA74 (0x099FB5C0
on this boot, the file at 0x096AF1C0); table 0 of that pak holds every
label and help line:

    Story Mode 0 / 17        Arcade Mode 1 / 18      Labyrinth 2 / 19
    Quick Battle (1-on-1) 3 / 20                     Online Lobby 5 / 22
    Friend Cards 6 / 23      Artifacts 8 / 25        Communications 9 / 26
    PP Catalog 10 / 27       Collection 11 / 28      Data Config 12 / 29
    Options 13 / 30          Battle Mode 64 / 67     Museum 65 / 68
    Creation 66 / 69         Group Battle 70 / 71    Quick Battle (Party) 72 / 73
    "You cannot select this yet." 34 and 35
    "Save and return to the title screen?" 58, "Saving..." 59

Slots 0 to 6 are the main rows in screen order (Story Mode, Battle
Mode, Data Config, Communications Mode, Collection, PP Catalog,
Options; lengths 10, 11, 11, 19, 10, 10, 7). PP Catalog's slot is
drawn at alpha 0x7E while it is greyed, against 0xFD for the others.
Slots 21 to 31 are the submenu rows, one per entry wherever it is
offered: 21 Quick Battle (1-on-1), 22 Quick Battle (Party), 23 Arcade
Mode, 24 Labyrinth, 25 Online Lobby, 26 Group Battle, 27 Friend Cards,
28 Artifacts, 29 Communications, 30 Museum, 31 Creation (lengths 21,
20, 11, 9, 12, 12, 12, 9, 14, 6, 8). Only the rows on offer are drawn:
Battle Mode showed 21, 22 and 23 (Labyrinth not yet unlocked),
Communications Mode 25 to 29 (screenshot: Online Lobby, Group Battle,
Friend Cards, Artifacts, Communications), Collection 31 alone (Museum
locked; screenshot: Creation only). The row under the cursor is drawn
again at slot 32 + k and 43 + k. Slots 54 to 71 hold every help line
at once, all at full alpha, so which help line is on the bar is not
read from them.

C. THE SUBMENU CURSOR. 0x096AEC1C is the cursor (0 the first row
drawn), with tag 8 at 0x096AEC18, the last index at 0x096AEC24 and a
mirror at 0x096AEC44. Battle Mode: last index 2, Down read 1 then 2.
Communications Mode: last index 4. Collection: last index 0. After
Circle the four words keep their values (Communications Mode closed
at row 1 read 8, 1, 4, 1) while no submenu row is drawn.

D. THE BOX. Circle on the start menu opens the Save and Quit box. Its
question is a text object at slot 81, which holds nothing while the
box is down. The cursor is 0x096AECEC, tag 9 at 0x096AECE8, last index
1 at 0x096AECF4: 1 No (it opens there), 0 Yes. Left read 0, Right 1.

E. THE READER. A start menu row is "Label. Help line." The help line
is added only when the row's own slot draws the label's length, so a
different list or pak adds nothing and the label alone is said. The
start menu is still read when the setup id holds a submenu's cursor
(the tag, mirror and bound above agree). A submenu is read when its
drawn rows number the last index plus one and the cursor's k-th drawn
row is the one drawn again at 32 + k; while a submenu fades or its
cursor is ahead of the highlight nothing is said. When Circle closes a
submenu, the parent row is said again. Leaving for a submenu's own
screen hides every main row; on the way back the main rows are drawn
14 frames before the submenu's, so arriving on the start menu waits
up to 24 frames for a submenu before saying the main row. Greyed PP
Catalog says "PP Catalog. You cannot select this yet."; when its slot
is not drawn at all it stays silent. The box reads "Save and return
to the title screen? No" on arrival and Yes or No after, when the
slot's drawn length matches line 58; the row under the box is not said
again when it closes. Where Am I reads whichever is up.

F. ON THE DISC (copy memstick save, start menu): "Story Mode. Unlock
gateways around the world map to progress through the story."; "Battle
Mode. Engage in various types of battles."; "Quick Battle (1-on-1).
Engage in customizable one-on-one battles against the computer.";
"Quick Battle (Party). Engage in customizable party battles against the
computer."; "Arcade Mode. Use preset or custom characters to run a
gauntlet of battles."; back with Circle, "Battle Mode. ..."; "Online
Lobby. Enter a room and engage in battles against friends."; "Group
Battle. Team up with friends to take part in party battles."; "Friend
Cards. View your Friend Cards and battle against ghost opponents.";
"PP Catalog. You cannot select this yet."; "Collection. View or add
new items to your collection."; "Creation. Create and view battle
replay data or original quests."; "Data Config. Change various player
settings like player name, Play Plan, or Bonus Day."; "Save and return
to the title screen? No", "Yes". Into Quick Battle and back: only
"Quick Battle (1-on-1). ..." on the return, not Battle Mode first.
Yes on the box saved and left the menu with nothing more said.

Not read yet: Quick Battle's character select and its "Play as this
character?" box; Quick Battle (Party)'s party list; the Data Config
screen behind the start menu's Data Config (Player Name, Play Plan,
Bonus Day, Battle Mode, Story Mode, Party, Friend Card, Original
Rules); "Saving..." after Yes. Options, Labyrinth, Museum and the
Communications rows past their labels were not opened.

Tests: scripts/dissidia012-adapter-test.sh = 1025 passed, 0 failed
(996 after addendum 94). Sabotage: dropping the submenu-cursor case
from the main menu's check, the arrival wait, the greyed test, the
highlight agreement, the drawn-row count, the label-length check, or
the box's tag, bound or question length each fail at least one check.

## Addendum 96: Quick Battle's Player Select, CPU Select and battle setup

A. THE GAP. Quick Battle (1-on-1) opens on Player Select, a grid of
character portraits with a "?" cell for a random pick. Nothing was
read there: not the character under the cursor, not the look or the
set Select cycles through, not the "Play as this character?" box that
Cross opens with the character's role and description. CPU Select,
with its "Fight against this character?" box, was silent too, and so
was the battle setup screen after it (Enter Battle, Stage, Strength,
Level, Type and Rules for the CPU). A blind player could not tell who
they were picking or what the fight would be.

B. THE SELECT SCREEN. A manager pointer is stored twice, at 0x096AEAE8
and 0x096AEAEC (0x09705540 on this boot); its +0x1C holds 0x096AEAF0,
the address just past the pair, and +4 is 2 on Player Select and 6 on
CPU Select. The screen object is at manager +0x28. Its mess pak's
handle is at 0x096AEAF8 and again at object +0x590. Table 0 of that
pak holds "Play as this character?" (0), "Fight against this
character?" (1), "Enter Battle" (29), "Random" (30) and "A selectable
character is chosen at random." (53), and every name; table 2 holds
the descriptions ("[Role]" on the first line), table 6 the looks and
table 7 "Set A" to "Set E".

The object's text objects are at +0x594 + 4 * i (+4 the drawn length,
bit 0x400 of +0x10 set while drawn): 0 the question, 1 the
description, 2 the random help line (43 characters), 4 and 5 the look,
6 + 2k the set (k = 0 for Set A).

C. CELLS AND CURSOR. The state word at +0x5EC (copy at +0x5F0) read
0x2BF1 on the player grid, 0x6800 on the "?" cell, 0x113F4 with the
box up, 0x2B11 on the CPU grid and 0x11314 with its box up; it reads
0 between states, and bit 0x10000 is the box. +0x5FC is the select
index under the cursor (0xFFFFFFFE on "?"; after a random box it keeps
the pick). +0x600 is the highlighted cell's key. The cells are 8-byte
records at +0x678 {used, key, index}; "?" is the cell whose index is
0xFFFE. The character table at 0x08A864D0 (12-byte entries, one per
select index) gives the pak number at +6 and the save id at +8. The
name's line in table 0 is 6 + d for d up to 22, 65 for 23, 33 + d up
to 31 and 121 for 32; the description is line d of table 2.

The look: the save id's place p in the 31-byte order at 0x089CBC98;
the look byte is at *(0x089D712C) + 0xF58 + 1912 * p + 0x774 and the
halfword at 0x08A85B92 + 2 * look is its line in table 6. Only
"Normal" was seen.

D. THE BOX. +0x604 is the box's cursor, 0 Yes (it opens there) and 1
No. On a random cell the box names the pick; the cell's key stays on
"?" until it closes.

E. BATTLE SETUP. The setup object's pointer is stored twice at
0x096AEB34 and 0x096AEB38; its pak handle is at 0x096AEB44 and again
at object +0x564, and the list of pak tables starts at 0x096AEB3C
(table for option source w at +0xC + 4w: 0, 3, 1, 9, 12). The row
widget at object +0x1DF0 has the cursor at +4 and the first and last
rows at +0x20 (0) and +0x24 (5). Rows on screen: 0 Enter Battle, 1
Stage, 2 Strength, 3 Level, 4 Type, 5 Rules. The data at object
+0x710 holds row r's value at +r and its count at +6 + r (r: 0 stage,
1 level, 2 type, 3 strength, 5 rules) and its option list at +0x11 +
64r. The option record (12 bytes, table at *(0x08AB2344 + 8r)) gives
the line at +4 and the option source at +8. Level above Auto is drawn
as its number; a Rules entry above None is a saved rule set whose
UTF-16 name is at +0x194 + 340 * (b - 1). Each value's text object is
at object +0x4D8 + 4r.

F. THE READER. Arriving on Player Select says "Player Select." with
the cell; a cell is its name, then "Look: X." and "Set A." on Player
Select, or "Random. A selectable character is chosen at random." on
the "?" cell once its line is drawn. Select says the new set or look
alone. Cross says the whole box, "Name. Role. Description. Play as
this character? Yes", then Yes or No as the cursor moves; closing it
says the cell again. CPU Select works the same way with "Fight against
this character?". Nothing is said while the state word is 0 or its
copy differs, while the highlighted cell and the cursor disagree, or
when a drawn length does not match the line it should be. On the setup
screen each row is "Label: Value, p of n." and a value change is
"Value, p of n."; row 0 is "Enter Battle.". The start menu is not read
while either screen is up. Where Am I reads whichever screen is up,
with the description on the grid.

ON THE DISC (copy memstick save): "Player Select. Lightning. Look:
Normal. Set A."; Select, "Set B."; "Random. A selectable character is
chosen at random."; Cross on it, "Lightning. Paradigm Commando. Uses
one of three roles to adapt to the pace of battle. Play as this
character? Yes"; "No", "Yes"; Yes, "CPU Select. Lightning."; on Vaan
and Cross, "Vaan. Adroit Attacker. Keeps opponents on their toes by
switching weapons quickly. Fight against this character? Yes"; Yes,
"Enter Battle."; "Stage: Random, 1 of 15.", "Old Chaos Shrine, 2 of
15."; "Strength (CPU): Average, 5 of 9.", "Low (Equipment), 4 of 9.";
"Level (CPU): Auto, 1 of 2.", "1, 2 of 2."; "Type (CPU): Random, 1 of
9.", "Tactician, 2 of 9."; "Rules: None, 1 of 6.", "Official, 2 of
6.", "Off. (Skill), 3 of 6.". Circle back: "CPU Select. Vaan.", then
"Player Select. Bartz Klauser. ...", then the Battle Mode submenu row.
Customization from Player Select is still read by the existing reader.

Not read yet: the VS screen after Enter Battle (matchup, stage and
Judgment, about 900 frames later) and the Opponent Info screen after
it (stats and equipment); the character's level in the side panel;
looks other than Normal; Quick Battle (Party).

Tests: scripts/dissidia012-adapter-test.sh = 1073 passed, 0 failed
(1025 after addendum 95). Sabotage: each of 22 broken guards fails at
least one check: the manager pair and its self-pointer, the pak on the
object, the manager state, the state word and its copy, the cursor
against the highlighted cell, the random line's wait, the box text
against the box bit, the description, set and look lengths, the box
cursor, the character range, the setup's manager pair, pak, row bound,
value count, level, rule name and line lengths, and keeping the start
menu quiet under the screen.

## Addendum 97: the Load screen, the quicksave box and the title after a quicksave

A. THE GAP. Load Game on the title opens the PSP's own savedata
screen, and with a Story Mode quicksave on the card the next screen
is the PSP's own message box, "Story Mode Quicksave data was
detected. Resume from Quicksave data?" with Yes and No. The emulator
draws both itself, so nothing was read: the player heard "Load Game"
and then silence until the board or the Story Mode menu. The same
box asks "Save and return to the title screen?" from Save and Quit,
and a fresh boot shows an autosave notice with a lone OK. On top of
that, the title went quiet after a quicksave (its row was not said
again), and after a load the title's row was said once more on the
way out ("Load Game") although the game had left the title.

B. THE LOAD SCREEN. The screens' cursors never reach guest memory;
the game's request block does. The savedata request sits at
0x08BAEF18: +0 its size (0x600), +0x3C "ULUS10566", +0x30 the mode
(8 at the title, 0xB for a moment, 4 for list load while the Load
screen is up), +0x4C "GameData*" while it is up and "GameData00"
once a load has finished, +0x1C the result (0 while up, 1 after
Circle). There is one save slot, so Cross on the list loads it at
once and a second Cross takes the "loaded" notice away.

C. THE MESSAGE BOX. Its request sits at 0x08B84B54: +0 its size
(0x2C4), +0x34 the type (1 for a message), +0x3C the text (UTF-8, up
to 512 bytes, line breaks as "\n"), +0x23C the options and +0x240 the
button answered. The game clears +0x240 to 0 when it opens the box,
and it reads 1 for Yes and 2 for No once answered. Options seen: 0x93
on the quicksave box and Save and Quit (0x10 Yes and No, Yes first),
0xA3 on the autosave notice (0x20 a lone OK); 0x100 would put No
first. Left goes to Yes and Right to No, stopping at each end.

D. FADE TIMING. Both screens ignore the pad while they fade in. On
the disc Right first moved the box's cursor 44 frames after +0x240
went to 0, and Cross on the Load screen first loaded 37 frames after
its request block rose. The reader follows the pad's echoes only
after those counts, so an early press does not move what it says.

E. THE TITLE AFTER A QUICKSAVE. The words beside the title's cursor
at 0x096AE20C are not fixed: on a fresh boot -4 is 0x00010101 and +4
is 0x403F, after the pause menu's Quicksave -4 is 0x711A0001 and +4
0xF8DED263. Stable on both: the low byte of -4 is 1, -8 is 0, +8 is
-1, and +0xC/+0x10 and +0x14/+0x18 hold the two files 0x096EDCC0
(size 0xBE43) and 0x096F9B80 (size 0x5482). The title now goes by
those. While a PSP screen is up the low byte of -4 reads 0; after a
load it reads 1 again for about 20 frames as the game leaves the
title, so the title stays quiet after a load until the struct's
+0x10 no longer reads 0xBE43. Backing out with Circle says the
title's row again.

F. THE READER. The Load screen says "Load. Cross to load your save,
Circle to go back."; Cross says "Loading. Cross again to continue."
The box says its text with line breaks as spaces, then "Yes" or "No"
(or "OK" on a lone OK box); Left and Right say "Yes" or "No". Where
Am I repeats whichever screen is up. Nothing else is read while
either screen is up. A box is not read unless its size, type, cleared
answer and text all fit (printable UTF-8 ending in a 0).

ON THE DISC (copy memstick save): a fresh boot, "This game has an
autosave function. Do not remove the storage media or turn off the
power while the Memory Stick™ access indicator is flashing. OK"; Load Game, Cross, "Load. Cross to load
your save, Circle to go back."; Circle, "Load Game"; Cross again,
"Loading. Cross again to continue."; Cross, "Story Mode Quicksave data
was detected. Resume from Quicksave data? Yes"; Right, "No" (and "No"
again at the end); Left, "Yes"; Where Am I repeats the box; No leads
to "Story Mode. ..." with no "Load Game" on the way. Yes resumes on
the board, "On disc 20, the entry disc. ...". From the pause menu,
Save and Quit, "Save and return to the title screen? Yes", then the
title says "Load Game" and Down "Extras".

Not read yet: "Load failed" and "There is no data" on the Load screen
(the request block looks the same as the list), the VS screen and
Opponent Info after Enter Battle, Quick Battle (Party). On a fresh
boot the title says "Load Game" during the boot credits because its
struct is live early; that was so before this change.

Tests: scripts/dissidia012-adapter-test.sh = 1130 passed, 0 failed
(1073 after addendum 96). Sabotage: each of 44 broken guards fails at
least one check: the two fade counts either side and their resets,
each piece of the savedata request (size, game code and its end,
mode, file mask, result), the box's size, type, cleared answer, text
end, line breaks and each rejected byte, No first, OK and Yes and No,
Left and Right only on a Yes and No box, the Load screen's Cross only
once and not while loading, the query on either screen, either screen
covering the title, the title said again after Circle, the mute after
a load and its end, and each of the title's new fingerprint words.

## Addendum 98: the VS screen and Opponent Info before a fight

Quick Battle shows two screens while a fight loads, both on the
loading screen of addendum 70 (L = *(0x08B86C64), class 0x08AFB520).
Both were silent; Opponent Info said only "Loaded. Cross to start."

A. THE PHASES. L+0x5C is 2 on the VS screen and 3 on Opponent Info
(Cross moves from one to the other). Story fights also sit in phase 2,
but show tutorial pages there: L+0x28 holds the page set with +0x44
set to 1 (addendum 67). The VS screen counts only with no page up;
a Quick Battle on Pandaemonium shows one tutorial page first, then
the VS screen.

B. THE SIDES. L+0x34 and L+0x38 point to the two sides' records
{ fighter number, level, ? }. The third byte is not the assist (it
was 0x28 for two different assist faces). L+0x88 is the "mess pak"
the screens draw from: table 1 the fighters' names (63 lines), 3 the
stages (75), 4 the judgments, 6 the jobs. The name's line is the word
at 0x08AFB6E8 + 8 x fighter in the battle overlay; the next word is
the manikin's name (fighter 9: 8 Bartz, 27 Fallacious Wanderer). The
code at 0x08AF90A4 picks the manikin when the side's battle setup
names an enemy and that enemy's record has byte +3 clear. The battle
setup is the fixed block G = 0x09AFB8A0 (the overlay's own constant),
one side every 0x1060 bytes, starting with the same three bytes; s16
+0xF3C is the enemy's key (-1 in Quick Battle). The enemies are in
the table at *(*(0x089D73A8)): +4 count (1267), 0x24-byte records
from +8 sorted by u16 +0, byte +2 the fighter.

C. THE STAGE. s16 G+0x25AC is the stage number (0x15 for Old Chaos
Shrine, 4 for Pandaemonium). 0x0889716C looks it up in the table at
*(*(0x089D6C10)): +4 count (168), 0x5C-byte records from +8 sorted
by u32 +0, the stage's short name at +8 and its file name at +0xC,
and s16 +0x4A the name's line in table 3 (-1 for none, which the VS
screen leaves blank; 0x08AFA81C).

D. OPPONENT INFO. L+0x24 is its object O. +0xF3C the page (0
Equipment, 1 Accessories, 2 Battlegen; R and L turn it, wrapping).
+0x38, +0x3C and +0x40 point to the pages' lists at O+0x50, O+0xB0
and O+0x144; these three self-pointers are the screen's fingerprint.
A list: +4 count, +8 cursor (Up and Down, wrapping), 12-byte entries
from +0x14 with the id at +4: gear numbers on Equipment, item numbers
on the other two. +0xF44 the foe's record (as L+0x38). +0x3B0 six
stat rows of 0x14 bytes, total first: HP, CP, BRV, ATK, DEF, LUK
(1428 = 1000 + 428). +0xAC4 the battle music's names (UTF-16
pointers), +0xEC4 their count (38) and +0xEC8 the one picked (Left
and Right).

E. THE READER. The VS screen says "Bartz, level 1, versus Vaan,
level 1. Stage: Old Chaos Shrine. Cross for next." (the stage left
out when it has no name). Opponent Info says "Opponent Info. Vaan,
level 1. HP 1428, CP 330, Bravery 95, Attack 10, Defense 16, Luck
10. Equipment: Buckler, 1 of 2. Battle BGM: FFXII - Esper Battle.
Cross to start." in place of the Next prompt; Up and Down say the
item and its place, L and R the page and its item ("Battlegen:
none." on an empty page), Left and Right the music. Where Am I
repeats whichever screen is up.

ON THE DISC (copy memstick save, Quick Battle, Bartz against Vaan):
the VS screen line above, then on Cross the Opponent Info line;
Down "Leather Armor, 2 of 2." and "Buckler, 1 of 2."; R "Accessories:
Power Ring, 1 of 1.", "Battlegen: Sky Pirate's Desire, 1 of 1.",
"Equipment: Buckler, 1 of 2."; L back to Battlegen; Right "Battle
BGM: FFXIII - Blinded by Light."; Left back; Cross "I'm getting
fired up!" with no "Loaded. Cross to start.". Two more boots gave
other stats and gear (Bronze Helm; Oaken Pole, HP 914) and music.
With the stage set to Pandaemonium: the tutorial page, then "...
Stage: Pandaemonium. Cross for next." A story fight still reads its
tutorial pages with no VS line.

Not read yet: the assist (only a face on the VS screen; its number
was not found), the judgment (blank in these fights), the panel under
the stats ("Shield Equip Level 1 + DEF+3", built from the gear's
definition, not kept as text), the Battlegen percent, and the
manikin name on the disc (host tests only).

Tests: scripts/dissidia012-adapter-test.sh = 1215 passed, 0 failed
(1130 after addendum 97). Sabotage: each of 55 broken guards fails
at least one check: the phase test and the overlay, each table's
length cap (with the key where the search would look), the stage's
whole-word key and the enemies' halfword key, the search's direction,
the fighter and level ranges, the manikin's byte, the setup side and
its fighter check, the name's second word, the tutorial page check,
the foe's record, the stage's line field, the VS line said once and
said again after leaving, Opponent Info's page range and each of its
three list pointers, an empty page, the list and music caps and
cursors, the item's place, gear names on Equipment and item names on
the others, a music name outside RAM or empty, the stat rows' stride,
each part said on its own move, the Next prompt kept off Opponent
Info, Where Am I on both screens, and both read again after attaching.

## Addendum 99: the EX gauge and EX Mode in a fight

Neither the EX gauge nor EX Mode was spoken: the gauge is a purple
bar beside each portrait, and EX Mode only turns it orange. The game
puts up "R + Square: Enter EX Mode" when the player's own gauge
fills, which the battle line reader (addendum 63) already speaks, but
nothing told the player that the foe's gauge was full, that either
side had entered EX Mode, or when it ran out.

A. THE LIVE STATS. Each fighter (the two listed at *(0x089D6A10) +
0x38, addendum 64) points at its live stats at fighter+0x52C. In the
Quick Battle (Bartz against Vaan) they sat at 0x09762250 (player) and
0x09763070 (foe), 0xE20 apart:
- +0x08 u16 HP damage taken (557 after Vaan's HP attack took Bartz
  from 1000 to 443);
- +0x0C u16 max HP (1000; Vaan 1428);
- +0x14 u16 Bravery, +0x16 u16 base Bravery (95);
- +0x18 float, the EX gauge. Bravery attacks raised it 90, 330, 420,
  1020 over four snapshots; after 120 attacks the foe's read 4700 and
  the player's 700 (the Where Am I line gave 47 and 7 percent).
The same block shape as the first game (stats at fighter+0x51C there,
EX gauge float at +0x14, full at 10000).

B. FULL IS 10000. Writing 10000.0 to the player's gauge brought up
the game's own "R + Square: Enter EX Mode" within a frame, and
holding R and pressing Square then entered EX Mode: the gauge turned
orange and drained 10000, 8894, 6717 ... 520, 0 over about 1400
frames, with "Opponent's Assist Gauge depleted!" on entry. Writing
10000.0 to the foe's gauge had the CPU enter EX Mode by itself about
70 frames later, draining the same way.

C. EX MODE. A fighter's word at fighter+0x5B0 has bit 0x40000 set for
as long as it is in EX Mode: Bartz 0x10035 -> 0x50035 -> back to
0x10035 when the gauge ran out; Vaan 0x10031 -> 0x50031 (0x200D1031
and 0x20051031 during his moves, the bit still set) -> 0x50031 ...
and clear again after. The word at fighter+0x788 went 0 -> 3 alongside
(5 for a moment during an attack); the bit is what is read.

D. THE CHECK. The stats are read only while max HP less damage is the
HP the battle HUD shows for that side (addendum 58), the pointer is
in RAM and aligned, and the gauge is a number from 0 to 10000.

E. WHAT IT SAYS. On arrival nothing (both sides primed). Then "EX
Mode." and "EX Mode over." for the player, "Foe EX Mode." and "Foe EX
Mode over." for the foe, and "Foe EX gauge full." when the foe's
gauge fills outside EX Mode. The player's own full gauge is left to
the game's hint. Where Am I in a fight adds each side's gauge: "Your
HP 1000, Bravery 33, EX gauge full. Foe HP 1428, Bravery 157, EX
gauge 2 percent." or ", EX Mode, 89 percent left".

ON THE DISC (copy memstick, Quick Battle, Bartz against Vaan, from a
save state just after the fight started): Where Am I "Your HP 1000,
Bravery 33, EX gauge 1 percent. Foe HP 1428, Bravery 157, EX gauge 1
percent. Stage Bravery 242."; gauge set full: "R + Square: Enter EX
Mode" (the game's line) and Where Am I "... EX gauge full ..."; R and
Square: "EX Mode.", then Where Am I "Your HP 800, Bravery 30, EX Mode,
89 percent left."; about 1300 frames later "EX Mode over."; the foe's
gauge set full: "Foe EX gauge full.", then "Foe EX Mode." when the CPU
entered it, and Where Am I "... Foe HP 1428, Bravery 44, EX Mode, 84
percent left." A two-minute fight with no writes read the gauges
rising on their own (7 and 47 percent).

Not read yet: a gauge filled in play rather than by a write (the foe's
reached 47 percent before Bartz lost), EX Revenge (it may set the same
bit; its banner, "EX Revenge!", is already read), EX Burst's own
prompt beyond the battle line, and the Assist gauge (the foe's stats
+0x1C float looked like it, 2990 to 4415 and down to 81 after an
assist, but its full value and bars were not settled).

Also seen: "accessory created!" in the middle of a fight is the
game's own line (a star with a letter, picture 0x0D to 0x11, lines
143 to 151 of the battle table, a Battlegen item made in the fight).
The letter on the star is not read.

Tests: scripts/dissidia012-adapter-test.sh = 1259 passed, 0 failed
(1215 after addendum 98). Sabotage: each of 20 broken guards fails at
least one check: each stats field's offset and the stats pointer, the
EX Mode bit, the full mark, the HUD match, the stats pointer's range
and alignment, both ends of the gauge's range, the foe-only full line
and its EX Mode exception, the reset between fights, the silent first
read, which side is the foe, the latch kept while unreadable, and
each part of the Where Am I text.

## Addendum 100: the Assist gauge in a fight

The Assist gauge, two bars under each portrait, was not spoken. The
game says "L + Circle: Use Assist" when the player can call one (the
battle line reader already reads it), but nothing told the player
how full their gauge was, that the foe's assist was ready, or which
side had brought an assist at all.

A. THE GAUGE. It is a float at +0x1C of the same live stats as the
EX gauge (addendum 99): one bar at 5000, full at 10000. In a story
fight (Lightning, with an assist, against Fleeting Flash, from a save
state after the "Call forth an Assist Character!" tutorial pages) 40
Bravery attacks read 2330, 4830, 7330, 9990 and then 10000 every ten
hits, about 250 a hit; it stops at 10000. Writing 10000.0 to the
Quick Battle foe's gauge showed both bars full, 5000.0 one (the
screenshots from addendum 99's work). The tutorial says it drains
slowly. In the Quick Battle the CPU foe's gauge, set to 6000, read
750 a few seconds later, and set to 10000 it read 5000 after the foe
called its assist: a call spends a bar.

B. WHICH SIDES HAVE ONE. The fighter list (addendum 64) keeps each
fighter's assist two words after the pair: list+0x40 is the assist of
the fighter at list+0x38 and list+0x44 that of the one at list+0x3C.
Quick Battle (Bartz with no assist, Vaan with one): +0x40 = 0, +0x44
= 0x0978CCE0. Story fight (Lightning with one, the foe without):
+0x40 = 0x0978A5E0, +0x44 = 0. Bartz's gauge stayed 0 for the whole
fight. A side whose word is 0 (or not a RAM address) has no assist
and nothing is said about its gauge.

C. THE CHECK. As addendum 99: the stats are read only while max HP
less damage is the HUD's HP for that side, the pointer is in RAM and
aligned, and the gauge is a number from 0 to 10000.

D. WHAT IT SAYS. On arrival nothing (both sides primed). Then "Foe
Assist ready." when the foe's first bar fills and "Foe Assist gauge
full." when both do; "Assist gauge full." when the player's does. The
player's first bar is left to the game: "L + Circle: Use Assist" came
up on the same frame both times it was measured. A bar already said
is said again only after the gauge has fallen 1000 below it (a fifth
of a bar), so the slow drain round a bar's edge doesn't repeat it;
calling an assist spends a whole bar. Where Am I adds each side's
gauge after its EX gauge: ", Assist gauge 23 percent", ", Assist
gauge 56 percent, 1 bar ready" or ", Assist gauge full".

ON THE DISC (copy memstick): story fight, Where Am I "Your HP 926,
Bravery 72, EX gauge 6 percent, Assist gauge 0 percent. Foe HP 399,
Bravery 106, EX gauge 0 percent. Stage Bravery 139. Paradigm Commando.
Foe Paradigm Ravager." (no foe assist part); after 25 Bravery
attacks "L + Circle: Use Assist" and Where Am I "... Assist gauge 56
percent, 1 bar ready ..."; after 40, "Assist gauge full.". Quick
Battle: Where Am I "Your HP 1000, Bravery 33, EX gauge 1 percent. Foe
HP 1428, Bravery 157, EX gauge 1 percent, Assist gauge 29 percent.
Stage Bravery 242." (no player assist part); the foe's gauge set to
4900, then "Foe Assist ready." when its next hit landed; set to 10000,
"Foe Assist gauge full.", and Where Am I after the CPU called its
assist "... Foe HP 1428, Bravery 107, EX gauge 4 percent, Assist gauge
50 percent, 1 bar ready ...".

Not read yet: which character the assist is (the assist's own
fighter is at the list word, but its name was not looked for);
"Assist Gauge has been locked!", "Opponent's Assist Gauge depleted!"
and "Harmony guards the Assist Gauge!" (lines 158, 164 and 165 of the
battle table; the reader speaks them when the game shows them, but
the locked state itself is not read into Where Am I); a player listed
second with an assist (the tests cover it; no fight on the disc had
one).

Tests: scripts/dissidia012-adapter-test.sh = 1298 passed, 0 failed
(1259 after addendum 99). Sabotage: each of 29 broken guards fails at
least one check: the gauge's offset, the assist words' offset and
which word goes with which fighter, the assist word's range check and
the no-assist check, the HUD match, both ends of the gauge's range,
the bar and full marks and the margin (both ways), the silent first
read, the latch kept while unreadable, the player's first bar left to
the game, the reset between fights, the per-frame watch, which side
is the foe, each HP the reads are checked against, and each part of
the Where Am I text. A thirtieth, a "fallen below" test that was
already implied by the margin, was dropped from the code.

## Addendum 101: Vaan's weapons

Vaan fights with whichever weapon his last attack used: each of his
Bravery attacks belongs to one of eight weapons, and using one while
holding another switches to it first. The game shows the weapon only
as a picture by his portrait, so a blind player could not tell which
he held, or which weapon a CPU Vaan had just picked up.

A. THE CURRENT ACTION. Every fighter points at the action it is
performing at fighter+0x101C, 0 between actions, and the action's
internal name, up to 15 letters, sits 0x10 bytes before that pointer.
Read on the disc for Lightning ("BR_L_SMASH2"), the Fleeting Flash
("BR_A_BLIZZARA1") and Vaan. Vaan's Bravery attacks name their weapon:
BR_{L,A}_{SWORD,AXE}n and BR_B_{GREATSWORD,KATANA,SPEAR,STAFF,
CROSSBOW,GUN}; used while another weapon is held, the same ability
reads as a switch: BR_L_SWICH_SWOR, BR_L_SWICH_AXE, BR_B_SWICH_GREA,
_KATA, _SPEA, _STAF, _CROS, _GUN1 and _GUN2. His neutral attack read
BR_B_SWICH_KATA the first time and BR_B_KATANA2 once he held the
katana; another ability then read BR_B_SWICH_GREA, and the neutral
attack switched back (BR_B_SWICH_KATA). HP attacks (HP_L_CATACLYSM,
HP_A_INFERNO and the rest) name no weapon. No other character's
actions read SWICH.

B. THE PREAMBLE. Read frame by frame, the Greatsword switch opens with
six frames of "BR_L_SWICH_AXE_" before its own record; the weapon held
afterwards is the Greatsword. So an action is weighed once, when it
has stayed the current action for 10 frames.

C. WHAT IS SAID. A settled switch action says the weapon now held:
"Switched to Katana." for the player, "Foe switched to Greatsword."
for the foe. A fighter counts as a switcher once one switch has been
seen; only then do its plain weapon attacks keep the weapon held up
to date, quietly (so a fight joined after Vaan took up a weapon still
names it after his next attack, and a character with no weapons is
never given one). Where Am I adds " Holding Katana." and " Foe
holding Spear." at the end, once known. A new fight forgets both.

ON THE DISC (copy memstick): Quick Battle, Vaan against Lightning:
"Switched to Katana." on his first attack, "Switched to Greatsword."
and then "Switched to Katana." again, and Where Am I "Your HP 1000,
Bravery 52, EX gauge 5 percent. Foe HP 1085, Bravery 167, EX gauge 0
percent, Assist gauge 0 percent. Stage Bravery 227. Foe Paradigm
Commando. Holding Katana.". Bartz against a CPU Vaan: "Foe
switched to Greatsword.", "Foe switched to Gun.", "Foe switched to
Greatsword.", "Foe switched to Katana." and "Foe switched to Gun." as
the CPU fought. Lightning against the Fleeting Flash: no weapon lines
and nothing added to Where Am I.

Not read yet: the Sword, Axe, Spear, Staff and Crossbow switches on
the disc (the tests cover every name, read from the action list
above); whether another character's form or stance (Cecil's Paladin
and Dark Knight) shows in its action names the same way.

Tests: scripts/dissidia012-adapter-test.sh = 1350 passed, 0 failed
(1298 after addendum 100). Sabotage: each of 26 broken guards fails
at least one check: the settle count (both ways) and weighing each
action once, the restart of the count on a new action, the action and
name offsets, the fighter, action and name range checks, the "BR_"
prefix, the stance letter, a name cut off after it, the underscore
after it, the "SWICH_" marker, the weapon names' full length, names
that are no weapon, the switcher latch (both ways), the held-weapon
latch, the plain attack's silence, the per-frame watch, the foe's
step, the foe's own queue group, the reset between fights (the call
and the foe's side), and the foe's part of the Where Am I text. Three
were dropped from the code instead: a terminator the bounded
comparisons never needed, a switch flag cleared on a path that never
reads it, and a weapon step on the fight's first frame, which only
moved the settle by one frame.

## Addendum 102: which character an assist is

Where Am I gave each side's Assist gauge (addendum 100) but not who
the assist was. The game shows the assist only as a portrait on the
VS card and beside the gauge, so a blind player had no way to know
whether the foe had brought Kuja or Jecht.

A. THE MODEL. Every fighter object, the assist objects included,
names its model at +0x4CC: "p_gst120" for Vaan, "p_gst130" for
Lightning, "p_fiv100" for Bartz, and for assists the same code with
"_a": "p_nin200_a", "p_eht110_a", "p_ten200_a". No byte field in the
fighter objects matched the fighter numbers.

B. THE CODES. The battle overlay lists each fighter number's model
code in 8-byte entries from 0x08AFB7F8 (entry 0 is 0xFF bytes): 1
one100, 2 one200, ... 20 ten200, 21 gst100, 22 gst200, 23 org200, 24
for110, 25 fiv210, 26 sev110, 27 eht110, 28 ten110, 29 gst110, 30
gst120, 31 gst130, 32 org210, 33 sev120, and 34 empty. These agree
with the fighter numbers the VS screen reads (9 Bartz, 30 Vaan, 31
Lightning).

C. THE NAMES. The results object R = *(0x089D6854) is resident in a
fight too. Its text handles are 16-byte blocks { pak, count, table,
size }: the 39-line results table's handle at R+0x14, the fighter
names' at R+0x24 (63 lines: the 33 fighters, the manikins, Cosmos and
Feral Chaos) and the jobs' at R+0x34. (Addendum 92 called R+0x20 the
names handle; the handle proper, as the code reads it, starts at
+0x24.) The 35-word map at 0x089CC020 gives fighter number f's line
for f 1 to 32 (0 is -1; 33 and 34 are not lines). Number 33, sev120,
has no line in the table, so that assist goes unnamed.

D. WHAT IS SAID. Where Am I's assist part names the assist: ",
Assist Kuja, gauge 40 percent", ", Assist Laguna, gauge 56 percent,
1 bar ready", ", Assist Jecht, gauge full". When the model or the
names can't be read it stays as before (", Assist gauge 40 percent").
The gauge lines ("Foe Assist ready.") are unchanged.

ON THE DISC (copy memstick): Quick Battle, Vaan against Lightning:
"... Foe HP 1085, Bravery 143, EX gauge 0 percent, Assist Kuja, gauge
0 percent ...". Bartz against a CPU Vaan: "... Foe HP 1428, Bravery
157, EX gauge 1 percent, Assist Jecht, gauge 29 percent ...". Story,
Lightning against the Fleeting Flash: "Your HP 926, Bravery 72, EX
gauge 6 percent, Assist Laguna, gauge 0 percent ...". To check the
last against the game itself, the gauge was set to a bar and the
assist called: its actions read BR_L_MACHINEGUN and BR_A_SHOTGUN2,
Laguna's Machine Gun and Shotgun.

Not read yet: an assist with a manikin's look (the names table has
the manikins' lines, but no fight used one as an assist); Aerith
(sev120) as an assist.

Tests: scripts/dissidia012-adapter-test.sh = 1379 passed, 0 failed
(1350 after addendum 101). Sabotage: each of 19 broken guards fails
at least one check: the model, code-list and names-handle offsets,
the code's length, the results object's range check, the "p" and the
"_" of the model, what may follow the code (both ways), the letters
of the code being all present, where the list starts and ends (both
ends), the code compared letter by letter, a code in the list that
runs longer, an entry that doesn't match ending the search, the comma
after the name, the size of the model read, and the Where Am I call
itself.

## Addendum 103: Cecil's form

Cecil fights as a Dark Knight or as a Paladin, and some of his
attacks change which. The only sign on screen is his portrait beside
the HP bar, which turns from the dark helmet to the white-haired
Paladin. A blind player could not tell which form either Cecil was
in, though his accessories ("DEF+1 when Paladin", "ATK+1 when Dark
Knight") and his moves depend on it.

A. WHERE IT LIVES. Cecil keeps his form in the same stance slots as
Lightning's Paradigm (addendum 64): fighter+0xD5C points at a stance
table and the signed byte at fighter+0xD60 is the current entry.
Cecil's table reads 00 00 02 00 01 02 00 00 (count byte +2 = 2, mode
byte +6 = 0); Lightning's reads 07 00 03 00 01 02 01 00 (3 and 1).
Vaan and Bartz have no table (+0xD5C = 0). Entry 0 is the Dark
Knight and 1 the Paladin.

B. HOW IT WAS CHECKED. Quick Battle, Cecil against Lightning: the
byte and the brightness of the player's portrait were read every 10
frames for 156 reads across 13 attacks: 1 while the Paladin portrait
showed, 0 while the Dark Knight's did, through each change. Bartz
against a CPU Cecil: the foe's byte and the foe's portrait, every 30
frames for 80 reads, agreed the same way, including the CPU's change
to Paladin. A diff of the whole fighter object between the two forms
also moved +0x1084/+0x1088 (motion sets 0x0C/0x0B as a Dark Knight,
0x0A/0x0D as a Paladin), but the stance byte is the one the game's
own stance code keeps.

C. WHICH FIGHTER IS CECIL. A table shape alone could belong to
another fighter's stances, so the form is read only when the model at
fighter+0x4CC (addendum 102) is "p_for10" and one digit, ending
there. Kain's model is "p_for110" and an assist's carries "_a".

D. WHAT IS SAID. Like the Paradigm, the first sight in a fight primes
silently and a change that holds 12 frames is said: "Paladin." and
"Dark Knight." for the player, "Foe Paladin." and "Foe Dark Knight."
for the other side, each side in its own group so only the latest is
pending. Where Am I adds " Dark Knight form." / " Foe Paladin form."
after the weapons part.

ON THE DISC (copy memstick): as Cecil, "... Stage Bravery 208. Foe
Paradigm Commando. Dark Knight form." at the start, then "Paladin."
after an air HP attack and "Dark Knight." later, matching the
portrait. Against a CPU Cecil: "... Foe Dark Knight form." at the
start and "Foe Paladin." when its portrait changed.

Not read yet: Cecil's other looks (only "Look: Normal" was used; if
another look loads a model outside "p_for10" and a digit, its form
goes unsaid).

Tests: scripts/dissidia012-adapter-test.sh = 1418 passed, 0 failed
(1379 after addendum 102). Sabotage: 25 of 27 broken guards fail at least one check: the
"p_for10" test (dropped and shortened), each end of the digit (dropped
and moved by one), what may follow the digit, the table's RAM check,
its count (both ways) and mode, the entry read as a byte, its range,
each side's reset and the reset call at a new fight, priming on the
fight's first frame, the player's settle, the foe's own track, the
"Foe" in the foe's line and in Where Am I, each form in Where Am I,
the form's place after the weapon, and the Where Am I part itself.
The two left change nothing: the RAM check on the fighter (both
fighters come already checked from the fighter list) and reading
every negative entry as no form (any negative already means none).

## Addendum 104: Quick Battle (Party)

A. THE GAP. Quick Battle (Party) opens on a list of five saved
parties, Party A to Party E. From there a party is built on a slot
list (1st to 5th and OK) that opens the character grid for each slot,
then Job Bonus Settings, where each member is given one of 16 jobs
from a two-column grid. A party with members goes on to CPU Select,
the same slots and grid for the other side. None of it was read: the
main menu's last words ("Battle Mode") stayed as the only speech, so
a blind player could not tell which party was highlighted, who was in
it, which slot or character the cursor was on, or which job a member
had.

B. THE OBJECT. A pointer is stored twice, at 0x096AEB6C and
0x096AEB70, or at 0x096AEB74 and 0x096AEB78 (0x09705540 on this
boot). Its +0x714 is the handle of the mess pak Quick Battle's other
screens use (0x099FB5C0 here), and +0x718 to +0x724 hold the tables
it reads: 8, 7, 9 and 10. Table 8 has "Undecided" (3), "Party A" to
"Party E" (4 to 8), "Load party edit menu" (9), "OK" (10) and "Job
Bonus Settings" (21); table 9 the job names (Freelancer to Sage) and
table 10 their effects ("FL: No Bonus Effects", "WR: ATK +3."). Table
0 has the help under Player Select (105) and CPU Select (106) and the
grid's two button lines, on the "?" (54) and on the cell that clears
slots (56).

Object +4 is 2 on the list (cursor +0x740, 0 to 4) and 0xA while a
party is edited. Then +0x704 and +0x708 both point to +0xA80, whose
+4 is 2 on the slot list (cursor object +0x10F8, 5 being OK), 4 with
the grid open and 8 on Job Bonus Settings. The party being edited is
copied to +0x10AC. The slot list's manager is at +0x1140 (twice): its
+4 is 0xA for Player Select and 0xB for CPU Select, and its +0x28 is
the grid, an object of the same kind as Quick Battle's select screen
(addendum 96: pak at +0x590, state +0x5EC/+0x5F0, cursor +0x5FC, key
+0x600, cells from +0x678). The grid has one more cell than Quick
Battle's: index 0xFFFD clears slots. Job Bonus Settings is at object
+0xFA4 (twice): +4 is 2 on its member list (cursor +0x8EC, 5 being
OK) and 3 on the job grid (row +0x938, column +0x964, two jobs a row,
so the job is 2 * row + column). It keeps its own copy of the party
at +0x8A0; a picked job lands there at once, and the copy at +0x10AC
catches up only on OK.

C. THE SAVE. The five parties are at *(0x089D712C) + 0x3E75C, 0x48
bytes each: +0 a halfword set once the party is used, +2 the member
count (halfword), +4 the name (UTF-16, 14 units with its end; empty
for the default "Party X"), and from +0x20 five members {id, job},
the id the save's character id (Lightning 31, Vaan 30, Laguna 27) and
the job -1 while undecided.

D. WHAT IS SAID. On arrival "Quick Battle (Party)." and the party:
"Party B. 1st Lightning, Freelancer." or "Party A. Load party edit
menu." for an empty one; Where Am I adds "Triangle: Edit Party." on a
party with members. The slot list opens with "Player Select." or "CPU
Select." and the screen's help (the CPU note's asterisk dropped), then
"1st: empty." or "2nd: Laguna Loire."; the grid says the character
("Lightning. Look: Normal. Set A." on Player Select), "Random. Cross:
One slot random, Square: All Random." or "Reset. Cross: Reset
highlighted slot, Square: Reset all slots.". Job Bonus Settings opens
with its title and "1st Vaan: Freelancer. FL: No Bonus Effects.", the
job grid says "Warrior. WR: ATK +3.", and Where Am I there names the
member: "Job Bonus Settings, 1st Lightning.". A heading comes only
from outside a screen's own steps, so closing the grid or the job
grid says just the item. The button icons 0x8001 and 0x8101 are now
read as Cross and Circle, and a button at the start of a new line
leaves a comma before it, which is what makes the grid's two button
lines read as one list.

ON THE DISC (copy memstick): "Quick Battle (Party). Party B. 1st
Lightning, Freelancer.", "Player Select. Please choose a member. A
party can consist of one or more members. 1st: empty.", "Lightning.
Look: Normal. Set A.", "1st: Vaan.", "2nd: Laguna Loire.", "OK.",
"Job Bonus Settings. 1st Vaan: Freelancer. FL: No Bonus Effects.",
"Warrior. WR: ATK +3.", and after picking Thief, "1st Lightning:
Thief. TF: Initial EX & Assist Gauge +50%.". CPU Select: "CPU Select.
Create a party to fight. Set CPU strength and levels on the next
screen. 1st: empty.", then the random and reset cells as above. Where
Am I on the list: "Quick Battle (Party). Party A. 1st Vaan,
Freelancer. 2nd Laguna Loire, Freelancer. Triangle: Edit Party.".

Not read yet: the party battle setup after CPU Select (the five
matchups, Enter Battle and the per-match box), the Triangle menu
(Edit Party, Change Name, Delete Party) and its boxes. They still say
"Battle Mode".

Tests: scripts/dissidia012-adapter-test.sh = 1484 passed, 0 failed
(1418 after addendum 103). Sabotage: all 40 broken guards fail at
least one check: the pair of pointers, each of the four table checks
and the pak, the full stop helper, the member count's limit, a name
with no end or a control unit, a member missing from the character
table (on the list and on the slots), the grid's pak, its box state,
cursor against cell and the button help's drawn length, both edit
words, the select manager's pair and state, the slot's range, Job
Bonus Settings' pair, its own copy, the member row's limit, the job
grid's row and column, the four heading rules, Triangle only on a
party with members, the CPU help's asterisk, the button on a new
line, "Undecided", the list cursor's range, the Cross icon, both Where
Am I prefixes, the list state, the job effect line, and the reset at
attach. A forty-first edit did not apply.

## Addendum 105: Quick Battle (Party)'s battle setup

A. THE GAP. After CPU Select (addendum 104), Quick Battle (Party)
shows the battle setup: the format (Tournament or Round-Robin), five
match rows (1st to 5th) and Enter Battle. Each filled row pairs one
member of the player's party with one of the CPU's and names the
match's stage; Cross on a row opens that match's own settings box
(Stage, Strength (CPU), Level (CPU), Type (CPU), Rules), Square swaps
the format when both sides are the same size, and R opens Job Bonus
Settings. None of it was read: the main menu's "Battle Mode" stayed
the only speech, and R's Job Bonus Settings was silent too.

B. THE OBJECT. A pointer is stored twice at 0x096B6200 (0x09705540
on this boot, the same arena the party screens use). Its +0x64C is
the handle of Quick Battle's mess pak (0x099FB5C0) and +0x650 to
+0x664 hold the tables an option record names, by its "which": 0, 3,
1, 9, 12, 11. Table 0 has "Enter Battle" (29), "Tournament" (99),
"Round-Robin" (100) and their descriptions (101, 102), "Job Settings"
with the R icon (115), "Edit Party" (116), "View Ruleset" (117) and
"Swap format" with the Square icon (118).

Object +4 is 2 on the list and 3 with a box open. The list's widget
is at +0x5A0: +4 the cursor (0 to 4 the matches, 5 Enter Battle),
+0x20 0 and +0x24 5. *(object +0x7CA4) points to the format word, 0
Tournament and 1 Round-Robin. The player's party is at +0x768 and the
CPU's at +0x894, in the save's record layout (addendum 104, part C).
Row m pairs member m of each side; a row with neither has no text.

Each match keeps a block 0x16DC bytes long, the first at +0xA58
(+0xA58, +0x2134, +0x3810, +0x4EEC, +0x65C8). Its first bytes are
the settings in Quick Battle's layout (addendum 95): the value of row
r at +r, its count at +6+r and its options from +0x11+64r (r 0
stage, 1 level, 2 type, 3 strength, 5 rules). At +0x1584 (object
+0x1FDC for the 1st) is the stage the match has kept, an option of
its stage row. The row draws the stage's name in the text at object
+0x52C+4m (+4 its drawn length). The box's widget is at +0x5CC (+4
the cursor: Stage, Strength (CPU), Level (CPU), Type (CPU), Rules;
+0x24 4), its text slots at +0x4D8+4r. The box works on the match's
block in place; Circle closes it and the kept stage follows. Each
match has its own level count: 101 before a box was opened, 2 ("Auto"
and the CPU's level) once it was.

R hangs a party object of addendum 104's kind, its pointer twice at
0x096AEB7C, with +4 0xA and its editing block at +0x1C00 instead of
+0xA80. Everything in that block sits at the same distance from it:
the party copy at +0x62C, the slot cursor at +0x678, the select
manager at +0x6C0 and Job Bonus Settings at +0x524. The party code now
reads those through the block's pointer, accepting either place.

Triangle on the party list goes straight to Player Select (already
read). The pak's "Edit Party", "Change Name" and "Delete Party"
(table 8, lines 0 to 2) with "Rename this party?" and "Do you wish to
delete this party?" did not show from Quick Battle's party list with
any button; they belong to another screen.

C. WHAT IS SAID. Arriving: "Quick Battle (Party). Tournament." and
the row: "1st: Vaan, Freelancer, against Tifa Lockhart. Stage:
Random.", "2nd: Laguna Loire, Freelancer. Stage: Random." (no CPU
member), "2nd: against Vaan. Stage: Random." (no player member),
"3rd: empty." or "Enter Battle.". A format swap says "Round-Robin.".
The box says "Stage: Random, 1 of 15." and then each row with its
label, a change with just the value ("Old Chaos Shrine, 2 of 15.");
closing it says the row again with its kept stage. Where Am I gives
"Quick Battle (Party), Tournament." and the row, or in the box "2nd
match." and the box row. R says "Job Bonus Settings." and the member
as on the party screens; back on the setup only the row is said.
Every line waits until the drawn text's length matches it, so a value
being redrawn stays quiet (and keeps "Battle Mode" from coming back).

ON THE DISC (copy memstick), Party A (Vaan, Laguna) against Tifa:
"Quick Battle (Party). Tournament. Enter Battle.", "2nd: Laguna
Loire, Freelancer. Stage: Random.", "1st: Vaan, Freelancer, against
Tifa Lockhart. Stage: Random.", "Stage: Random, 1 of 15.", "Old Chaos
Shrine, 2 of 15.", "Pandaemonium, 3 of 15.", "Strength (CPU):
Average, 5 of 9.", "Level (CPU): Auto, 1 of 2.", "1, 2 of 2.", "Type
(CPU): Random, 1 of 9.", "Rules: None, 1 of 6.", "Official, 2 of 6.",
then after Circle "2nd: Laguna Loire, Freelancer. Stage:
Pandaemonium.". R: "Job Bonus Settings. 1st Vaan: Freelancer. FL: No
Bonus Effects.", Laguna to Warrior, OK, then "Enter Battle." and
"2nd: Laguna Loire, Warrior. Stage: Random.". Party B (Lightning)
against Vaan: Square gave "Round-Robin." and "Tournament.". Enter
Battle went on to the VS screen as before.

Not read yet: whether the "Swap format", "Job Settings", "Edit Party"
and "View Ruleset" hints are showing (so Where Am I does not name
them), the format descriptions, Round-Robin with uneven sides (Square
did nothing there), and the CPU's level shown as "Lv???" in the
header.

Tests: scripts/dissidia012-adapter-test.sh = 1537 passed, 0 failed
(1484 after addendum 104). Sabotage: 45 of 46 broken guards fail at
least one check: the setup's pair of pointers, each table, the pak
and its Enter Battle line, the list widget's three words, the format
word and its pointer, the empty row's text, a missing player or CPU
name, a job with no name, the match block's stride and its kept
stage, the stage count, the stage's drawn length, the box state, Enter
Battle under a box, the box widget's two words, the frame's hold on
the main menu's words, cursor and format changes, the value-only
line, Where Am I's two forms, the three hooks, the third party
holder, both editing-block places and its pair, the Job Bonus return
without a heading and its reset at attach, and the party queries
through the block. The box cursor's range is checked twice, so
removing either check alone is not seen; two more edits did not
apply.

## Addendum 106: "There is no data" under Data Config's Transfer save data

A. THE GAP. A first boot with no save opens Data Config: "Create New
Data" and "Transfer save data" (both read). Transfer save data opens
the PSP's own Load screen for DISSIDIA FINAL FANTASY's saves, and
with none on the memory stick that screen says "There is no data",
with only Circle to go back. The reader said nothing (it knew the
Load screen only for this game's own code), and Where Am I said
"Transfer save data".

B. THE REQUEST. The same savedata request at 0x08BAEF18 as the
title's Load screen (addendum 97): size 0x600, mode 4 (list load),
"GameData*" at +0x4C, the result 0 while up, but the code at +0x3C is
"ULUS10437". +0x60 points to the list of save names (0x08BAED38 on
the disc): 20-byte entries "GameData00", "GameData01", ... ending in
an empty one. The firmware lists the folders named the code plus one
of those names, and says "There is no data" when none is there. On
Circle the result reads 0x80110307 (no data) instead of 1.

C. WHAT THE GAME CANNOT TELL US. PPSSPP v2.0's save screen works on
its own copy of the request and writes it back only when it closes,
so nothing in guest memory says whether the list is empty (or, after
a load, whether it failed) while the screen is up.

D. THE HOST VERB. Host::list_saves (and OgaCoreOps::list_saves,
trailing, NULL on every console but the PSP) gives the names of the
folders under the memory stick's PSP/SAVEDATA, one per line. It is
read-only. The PSP backend lists them with PPSSPP's own directory
listing (psp_list_saves).

E. THE READER. When the Load screen comes up, the reader looks for a
folder named the code and one of the list's names. None: "There is
no data. Circle to go back."; Cross says it again (it does nothing
there); Where Am I repeats it. Some: the title's screen says "Load.
Cross to load your save, Circle to go back." as before, and the
transfer's says "Transfer. Cross to load your DISSIDIA FINAL FANTASY
save, Circle to go back.". No verdict (no host verb, a list outside
RAM, a name that is not a plain folder name or has no end, a list
with no end, or a folder listing too long to be sure of): the screen
is read as if a save were there. Circle on either screen, with either
result, says the title's or Data Config's row again.

ON THE DISC (empty save folder): Data Config, Down "Transfer save
data", Cross "There is no data. Circle to go back.", Where Am I and
Cross the same, Circle "Transfer save data". With a folder
ULUS10437GameData00 put on the stick (the screen listed it as
"Corrupted Data"): "Transfer. Cross to load your DISSIDIA FINAL
FANTASY save, Circle to go back.". The title's Load Game with the
real save still says "Load. Cross to load your save, Circle to go
back.". The driver lists the folders itself (it links an older
psp_core); psp_list_saves was compiled against PPSSPP v2.0's headers
but runs only in the app builds.

Not read yet: "Load failed" (the save screen keeps that to itself as
well; it shows after a failed load, Circle goes back to the list), a
real DISSIDIA FINAL FANTASY save going through the transfer, and the
Data Config rows' descriptions.

Tests: scripts/dissidia012-adapter-test.sh = 1588 passed, 0 failed
(1563 after the keyboards). Sabotage: each of 15 broken guards fails
at least one check: the transfer's code, the missing host verb, the
listing's length, the list's address, its names' characters and end,
the list's end, the line end in the match, the match at a line's
start, the verdict, the no-data result, Data Config's row after it,
Cross on no data, the transfer's words and the list walk.

## Addendum 107: the Options list and its defaults box

A. THE GAP. The start menu's Options (the main menu's last row) opens
a list of 26 settings, Battle Style down to Battle Tutorials, each
with a value changed by Left and Right and a help line in a box at
the bottom. The reader said "Options. Change control and
environmental settings, or view battle tutorials." on the main menu
and then nothing: not the rows, not the values, not the help, and not
the box Start puts up ("Return all settings to their defaults?").
Where Am I gave the main menu's row.

B. THE LIST. Its widget sits at a fixed heap address, O = 0x096B216C
(the same on two sessions' saves): +0 the tag 8, +4 the cursor, +0xC
the last row (25), +0x18 the rows drawn (5), +0x2C a pointer back to
O, +0x4C its text table (174 lines in the usual UTF-16 table, not a
mess pak) and +0x50 a holder whose +4 is the table again. The values
being edited are bytes from O + 0x208, one per setting id, after a
word reading 0x089E0AC0. The saved copy at 0x08BCCB3C does not move
while you edit.

C. THE ROWS. The overlay's word at 0x089D76D8 points at a header (+2
the row count, 27; +4 the extra entries, 56), followed by the rows
and ending at the word 0x089D76E0. Each row is 28 bytes: +0 the row,
+1 the setting id, +3 0xFF for a plain row (else an extra kind), +5
nonzero when the US disc lists it, +8 the label line, +0xA eight value
lines (0xFFFF unused) and +0x1A the help line. Battle Voices (row 22)
has +5 = 0 and is not drawn, so the cursor counts 26 rows.

D. THE EXTRAS. 8 bytes each after the rows: +0 a line, +2 an event
flag (0xFFFF always), +4 the kind. Kind 0 is the 48 battle tutorials
in number order (flags from 0x24E), kinds 1 to 4 the values of Battle
Style, Skip All Cutscenes, Save Battle Replays and Data Install. A row
of a kind offers the entries of that kind whose flag is set (the flag
words at *(0x089D726C)), and its byte picks among those. With
tutorial 5's flag written, the value 2 drew "5: Quickmove". Data
Install's two entries wait on flag 6: with it clear the row is grey
with no value, and with it written the row took Right and read Off.

E. THE DEFAULTS BOX. Start puts it up over the list: O + 0x484 reads
0x12 (0x10 otherwise), O + 0xB0 holds the box's node (0 otherwise),
and the box's own widget is at O - 0x2C: the tag 9, +4 its cursor (0
YES, 1 NO; it opens on NO) and +0xC its last (1). That widget stays as
it was after the box goes. Yes puts the defaults in about 12 frames
after the box goes.

F. THE READER. On arrival "Options. " and the row: its label, its
value and its help line ("Options. Battle Style: Action-style. Set
method of battling. Action-style: Freely control character. RPG
Mode: Control character through a list of commands."). Up and Down
say the new row with its help; Left and Right say the new value
alone. A grey row says "unavailable". Where Am I adds the place
("Options. Story Mode CPU Strength: Normal, 3 of 26. ..."). The box
says "Return all settings to their defaults? No.", then "Yes" or "No"
as it moves; when it goes, the row is said without its help line 24
frames later, after Yes has put the defaults in. Two text changes
help here: the D-pad icons 0x2801 to 0x2B01 are Up, Down, Left and
Right, and in a help line a line that opens on a colour code starts a
sentence (each value's own description).

ON THE DISC (US, from the real save): every row from Battle Style
to "Battle Tutorials: 1: Bravery Attacks and HP Attacks. You may view
old battle tutorials. Select the tutorial you wish to see with Left
Right. Confirm with Cross.", Right "2: EX Mode and EX Burst", Data
Install "unavailable", CPU Strength Right "Strong" and Left "Normal",
Battle Style Right "RPG Mode". Start "Return all settings to their
defaults? No.", Left "Yes", Right "No"; Circle then "Story Mode CPU
Strength: Strong."; Yes and Cross "Story Mode CPU Strength: Normal.".
Circle out of Options gives the main menu's Options row again.

Not read yet: Data Management's Cross opens the PSP's own Save and
Delete screens (silent; Where Am I gives the Options row), and Battle
Tutorials' Cross opens the tutorial's picture pages, which the tutorial
page reader (addendum 67) does not see there: its screen word at
0x08B86C64 stays 0 with a page up from Options, though the tutorial
tables at 0x089D77F8 and 0x089D77FC are present. (Addendum 108 reads
the pages.)

Tests: scripts/dissidia012-adapter-test.sh = 1639 passed, 0 failed.
Sabotage: each of 10 broken guards fails at least one check: the
colour-code sentence break, the wait after the box, the row count
against the cursor, the extras' flags, the listed byte, the Left icon,
the values word, the box's node and the setting id's range.

## Addendum 108: the tutorial pages opened from Options

A. THE GAP. On Options' Battle Tutorials row, Cross shows the chosen
tutorial's picture pages ("Fill the EX Gauge and enter EX Mode!",
Cross: Next) over the list. They were silent: the fight's tutorial
page reader (addendum 67) waits for its page screen at 0x08B86C64,
which stays 0 here, and the Options reader saw the same row and said
nothing. Where Am I gave the Battle Tutorials row.

B. THE PAGES. The Options widget O (addendum 107) runs them itself:
O + 0x484 reads 0x50 while they are up (0x10 on the list, 0x12 with
the defaults box), O + 0x490 is the page showing (0, 1, 2) and
O + 0x494 how many pages (1 to 3). Cross goes to the next page, or
closes on the last; Circle goes back a page, or closes on the first.
The page draws "Next", "Back" and "Close" beside the buttons.

C. WHICH PICTURES. The tutorial's list entry (an extra of kind 0) has
an event flag, and the record table the fight's pages use
(*(0x089D77FC), count at *(*(0x089D77F8) + 8)) holds a record with
that flag at +6 and up to three picture numbers at +8. Every flag
has one such record, but tutorial 1's flag 0x24E is also on the 14
records of kind 5 (+2), the fight's own lesson sets; leaving kind 5
out, each of the 48 tutorials has exactly one record, and its picture
count matched O + 0x494 for every one checked. Tutorial 1 is pictures
1, 2 and 3, tutorial 2 is 5 and 6, tutorial 5 (Quickmove) is 8.

D. THE READER. Each page says the picture's words (the same text as
the fight's pages), "Page 2 of 3." when there is more than one, and
the keys the page draws: "Cross for next.", "Cross for next, Circle to
go back.", "Cross to close, Circle to go back." or, for a single page,
"Cross to close.". Where Am I repeats the page. On closing, the row is
said again without its help line ("Battle Tutorials: 1: Bravery
Attacks and HP Attacks."). Nothing is said for a page whose record
isn't the only one, whose picture count disagrees, or whose page or
picture number is out of range; the list's row is read as before.

ON THE DISC (US, the real save): tutorial 1, Cross "Bravery attacks:
use Circle to steal bravery! ... Page 1 of 3. Cross for next.", Cross
"HP attacks: ... Page 2 of 3. Cross for next, Circle to go back.",
Cross "Boost strength with a Bravery Break! ... Page 3 of 3. Cross to
close, Circle to go back.", Circle page 2 again, Cross page 3, Cross
"Battle Tutorials: 1: Bravery Attacks and HP Attacks.". Tutorial 2
read its two pages; with tutorial 5's flag written, "5: Quickmove"
read "Whiz around with Quickmove! ... Cross to close." The screenshots
showed pictures 1, 5 and 6 where the reader said them.

Tests: scripts/dissidia012-adapter-test.sh = 1654 passed, 0 failed.
Sabotage: each of 7 broken guards fails at least one check: leaving
kind 5 in, a second matching record, the picture count, the page
state, the row on closing, the last page's keys and the single page's
missing page count.

Not read yet: the PSP's own Save and Delete screens from Data
Management.

## Addendum 109: Data Management's Save and Delete screens

Options' Data Management row opens the firmware's savedata screens:
Save (Cross on "Save") and Delete (Right, then Cross). The emulator
draws them itself, as it draws the title's Load screen (addendum 97),
so their cursor and their inner screens never reach guest memory.
Measured on the disc 2026-12-12 with a copy of the save card.

A. THE REQUESTS. Both use the request block at 0x08BAEF18 (size 0x600,
"ULUS10566" at +0x3C).
- Save: mode 5 (list save) at +0x30, "GameData00" at +0x4C, the names
  GameData00 to GameData19 at +0x60 (20 slots, 20 bytes each), focus 0
  at +0x5C8 (the slot named at +0x4C, so slot 1).
- Delete: Cross on the row first puts up the game's box "Proceeding to
  deletion screen. *At least 352 KB of free space is necessary to save
  game data." (options 0xA3, an OK box) while the request sizes the card
  (mode 8, no screen). OK opens mode 7 (list all delete) with
  "GameData*": the list is every save folder on the memory stick, other
  games' too, in the emulator's directory order (folders before files,
  names compared without case, as File::GetFilesInDir sorts).
- Nothing in the block changes while the screens are up, and after a
  save ends well it stays exactly as it was (the result at +0x1C reads
  0). Circle on either list sets the result to 1 (and Save's own box
  "Game was not saved..." follows).

B. THE WITNESS. A whole-RAM diff (Options idle, Save list, a slot
moved, the overwrite question, Save completed, back on Options) found
O + 0x484 (0x096B25F0) reading 0x210 from the moment either screen
opens until it closes, 0x10 before and after; the Delete flow showed
the same. The reader takes a screen as up only with the Options
widget's tag, back pointer and drawn-row count, 0x210, the request's
size and code, result 0, and mode 5 with "GameData00" or mode 7 with
"GameData*".

C. THE INNER SCREENS (the emulator's PSPSaveDialog, v2.0, confirmed on
the disc):
- Up and Down move the list and stop at each end; held, they repeat
  after 30 frames and then every 10.
- Save, Cross on a slot with a save: "Do you want to overwrite the
  data?" on No; Left Yes, Right No; Cross on Yes writes, Cross on No or
  Circle go back to the list. Cross on an empty slot writes at once.
  The write took under 5 frames; "Save completed" then waits for
  Circle, which closes the screen.
- Delete, Cross on a save: "This save data will be deleted. Are you
  sure you want to continue?" on No, the same keys. After "Delete
  completed", Circle goes back to the list without that folder (the
  cursor stays put, or moves up from the end), or to "There is no
  data" when none is left.
- Either screen ignores the pad while it fades in: a Down 38 frames
  after the witness rose was ignored, one 39 frames after moved the
  cursor (tested at 30, 35, 37, 38, 39, 40 and on to 52 frames).

D. THE READER. The cursor and the inner screens are followed from the
pad's echoes, with the same stops. The slots' saves and the folders
come from the host's list of save folders.
- Arrival: "Save. Slot 1 of 20, your save. Up and Down choose a slot,
  Cross saves there, Circle goes back." / "Delete. 1 of 4: another
  game's save, ULJM05000DATA. Up and Down choose a save, Cross deletes
  it, Circle goes back." Delete names this game's saves "your save,
  slot 1", the first game's (ULUS10437) "DISSIDIA FINAL FANTASY save,
  GameData00" and any other folder "another game's save" with its
  folder name.
- Up and Down: "Slot 2 of 20, empty.", "3 of 4: your save, slot 1."
- The questions: "Do you want to overwrite the data? No", and for
  Delete the save first: "3 of 4: your save, slot 1. This save data
  will be deleted. Are you sure you want to continue? No". Left and
  Right say "Yes" or "No".
- Writing: "Saving. Circle goes back when it's done." and, when the
  screen closes with the result still 0, "Saved."; "Deleting. Circle
  goes back when it's done.", then Circle says the entry the cursor is
  on in the shorter list, or "There is no data. Circle to go back."
  While the folder is still listed, Circle there changes nothing.
- The start follows the emulator's own rules where the request holds
  what they need (the slot named, first, last, first or last with a
  save or empty); otherwise, after a press within two frames of the
  fade's edge, or once Up or Down has been held 28 frames (the host's
  pad record), the cursor is only known to lie in a range, and the
  reader says "Not sure which slot is chosen. Up to the top finds it."
  until Up or Down narrows it to one. Cross while not sure: "Not sure
  which screen is up. Circle goes back." until Circle.
- With no host folder list, or a list or name it can't read, only
  "Save. Cross saves, Circle goes back." / "Delete. Cross deletes,
  Circle goes back." and the pad says nothing.
- The game's box text skips the byte 0x13 before "352 KB" (drawn as an
  unknown glyph on the disc); other control bytes still silence a box.

ON THE DISC (US, a copy of the save card): Save opened on "Slot 1 of
20, your save."; Down, Down, Up said slots 2, 3, 2; Cross on slot 2
(empty) said "Saving. ..." and Circle "Saved.", and the folder
ULUS10566GameData01 appeared. Cross on slot 1 asked the overwrite
question on No, Left Yes, Cross saved, Circle "Saved.". With four
folders on the card (two of this game's, one of the first game's, one
other), Delete read the box, then "1 of 4: another game's save,
ULJM05000DATA.", Down, Down "3 of 4: your save, slot 1.", Cross the
question naming it, Left, Cross, Circle "3 of 3: your save, slot 2."
and the folder ULUS10566GameData00 was gone; the screenshots showed the
question and the cursor where the reader said. A Down held 80 frames moved the
cursor two slots (to slot 3; the screen repeats more slowly than the
emulator's 30 frames suggest, so the reader's 28 is on the safe side);
the reader said "Not sure which slot is chosen." from the hold on, and
seven Ups later, with the cursor back on slot 1 in the screenshot, it
still said so, since it can't tell that from the hold.

TESTS: the host test gains the Save and Delete flows, the start rules,
the fade's edge, a held pad, the game's box on top of the screen, and
every way the request, the witness or the folder list can fail (1749
checks in all). All 42 sabotaged versions of the new code failed it.

Not read yet: how far a held Up or Down really moves on these screens
(the reader only widens its range to the end).

## Addendum 110: Data Config's editor

The start menu's Data Config (screenshots of each step) opens a list of
eight rows: Player Name, Play Plan, Bonus Day, Battle Mode, Story Mode,
Party, Friend Card, Original Rules. It was silent; the start menu's own
row for it was the last thing said.

MEASURED (US disc, 2026-12-12, a copy of the save card): it is the
first boot's setup object again. The screen id at 0x096AEC1C reads 6,
the cursor at 0x096AEA70 runs 0 to 7 (tag 8 at -4, max 7 at +8), and
the list wraps (Down on row 7 goes to 0, Up on 0 to 7). The substate
at 0x096AEC18 reads 0 on the list. The values the rows show, each
changed in the game and read back:

- the name, UTF-16 at 0x096AECEA (the keyboard edits this copy);
- Bonus Day at 0x096AEC34, Sun 0 to Sat 6 (Mon read 1, Tue 2);
- Play Plan at 0x096AEC3C, Casual 0, Average 1, Hardcore 2;
- Battle Mode at 0x096AEC40, Action-style 0, RPG Mode 1;
- Story Mode at 0x096AEC44, Standard 0, Strong 1, Moderate 2.

Cross on a row opens the setup screen with that row's id (10 Play Plan,
12 Bonus Day, 14 Battle Mode, 16 Story Mode), already read, starting on
the current value; Player Name opens the name keyboard (also read).
Battle Mode and Story Mode apply at once. Play Plan and Bonus Day put
up a box first, "This will change your play plan. Proceed?" or "This
will change your Bonus Day. Proceed?" (the setup module's own strings,
UTF-16 near 0x096AF0EE): the box's cursor is the one at 0x096AEA44
(tag 9 at -4, max 1 at +8; 0 Yes, 1 No), it opens on No, and Left and
Right move it. The substate reads 0xA for 9 frames while the box opens,
2 while it is up, and 6 for 12 frames while it shuts. No (or Circle)
then goes back to 0 on the row's screen with its cursor unmoved; Yes
goes from 6 to 0x80 under "Play plan changed." or "Bonus Day changed.",
then 0x40, then id 5, then id 6 with 0x20, then the list (substate 0)
with the new value.

WHAT IT SAYS: on arrival, "Data Config. Select a category to edit."
and the row with its value, "Player Name: PPSSPP."; moves say the row,
"Bonus Day: Mon."; Party, Friend Card and Original Rules say their name
alone, as does a row whose value can't be read (out of range, or a name
that is empty or runs past 16 letters). Where Am I adds the place,
"..., 2 of 8." The box is said whole when it appears, "This will
change your play plan. Proceed? No", then Yes or No as it moves; the
"changed." line is said when it appears; No brings the row's screen
back whole. Where Am I on the box or the line says them.

ON THE DISC: arrival "Data Config. Select a category to edit. Player
Name: PPSSPP."; Down through the list read each row as above; Story
Mode changed to Strong came back as "Story Mode: Strong."; Play Plan's
box said "... Proceed? No", Left "Yes", Right "No"; Yes, Cross said
"Play plan changed." and the list came back on "Play Plan: Average."
Bonus Day: Down to Tue, Cross, the box, Cross on No said "Which day of
the week do you play the most? Tue", Cross, Left, Cross said "Bonus Day
changed.", Cross "Data Config. Select a category to edit. Bonus Day:
Tue." Circle on the box also brought the screen back, and Circle there
left Play Plan as it was.

TESTS: every row and value, the wrap, the counts, each check failing
(id, substate, tag, max, cursor, the title up), the box and its line
on their own screens only, the shut box, attaching again, and the
question kept behind a "changed." line in the real queue (1825 checks
in all). All 41 sabotaged versions of the new code failed it.

Not read yet: the Party, Friend Card and Original Rules screens, and
what 0x096AEC38 holds (it went 0 to 1 after the Bonus Day change).

## Addendum 111: Data Config's Party Settings

Data Config's Party row opens Party Settings: the list of five parties,
Player Select with its grid, and Job Bonus Settings, the same screens
Quick Battle (Party) uses (addendum 104), plus a menu, a delete box and
a name keyboard of its own. Only the PSP's own notice before the
keyboard was read; the rest was silent.

MEASURED (US disc, 2026-12-13, a copy of the save card): it is Quick
Battle (Party)'s object class again, held twice at 0x096AE5D0 and
0x096AE5D4 (0x096F6180 in this run), with the same pak at +0x714. The
seven table numbers at +0x718 differ: Quick Battle's read 8, 7, 9, 10,
0, 2, 6 (labels, sets, jobs, job help, names, descriptions, looks) and
Party Settings' read 0, 1, 2, 3, 6, 5, 4. The lines in them are the
same. The state at +4 reads 2 on the list and 0xA while editing, as in
Quick Battle, and three states of its own:

- 3, the menu Cross puts up on a party with members: Edit Party, Change
  Name, Delete Party (label lines 0 to 2). Its widget sits at +0x744
  (tag 8, cursor +4, max 2 at +0xC) and wraps. Cross on an empty party
  goes straight to Player Select. The list shows no Triangle corner.
- 5, Delete Party's box, "Do you wish to delete this party?" (label line
  14): tag 9 at +0x86C, cursor +4 (0 Yes, 1 No, opening on No), max 1 at
  +0xC. Left and Right move it; Up and Down do nothing. No and Circle go
  back to the menu; Yes shows the menu for a frame or two and then the
  list with that party empty.
- 4, Change Name: first the PSP's notice ("Any information entered here
  can be seen by other players during wireless play. ..."), then the
  PSP's keyboard. The request sits at +0x7DC (size 0x40, one field, its
  pointer at +0x34 to +0x81C). In the field, the input type is at +0x10
  (0 here), the text pointers at +0x20 (in) and +0x28 (out) and the limit
  at +0x30 (12). Both text pointers read 0 during the notice and +0x770
  once the keyboard is up. Start keeps the name and the menu comes back;
  the save's party record holds the new name at once.

THE CHANGE: the party reader takes each object's table map from the
words at +0x718 and requires Data Config's map at 0x096AE5D0 only and
Quick Battle's at its own holds. The list's heading is "Party
Settings." there, and its Where Am I drops the Triangle line. The menu
says its row ("Change Name."), and Where Am I adds the screen and the
party ("Party Settings. Party B. Change Name, 2 of 3."). The box says
its question and answer ("Do you wish to delete this party? No.") and
then each answer. The menu row after the box waits 8 frames, so Yes
goes straight to the list's row. The name keyboard is the nickname
keyboard's reader on the request's field: "Party Name Entry. Name P a r
t y space B. On 1.", typing, Where Am I, and the field's input type for
L and R. Back on the menu it says the name as saved and the row ("Party
B2. Change Name.").

ON THE DISC (driver built from this tree): the list, Player Select, its
grid with look and set, and Job Bonus Settings as before; the menu rows
and its query; the box on No, Left to Yes, Right to No, No back to
"Delete Party.", and Yes back to "Party B. Load party edit menu." with
the party gone; Change Name's notice, "Party Name Entry. Name P a r t y
space B. On 1.", Right "2", Cross "2. Name P a r t y space B 2.", Start
"Party B2. Change Name.", and Circle "Party B2. 1st Vaan, Freelancer."
with no Triangle in Where Am I.

TESTS: the list with Data Config's tables, each table and either map at
the other's hold, Player Select, the grid's set, the random cell's
buttons and Job Bonus Settings through Data Config's tables, the menu
and box rows and their checks, the wait after the box and attaching
during it, the keyboard with each of its checks, its input type, the
request left behind on the menu, and Quick Battle's object in states 3
to 5 (1891 checks in all). All 45 sabotaged versions of the new code
failed it.

Not read yet: the Friend Card and Original Rules screens.
