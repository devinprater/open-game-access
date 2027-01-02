# Open Game Access — next work

## Product work

- [x] **The static recompilation landscape surveyed (2026-10-12).**
  `docs/research/static-recompilation-landscape.md`. Trigger: Devin pointed at
  `snuri00/psp-web-recomp` and `snuri00/ps2-web-recomp`. Findings that change our reasoning:
  every major console now has a translator (N64Recomp, XenonRecomp, DolRecomp, PSXRecomp,
  PS2Recomp, PSPRecomp, xboxrecomp, 3dsrecomp, SwitchRecomp) and most have shipped
  player-facing ports; the third family from `budokai3access-lessons.md` is now the busiest
  area of new work. ⭐ **The mechanism difference is the point:** every framework has an
  intended door for outside code and the door is a *named symbol*, not a RAM address —
  XenonRecomp's override-with-weak-linking plus mid-asm hooks, N64Recomp's single-file
  output mode (its `patches.func`/`patches.hook` are documented as still unimplemented),
  Zelda64Recomp's `RecompModTool` mod framework, PS2Recomp's game-override hooks, and
  BlueWake's option-sites and hook sites. ⭐ **And the JIT wall is not a wall on this route:**
  `chrissotraidis/bluewake` runs Wind Waker natively on iPhone (arm64, iOS 17+, no JIT,
  Dolphin-derived runtime, player builds their own IPA from their own disc) — the same wall
  our PSP, DS and N64 cores hit under interpreters. Price: one game at a time.
  ⛔ **No screen-reader mod exists for any recompiled port except Budokai 3 Access**; the
  other accessibility mods in this space (blind-starship, Diablo Access, Silence) attach to
  source ports. ⛔ **Nothing was run** — repo notes are read, not measured. One sweep
  returned 114 matching repositories, many machine-generated and single-author: judge by
  running, never by stars. Watch trigger: a second BlueWake Builder profile would prove the
  pipeline reusable for other games.

- [x] **The field-mode CUE RENDERS — the first audio proof of the radar (2026-10-11).**
  `scripts/cue-field-drive.sh` drives the game into the story field through the real PSP ABI and
  writes a savestate THIS build wrote (7,414 frames); `scripts/cue-field-capture.sh` loads it, flies
  a circle, mixes the beacon into the game's own audio. Measured: 458,640 frames / 14.0 s, kind=2
  (CITY), 780 Hz timbre, mean pan +0.497 over 840 cued frames, 20 pulse rises in 14 s = 1.43/s,
  which is the encoder's own arithmetic for a target 4268 units away clamped at FIELD_FAR (1.2 Hz).
  Checked against the bytes: Goertzel 246.9 at 780 Hz, 16.8 at 520 Hz, 2.2 at 1000 Hz.
  ⭐ **Five bugs, four of them in the harnesses** — the game's "Save completed" dialog wants CIRCLE
  and no run pressed it; two liveness oracles disagreed and the drive's was the wrong one; a
  readiness check ran before a single frame; the pulse counter counted the carrier; and a 44-hour
  orphan process was found still running. Full write-up: `docs/research/dbzar-field-cue.md`.
  ⛔ **OPEN, not pretended otherwise:** only the FAR end of the distance scale is exercised, the
  damage bands still need an enemy to attack a city, and no device has ever played the cue.

- [x] **Budokai 3 Access (native PC port) studied and written up (2026-10-10).**
  `docs/research/budokai3access-lessons.md`. Source reading of
  `BlindChallengerX/Budokai3Access` v1.0 (C, MIT, released 2026-10-10), a screen reader mod for
  Budokai 3 HD running under NovaPowers' ReXGlue static recompilation of the Xbox 360 game.
  ⭐ **It is a third family, and the survey has no row for it:** native C inside a recompiled
  console binary, hooks placed at GUEST PowerPC addresses resolved through the runtime's host
  pointer table, big-endian guest reads behind a validated page cache. Neither Family A
  (in-process .NET calling NVDA) nor Family B (emulator-driven). Mechanism does not transfer;
  the guest/host discipline does.
  ⭐ **Findings worth keeping:** text-as-textures solved by the same offline catalog rule we use
  (BT2 and this mod converged on it independently); the first shipping dwell/expiry numbers for
  "speak only what stays on screen" (120 ms drawn before speaking, 400 ms gone before
  forgetting); a screen-ownership rule (control-hint lines never auto-read, whole texture packs
  muted where a menu reader owns the screen); a tone can time an input, not just locate a thing;
  timbre repeating the pan channel.
  ⛔ **Open, not folded:** the 120/400 pair and the ownership rule belong in
  `docs/design/announcement-queue.md`; the audio findings wait for an input-timing screen.
  Nothing was playtested — no game data on this host.
  ⛔ **The PC install itself is parked and cannot finish:** `C:\Users\Devin Prater\Games\DBZ3\game`
  holds port v1.4.2.3 (the version the mod names; 1.4.3.1 is newer and unmatched) plus Budokai 3
  Access 1.0 installed and repaired — loader in place, keyboard controls on, sound delay reduced,
  each confirmed in the mod's own `launch.log`. What it waits on is Xbox 360 game data
  (`default.xex` plus the `us\` archives). The 360 store closed in 2024, so the only legal source
  is a disc Devin dumps himself. Checker written for that day:
  `C:\Users\Devin Prater\Games\DBZ3\check-game-files.py` (verifies against the port's
  `baserom.md` hashes, one line per problem).

- [x] **In-game debug channel — BUILT (2026-11-24).** `Core/debug_channel.h`, hosted by
  `Core/pokecore.cpp`; design and commands in `docs/design/debug-channel.md`. A `cmd.txt`
  saved into `oga-debug/` (iOS Documents, Android external files) runs against the live game:
  `peek`, `poke`, `watch`, `pad`, `wait`, `count`, `trace`, `status`, `speak on`. Replies go to
  `replies.log` and the reading log; iOS's Reading log screen also takes typed commands.
  Works on every console pokecore runs (DS, GBA, NES, SNES, Genesis, PSP on iOS); `poke` where
  the backend has a write path (DS RAM, SNES, PSP); `count`/`trace` on the GBA through real
  mGBA breakpoints. Tested against a fake console with sabotage proofs
  (`scripts/debug-channel-test.sh`, in CI).
  Left over, each its own item: watchpoints that name the WRITER (below); `count`/`trace` on
  the PSP (the PPSSPP exec-hook item); Game Boy and PSP on Android, which run their own hosts.

- [ ] **Debug channel: watchpoints that name the writer.** Today `watch` reports a value change
  once per frame. Budokai 3 Access names the instruction that wrote it, which is what finds the
  routine behind a value. mGBA's `mWatchpoint` can do this for the GBA through the same
  debugger `gba_set_debug_hook` already attaches; PPSSPP's MemChecks can for the PSP, but only
  on the classic interpreter. No console needs it for a feature today.

- [x] **Give OGA a file-driven RE workbench, the way Budokai 3 Access has one.** (Done as the
  in-game debug channel above; the original note is kept for its RetroArch measurements.) Its `cmd.txt`
  channel is read while the game runs and offers call counters on every function, per-function
  traces with the argument registers, hardware watchpoints that name the WRITER of an address,
  poke, and `pad BUTTONS MS` controller injection so a menu can be walked with no hands on the
  pad. Our equivalents are split across the PPSSPP WebSocket debugger, BizHawk Lua and one-off
  `scripts/*-live-addresses.mjs`; the piece we lack is one channel the blind player can drive
  WHILE playing. See `docs/research/budokai3access-lessons.md` §6.
  ⭐ **Half of it is now measured — with someone else's code, not ours.** RetroArch's new
  MCP server (`docs/retroarch-mcp-harness.md`, evidence in
  `docs/evidence/retroarch-mcp-core-sweep.txt`) gives controller injection with no hands on
  the pad (`SET_INPUT`), exact frame stepping (`RUN_FRAMES`), liveness (`GET_STATUS`,
  `GET_LOG`) and real address reads on four cores: Mesen (NES), Mupen64Plus-Next (N64),
  Beetle PSX HW (PS1) and mGBA (GBA), each confirmed by pulling bytes out of a real address.
  ⛔ It reads nothing on melonDS, ppsspp, snes9x, genesis_plus_gx or flycast — those
  cores never declare a memory map — so **no existing adapter can move onto this route**;
  the DS and PSP adapters keep their own vendored cores. The driving half is
  frontend-level and works on every core, including those two. Next experiment if it is
  worth one: ask Mesen the same NES addresses `nes_adapter` reads, and compare.

- [x] **DBZ: Shin Budokai - Another Road (PSP) STORY MODE reader — the FIELD MODE (2026-10-08).**
  Another Road's story mode is not a menu: the player flies a map and must keep the cities
  on it alive. That mode now has an adapter, `Core/dbzar_adapter.cpp` (game id `ULUS10234`),
  answering the questions a blind player actually has — the lowest-health city first, how
  many are critical or hurt, the live enemy count, the full city list worst-first, and the
  nearest city in distance bands — plus one frame event: a city crossing a damage band.
  The bands are the GAME'S OWN (80 / 50 / 30 percent), read out of `FUN_0001a90c`'s three
  ratio comparisons, so no spoken number is invented.
  ⭐ **The addresses came from LIVE memory, and that is the finding worth keeping.**
  `EBOOT.dec` is RELOCATABLE (`.rel.text` patches `lui`/`addiu` pairs on load), so the
  static `addiu r18, r18, 0x1780` is an ADDEND, not the address: the field arrays really sit
  at `0x08A852D0` (entities, 37 x 0xF0) and `0x08A876B0` (cities, 5 x 0x70), about 2 MiB above
  their static values. Both accessors were disassembled live to confirm them, and
  `scripts/dbzar-live-addresses.mjs` is committed so the next person does not re-derive it.
  Full map: `docs/research/dbzar-field-mode.md`.
  Tests: 328 checks in `Core/dbzar_adapter_test.cpp` via `scripts/dbzar-adapter-test.sh`,
  wired into `adapter-tests.sh`; mutation-proved (wrong bands, shifted base, removed mode
  gate, wrong stride, unordered list, empty slots as present must each fail). The new TU is
  in the SHARED list (`scripts/core-sources.sh`) and in every hand-written per-adapter list.
  Field-mode remainder (2026-12-23, `docs/research/dbzar-field-remainder.md`): city names from
  the MSG_AR_CITY container (city +0x04), player-side field health (entity +0x5C/+0x60) with
  80/50/30 bands, the mission countdown (`limit*60 - tick` from AR state 0x08A8A6E0, the same
  arithmetic the HUD timer draws), Clear Condition and Mission text from the loaded MSG
  containers (chapter index 0 live-verified), and the side split fixed to the game's own entity
  slot ranges (Dabura is slot 3 team 1 — the old `team >= 2` count called him a player).
  ⛔ STILL OPEN, and not pretended otherwise: WHICH enemy is attacking a city (the proximity test
  returns a boolean and never stores the entity; entity +0x80 bit 0 is only a transient in-range
  bit), the Senzu Bean counters (not found; the ally read says "Senzu count not tracked yet."),
  the clear/mission index mapping beyond chapter index 0 (refused), the mission pass/fail
  state, and any field-mode audio beacon.

- [x] **Birth by Sleep: the title-menu gate fires before the title is interactive (observed 2026-10-21).**
  With the converted ISO in the host core, the adapter is ready at frame 540 and says "Title menu.
  New Game, 1 of 3" while the framebuffer is a white transition; three Down taps never moved the
  cursor and the reader repeated New Game. The gate (submenu pointer 0 plus a valid cursor and
  count) is satisfied by values that survive the intro and the save-data prompt. It needs a
  positive "the title menu is on screen" witness, not another inference. Until then the first menu
  line can arrive early and navigation can be silent even though the rows and camp menu are mapped.
  **FIXED locally 2026-10-22 (not yet pushed).** Root cause: TITLE.ELF writes the title count and
  cursor when the title struct is built — before the boot logos finish — so the old gate fired at
  the Disney logo fade and stayed fired through the logos, the opening movie and the title fade-in.
  Bench proof (khbbs-titlegate, six cold boots, two profiles, skip and no-skip paths): the positive
  witness is a triple in the title struct — flow phase u32 @ 0x09920CD0 == 3 (1 = logos, 2 = movie),
  title step u8 @ 0x09920D98 == 4 (menu idle; 3 = fading in), fade word u32 @ 0x09920F44 == 0
  (settled). The step reaches 4 and the fade word zeroes in the same few frames, and the cursor
  answers the next D-pad tap after that event on every boot; every probe before it failed. The
  difficulty round-trip leaves all three in their title state, so the gate reopens on return.
  OnTitleMenu() now requires all three; host test 101 checks (five new plants cover the logo,
  movie, fade-in and unsettled-fade fakes), full suite green, live bench re-run: ready() now
  stays false until the title actually answers input. Side finding, NOT fixed: on these cold
  boots the difficulty object sat at 0x09922ED0, +0x20 from the address OnDifficulty() checks
  (0x09922EB0, fixture lineage) — the exact-pointer difficulty gate may fail closed on cold
  boots; worth its own hunt.
  **Difficulty side finding FIXED locally 2026-10-22 (not yet pushed).** Bench hunt
  (khbbs-diffgate, three boots per lineage plus the hunts 4-5 dumps): placement is
  deterministic per profile — no system data (title count 3) → object at 0x09922EB0; system
  data present (title count 4, Trinity Archives; SYSTEM.DAT alone drives it, removing the
  game slots changed nothing) → 0x09922ED0, because that title leaves one extra 0x20 heap
  block ahead of the object, present from title-build time. The old gate read zeros at its
  fixed addresses on the system-data lineage, so the difficulty select was entirely
  unspoken on those boots. OnDifficulty() now follows the submenu pointer, verifies the
  object's header words (u32 @ +0x00 == 0xFFFFFFFF, u32 @ +0x0C == 0x08B90160 — identical in
  all nine difficulty-open dumps across both lineages) and reads cursor/count at +0xF6/+0xFA
  from the base. Host test 108 checks (seven new plants: the shifted base speaks, the
  confirm-dialog count 2 fails closed there, an impostor block fails closed, half an
  identity fails, the full identity at a third address passes); full suite green;
  test-strength PASS (109 sites, floor 97). Live bench re-run: the fixed adapter speaks the
  difficulty screen end-to-end on BOTH lineages. During the confirm dialog the count word
  reads 2 on both lineages, so the gate closes there exactly as the old gate did on the
  lineage where it worked.
- [x] **Birth by Sleep: camp menu cursor cross-boot audit (done 2026-10-22, local only, not pushed).**
  Question left by the difficulty hunt: do the camp cursors shift on cold boots of either
  profile lineage? Bench khbbs-campgate (cold boot -> Continue -> load -> field -> camp,
  std + nosys). Answer in two parts. (1) Cold boots do NOT shift the camp heap: a session's
  first camp build lands on the fixture addresses on both lineages and every cursor tracked
  live walks. (2) But the camp screen objects RELOCATE within a session — every dive/return
  cycle rebuilds them at fresh heap addresses (main object 0x099195F0 -> 0x0992E020 ->
  0x0992E0C0; slot widget 0x09925170 -> 0x09922CF0 on visit 2), so the fixed addresses went
  stale from the second build on. Fix: all camp reads follow the game's per-session screen
  registry (0x09919264; slot 3 = main object, slot 6 = decks object, class-tag verified:
  0x08BAD400 / 0x08BA59D0) and the decks object's child chain (slot screen @ +0x9C, tag
  0x08BA29E0; slot widget @ +0x84; slot cursor +0x66, count +0x6A, tab +0x134, inventory
  +0x138) — CampMainObj / CampDecksObj / CampPaneObj / CampSlotWidget in khbbs_adapter.cpp.
  Audit also caught a live bug: the decks-submenu word churns under the slot list on cold
  boots (same-frame and delayed variants; cg-std1/3/4 demoted to "Meld Commands, 2 of 5"
  through the slot list) — arrival now outranks the sub word and the SlotList/Inventory
  branches ignore sub moves. Host test 128 checks (relocation plants at the real cycle-2
  addresses + a registry impostor); full suite green; test-strength 129 sites vs 97 floor.
  Live-verified on the locator build: full flows on both lineages (cg-std6, cg-nosys3),
  main/decks epoch walks (cg-p8b), slot/inventory on visits 1 AND 2 on both lineages
  (cg-p9b, cg-p9nosys). Detail: RE doc section "Camp menu cold-boot audit + RELOCATION fix".
- [x] **Birth by Sleep: app-exposure audit + Mirage Arena Hub landmark guide (done 2026-10-22, local only, not pushed).**
  Every Core khbbs feature checked against the app surface. Present: title,
  difficulty, field and camp speech ride the input bridge's automatic menu
  echoes (D-pad edges forward to every adapter, ungated by the button list)
  plus the Where Am I and Menu status buttons; the foe and lock queries are
  the Next Ally / Next Enemy buttons; the beacon's cue snapshot is polled
  generically (poke_cue_snapshot). Deliberately NOT buttoned: the PrevAlly /
  PrevEnemy / NextUnactedAlly self readout — the shared Swift labels would
  misdescribe it, and Where Am I already speaks the same field line. One real
  gap found and fixed: Guide. The Hub's proven landmark table
  (~/workspace/games/kh-bbs/hub-landmarks.md, from the room's .olo spawn data)
  is wired as CmdHubGuide behind Command::Guide, with .guide added to the
  Swift supported list for khbbs: in world 15 room 1 it speaks only the
  current floor's landmarks (platform z < -20: Save point, Transporter;
  lobby: Arena terminal, Moogle Medal Shop, Transporter), each with its
  distance and — once a movement leg sets the facing — a clock bearing in
  DBZ: Another Road's form ("3 o'clock" / "straight ahead"); no facing means
  distance only. Silent outside the Hub, while camp is open, when the two
  location copies disagree, and when the position cannot be located.
  Registry coverage/notes updated to name the guide. Host test 140 checks
  (12 new plants: both floors, bearings, the z split, the silent states);
  full suite green; test-strength 141 sites vs 97 floor — raising the
  baseline is owed at push time. The Swift change is one list entry plus a
  comment; swiftc is not installed on this VM, so CI must verify the Swift
  build.
- [ ] **MK Unchained may simply be sluggish on iOS, not in OGA (observed 2026-10-21).**
  RetroArch from the App Store is just as sluggish on the same phone, so the delay is not this app's
  input or audio path. OGA pins PPSSPP f293b10fb2 (2026-09-19); RetroArch ships its own core, so the
  common factor is iOS 27.2 plus the PSP core, not one frontend. OGA's own numbers: menus 60 fps
  (avg 5 ms, p90 11 ms), a fight around 26-30 fps with the old frameskip; with frameskip removed the
  tick rate is 60 but the game still decides how fast it runs. ⚠ At 26 emulated frames a second the
  core produces only 26/60 of a second of audio per wall second, so no queue can stop the stutter —
  it can only smooth jitter. Next: compare another PSP title (Dissidia, Birth by Sleep) in OGA and
  RetroArch, and re-test after an iOS or PPSSPP update. Do not call the remaining stutter an OGA bug
  until that comparison exists.
- [~] **MK Unchained: speak the tower, so the next opponent is known (first-fight tower wired 2026-11-07, not yet run on a device; 'after a win' still open).**
  2026-11-07: after P1 locks, the P2 id word 0x08D92A2C is already written while the tower pans
  (see mortal-kombat-unchained.md, 'The arcade tower'). `OnTower()` speaks "Next opponent: <name>".
  Still to do: sample the tower AFTER a won fight, and check the round word clears between matches.
  Older note follows.
  After a win the game shows the next fighter on the tower before the match, and today the adapter
  says nothing there. Feasible, but not mapped: the opponent-select screen that precedes it already
  fails the same way (a third fighter table; holder 0x090E7850 with the static cursor still on P1),
  and the fight struct's P2 id cannot be trusted on menu screens (measured 0 on the matchup screen).
  Next: a live capture on the tower — screenshot plus a state dump at the moment the next portrait
  is shown — then find a word that matches the roster index and changes when the opponent changes.
  Speak it once on entry as "Next: <name>", and keep it silent if no index is proven.
- [x] **MK Unchained: a proximity click that quickens as you close on the opponent (MK1 2023 style) (2026-11-17, host-tested; positions measured live in PPSSPP, not yet heard on a device).**
  Each fighter block holds a pointer to its actor (P1 0x08D929C4, P2 0x08D92A30); the actor's
  x/y/z floats sit at +0x20. `mku_cue_snapshot` now returns a lock (state 2) with the x/z gap,
  rescaled from the arena's ~1..10 units onto the synth's 4..45 band so `CueSynth` is unchanged.
  Silent outside arcade/versus fights, while paused, and whenever a pointer or coordinate fails
  its range check. Still to do: hear it on a device; Konquest bouts have no mapped actors.
- [~] **MK Unchained's SECOND-PLAYER character select (Practice; wired 2026-11-07, host-tested, not yet run on a device).**
  2026-11-07: the opponent grid's holder steps like the P1 tables and the index is recovered by
  climbing the table (no static word exists). Speaks "Opponent: <name>, row, column". Check Versus too.
  Older note follows.
  The first grid is read, but after P1 locks a fighter the opponent grid is a
  second screen with its own state. Measured live from the 9:34 recording: P1
  Shao Kahn versus P2 Tanya, while the static cursor still held 24 (P1's pick)
  and the holder read 0x090E7850, an object in a third table. ready() was false,
  so the app sat on "reader loading" and the opponent was never named. Next:
  diff RAM while moving the P2 cursor (it is not 0x08C1B3B0), find its holder,
  gate it like the other two tables, and speak the opponent on entry. Then
  re-check the fight ids against that selection.
- [x] **Another Road's menus, pause, cutscene dialogue and 1v1 battle reader (done 2026-12-24; was open 2026-10-21).**
  The front-end menus (main, Arcade, Z Trial, Profile Card and its children, Options and
  submenus, toggle values), character/partner select, Stage Select, Team Edit / Customize /
  Booster Album, battle and field pause menus, the post-battle result panel, story cutscene
  dialogue (live line tracking) and the 1v1 battle HUD are read from the game's own
  structures and host-tested; see `docs/research/dbzar-adapter-gaps.md` and
  `docs/research/dbzar-menus-adapter.md`. The app wiring exposes the same commands on iOS and
  Android. RELEASED as v0.6.9 (2026-12-24) with the APK and IPA attached from its own tag.
  Still open: Chapter Select node names/flags, the Booster pick screen, sound-volume
  slider values, the "+Zenie" result row, story speaker names, and battle
  intros/guard-breaks/counters/ring-out/in-fight distance; the on-device speech/cue check
  (iOS and Android, no phone has run the reader yet).

- [x] **DBZ: Tenkaichi Tag Team (PSP, ULUS10537) reader and app wiring (shipped in v0.6.10; gap-closure release v0.6.11 on 2026-12-26; reader speech heard on an Android emulator, physical phone/TalkBack/iOS and cue tones open).**
  The Core adapter `Core/dbztt_adapter.cpp` (registry id `dbztt`) speaks the battle (four
  heap-located fighter slots with health and ki, lock-on target, timer, combat bands, named
  fighters and result stats), the live-mapped menus (Main Menu, 1P pause, post-battle,
  Battle Selection, Training, Yes/No confirm, Customize, Character Select roster and Custom
  panel, team setup, Free Battle lobby, MAP SELECT carousel), the Dragon Walker field
  (position, measured heading, screen predicate), story cutscene dialogue and narration with
  the game's speaker names, the field "About Mission" tutorial pages, and the live mission
  title/objective list. Everything was read live in PPSSPP with RAM dumps and screenshots,
  and the host suite `scripts/dbztt-adapter-test.sh` (570 checks) covers it. Since v0.6.10
  the gap-closure cards added: battle intro calls and lock-target distance; live-verified
  story-battle team membership; field HUD numbers (health, ki, senzu, union stock) and the
  objective distance and compass bearing; a cue snapshot (battle lock beacon, health-pitched
  hit beeps, ki-full earcon, field objective beacon) polled on both platforms; the remaining
  menus (Map Select settings values, Dragon Walker chapter select, LOBBY per-slot values,
  in-battle tutorial pages, pause row counts, system message dialog, Customize stat gauges,
  Select Form/Color, player name entry); and the story remainders (line counts from validated
  script runs, About Trial Adventure pages, mission-gap refusal, narration has no speaker).
  iOS's `AdapterCommand.supported("dbztt")` and the generated Android
  `AdapterLibraryData.kt` expose the same nine commands in the same order: Where Am I,
  Next/Previous item, Previous/Next value, Status, Next waiting ally (the re-read key), Name
  entry (game toggle 3, added in v0.6.11 as a re-read key) and Copy state to log.
  Gap map: `docs/research/dbztt-adapter-gaps.md`; research log:
  `docs/reverse-engineering/dbz-tenkaichi-tag-team.md`. Still open: the Dragon Walker field
  pause menu is not tracked, entering the chapter select screen itself answers "This menu is
  not tracked yet.", Multiplayer room screens and the Option menu rows are unmapped,
  guard-breaks/counters/ring-out bounds are scoped negatives, the roster-cell lock flag is a
  negative, Select Form/Color refuse outside Free Battle/Training, the Trial Adventure
  reward list and story-battle result narrative are dropped, the attract-demo battle
  re-speaks the lineup as its timer falls, and a physical phone, TalkBack's screen-reader
  path, iOS VoiceOver and the cue tones are not proven on hardware. Shipped in v0.6.10 and
  again in the v0.6.11 gap-closure release (CI-built iOS IPA and Android APK attached to
  the tag).
  On-device speech check (2026-12-26): OBSERVED on an Android 14 x86_64 emulator with the
  current main build (`4dcb477`) — real reader speech for battle (lineup, Ready/Fight,
  lock-on, health/ki bands, countdown, result menu), Main Menu rows with position,
  Yes/No confirm, Dragon Walker chapter select, story narration and named dialogue,
  mission/tutorial pages, and field Where Am I (position X 930 Y 0 Z 950, health/ki/senzu,
  objective bearing). Details in `docs/research/dbztt-adapter-gaps.md`.
  Fresh-boot title-screen fix (2026-12-26): on a fresh install the Main Menu was
  unreachable because the Title menu (START: New Game / Load Game / Install Data, layer
  vtable 0x08A8E850, cursor +0x94, settled state +0x48/+0x4C/+0x50 = 5/4/5) was untracked
  and ReadMenu returned kMenuNone. The adapter now reads the Title menu, says "Title
  screen. Press Start to open the menu." on the Press-START splash, reads the boot
  autosave and first-run notices (message popup class 0x08A75AD8 at the active layer), the
  first-run player-name entry (context static 0x08A8F424, text field +0xB0/+0xB8) and both
  first-run confirms (name confirm 0x08A8ECE0, save confirm VT_CONFIRM, cursor +0x7C).
  Live-proofed on PPSSPP RAM dumps of the whole fresh-boot path up to the Main Menu after
  New Game; host suite 646 checks (floor 646). Still to retest on the Android emulator with
  a fresh memstick (title menu, first-run name entry, confirms).

- [x] **Dissidia 012 Final Fantasy (PSP, ULUS10566) reader, app wiring, gap map and release (2026-12-28; shipped in v0.6.12).**
  The Core adapter `Core/dissidia012_adapter.cpp` (registry id `dissidia012`) reads Main Scenario 012
  end to end (Prologue, Chapters 1-7, the Epilogue with its optional blue gateways and the ending),
  Main Scenario 013 through Chapter 3 complete plus Chapter 4's first board and Gateway to the Shore,
  the system menus (title, setup, nickname keyboard, start menu and submenus, Load screen and
  firmware boxes, Options and Battle Tutorial pages, Data Management Save/Delete, Data Config with
  Party Settings, Friend Card Settings, Original Rules and the rule editor, Help Manual and
  notices), Customization (Abilities, Equipment and Accessories' slots, lists and sorts, Assist,
  Adjust Level, Summons' first list, the Shop), the PP Catalog, Reports, the gateway boards (53
  tabled), the field (position, gateways with on-foot routes, orbs, talk prompts, the R3 Guide cycle
  and beacon, wall/cliff warnings), battles (health beeps and milestones, BREAK, message line,
  banners, Paradigm, Cecil's form, Vaan's weapons, EX and Assist gauges, assist name, Assist Lock
  timer, lock-on beacon, the foe query, VS/Opponent Info with stats, gear, effects and Battlegen
  items, results and level ups), and Quick Battle (1-on-1 and Party). The host suite
  `scripts/dissidia012-adapter-test.sh` (3,297 checks) covers it. App wiring:
  `AdapterCommand.supported("dissidia012")` and the generated Android `AdapterLibraryData.kt`
  expose Where Am I, Guide (R3) and the Next Ally / Next Enemy foe query; the R3 Guide and
  save-state load fixes came from the Android emulator pass (addendum 158). Gap map:
  `docs/research/dissidia012-adapter-gaps.md`; research log: `docs/research/dissidia-012-start.md`.
  Still open: Main Scenario 013 from Gateway to the Shore's disc 41 fight onward (Chapters 5-10,
  013's Epilogue, Gateway to the Shrine's entry), Scenario 000 (An Untold Tale), Arcade, Labyrinth,
  Communications Mode, Collection, Museum, Creation, the deeper Summons screens, the PP Catalog
  Complete percentage and NEW marks, the Battlegen chance and stats panel on Opponent Info, the fresh
  unlock notices; and a physical phone, iOS, a device screen reader and the audible beacon tones.
  Shipped in v0.6.12 with the CI-built IPA and APK attached from its tag.
- [x] **Dissidia first-battle vertical slice:** host-verified with synthetic RAM built from the validated layout (same rule as the other adapter tests: no PSP boot on this host). `dissidia-adapter-test.sh` now covers the YES/NO dialog confirm branch (YES speaks) and cancel branch (NO speaks) on both dialog systems, dialog nav re-reading RAM, the title -> Play Plan -> Bonus Day path, and the first accessible battle screen (self + foe speech). 56 checks pass locally; live-RAM re-proof is now unblocked (real PSP core landed — see below) but not yet run.
- [x] **Reconcile pending Windows-only work:** 0 untracked scripts and 0 untracked docs (2026-09-27). Update 2026-10-03: the Windows tree and the WSL mirror are retired — `~/oga-work` is the only tree (see `docs/where-things-run.md`); the sync/stage scripts were removed and `scripts/git-hooks/pre-commit` is the ROM guard. The 85 Windows-only files were all obsolete one-shot commit/sync helpers whose payloads the repo had superseded (verified by content diff); deleted. The adapter-contribution guide and announcement-queue proposals are tracked under `docs/proposals/` (the latter sketches the C queue API behind the policy in `docs/design/announcement-queue.md`). The Chrono Trigger DS notes were removed (SNES version instead; git history keeps them). The Dissidia battle-audio spec is tracked at `docs/proposals/dissidia-battle-audio.md` (in-battle cues, speech for menus/queries only). The `reverse-engineering/ctds/` dir holds SNES ChronoAccess research (live WRAM verification) and is tracked. (Chrono Trigger DS research dropped — SNES version instead.)
- [x] **The readers' positional sound cues reach the host (2026-10-07).** All 42
  `audio.play` sites in the reader set were silently dropped: `oga_audio.lua` was a
  recording stub with a `set_sink()` handoff that nothing ever called, so the pan —
  which IS the information (gb.lua pans a boulder's sound to the boulder's side) —
  never left Lua. Android had a working path already
  (`MGBAScript::setSoundCallback` → JNI → Kotlin), so the shared core was given the
  same seam rather than a second mechanism: `LuaPlaySound` → `_G.oga_play_sound`,
  `poke_set_sound_callback`, and `GbaSoundForward` to bridge them. `CuePlayer.swift`
  plays the reader's own WAVs with pan applied, OFF the emulator's render graph
  (the files are mono/stereo 8- and 16-bit at 44100 Hz, not the engine's 32768 Hz
  int16, so they cannot share it) and under the existing "Game sound" setting.
  Proven by driving the real `oga_audio.lua` with a stand-in host sink; the IPA's own
  bundled copy was then driven the same way. `scripts/cue-sink-test.sh` guards it
  with 4 sabotage mutations and runs in adapter-tests CI.
  ⚠ Host-side only so far: no phone has heard a cue yet.
  **RELEASED as v0.6.3** (IPA verified from its own published bytes: `platform ios`,
  unsigned, 33 WAVs and the `oga_play_sound` binding in the shipped binary). Still
  unconfirmed by ear on a device — that is the open part, not the code.
- [x] **Announcement queue design:** `docs/design/announcement-queue.md` defines the four priority levels, the interruption matrix, same-key coalescing with rate caps, on-demand opponent/location queries, and the lock-on audio beacon. Passive speech stays off until a playtest passes the criteria in that doc.
- [x] **Announcement queue core:** `Core/announce.*` implements `docs/design/announcement-queue.md` (one line in flight, 3 levels, groups, dedup, expiry, time rate limit, bounds, stop, retry). `scripts/announce-test.sh`: 49 checks plus 7 sabotage builds that must fail; runs in the adapter-tests CI workflow.
- [x] **Wire the queue into hosts** (2026-10-01; sequenced in `docs/design/announcement-queue.md`
  "Host wiring"): (1) core owns one `AnnounceQueue` per `PokeCore` (`QueueSpeak` sink into the
  unchanged `speechCb`, `EndFrame` stamps `Host.now_ms` + ticks on all three console paths,
  the `StopSpeech` command and the script stop key clear the queue, additive
  `poke_announce_done` / `poke_announce_id_for_text` ABI); (2) ALL FIVE adapters migrated
  to `oga::announce` with per-site groups/priorities (Dissidia `Say`/`SayRaw`; FE `HostSay`;
  GBA/DBZ/DQ9 `Say`; null-queue fallback keeps the host-test stubs synchronous) plus
  Dissidia queue-mapping host tests (High interrupt, estimate pacing, group replacement);
  full suite green (dbz 17, dissidia 149, dq9 26, gba, osk); (3) iOS completion hooks: synth `didFinish`/`didCancel` +
  `announcementDidFinishNotification` report done via id lookup (2026-10-03: ids now arrive
  with each line through `poke_set_speech_id_callback`; the text lookup missed lines over
  63 bytes, trimmed lines and repeats), the Stop-speech button also
  sends `StopSpeech` (raw 37, never a player button); (4) Android: per-utterance ids +
  `UtteranceProgressListener` in `MainActivity` (observed/logged). REMAINING: the Android
  native port (the app embeds melonDS-android, not the shared core, so adapter commands
  and `poke_announce_done` need the NDK port first) and device proof with VoiceOver and
  TalkBack on and off.
- [x] **Finish PSP simulator linking (gated):** the app link failed with unresolved `psp_*` from `pokecore.o` (run 36214860816); `Core/psp_stub.cpp` gated it as an explicit no-op so the simulator app links.
- [x] **Promote the real PPSSPP core:** PPSSPP is pinned in `bootstrap-deps.sh` (`f293b10`, IR interpreter + software GPU only), the audited 386-TU subset lives in `core-sources.sh` (`PPSPP_CORE`/`PPSPP_EXT_*`/`PPSPP_LUA`/`PPSPP_X86*`), both build scripts compile it via the `ppspp` lang cases, and `scripts/psp-host-proof.sh` re-proves the pin from those same lists (Dissidia ULUS10437, 900/900 frames, live 480x272 framebuffer, clean shutdown). `scripts/ppsspp-subset-test.sh` guards the lists against upstream drift in CI. Done 2026-09-26: PPSSPP runtime assets bundle with the app — the strace-proven
8-file manifest (PPSPP_ASSETS) is staged by scripts/ppsspp-stage-assets.sh
into the .app, verified by verify-sim-app.sh, and psp_load_rom fails loudly
naming any missing file. flash0 needs nothing: PPSSPP auto-installs it from
the game disc's updater partition on first boot (verified: fresh memstick
boots Dissidia 900/900). Remaining: no Swift PSP path exists yet (the picker
only offers nds/gba) — when it lands, it must call psp_set_asset_dir() with
the bundle path before psp_load_rom. Update 2026-09-26: both landed — the
picker offers iso/cso/pbp, loadROM points the core at the bundled
ppsspp-assets via poke_set_psp_asset_dir(), and the UI adapts per system
(GameSystem: PSP shows Cross/Circle/Triangle/Square with no script keys, GB
shows A/B with the verified P/E/K/J/L reader keys, the screen picker is
DS-only). iOS simulator CI green with all of it (run 36272995003). Update 2026-09-26: iOS simulator CI is green with the real core (run 36242939387 — 640+ PPSSPP TUs under AppleClang, app links, boots on a simulated iPhone).

- [x] **PPSSPP on Android (DEFERRED 2026-10-03; SUPERSEDED 2026-10-22 by the
  user's direction — "get PPSSPP working on Android" — and LANDED 2026-10-23,
  stages 1–4):** PSP now runs on Android with adapter speech, from the same
  audited subset iOS ships. The subset compiles and links for arm64-v8a +
  x86_64 into the frontend .so (armeabi-v7a gets an empty PSP core by design —
  the lists were never audited for 32-bit ARM); a real PSP session starts
  from the launcher like a GB game (picker → Start), with AudioTrack sound,
  whole-core savestates and the accessible pad; and the four PSP adapters
  (Dissidia ULUS10437, DBZ: Another Road ULUS10234, MK: Unchained ULUS10102,
  KH: Birth by Sleep ULUS10505) attach by DISC_ID through a small native host
  (`PspAdapterHost`, not a pokecore port — the adapters were already
  self-contained) and speak through the app's speech path. Proven on the
  Legion's AVD (test34): Dissidia boots from the launcher end-to-end and its
  title speaks; BBS speaks its title state, Menu status and live cursor
  moves; a Pokémon Blue GB regression stayed green in the same builds. CI
  builds the frontend with NDK 28 (it no longer links under the old 26.1 pin
  — upstream's, not PPSSPP's, breakage) and runs the subset gate.
  The three 2026-10-03 reasons, and what became of them:
    1. LICENSE IS PERMANENT. Accepted with the direction; the source-offer
       note lives in README.md's PPSSPP attribution. (The app was already a
       GPL combination via melonDS; PPSSPP adds a GPL-2.0+ component.)
    2. SIZE. Real: the APK grew from ~58 MB to ~96 MB.
    3. THE READER IS A PORT, NOT A CARRY-OVER. It was a small one — see the
       host above.
  DONE (stage 5b, 2026-10-23): the ffmpeg Android port + `USE_FFMPEG`.
  scripts/build-ffmpeg-android.sh cross-builds the SAME minimal set as
  build-ffmpeg.sh (the pinned ppsspp-ffmpeg fork; h263/h264/mpeg2video/
  rawvideo + aac/atrac3/atrac3p/mp3/pcm; mpegps/mpegvideo/aac/oma) for
  arm64-v8a + x86_64 with the NDK, and the overlay (§8) defines
  USE_FFMPEG and links it exactly as iOS does. The open question is
  answered: the stall WAS this build's missing PMF playback. On AVD
  test34, BBS now cold-boots UNAIDED — first-boot dialogs, the opening
  movie plays through (savestate autopsy: flow phase 2 → 3, title step
  4, fade settled), the title screen is reached and Menu status speaks
  "Title menu. New Game, 1 of 3." Movie-window audio frames advanced
  in step at 32768 Hz throughout. Dissidia + Pokémon Blue regressions
  stayed green in the same APK. Proof: ~/workspace/oga-android-proof
  (oga-psp6-*). CI builds the ffmpeg step (cached) before the overlay.
  ROM STORAGE: PSP images picked through SAF are materialised into
  `filesDir/psproms` (app-specific, NON-cache storage): an earlier cacheDir
  version was evicted by the system within ~a minute on a 6 GB device,
  killing boots mid-load. The copy is a second full 0.5–2 GB per game and
  counts toward app storage until uninstall/clear-data; a `file://` image
  is still used in place. Savestates stay in `filesDir/ppsspp-states`.
  Original 2026-10-03 deferral text, kept for the record:
  PSP is complete and proven on iOS (`Core/psp_core.cpp`, PPSSPP pinned at `f293b10`,
  IR interpreter + software GPU, Dissidia ULUS10437 900/900 frames) but Android has
  NOTHING for it — the Android shell is melonDS-only.
  Three reasons it is parked rather than started:
    1. LICENSE IS PERMANENT. Linking PPSSPP (GPL-2.0-or-later) makes the whole
       distributed app a GPL combined work: anyone who gets the APK must be offered
       all of its source. Irreversible — no future closed build. See
       `docs/proposals/multi-core-mgba-ppsspp.md` §2.
    2. SIZE. PPSSPP is roughly 10x the melonDS core by source (~386 audited TUs on
       the iOS side already). Every APK build and every CI run gets slower.
    3. THE READER IS A PORT, NOT A CARRY-OVER. PPSSPP has no Lua, so the Dissidia
       reader would be rewritten natively against the `Native*` layer.
  Prerequisite before this is even discussable: the DS APK must build and ship.

- [x] **Android APK BUILDS (2026-10-03, run 37151443355, all steps green):** the first
  successful Android build. 51 MB APK, artifact `open-game-access-android` uploaded,
  and the Lua-assets check passes. Reached by retargeting the borrowed shell to our
  core's API, then compiling the core with `ENABLE_OGLRENDERER=OFF` (its GL is desktop
  GL, not GLES -- 2071 differing lines), then setting the build flags in CMake rather
  than Gradle. NOT yet done: install it on a device and boot a ROM.

- [x] **The GBA/GB code is COMPILED AND LINKED into the Android APK.** DONE
  2026-10-04, run 37189884773, every CI step green, 57 MB APK. Verified against the
  shipped .so rather than assumed: GBCoreCreate, GBIsROM, SM83Init, luaL_newstate and
  SzArEx_Open are all present. Before this, the library contained NDS/GPU/ARMJIT and
  ZERO of them -- the Game Boy/GBA code was copied into the tree and never built, and
  even Lua was missing, so the NDS Lua host was unwired too. 336 -> 510 translation
  units.

- [~] **THE GBA PATH IS NOW REACHABLE ON ANDROID (2026-10-04).** `GbBridge.kt`
  is a @JavascriptInterface object the launcher page calls; `MainActivity` routes
  the SAF picker result into it; `index.html` is a real launcher (select/start/
  stop, the pad built from mGBA's key mask, the reader's hotkeys). The page ASKS
  the native side whether the core is present instead of hardcoding the old
  "not compiled into this test build" line, which had gone stale on screen.
  Guarded by `scripts/android-gb-bridge-test.sh` (8 checks + 5 mutations in
  adapter-tests), which crosses the two languages over: every `oga_gb.<method>`
  the page calls must be exported, every `window.<fn>` Kotlin calls must be
  defined, every `external fun` must have its exact JNI symbol, and the page's key
  mask must match mGBA's. ⚠ NOT device-proven, and the speech is not meaningful
  yet (see the Game Boy entry above).
- [x] ~~BUT NOTHING CALLS IT YET~~ — superseded by the entry above.
  The native side is complete -- MGBAScriptJNI.cpp exports all 10
  Java_..._GbAccessibilityScript_* entry points and they link -- but no Kotlin or JS
  code invokes them. Concretely:
    * assets/index.html still says "emulator core integration is not compiled into
      this test build", its Select ROM button is a `// TODO`, and nothing calls
      hermes_tts beyond speech.
    * Nothing constructs a GbAccessibilityScript/GbRomResolver; the only reference to
      either is a doc comment.
    * The ROM picker is upstream melonDS's, which is DS-only -- its loadRom() has a
      GBA-slot parameter for DS games, not a standalone GBA loader.
  So "GBA works" is still NOT true. What is true: the code that makes it possible is
  now in the binary, which it never was. The remaining work is UI/plumbing, not
  emulation.

- [x] **Wire the overlay's GBA/GB sources into the Android build.** DONE — the link
  succeeded (see "The GBA/GB code is COMPILED AND LINKED" above, run 37189884773);
  loading a .gba on a device is tracked by "THE GBA PATH IS NOW REACHABLE ON ANDROID".
  The M_CORE_GB scope call below is still Devin's to make. Original entry
  (2026-10-04): The four accessibility hosts (MGBACore/MGBARunner/MGBAScriptJNI/
  PokeScript.cpp) and the mGBA core are now compiled into the frontend target; the
  build went from 336 to ~498 translation units. Feasibility was measured with the
  real NDK before writing anything: 126/126 mGBA sources, 23/23 Game Boy sources,
  14/14 LZMA sources and 34/34 Lua sources compile for aarch64-linux-android26.
  Four things had to be discovered from CI logs, each a platform difference the iOS
  flag set does not cover:
    * HAVE_PTHREAD_SET_NAME_NP must be REMOVED (BSD spelling; bionic has the other one)
    * HAVE_STRTOF_L must be ADDED (bionic provides strtof_l; mGBA's fallback collides)
    * LZMA: iOS borrows PPSSPP's SDK copy, so mGBA's own third-party/lzma is compiled
    * version.c: mGBA generates it from git; Core/mgba_version_stub.cpp is reused
  ⚠ SCOPE CALL FOR DEVIN: I added M_CORE_GB, i.e. real Game Boy / Game Boy Color
  emulation, which iOS does NOT enable. The audited list is GBA-only, so this pulled
  in 23 more source files. Justification: the app's own UI and the shipped
  assets/lua/gb/ scripts cover .gb/.gbc as well as .gba. But it IS beyond "fix GBA",
  so flagging rather than assuming. Say the word and it comes back out.
  REMAINING: the link must succeed, then the app must load a .gba on the emulator.

- [x] **Android GBA/GB reader set was STALE, and the CI gate could not catch it**
  (2026-10-07, `bc9de43`). Measured against the shipped v0.6.1 APK: `assets/lua/gb/`
  was a 2026-09-15 snapshot missing `oga_bootstrap.lua`, `mgba_compat.lua`, `crc32.lua`,
  `encoding.lua` and all five `oga_*` helpers — the shim layer added 2026-09-20. So the
  GBA path shipped without its bootstrap or its mGBA API shim. iOS was fine
  (`Package.swift .copy()`s the whole dir). Synced the 15 runtime files and replaced the
  gate: it was `grep -qi lua`, which matched 197 entries and passed with the GBA path
  absent; it now asserts the files that exist ONLY when the feature works. Both gates
  replayed against the real APK file list to prove the difference. Full writeup:
  `docs/android-assets.md`.
  DONE (`4870f45`): `assets/lua/gb/` is now STAGED at build time from
  `Sources/.../gba-lua/` — one tree — with `scripts/check-reader-assets.sh` failing if a
  duplicate reappears. Two further divergences surfaced while restructuring: `sounds/`
  (33 WAVs the readers name) existed only on the Android side and is now canonical, and
  `bizhawk_compat.lua` genuinely differs between the platforms (its Android copy has an
  inert `joypad.set`) and still needs its own decision.
  DONE since: the NES readers ship on Android too. `scripts/android-apply-overlay.sh`
  section 1c stages every set from `Sources/.../nes-lua/` (the tree iOS bundles) into
  `assets/nes-lua/`, `MesenGameSession.kt` copies the chosen set to a writable dir at
  start, and the APK gate now requires each canonical set's `.lua` files inside the
  built APK (no "iOS-only" escape branch). Main's run on `18f4a60` (2026-11-24) staged
  2 sets (17 files) and the gate saw them in the APK.

- [x] **Android has the adapter game list, at parity with iOS** (2026-10-22, local —
  lands with the next push). iOS opens on the adapter library; Android's launcher
  had no equivalent. The launcher now has a "Games with readers" screen listing
  the same nine games with the same coverage and notes, each row a single
  TalkBack stop ("Name. Coverage."), and a per-game page with console name,
  version line and notes, mirroring AdapterLibrary.swift — including being
  honest where iOS is not: no per-game Load button, because the Android build
  only runs the Game Boy family today, so DS/PSP/SNES pages say the reader is
  not in this build yet instead of implying a load that cannot work. The data
  is NOT hand-copied: the Android layer never links the Core registry, so
  `scripts/gen-android-library.sh` builds `tools/android-library-gen.cpp`
  against the real registry TUs and generates
  `app/.../AdapterLibraryData.kt` from `oga::all_adapters()`; `--check` mode
  fails on drift, and the launcher contract test now counts the entries
  against `Core/adapters.cpp` (a deleted entry is a sabotage case). Proven by
  a full local build (`scripts/android-build-local.sh`, DONE): the APK's dex
  carries the screen and the registry text.
  FOUND AND FIXED ON THE WAY: the APK gate failed — `assets/lua/gb/` was the
  stale snapshot AGAIN (missing oga_bootstrap.lua, mgba_compat.lua and the
  rest of the current set), because the 2026-10-07 staging design and
  `scripts/check-reader-assets.sh` are both absent from main@7567ac3 while
  `android-apk.yml` still runs the script — so Android CI has been failing
  before the build. The assets are resynced in-tree (10 files) and the guard
  script restored for the in-tree layout; `docs/android-assets.md` is still
  missing. STILL OWED: on-device proof (TalkBack pass over the new screen,
  a GB game actually loading) — this VM has no configured emulator and no
  KVM; run it on the Legion or a real device. PSP on Android remains the
  deferred 2026-10-03 decision, unchanged.
- [x] **Android APK builds on `main` (2026-10-07).** `android-apk.yml` now runs on
  `push: branches: [main]` with a path filter over the reader sets, the overlay,
  `app/src/main`, `Core` and the Android scripts, plus the tag trigger and
  `workflow_dispatch`. Measured: a `main` push built green, so the reader-set gate
  is exercised on every relevant change instead of only at release time. (Was:
  tag-only, so every commit that fixed the reader set landed with the APK unbuilt.)
- [x] **WITHDRAWN: "Android's `joypad.set` is inert" was wrong** (2026-10-07).
  Android's NDS host has no button-override path at all (`setJoypadState` is
  defined and never called), so an empty `joypad.set` is consistent, not broken.
  The error was reading Android's reader environment from iOS's: iOS loads
  `oga_bootstrap.lua` + `mgba_compat.lua`, Android loads only `pokemon.lua` and
  installs the surface in C. See `docs/android-joypad-set.md` (retracted).

- [~] **Android menus need TalkBack labels.** ⛔ **THE TWO DEFECTS THIS ENTRY NAMED
  WERE ALREADY FIXED** — measured against the shipped v0.6.3 APK, not the source:
  `mergeDescendants`/`contentDescription` are present in its dex and the pause dialog
  carries its title, so TalkBack announces the menu and reads each ROM row as one
  labelled item. What this entry described as outstanding had shipped. Scope per Devin:
  label the MENUS; do not label all 571 UI files (that would be fluff). The game itself
  is narrated by the Lua script, not by the UI.
  **The real gap found by sweeping for the CLASS rather than the named instances:**
  `ConfigurableRomItem` was labelled but its sibling `RomItem` was not, and RomItem is
  what the DSiWare ROM picker (`DSiWareRomListDialog.kt`) and the shortcut ROM picker
  (`ShortcutSetupActivity.kt`) use — so those two lists still read as text fragments,
  the exact failure the sibling's fix was written to prevent. Fixed in the overlay as
  step 7c, same label-from-the-ROM's-own-fields approach, no new words. Overlay verified
  idempotent and applied to a fresh upstream clone; APK build pending.
  **Achievement rows (step 7d) — Devin asked for these.** The shared
  `RomAchievementUi` row had NO semantics, so TalkBack read each one as loose
  fragments (title, description, "13/47", "250", "PTS") with nothing saying what the
  row was or whether it was unlocked. Now one merged stop labelled from the row's own
  data and its existing strings (Unlocked/Locked, Points, Missable, the progress pair)
  — no new words. ⛔ The merge is on the inner content Row, NOT the outer Column: the
  Column owns the expand/collapse click and contains the "View achievement" button,
  and merging there would swallow that button as a focusable action. Verified on a
  fresh upstream clone that the merge attaches to the inner Row and the button
  survives.
- [x] **Stop speech never ends a game on any Android console (2026-11-24).** Game Boy's
  Stop speech used to tear the core down (fixed by the shared-Core move above). The other
  sessions never ended the game, but Genesis and PlayStation only stopped the voice and left
  the core's announcement queue alone, so a queued line could start again; Nintendo 64 did
  the same. All three now send pokecore's StopSpeech (37) too, as iOS, DS, PSP, NES/SNES
  and Game Boy do. `scripts/android-stop-speech-test.sh` (in adapter-tests CI) holds every
  `*GameSession.kt` to this by file name, so a new console is checked too: stopSpeech tears
  nothing down, sends StopSpeech, its native side only reaches poke_command, and the
  controller chord reaches every session but DS. Seven planted bugs must each fail it.
- [~] **Android on the shared Core (plan steps 2 and 5; Game Boy moved 2026-11-24, PSP moved 2026-12-22, NOT yet run on a phone).**
  Every Android console now runs on `Core/pokecore.cpp`, the iOS host: DS
  (DsSessionJNI), NES/SNES (MesenSessionJNI), Genesis (GenesisSessionJNI),
  PlayStation (Ps1SessionJNI), N64 (N64SessionJNI), PlayStation 2 (Ps2SessionJNI),
  Game Boy / Game Boy Color / GBA (GbSessionJNI over `Core/gba_core.cpp`), and PSP
  (PspSessionJNI over `Core/psp_core.cpp`).
  The Android-only Game Boy host (MGBARunner/MGBACore/MGBAScriptJNI), the unused
  PokeScript host, and the Android-only PSP adapter host (`PspAdapterHost.{h,cpp}`)
  are deleted; the GB audio queue moved into `Core/gb_audio_queue.h`, so
  iOS Game Boy sound gets the same resampler and latency cap. Side effects worth knowing:
  Stop speech on a Game Boy game now stops the voice and leaves the game running (it used
  to end the game while the screen still showed it); Game Boy and PSP both join the debug
  channel; Android PSP regains `Host::write32` (MKU SCREAM voice panning), `Host::list_saves`,
  and commands past `Objective` (KH:BBS `Enemies`, Dissidia 012 `OskPrevLang`/`OskNextLang`);
  `SystemRegistry.kt` + `SystemRegistryJNI.cpp` expose `oga_system_*` / `oga_unsupported_reason`
  over JNI so `LauncherScreen.kt` routes picks, extension display, and unsupported-file refusals
  through the shared registry instead of the seven `pickedIs*` booleans or silent Game Boy
  fallthrough; and Game Boy is now 64-bit only on Android, like DS/NES/SNES/Genesis/PSP.
  Check on a phone: a .gb, a .gbc and a .gba Pokemon game, plus a PSP game (e.g. MKU, KH:BBS,
  Dissidia 012), load, speak, play sound, honour the Game sound switch, play cues, answer
  reader buttons/hotkeys, keep running after Stop speech, and keep saves across reloads; also
  verify unsupported files (e.g. `.3ds`, `.zip`) speak the honest refusal from `Core/systems.cpp`.
  * **2027-01-02 — the GBA reader was checked on Android (AVD `test34`, `emulator-5554`) and
    the "Ready then silence" report was traced to two shim bugs, not to the exec hooks:**
    `main_loop()` ticks (~60/s), the exec hooks are real breakpoints and fire with correct
    registers (`render_text` saw r15 `0x0800587E`, glyph codes and the window pointer), and the
    naming screen was read. What failed: (1) hotkey letters never reached the reader —
    `mgba_compat.lua`'s `oga_set_keys` was a local, so the C host's `lua_getglobal` got nil;
    now exported, test `scripts/gba-hotkey-delivery-test.sh`. (2) every textbox on screen was
    missed because `get_screen_starting_position()` reads the hardware BG scroll registers and
    mGBA reported `219` on all eight while the game's own BgConfig2 shadow (`sGpuBgConfigs2`,
    `RAM_BG_TILEMAPS`) held `0`; the CPU tilemap buffers use the shadow, so `get_bg_screen()`
    returned an empty screen and `get_textbox()` found no border. The shim now answers those
    eight reads from the shadow; test `scripts/gba-scroll-shadow-test.sh`. Both tests are in
    `.github/workflows/adapter-tests.yml` and require their mutation to fail. Verified on the
    AVD: the jan02 APK reads Emerald's intro textboxes automatically ("Hi! Sorry to keep you
    waiting!", "Welcome to the world of POKéMON!", …) and "Where am I" answers. Reader files
    (`gba.lua`, `pokemon.lua`) stay unmodified. Still open on Devin's S25+ and real saves:
    map-name popups, a GB title's dialog, saves, and the rest of this checklist.
  LEFT: `MelonInstance` and the rest of the upstream melonDS frontend are still compiled around
  the shared-Core glue.
- [~] **Make the shell emulator-agnostic (started 2026-10-04):** plan at
  `docs/plans/emulator-agnostic-shell.md`. Three of its steps are DONE:
  * **Registry:** 14 consoles (Genesis/Dreamcast/3DS added -- each has an
    installed core), 58 tests + 6 mutations in CI. ⛔ It was in NO BUILD LIST, so
    on device it did not exist; now in OGA_GLUE and build-host.sh, and exposed to
    the UI through the C ABI in pokecore.h.
  * **`OgaCore` vtable** (`Core/oga_core.h`): the ~100 `isGba`/`isPsp` dispatch
    sites are gone. `poke_frame` and `poke_framebuffer` are one body each for
    every console. DS ops live in pokecore.cpp (they need its private type); the
    Game Boy and PSP ops plus the extension->backend resolver live in
    `Core/oga_core.cpp`. Verified: Pokemon Black .nds boots (900 frames, VRAM
    live), FireRed .gba boots (240x160, 64 colours, speech).
  * **iOS reads the registry:** hardware facts (screens, shoulders, sticks, the
    face-button list) come from the core; the script/hotkey tables deliberately
    stay in Swift, because they belong to the loaded script, not the console.
  NEXT: **the Game Boy reader's speech is MEANINGFUL, and the "numbers and nil"
  report was misdiagnosed** (2026-10-07). Measured on Pokemon Red (40000 frames,
  traceback-instrumented sink): the Game Boy path reads Oak's speech line by line,
  then the naming screen and the typed name -- ZERO `nil`, zero raw numbers, zero
  hook errors. The `nil`/numbers symptom belongs to the GBA TITLE-SCREEN path only
  and is expected there.
  ⛔ The real bug that run found: `registerexec` folded a RESET handler into the
  MOVEMENT poll. `pokemon.lua:1057-1058` registers `init_script` at the CPU entry
  vector (0x100 GB / 0x8000000 GBA) to survive a soft reset; the shim fired every
  registration on player movement, so `init_script` ran on EVERY STEP -- reloading
  the reader and re-speaking "Ready" 729 times in one run (caller proven by
  traceback: pokemon.lua:893 via mgba_compat.lua:342). Fixed: entry vectors live in
  their own table, never movement-polled, still reachable from the PC sample.
  Re-measured: "Ready" 729 -> 1, dialogue preserved. Gate:
  `scripts/registerexec-kind-test.sh` (3 mutations, CI).
  ✅ THE WORLD IS REACHABLE NOW (2026-10-07): `scripts/gba-reach-world.sh` walks the
  intro with a no-op script (120000 frames in ~20 s, measured) and captures a
  savestate; resuming it with the REAL reader boots straight into the world. No
  save file was needed and none exists in the ROM library or on archive.org.
  ⛔ AND IT MEASURED THE REAL GBA GAP: in-world, the reader emits a mix. Hooks whose
  body reads a CPU register (18 of gba.lua's 68, 6 of rse.lua's 19 -- the text and
  menu readers) fire from the movement poll a frame late and speak unrelated data
  ("49154:58718", "4", spaces). The screen-buffer path (Game Boy; GBA naming/title)
  is meaningful. So GBA in-world text/menu reading needs each of those hooks rebuilt
  around an OBSERVABLE EFFECT rather than the PC -- per-hook design work the shim's
  own header predicted, deliberately not attempted yet.
  Then NES as the first console neither existing backend resembles.
  ⚠ The step-3 work turned up two things recorded as done that were NOT
  reachable in a shipped build: the registry was in no build list, and nothing on
  Android called the Game Boy path at all. Every console step from here should
  end with a REACHABILITY check, not a build check.
  ⚠ ONE EXPECTATION TO CORRECT: Mario Kart 8 / Deluxe is a SWITCH game. No Switch
  emulation is viable on iOS or Android for sideloaded apps -- it needs hardware
  support no phone has, quite apart from the legal position. That title will not run
  here. Mario Kart 64 (N64) or Double Dash (GameCube) are the reachable ones.
  ⚠ PS2 and GameCube/Wii are listed in the registry but are NOT near-term: both need
  cores far heavier than anything currently in the app, and I would not plan around
  them. They are in the table so the UI can name them honestly, not as a roadmap.

- [x] **NES readers are IN the app (2026-10-07), and the previous release over-claimed
  them.** v0.6.0-nes shipped "Zelda 1 Access hosts and speaks" with no reader assets in
  the IPA at all: `Resources/nes-lua/` was gitignored, `Package.swift` never copied it,
  and `poke_set_script_dir` was called only for `gba`/`gbc`/`gb`. Fixed: the sets are
  bundled resources now; the core identifies the reader by the ROM's CRC32 (never a
  filename) via `kReaderSets` in `Core/mesen_core.cpp`; `poke_reader_set` exposes it
  through the ops table; the app stages a writable copy and points the backend at it.
  Two device-breaking wrapper bugs fixed on the way (a hard-coded
  `/home/devin/...` reader path, and `io.popen("ls")` to enumerate Data files, which
  iOS cannot run — DW would have been mute). Verified with real ROMs on the host
  (`scripts/nes-reader-set-test.sh`, speech required, CRC identity mutation-proved) and
  in the built IPA (17 reader files, byte-identical to source, `platform ios`,
  re-signable). ⚠ Still host-side only: no phone has run it. Zelda's map/room narration
  remains unobserved, DW's "Critical health" on a fresh boot is uninvestigated, and the
  mods' PowerShell SoundBridge (spatial cues) is not ported.

- [x] **Navigation/guidance prior art read (2026-10-07).** Studied buu420's *Foresight*
  (Chrono Trigger, Windows/Steam) and his Digimon World 2 work in `beetle-psx-libretro` for
  technique — **ideas only, credited; no code copied** (his GPL-3.0 / GPL-2.0-or-later, ours
  GPL-3.0, so reuse would be legal but attribution is the honest form). Written up at
  `docs/design/navigation-prior-art.md`.
  The transferable findings, in the order they would change our work:
  1. **Heading belongs in the search state.** Their nodes are `(point, xDir, yDir)` so equal
     paths can prefer fewer turns; the position budget is charged once per position, not per
     heading. Goals <=64, neighbours <=16, visited <=131072, and exceeding a bound is SPOKEN,
     never a silent hang.
  2. **Counted legs, not continuous bearings** — "left 3, then down 2", up to three legs
     announced, then only the new leg at each turn. Whole cardinal legs only: counting to a
     waypoint inside a leg restarts the instruction.
  3. ⛔ **Navigation and footstep counting must share ONE unit constant per map type.** Their
     mismatch (384 vs 256/128) gave four beats walking and three running on the same six steps.
     The tracker now THROWS when guidance and movement disagree.
  4. **Arrival is three states, not two** — ready / unreachable / **`ConfirmPending`**: in
     geometric reach but the game would not give Confirm right now. "Neither ready nor
     unreachable: wait there." Our readers have no middle state.
  5. **Destinations have APPROACH POINTS (plural)**, and rejecting one must be forgotten when
     the actor moves.
  6. **Visibility is the game's own test** (their `IsDrawn` = the native draw flag AND the
     camera window), and exits/chests need rectangle overlap, not a point test — a point sat
     exactly on the window's exclusive edge and hid the only exit.
  7. **Footstep fractions survive a pause**; only discontinuities, identity changes and scripted
     movement discard them; held-into-a-wall is silent; one bounded world step after key release.
  8. **Generated scene catalogs** (their 2.5 MB `game-navigation.json` comes from walking the
     game's own scripts, with `ExtractionWarnings`/`MissingScripts` recorded).
  9. **Coverage as a test**: every interactive actor in every scene is either offered or
     accounted for by a named owner — 1,523 offered, 450 accounted for, nothing missing. The
     same "enumerate the class" discipline we use for code, applied to game coverage.

  **For Chrono Trigger SNES this is the missing layer.** We already have the addresses
  (`reverse-engineering/ctds/prior-art.md`, verified live): location `0x0100`, tile
  `0x0102`/`0x0103`, context `0x0D13`, busy `0x0D76`, object position `0x1800`/`0x1880`,
  facing `0x1600`, and move flag/length `0x1A00`/`0x1A01` — the footstep source. What we lack
  is the passability graph, the heading-aware search, counted legs, and a generated target
  catalog. ⛔ His addresses are the STEAM PORT, not the SNES — do not assume they transfer.
  ⭐ **Probe 5 (2026-10-13) narrows the blocker and changes the tooling.**
  `reverse-engineering/ctds/snes-verify.md` (Probe 5), evidence in
  `docs/evidence/ct-snes-mcp-probe.txt`. SNES state is now readable AND drivable with
  no BizHawk at all: RetroArch nightly plus the `snes9x2010` core over its MCP server
  (`SET_INPUT`, `RUN_FRAMES`, `READ_CORE_MEMORY` at `0x7E0000 + offset`). ⛔ `snes9x`,
  `bsnes` and `mednafen_supafaust` declare no memory map and cannot be read, so
  `snes9x2010` is the one to use. The verified addresses hold, and a new idle control
  proves a held direction reaches the GAME, not just the frontend (title menu: idle
  300 frames changes 0 bytes, one DOWN press changes 8). ⛔ Under that control Crono
  still does not move in loc 02 and the `0x1800` object window changes by zero, so the
  blocker is the game's state, not the tooling. ⛔ `0x0102`/`0x0103` have never been
  moved by anything; stop calling them the player's tile position.
  ⭐ **Probe 6 (2026-10-13) finds the actual cause: the game has CONTROL LOCKED, and
  the addresses we were watching were the wrong pair.** `reverse-engineering/ctds/snes-verify.md`
  (Probe 6). The disassembly (now cloned at `third-party/belthasar`, and written up in
  `docs/research/chrono-trigger-decomp-and-recomp.md`) decodes the player controller `C0/881E`:
  it clears the d-pad intent, then dispatches the d-pad only `if ($0162 == 0 && $011F != 0 &&
  $0138 == 0)`. Read live in Crono's house (loc `02`, ctx `01`): **`$011F == 0`** — control
  locked — and a direction hold moves nothing, because nothing reaches the dispatch.
  ⭐ The real position is `$1800,X`/`$1880,X` with `X = $0197` (Crono: `$1802`/`$1882`, read
  as `1A80,08FF`). ⛔ `$0102`/`$0103` is not the player position and never was — retire it.
  ⭐ `$011F` is a usable control oracle for the adapter: it read `01` at the title and `00`
  through loc `0F` and the house, so a reader can say "the game has taken control away"
  instead of narrating a player who is not being listened to. ⛔ Still open, and open in the
  decomp project too: **what clears `$011F`**. Not A presses, not waiting, not direction holds.
  ⭐ **Probe 7 (2026-10-13) answers it, and Crono MOVES.** `$011F` is the field engine's
  explore flag, written by field-VM opcode `0xE3` (dispatch `0xE3→C0/3C05`, store at
  `C0/3C0D`): `E3 00` locks, `E3 01` unlocks. ⛔ Nothing the player does can clear it. Restored
  the house savestate and watched: the scene runs its dialogue, **moves Crono itself**
  (`1A80 → 1A5D → 18AB → 18A4`, and `18A4` is the decomp project's own recorded value),
  and at watch 23 — about **2,900 frames** in — sets `$011F = 1`. Then a held direction moves
  him: right dX=+96, down dY=+256, left dX=-432, up dY=-512, with one direction blocked by a
  wall. ⭐ The room's own script can lock but cannot unlock: this scene has five `E3 00` sites
  and three `E3 01`, and none of the unlocks is in the room's shared code. ⛔ Every earlier
  attempt watched a few hundred frames against a scene needing ~2,900, which is why five probes
  concluded the player could not move. ⭐ `$011F` is a control oracle: read it first, and say
  the game has control rather than narrating a frozen player.
  ⭐ **Probe 8 (2026-10-13) — he walks, and the room is mapped.** Replayed the opening to
  the handover (about 2,400 frames), saved it as state slot 2, then drove with `SET_INPUT`:
  all four directions move him, and a vertical raster covers the whole bedroom without
  changing the room. ⭐ Location 002 is **Crono's House, Upstars** per the Chrono Compendium's
  location list, so the way out is `002 → 001` and then out to the fair (005). ⛔ No map exit
  is reachable by walking: the decomp has doors being **bumped**, not walked onto
  (`field_door_list.md`), and the map-exit test only runs on an ACCEPTED step (`C0/9CA1`,
  guarded by `$0117` bit 7). ⭐ Next: scan `$7E:3000` for the door metatiles, convert with
  `(row << 8) | col`, and walk INTO them.
  ⚠️ **Probe 9 (2026-10-13) CORRECTS THAT: doors are not the room exit.** ⭐ The tile
  geometry is now confirmed by the game itself: `tile = pos >> 8`, `index = (row << 8) | col`.
  Driving Crono into tile row 7 col 0x13 made the ROM latch `$015B = 0713` and raise
  `$0117 = 10`, the exact index I predicted. ⭐ Location 002 is a **64 x 64 tile map**
  (wrap masks `$1D1E`/`$1D1F` = 3F/3F) with a 16 x 14 window at cols 0x10-0x1F, rows 0x01-0x0E.
  ⭐ **Two different mechanisms, two different latch bits**: a door bump sets `$0117` bit 4
  and only moves the door GRAPHIC (`C0/0D3E` dispatch on metatiles E6/EC/EE/FA/FC), while the
  room transition is the map-exit scan at `C0/9CA1` under `$0117` bit 7. ⛔ No exit is
  reachable from the bedroom pocket (cols 0x13-0x19, rows 0x06-0x0D): bit 4 fired once and was
  consumed with no effect, bit 7 never fired in 80 polls. ⭐ Real doors, cross-validated in
  both planes: `0829` (FA), `0C3A` (EC), `0C3B` (EE) - all outside the pocket, `0829` one
  screen to the right on his own tile row. ⭐ `$0117` is the oracle to keep: bit 4 = door
  bump consumed, bit 7 = transfer pending.
  📘 **Chrono Compendium surveyed — very useful** (`docs/research/chrono-compendium-findings.md`):
  it calls our control flag `ExploreModeOff` / `ExploreModeOn` (Temporal Flux command names),
  keys a room-name table by the `$7E0100` byte we already read, and supplies a live RAM map
  that I checked entry by entry — Crono's whole stat block at `7E2603` (0x50 stride per
  character), party at `7E2980`, gold at `7E2C53`, brightness at `7E0119`, scroll masks at
  `7E1D1A`–`1D1D`. ⚠️ It has no per-location door table and no field-VM opcode encodings,
  so our own `OPLEN` table stays necessary.
  ⭐ **Probes 11-15 (2026-10-14) — the collision planes are the room, and the exit is WALKED.**
  `reverse-engineering/ctds/snes-verify.md`, evidence in
  `docs/evidence/ct-collision-planes-and-the-stairs.txt`. The decomp (`third-party/belthasar`
  `src/collision.h`, `src/field.c`, `disasm/notes/collision.md`) gives the WRAM layout: a
  64-tile row is `0x100` bytes carrying four `0x40`-byte sub-planes — `7E3000` mapL1,
  `7E3040`/`7E3080` mapL2/L3, **`7E30C0` prop0 (shape: 0 walkable, 1 solid, 2..0x17 slope,
  >=0x18 one-way)**, `7E7000` prop1 (bit4 = door flag), **`7E7040` prop2 (bit7 = mover-solid)**
  and **`7E7080` the trigger plane** (an index into the location's `$E5:0000` exit records,
  `$80` = none). Drawing those planes reproduces EVERY walk measurement this project has made:
  the room is one MCP read, and this is the passability graph the navigation layer was missing —
  it replaces the raster. ⭐ `WRITE_CORE_MEMORY` places the lead object (`$7E1802`/`$7E1882`, low
  byte sub-pixel, high byte tile), so geometry is now tested tile by tile instead of swept.
  ⭐ **The exit: 002 -> 001 (Crono's House Upstairs -> Downstairs), walked with input only.**
  The stair run is entered from the CORRIDOR at row `0B`/`0C` col 14 by stepping RIGHT — not from
  the open floor above it, where row `0A` is a one-way band that takes one step and refuses the
  next. `$0117` bit 7 fires as probe 9 predicted. ⛔ Retired: probe 10's "the doorway is walled
  off" (it is refused sideways at row 0D only) and every raster sweep. ⭐ Probes 16-18: the transfer watched through (latch bit 7 at the stair mouth, `$0119` dims `0F`->`0A`->`00`->`0F`, loc `002` -> `001` with the new window cols `00`-`0F` rows `00`-`0D`), and `$0197` is the lead object's **byte offset** in the object tables (02 upstairs, **04 downstairs**), so X = u16 at `$7E1800 + $0197` and Y at `$7E1880 + $0197` — reading the old slot gives `$FF00` and the false conclusion that the player cannot move. He does walk there: diffing the tables, object 2 at `$1804`/`$1884` answers the d-pad. ⭐ **Probes 23-25 (2026-10-14):** location 001 read out of its own planes has exactly four trigger tiles - `(03,09)`/`(04,09)` index 01 on the staircase (back up to 002) and `(0D,0A)`/`(0D,0B)` index 00 at the front door, the same index the upstairs stair mouth held. So the trigger plane names a room's ways out without walking it. The descent 002 -> 001 repeats from slot 2 with input only, arriving at (row 06, col 0D). ⛔ **What blocks the front door is not geometry:** stepping down to (row 07, col 0D) sets `$011F` to 0 and it is still 0 after 4,080 frames (68 s) with nothing animating, nothing fading and `$0D13`/`$0D76` unchanged at 01/07. Pressing A into it **twice** ended with a black screen, the latch at `$40` and the position reading garbage - read, do not mash. ❓ Open with two candidates: `SET_INPUT` HOLDS and never edges, so an edge-triggered text advance may be invisible to a held button; and the byte that says "a text box is up" is still unknown. ⛔ Slot 3 is dead (saved mid-load); re-derive the state from slot 2 with the route in the note, and never save during a transfer. ⭐ **Probes 26-37 (2026-10-14): HE IS OUTSIDE.** The front door tile - (row 0D, col 0A) - takes loc `001` -> `1F0`, the world map in 1000 A.D., confirmed by screenshot. The route, input only: handover -> west along row 08 to col 14 -> down to row 0B -> right off the corridor and down the stairs to 001 -> one step down to row 07 starts MOM's conversation -> A x3 -> **START finishes the character-naming screen** -> A for her last line -> down to row 0B, left to col 0A, down onto the front door. ⛔ Retired: "pressing A breaks the state" - the dead-looking state was the game's **naming screen** (`$0119` 00, `$0D13` 1D, `$0117` bit 6, position reading garbage) and the A presses were *typing into the name box*, which read `AAAAA`. Three probes of byte-reading got that wrong and one screenshot settled it: look at the screen before writing a rule. What the "freeze" was: a text box holds `$011F` at 0 until every line is advanced, by design. ⚠ `$0119` reads 00 on the world map while the screen is fully visible, so it is not a black-screen test. States: slot 12 = the world map outside, slot 9 = the naming screen, slot 2 = the handover. ⭐ **Probes 38-42 (2026-10-14): HE IS AT THE MILLENNIAL FAIR, loc `005`, 400 G.** The house door leads to the OVERWORLD (`1F0`, the 1000 A.D. world map - the space *between* places, labelled with its era), and the fair is a place you walk to and step into: north to Leene Square, then A at the south entrance. The decomp project had already recorded that walk - `third-party/belthasar/tools/recipes/fair_entrance.json`, pad scripts plus the expectation `{"loc": "0x005", "wram": {"0x2C53": "0x90", "0x2C54": "0x01"}}` - and **replayed pad for pad through MCP it landed on loc 005 with gold 0x190: their oracle and this harness agree on the value, not just the location.** Their pad syntax is LakeSnes serial bits (`R=80 L=40 D=20 U=10 Start=08 Select=04 Y=02 B=01, A=100 X=200`, B = run). 📘 The game's own scene-name table is `third-party/ctviewer/data/snes_na_scenes.txt`, keyed by `$7E0100`: 001 Crono's Kitchen, 002 Crono's Room, 003 Lucca's Kitchen, 004 Lucca's Workshop, 005 Millennial Fair, 006 Gato's Exhibit, 00D Truce Mayor's Manor 1F, 013 Guardia Forest - the narration table the adapter wants, and the ROM's own. ⚠ The overworld is its own module: on `1F0`, `$0119` reads 00 and `$0117` bit 7 stays set while the map is on screen and answering the d-pad, and the position at `$1800+$0197` never moves (`disasm/notes/menu2_overworld_entry.md`: main loop `C2/23CF`, its own NMI at `$7E:0500`, state stashed to `$7F:2800-89FF`; the menu polls the HELD X at `$027C = 5`). States now: slot 15 = Millennial Fair, slot 13 = overworld outside the house, slot 2 = handover. ⭐ **Probes 43-55 (2026-10-14): MARLE JOINED - party `$7E2980 = 00 01`, storyline `$7F0000 = 08`**, exactly the `marle_joins` expect. The pendant came first by walking to object 15's tile and pressing A: `$7E2400 = D6 / $7E2500 = 01`, the pair `disasm/notes/field_item_gold_family.md` states for scene 439's pickup. **Marle is object 3** in scene 439 (`tools/regress_checks.json` names her join script at ip `$05F1..$05F9` and the adjacency moment by her tile byte `$1807`); a bare A press (not A while walking) ran the join, op 0x95 walking her to Crono. 📘 **Corrected field facts: tile = `x >> 8, y >> 8`** (8.8 fixed point; every earlier `>> 4` tile was nonsense) and `$1D1A-$1D1D` is the map window - loc 1B7 is 48x23, loc 005 is 48x29 below it. The plaza's exits, from its trigger plane at `$7E7080 + row*0x100 + col`: index 00 = the south edge (22..26, 22) into the fair; 01 = the north edge (23..25, 1) to the Telepod Exhibit; 02/03 = the west and east edges. ⚠ **The telepod show is gated on `$7F0055` bit 7** (reads `1A`, clear): the twins block the north stairs at row 1, which is what the decomp's `fair_candy` step sets (`$10055 -> B2`). Next leg: south into the fair, the fountain girl's news, back up, the candy stand, then `telepod_show` (loc 008) and `gate_to_600` (loc 071, storyline 0C, 600 A.D.) - the fair's end. ⚠ Harness lessons: a frame-exact pad script from another engine holds only while the engines agree (the `fx_a_*` chain matched its oracle through the demo - `$2990=84`, `$29C4=B3` - then ran a scene out of step, visible only in a screenshot); mark blocked **edges**, not tiles, or the walker strands itself; `RESET` is a no-op on this MCP build, so a true power-on is `LOAD_CONTENT`. States: slot 21 = the plaza with the pendant, **slot 22 = Marle joined**, slot 24 = the plaza at (25,8) below the twins. 🔧 **Mesen's headless CLI is installed here** (`$HOME/.local/bin/mesen-agent`, Windows x64 v0.1.0 from `atonamy/mesen-agent`, checksum-verified 2026-10-14; SNES verified on this ROM: `SnesWorkRam` = the whole 128 KB `$7E0000-$7FFFFF`, `SnesSpriteRam` = OAM, `.mss` states, scheduled `--input`, breakpoints, traces, Lua). **The decomp's pad scripts translate straight onto it** - `--input '0:b@11300-11306' --frames 11486` for `fx_a_newgame`'s `0:11300,1:6,0:180` read `$2990 = 84` and `$29C4 = B3`, the recipe's own expect, and the same `$0100 = 01B1` dirty-WRAM value the MCP harness leaves. **STANDING RULE (2026-10-14, the user's): every Mesen console goes through this CLI** - NES, SNES, Game Boy/GBC, GBA, PC Engine, SMS/Game Gear, WonderSwan - not a GUI and not a second harness; RetroArch's core build stays only for the consoles Mesen does not cover (PS1, PSP, N64, DS, Genesis, Dreamcast, PS2, 3DS). Memory spaces measured here with `--frames 0 --list-memory` (`C:/Users/Public/mesen-consoles.sh` re-runs it): NES `NesInternalRam` 2048 + `NesSpriteRam` 256; SNES `SnesWorkRam` 131072 + `SnesSpriteRam` 544; GBA `GbaIntWorkRam` 32768 + `GbaExtWorkRam` 262144 + `GbaVideoRam` 98304. ⚠ Only NES, SNES and GBA ROMs exist under `Dropbox/games/` here, so Game Boy, PC Engine, SMS/Game Gear and WonderSwan are installed but unexercised. So the next Chrono Trigger run should replay the recorded chain there: frame-exact, no per-token round trips, ~60 fps (11,486 frames in 3m11s), and OAM readable means a character can be identified by sprite instead of by sweeping tiles with the A button. ⚠ Pass native `C:/...` paths to it - an MSYS `/c/...` path writes artifacts under `C:\c\...` while still reporting success. 📘 **Where the answers live:** `reverse-engineering/ctds/decomp-paths.md` - the five vendored Chrono Trigger projects under `third-party/` and which parts of each have earned their keep: belthasar's 105 recorded input recipes (replayable through the harness, with asserted results), its `tools/recipes.py` pad syntax, `src/collision.*`, `src/field.c`, `src/ct_vm.*`, `src/ct_world.c`, `src/harness_drive.c`, the 267 `disasm/notes/` dossiers, and the ROM's own location names at `ctviewer/data/snes_na_scenes.txt`. Grep these before probing.

## PSP (parked, with a measured capability note)

- [ ] **PPSSPP exec hooks — SURVEYED, NOT STARTED.** (When this lands, wire it into the debug
  channel's `count` and `trace` too: `DbgExecHook` in `Core/pokecore.cpp` names the GBA today and
  becomes an `OgaCoreOps` member once a second backend has hooks.) Read from the pinned source while looking for
  the PSP analogue of the GBA exec-hook work; written up in `docs/research/ppsspp-exec-hooks.md`.
  Headline: the IR interpreter (what this app runs) has a COMPLETE real exec-hook path
  (`IROp::Breakpoint` emitted by `IRFrontend::CheckBreakpoint`, fired in `IRRunBreakpoint`), with
  block-cache invalidation already handled. ⛔ The project's existing note that “the IR
  interpreter's memory ops bypass MemChecks, so use the classic interpreter” is about MEMORY
  breakpoints; EXEC breakpoints work on the fast IR path.
  It would make three reads more precise: a routine that runs and returns inside one frame, what
  called what (live confirmation of the board-tooltip decomp call path), and the ordering of
  several writes to one address in a frame. ⛔ All three are OBSERVABILITY, not speech — a
  firing hook says nothing to the player by itself, and anything turned into speech must pass the
  announcement queue's rate limits. PARKED because the native Dissidia reader works without it and
  no player-visible bug needs it today; start it when one of those three blocks a feature, with the
  same prove-the-primitive-then-measure-cost spike the GBA work used
  (`tools/gba-debug-hook-spike.c`).

- [x] **GBA exec hooks are REAL breakpoints now (2026-10-08, v0.6.4).** The reader's text/menu
  hooks read CPU registers and the movement poll read them a frame late, so in-world speech was
  garbage ("49154:58718", "4", spaces). mGBA HAS real breakpoints and the debugger was already
  compiled in; our frame driver called runFrame(), which does not check them. Now
  memory.registerexec installs a real breakpoint via the new oga_set_exec_hook binding, and
  gba_frame drives mDebuggerRunFrame only when hooks exist. Measured before/after on the same
  Emerald savestate and input: garbage -> "BAG", "CLOSE BAG", "Return to the field.". Cost ~2.2x
  baseline, still ~50x faster than real time. Gate: scripts/gba-exec-hook-test.sh (3 mutations).
  ⚠ Host-proven only; no device has run it.
- [x] **Game Boy sound and the "numbers" are FIXED (v0.6.6).** Two real bugs, both measured on
  host with real cartridges:
  (1) **Every GB/GBC/GBA title was SILENT on iOS.** `memset(&opts, 0, sizeof(opts))` left
  `opts.volume` at 0, and mGBA multiplies every sample by `audio->masterVolume`
  (`sampleLeft = (sampleLeft * audio->masterVolume * 6) >> 7`), so the game played and the host
  threw all of it away. Instrumenting mGBA's own sample site printed `nr52=81 vL=7 vR=7
  masterVol=0` — the console's registers proved the game was fine. Fix: `opts.volume = 0x100`
  (`GB_AUDIO_VOLUME_MAX`, mGBA's own default). Measured: Crystal 0 -> 2,570,978 nonzero samples,
  peak 22652; FireRed 3,145,244 nonzero, peak 24528.
  (2) **The "bunch of numbers" was the native GBA reader attaching to a GBC cartridge** and
  reading GBA addresses at it. Fix: a console gate in `gba_attach` (`g_platform == 1`). Measured:
  Crystal refuses and logs why; FireRed still attaches.
  ⚠ Host-proven only — no phone has heard either fix. Android is unaffected by both (no native
  GBA reader there; it reads the console correctly via Lua) and, at v0.6.6, still had NO
  emulated-audio path, so Android Game Boy games stayed silent — added since, see the next entry.
  ⛔ The first attempt fixed a real bug (the NULL `read_audio` slot) and proved it with "2048
  frames returned" — which a ring full of ZEROS also satisfies. The gate now measures peak
  amplitude and the nonzero fraction, and both bugs were re-introduced to confirm it fails.
- [~] **Android Game Boy games play their own sound (2026-11-24, host-tested, NOT yet heard on a phone).**
  They were silent: `MGBARunner` ran mGBA, mGBA filled its audio ring every frame, and nothing
  read it (iOS had the same hole until v0.6.6; Android's GB path never links `Core/gba_core.cpp`).
  Now the frame thread drains the ring right after each frame (`runGbFrame` ->
  `MGBARunner::drainAudio`) into `GbAudioQueue.h`, which resamples to the 32768 Hz every Android
  session uses, and `GbGameSession` plays it through an AudioTrack from its own thread (the DS and
  PSP shape), stopped and joined before the core is torn down. GB, GBC and GBA all take this path.
  (Same day, later: the Game Boy moved onto the shared Core, so the drain now lives in
  `Core/gba_core.cpp` and the queue in `Core/gb_audio_queue.h`; see "Android on the shared Core".)
  Three details that matter by ear: the 131072 Hz Game Boy stream is AVERAGED down, not picked, so
  square-wave harmonics do not fold back as whine (a 30 kHz tone leaves 10% alias, against ~100%
  picking); the resampler's phase carries across frames, so there is no 60 Hz click; and the GB
  frame clock is now PACED to the console's 59.7275 Hz like the other sessions', because on a 90
  or 120 Hz screen it ran the game 1.5-2x fast, which with sound on would overproduce audio and
  be heard as gaps. The backlog is capped at a quarter second. The Settings "Game sound" switch
  now gates it (speech and the reader's cue sounds are untouched), and the master volume is set
  explicitly (`opts.volume = 0x100`), the iOS v0.6.6 bug, though this runner never zeroed it.
  Gate: `scripts/android-gb-audio-test.sh` (20 behaviour checks on the real header, 4 mutations,
  9 wiring checks) in adapter-tests CI.
  ⚠ OPEN: nobody has listened on a phone. To close it: play a Game Boy game on Android and hear
  its music and effects at normal speed and pitch, with no crackle; flip Game sound off and on.

- [x] **The Game Boy "numbers and nil" report was WRONG, and the real bug is fixed (v0.6.4).**
  Measured on Red: the GB path reads Oak's speech line by line with zero nil, zero raw numbers and
  zero hook errors -- that symptom is GBA-title-screen only. The real defect was a RESET handler
  (init_script at the entry vector) firing from the movement poll, re-speaking "Ready" 729 times in
  one run and rebuilding the reader every step. Now 729 -> 1, dialogue preserved. Gate:
  scripts/registerexec-kind-test.sh (3 mutations).

## Game readers

- [~] **ALttP auto walk: what is left (updated 2026-12-22).** Done: the stop earcon (bit 16 of
  `poke_cue_health`, voiced by iOS `CueSynth` and Android `PspCueSynth`), the push-block
  census from the live `$7E:F940` table (`oga::AlttpPushBlocksInRoom`, logged by DumpState
  as `pushblocks=N`), and — wired 2026-12-22, contract-tested, not yet run on a phone — the
  `alttp_auto_walk` per-game setting (`docs/design/per-game-settings.md`) calling
  `poke_set_alttp_auto_walk` at session start on both iOS (`GameSession.start`) and Android
  (`MesenGameSession` → `MesenAccessibilityScript.setAlttpAutoWalk` → `MesenSessionJNI.cpp`)
  plus exposing `WalkToggle` ("Auto walk") in ALttP's supported commands on both platforms
  (`AdapterCommand.swift`, `tools/android-library-gen.cpp`, `AdapterLibraryData.kt`,
  `MesenAdapterCommands.WALK_TOGGLE`). Left: (1) indoor steering, which must stop before any
  room with a push block or an unknown census (§6); (2) the stage B Kakariko walk; (3) hear
  the earcon and exercise Auto walk on a phone; (4) check `pushblocks=` against a real
  dungeon room with push blocks.

- [x] **Dissidia title tap-to-read diagnosis + fix:** root cause was the
  ready gate, not the fingerprint — `Ready()` was `ManagerOk()` only and
  `CmdWhereAmI` gated on the manager before reaching the title, so on-device
  (manager slot not live on the pre-game title) every command was refused as
  "Game state is not ready yet." Fixed: title/setup screens are fingerprint
  readers — `Ready()` includes title/Play-Plan/Bonus-Day, `CmdWhereAmI`
  speaks them before the manager gate, and D-pad MenuNext/Prev/Left/Right
  re-read the title/setup cursor from RAM (no tracking to desync, same rule
  as the YES/NO dialog nav). Host tests cover manager-dead title speech,
  D-pad re-reads, and the still-not-ready neither-live case. Needs on-device
  re-proof with the same CSO (title row should now speak on Where-Am-I and
  on D-pad moves). Update 2026-09-30: menus now speak with no tap at all --
  the adapter gained a frame-polled identity watch (OnFrame, driven by
  poke_frame every frame): title/setup/dialog RAM cursors plus main-menu and
  options entry announce on change after a 2-frame confirm, battle/board and
  the toggled trackers suspend it. iOS InputBridge now forwards D-pad edges
  as MenuNext/Prev/Left/Right (the adapter.h contract -- previously only OSK
  keys were forwarded, so echo-tracked menus never moved). Host tests: 8 new
  watch cases (entry, move, steady-silence, fingerprint-break/restore, board
  and battle suspension, dialog, options). Needs on-device re-proof: title
  row should announce on appearance and on every D-pad move.
- [x] **Dissidia board pop-up descriptions:** arrivals read the pop-up verbatim
  from a pinned per-type TEXT table ("Stigma of Chaos. Engaging this piece
  finishes the level." / "Potion. Restores HP and EX Gauge to 100%."). Text
  verified twice (s109/s110 tooltip OCR + live prologue-3 RAM tile table at
  0x9C10C3C/0x9C10D02 -- heap, moves per boot, so TEXT is pinned, not address).
  Future: a real RAM reader -- record format known (u16 len, u16 0x0010?,
  01 01 81 FF magic, name, 1B 0A seps, wrapped desc lines) but index scheme +
  base pointer unknown (no absolute pointers into the block).
- [ ] **Dissidia enemy pop-up text:** the roster exists in RAM (heroes +
  enemy titles as a length-prefixed UTF-16LE name pool, e.g. prologue-3
  0x9C10878: Warrior of Light..Shantotto then False Stalwart..Counterfeit
  Youth), but marker->name is unmapped. Candidates: catalog O+8 (type0 reads
  1; possible one-based character index), catalog O+10 (0x98), and O+20 (6;
  possible level), all unverified. Falsified: slot+4 is not a name ID -- the
  enemy at (2,2) reads 0x0152=338, exactly the foe HP observed when that
  battle is instantiated -- and catalog O+0 (type0 0x8A, type2 0xCF, type5
  0x9B) is not a local/global record ordinal (counts do not match).
  Live retry 2026-09-30: clean boot/load reached the same chained board
  (M=0x08C168F0, P=0x9C115C0, B=0x9C11740, D=0x9C11940), and a no-press dump
  reproduced cursor (0,2), the sole enemy at (2,2), slot+4=338, and catalog
  fields O+8=1/O+10=0x98/O+20=6. The screen remained in the noninteractive
  board-camera presentation: repeated debugger D-pad presses were accepted
  while D+0x194/195 stayed (0,2), so no enemy tooltip appeared and no press
  was treated as evidence. Offline follow-up found an adjacent integer/offset
  table at 0x9C106F8..0x9C107BC and two ordered manikin-title sets in the
  pool, but did not find a pointer or proven field joining the active catalog
  record to a title. Decompile 2026-10-01: the board tooltip builder is
  FUN_001cfe78 (key->O via FUN_001c5d90, then name via O+10 through
  FUN_001f1750, title from +5, name text from +4 via
  FUN_00194e24->FUN_0024e5d8->FUN_000fd0f4; task6:5176/5249-5286,
  api-base:67587-67698; string lookup is FUN_00194df0 on DAT_00394218).
  So O+10 is the species/name index (0x98 observed), not display text --
  live proof still needs O+10 read + f1750 deref + OCR match on TWO
  different enemies. 2026-10-01: live board reached (Trunks save, Odyssey
  I-1 Order's Sanctuary, Epyon save chapters verified turning I->II->III).
  Tooltip OCR ground truth "False Hero / Lv 1 / BATTLE MAP / Order's
  Sanctuary" on big figure AND blue pawns (second species still open).
  Same-boot RAM diffs: tooltip latch pair (low u16 2->3 + 0xFFFF->0x0000)
  + hover flag 0->1; pool string present with tooltip closed (pool, not a
  display copy); NO in-RAM pointers to pool strings anywhere (species table
  lives outside user RAM) -- reader must use index/latch method, and all
  addresses shift per boot. Next: cursor-tile field (float-block +
  small-int candidates noted) + a second species name. 2026-10-02: WIRED for 5 live-verified keys (commit 8b59694, 155/155 Dissidia
  checks): 0x30 False Hero (Trunks board), 0x137 Delusory Knight / 0x138 Transient
  Lion / 0x139 Imaginary Soldier / 0x13A Capricious Thief (Cecil board, EPYON 100%
  save Destiny Odyssey IV). Species key = s16[O+10]; keys globally unique per
  enemy (Trunks base 0x30, Cecil base 0x137). Table: kEnemySpecies in
  Core/dissidia_adapter.cpp. Unknown keys keep "enemy here." + log the key.
  Still open: Trunks 0x31/0x7F/0x80/0x32 (tooltips AND Opponent Info blank --
  Scan mechanic suspected), Terra board.
  Until then unverified enemies stay "enemy here." -- never guess.
- [x] **NEXT LIST coroutine 2026-10-02:** (1) Terra board banked 2/7
  (0x177/0x178 wired; 0x179-0x17D fight-gated, needs battle automation);
  (2) tutorial hints DONE (engage + DP-zero, eebdc25); (3) dialogue: portrait
  names + 137-scene tables + runtime scene-ID/title all DONE
  (044b59a/d7db670/889eecd/1796757, 175/175 green).
- [ ] **Trunks unknowns via Scan** (0x31/0x7F/0x80/0x32 tooltips blank +
  Opponent Info blank, likely Scan-gated), ~2-4 h uncertain.
- [ ] **FE11 past-prologue save,** open-ended hours+. **UNBLOCKED + PARTLY DONE 2026-10-08:**
  two USA saves exist (`~/fe/saves/`). Continue works with `fe11-usa-finalboss.sav` (reaches
  Chapter Saves -> Endgame; 15 units, map cursor valid) but NOT with `fe11-usa-ch10.sav` (returns
  to the main menu). The Chapter Saves screen is now read (`FeFileSelectActive`, stage byte
  0x020E3CA8 = 02, two boots). Still open: the highlighted-slot cursor (no ordinal found;
  0x0224F540 is static), the Map Savepoints list, and battle-preparation/unit-list screens.
- [x] **Device build:** v0.4.0 predated the Oct-2 Dissidia work; superseded by
  v0.5.0 (2026-10-04) through v0.6.8 (2026-10-10), all cut after it.
- [ ] **Dissidia Tutorial-mode prompts:** tutorial fights already get the
  battle/QTE path (fighters + prompts resolve there), but the scripted
  instruction sentences ("Bravery attacks: use circle") are OCR-only with no
  RAM source pinned. Next: find the prompt-text source and speak each new
  instruction tersely on change.
- [x] **Dissidia cutscene AD (2026-10-01):** best practices researched --
  present tense, describe-then-dialogue, name speakers (boxes have no
  names), voice unvoiced on-screen text, fit between lines, never over
  them. Opening narration + Chaos-speaks + Garland-answers described:
  script + 3 audio renders in docs/research/audio-description.md.
- [ ] **Dissidia dialogue-box reader (partly done 2026-10-02):** scene title
  on entry + speaker name per portrait change (verified IDs) are wired and
  tested. Still missing (this entry also holds the former "Dialogue remainder"):
  (a) per-line speaker via advance-map (portrait change -> table order ->
  per-line speaker, needs box-line segmentation validation); (b) portrait
  address boot-stability proof across boots; (c) quoting the line text itself,
  which needs the current-line text anchor (heap, no pointer found); (d)
  portraits beyond the 5 verified, i.e. portrait table growth per scene walked.
- [x] **Dissidia name-entry reader:** implemented as the universal PPSSPP OSK
  reader (`Core/osk_echo.h/.cpp` input-echo engine + `OskToggle/Type/Delete/
  Space/Shift/Finish` commands, `oga::Command::OskToggle..OskFinish`): Dissidia
  wires it with guest-buffer grounding (`OskParams` 0x09B3FAE4 chain, outtext
  0x09B3FC00 revalidated every use) and Play-Plan auto-exit; iOS auto-forwards
  pad A/B/X/Start/Select on the down-edge (silent unless OSK live). Host tests:
  `scripts/osk-echo-test.sh` + 8 OSK cases in the Dissidia suite, full
  `scripts/adapter-tests.sh` green. Needs on-device proof with the same CSO.
- [x] **FE11 menu reader:** DONE Oct 1 2026 (was: ready gate map-only, pre-map
  flow sat at "reader loading" — confirmed on-device 2026-09-27). Title, main
  menu, and difficulty now speak via content-anchored predicates in
  `Core/fe_access.cpp` (menu string-bank scan + stage byte 0x020E3CA8 +
  difficulty cursor flip-flop, all gated so drift yields silence, never a wrong
  line) with MenuState/Next/Prev/Left/Right in the adapter; ready gate is map
  OR tracked menu. Proven live on two boots (title/menu/Normal/Hard speech).
  Queued RE: save-file landing rows, file-select/preps screens (need a save),
  prologue advance. (Original brief: map out the menu screens with the same
  content-scan anchoring the map reader uses, add menu states to the ready gate
  and menu commands to the adapter.)

- [x] **CI builds the DEVICE IPA (2026-10-07).** The simulator workflow was always
  green, so "iOS CI works" was true while the only artifact Devin installs was
  hand-built on one box and attached by hand — a release whose IPA is unreproducible
  from its own tag, and a device build nothing verified. New
  `.github/workflows/ios-ipa.yml` builds the device core, packages an UNSIGNED ipa, and
  on a `v*` tag attaches it as `OpenGameAccess-<tag>.ipa` (the name the hand-upload
  path used, so no link breaks).
  ⛔ `scripts/build-core.sh` hardcoded xtool's artifactbundle SDK — that is WHY the
  device build had no CI. It now resolves `SDK=` -> `SDKROOT=` -> `xcrun --sdk
  iphoneos` -> xtool's bundle, last, so local behaviour is unchanged (verified: a real
  local build still archives the same size).
  `scripts/verify-ipa.sh` asserts on the UNPACKED artifact (platform `ios`, unsigned,
  reader sets by name, >=33 cue WAVs, the cue binding, no game data);
  `scripts/verify-ipa-test.sh` mutates the real IPA into each known-bad shape and
  requires rejection.
  **Three bugs in the plumbing surfaced, each invisible until it ran somewhere new:**
  1. `find -iregex` is GNU-only — on the macOS runner it errored, returned empty, and
     read as "no game data", passing a deliberately-ROMmed IPA. Portable `-iname` plus
     a probe that proves the search works before an empty result is trusted.
  2. The workflow's path filter listed scripts by name but NOT `verify-ipa.sh`, so the
     commit fixing a bug in that gate could not trigger the gate. Now matches classes
     (`build-*.sh`, `verify-ipa*.sh`).
  3. No `permissions:` — the token was read-only and `action-gh-release` failed with
     "Resource not accessible by integration". Only reachable on a TAG, which is the
     one run a release gets; found by exercising the tag path on a disposable tag.
  Verified: a full tag run went green and the released IPA was downloaded back and
  passed the gate independently. (Two CI builds of identical source differ by 46 bytes
  — `LC_UUID` is random per link. Content is identical.)

- [~] **Mortal Kombat: Unchained (PSP, ULUS10102) adapter:** far past the
  2026-10-16 scaffold this entry originally described. Live-verified and spoken:
  main menu, Kombat submenu, character select, fight state (health, round wins,
  timer), pause menu, and Konquest dialogue (auto-speaks each new line). Host
  tests: 172 checks, all passing locally (2026-11-12). On GitHub main since
  2026-10-17 (commit 96746ce), with Hermes's 2026-10-19 commits wiring the
  red objective line's speech and gating Konquest on flag A alone. **2026-11-12:
  the dojo lesson prompts are spoken.** The drawn move-name and input boxes are
  backed by ASCII in the resident training table: name pointer `0x09179814`,
  input glyph `0x09179818`, drill counter `0x09179808` as
  `(required << 8) OR done`. Measured live against screenshots, then proved by a
  driver that played the whole dojo from those words alone (all named lessons
  2/2, four-attacks drill 4/4). The adapter speaks `Move, Leaning Fingers.
  Triangle. 0 of 2.`, speaks the count as it advances, and repeats the current
  move on WhereAmI. **2026-11-12, same day: village conversation text is
  spoken.** Village talk is not a button — walking near a villager starts a
  letterboxed cutscene, and the line is drawn as a subtitle. The live line sits
  at `0x09106354` (whole) and `0x09105F6C` (word split); the workspace is never
  cleared, so speech rides on change and the first line seen is swallowed. Also
  corrected the old "no proximity trigger" note, which was measured at 3-7 AM
  when the quest NPCs are despawned. The live NPC table is at `0x09151098`,
  stride `0x810` (name, position, state), read by `scripts/mku-npcs.py`, and
  `Circle` meditation fast-forwards the clock to a quest window. Host tests:
  178. Still open: finishing a quest end to end (Apep's own cutscene was never
  triggered on the bench), the QUIT GAME dialog's selection (decomp route), and
  free-roam position/sector/clock (the HUD draws a compass + grid coordinate;
  their RAM values are unlocated). Detail:
  docs/reverse-engineering/mortal-kombat-unchained.md.

- [~] **Kingdom Hearts: Birth by Sleep (PSP, ULUS10505) adapter:** local only,
  pushed 2026-10-21 at the user's word (the push was LAST on his
  completion list until he moved it up). Host
  tests: 140 checks, all passing locally (2026-10-22; the pushed state had 95).
  Local-only fixes since the push, all live-verified and awaiting the user's
  push word: the title-gate triple witness, the difficulty-object locator
  (SYSTEM.DAT +0x20 shift), and the camp-menu screen-registry locators +
  slot-list churn fix (see the camp audit item above). App-exposure audit +
  Mirage Arena Hub landmark Guide also wired locally 2026-10-22 (see the
  wiring item above). Live-verified and spoken: title
  and difficulty menus, field state (character, health, selected command,
  gauge), world + room names and player position, camp menu and command
  inventory, the Meld Commands screen, lock-on foe readout (health + distance),
  and the lock-on beacon data feed. Still open, in the user's order: directions
  to exits/objectives (landmark tables — the Mirage Arena Hub table is wired
  behind Guide; other rooms still open), the enemy's
  NAME, multi-enemy awareness, Focus/shotlock + D-Link + low-HP warning,
  game-over and movie-pause menus, meld speech, the remaining camp sub-screens,
  save/load, shops, field dialogue boxes, world map speech, and Command
  Board/minigames/arena entry. Detail:
  docs/reverse-engineering/kingdom-hearts-birth-by-sleep.md.

- [~] **Chrono Trigger (SNES, USA) — first adapter slice (2026-11-28):** `kChronoTrigger` in
  Core/ct_adapter.cpp, keyed `crc:2d206bf7`. Built on the research entries further down
  (probes 1-55, the decomp, the Compendium). Speaks place names on arrival (the ctviewer scene
  table, generated by tools/gen-ct-scene-names.py; world maps by era), the naming screen (A
  types, Start keeps the name), and on request Where Am I (place, exit count, "the game has
  control"), Guide (each exit, where it leads, the tile offset from the lead), Status and the
  party walk. ⭐ The exits come from the ROM's own exit table at `$E5:0000`, read through a new
  read-only ROM window in Core/snes_core.cpp (`SNES_ROM_BASE` 0xC00000) — no game data ships.
  Host test 204 checks, 147 sabotage mutations caught. Driven live on the owner's cartridge through
  the app's SNES core with the decomp's `fx_a_*` recipes: it found and fixed the attract demo
  being announced (gated on `$7F0057` bit 2) and garbage directions on the naming screen, and Status reading the demo party at the title. ⚠ The
  replay harness is not frame-exact (Mesen runs on its own thread). ⭐ **Dialogue (same day):**
  every field text box is read page by page in the game's own words — the box machine at
  `$0129`, the string at `$012A` in the scene's table `$012B-D`, decoded from the ROM (the
  dictionary at 0x1EFA00) with the RAM name buffer `$2C23` for names; live on the opening's
  lines, every page turn a state-8 entry. ⭐ **Choices:** the decision machine `$0162`-`$0165`;
  the highlighted answer is read as it moves ("No. 2 of 2."), live on Marle's pendant question.
  ⭐ **Names inside text:** {item} (`$7F0200`), techniques and enemies (code `12`, the id at the
  number cursor) from the ROM's name tables, the way `C2/5A4C`/`C2/5B9B` print them; all 630
  records checked against the decomp's decoder on the owner's ROM.
  ⭐ **Routes:** Guide speaks a walking route in counted legs over the room's own collision
  planes (`$30C0`/`$7040`/`$70C0`, the ROM's height gate), fewest turns among the shortest,
  diagonal on stairs; live, all three house routes walked as spoken reached their rooms.
  ⭐ **People:** routes go round solid people (the ROM's actor check `C0/9923`); live, round Mom
  in the kitchen and out the door.
  ⭐ **Footsteps and wall bumps:** a tick per tile walked (the routes' unit) and a thud when
  pushing into a wall (intent `$1D2C/$1D2D` with applied velocity `$1D32/$1D33` zero), new cue
  bits 32/64 voiced on iOS and Android; live, four steps for "4 tiles left".
  ⭐ **The world map:** place names on arrival ("Truce Inn. A enters.", the latch `$1B32`), the
  nearest place, and Guide's routes in 8-pixel steps over the mover's own walkability, from the
  entrance records `$7E7E00` and the ROM's place names `$06:F400`; live, four routes from Truce
  walked as spoken and entered.
  ⭐ **Route following:** each turn of a Guide route says what is left; straying says "Off the
  route."; live on the bedroom stairs and to Leene Square.
  ⭐ **The ferry:** "The ferry to Porre." from `$1BA7` bits 2/3; the world map's arrival is now
  announced (it keeps `$0117` bit 7 set). Live: paid the Truce clerk, rode to Porre. ⚠ The Epoch
  is unread: no save that far.
  ⭐ **Battles:** start and enemies, turns, command/item/target cursors, HP changes, defeats, the
  end (`$0117` bit 0, blocks `$5E2D`/`$5FAD`, `$95D5`/`$95DC`/`$95DB`, `$A62D`, `$1580`); live, the
  Gato fight start to finish. ⭐ **The menu:** ribbon, screens, the Item screen (`$0A00` `0601`,
  `$0067`, `$0411`, `$0054`); live in Gato's exhibit.
  ⭐ **Routes by the walker's own probes** (`C0/9AD3` points, `C0/8A6D` sweeps, diagonals landing on
  stairs): live in Algetty (an 11-leg climb) and the house again. ⭐ **Tech list and rewards in
  battle** (`$9EE3`, `$B28C`/`$B2A5`/`$B2DB`/`$B2A7`) and **the menu's Tech screen** (`$0F4C`, MP
  `$CC:253B`); live from Fantasyanime's SNES save #9.
  **Next:** the Epoch (save #9 slot 1), the menu's Equip/Save screens, Mt. Woe's summit route.
  Design: docs/design/chrono-trigger-adapter.md.

- [~] **Pokémon Stadium (N64, USA Rev 2) — lineup + battle reader, run live (2026-11-26):**
  `kPokemonStadium` in Core/n64_adapter.cpp, keyed `n64:NPOE:2` (LoadN64Rom
  looks up cartridge ID + header revision before the console row). Reads the
  lineup (your six with their buttons, each pick), the game's own battle text
  (enemy nickname → species), the command-menu line, the Fight menu by C button
  with PP, the switch list (the battle's three only), settled HP changes from
  the draining record, faints, switches, status and Attack/Defense/Special
  stages; health beeps; Where Am I, Status (long form), team walks with
  positions — the enemy's limited to Pokémon seen on the field (parity). Brief
  battle speech is a per-game setting on both platforms; unreadables go to the
  reading log. Ideas from docs/accessibility-tricks.md (table in the spec).
  Host test: 118 checks; 25 sabotage mutations all caught. Driven live headless
  from boot through the lineup and three battle turns on the owner's cartridge
  (transcript in the spec). ⛔ The bench addresses are RAW (host-order words);
  the reader uses CPU addresses — translation table in the spec.
  Moves are picked with the C buttons; the app's pad gained C-up (and the
  N64's L) in devinprater/open-game-access#56, so every move is reachable. **Next:** a phone
  run; the switch screen's buttons; the "Keep battling?" prompt (its
  signature's hand-word addresses are not in the repo); a "your move" chime
  (needs a CueSnapshot field); an `n64:` display form for the library's
  "Supported game code" line. Not built on device: the Swift UI files
  (GameSession, SettingsView) and all Kotlin — swift-check type-checked only
  GameSettings.swift and AdapterCommand.swift.
  Earlier data work: crowned and screen-verified: the party store (HP, species, level,
  status byte, moves + PP for all six, both teams), HUD HP, the battle-phase
  word, the "Keep battling?" dialog word, and stat-stage indices 0 (Special),
  2 (Defense) and 3 (Attack). Battles 1–3 are banked via Save and Quit. Still
  open: confusion (never observed — no trainer through battle 4 carries a
  fishable confusion move), freeze, substitute, the foe's stage array, stage
  indices 1/4/5/6/7, the continues-remaining count, and the Phase 2 road
  screens. Current blocker: the second send-in in battle 4 never lands (the
  pick screen's input rules are the open question); per the user, finish the
  confusion hunt and the foe's stage array, then park. Spec:
  docs/design/pokemon-stadium-adapter.md; evidence:
  docs/reverse-engineering/pokemon-stadium.md.

## Verification

- [x] Add `MGBA_DEFS` and `MGBA_INC` specifically to the `gba_core.cpp` C++ compile; validate cached objects against compiler/toolchain, effective flags, target, SDK metadata, and compiler-emitted header dependencies (including generated `flags.h`). `scripts/build-cache-test.sh` passes, and both archive builds pass locally with verified cache hits on the next run; the remote simulator core-build step passed in [run 36212903265](https://github.com/devinprater/open-game-access/actions/runs/36212903265).
- [x] Make all three adapter tests link the complete four-adapter registry; `scripts/adapter-tests.sh` passed locally.
- [x] Add a Linux GitHub Actions workflow; the adapter-host-tests check passed on [PR #1](https://github.com/devinprater/open-game-access/pull/1).
- [x] Re-ran the full simulator workflow after the link fixes: `.app` packages and boots on a simulated iPhone (run 36235169070, all steps green; screenshot shows the idle UI).

2026-10-02: task1 banked 2/7 Terra species (0x177/0x178 wired, tests 160/160); 0x179-0x17D fight-gated. Task2 DONE: board hints (engage + DP-zero, verbatim pool).


## NEXT UP — marked 2026-10-14 by the user

### 1. GBA: get Mesen past the BIOS wall

Mesen's GBA core loads a ROM, parses the cartridge header (Buu's Fury reads `DBZBUUSFURY`, game
code `BG3E`, EEPROM save) and runs 3,000 frames with `ok = true` and exit 0 — **while the screen
stays a flat colour and EWRAM stays empty: 0 to 26 nonzero bytes out of 262,144 across three
different games.** That is a GBA that never runs its boot code, and the JSONL looks like success.
The core wants a GBA BIOS, and this machine has none (only DS and PlayStation firmware under
`Dropbox/games/Bios`).

- **Needed from Devin: a 16 KB GBA BIOS dump from his own hardware.** Until it exists, GBA work
  stays on mGBA, which needs no BIOS. (Game Boy needs nothing: Pokemon Red reached its title
  screen first try, so NES, SNES and GB are already real here.)
- Then: put the BIOS where the tool looks for firmware under `--home`, re-run the GBA titles, and
  accept the result only when EWRAM has content and a title screen renders — never on exit 0 alone.
- **No adapter exists for the DBZ GBA titles** (Buu's Fury, Legacy of Goku II, Supersonic Warriors,
  Advanced Adventure, GT Transformation). A candidate once the console boots here.

### 2. DBZ: Attack of the Saiyans (DS) — drive the adapter against the live game

The adapter is written and registered (`Core/dbz_adapter.cpp`, `dbz-saiyans`, game code `BRPE`;
commands WhereAmI / NextAlly / PrevAlly / NextEnemy / PrevEnemy / DumpState; synthetic-memory host
tests in `scripts/dbz-adapter-test.sh`), and its map was confirmed against the game's own Status
screen: party pointer array `0x020CC774`, count word `0x020CC794`, records at `0x020CD660` with
stride `0x24C`, HP `+0x0A0`, KI `+0x0B0`, NEXT `+0x240`. What has never happened is driving it
against the running ROM.

- **Next: run it live and check the spoken names and stats against the Status screen.** A spoken
  name that matches the screen is the acceptance test; a plausible-but-wrong neighbour record is
  the failure this map was built to avoid.
- Still open in `docs/reverse-engineering/dbz-attack-of-the-saiyans.md` (reconciled 2026-12-05 —
  this bullet previously listed two items the doc has since closed): `0x020CC770` is the **Zeni
  counter** (proven static: `FUN_020469C4` adds its argument to `*0x020CC770`, clamped; proven
  live: 0 → 80 after battle 1), and the count word's **low u16 is the entry count** (time series:
  `0x00060003` → 6 entries at init, `0x00030003` → 3 after; the low half tracks the list length
  exactly). Genuinely still open: the count word's **high u16** (observed constant `3` across every
  state; one experiment settles it — field or recruit a 4th member and see which half moves), the
  **AP address** (Status screen shows AP 0; `+0x240` is NEXT, not AP), the **prologue completion**
  thread (round 20 audit §20.4 left "align live stands to the file frame" as round 21's first job;
  tut02 has never been entered), and the live drive itself. ⛔ Never narrate from the 8-record
  character-definition array: it includes two entities the player cannot field.
- [x] **MK Unchained Konquest: the Guide also names the nearest three villagers (2026-11-17, host-tested, not yet run on a device).** After the four landmarks, the Guide reads up to three spawned NPCs within 40 units, nearest first, with distance and the same facing-relative clock bearing; unseen names stay "Someone". Uses the 0x810-stride NPC table (mortal-kombat-unchained.md, "the NPC table"). Still open: the bridge chain (dog woman -> butcher meat -> guard) needs a bench hunt.
- [x] **MK Unchained Konquest: meditation is announced (2026-11-17, host-tested, not yet run on a device).** Circle seats the player (y 0.87 -> 0.23, input ignored, clock races); the adapter says "Meditating. The clock is running fast." and "Standing again." on the debounced height edge, village box only, silent when a bout or dialogue owns the screen. Only two heights were measured, so check other areas before widening the box.
- [ ] **MK Unchained Konquest: say something on the Inventory screen (found 2026-11-17).** Square opens it in free-roam (12-slot grid plus a six-colour KOINS column), Triangle closes it, nothing is spoken. Next: find the cursor and slot words, and the koin counts, with a live diff; see the 2026-11-17 bench section of mortal-kombat-unchained.md.
- [ ] **MK Unchained Konquest: the NPC table has 90+ records, the adapter reads 40 (2026-11-17).** Names such as npc_blacksmith, npc_pickpocket and npc_vase_thief sit past the cut. Widen kNpcRecords after checking the real end of the table, and note a record is a scripted position, not proof the villager is present.
