# DBZ: Tenkaichi Tag Team (PSP, ULUS10537) — fighter identity

Research record for the FIGHTER IDENTITY card (2026-12-24). Companion to
`docs/design/dbztt-memory.md` (the adapter constants), `docs/research/dbztt-menus.md`
and the chronological log `docs/reverse-engineering/dbz-tenkaichi-tag-team.md`.

Question: which character is in each of the four fighter slots, for the player's team
and the enemy team, and how does the running game name them?

## Answer

The game names a fighter from a four-link chain, every link read from the running
game (never a transcribed list):

```
static 0x08B61178[i]  ->  battle-character definition struct
    +0x04 = 0x101           live marker (absent on menu/pool objects)
    +0x08 = character id    (e.g. 3 Goku, 34 Vegeta, 103 Android #19, 104 Dr. Gero)
    +0x0C = fighter slot    (0..3, 0-based)
static 0x08A69720[char id]  ->  variant index 0..68 (255 = no character)   (161-byte table)
static 0x08A72100[variant]  ->  message id      (69-entry u32 table)
message id  ->  static 0x08A78EF8[0] -> loaded message table
    header: +2 min id (u16), +4 max id (u16), +8 + lang*4 base index (u16),
            0x08A78F38 = language index (1 here), +0x48 offset table
    string = table + R32(table + 0x48 + idx*4), UTF-16LE NUL-terminated
```

Measured values (live): 3→0→1109 "Goku"; 34→18→1120 "Vegeta"; 79→37→1132 "Saibamen";
84→42→1135 "Dodoria"; 103→56→1146 "Android #19"; 104→57→1147 "Dr. Gero".

All four static addresses are in the pre-linked ELF's data segment, so they are fixed
across boots (`RAM = ELF vaddr` for this title). The message table itself is loaded
RAM reached through the pointer at `0x08A78EF8`, so its address is read live.

## How it was found (the decompile route, then live confirmation)

The earlier log's "fighter identity is open" standing was based on searching the
fighter slot structs (`base + N*0x1A90`) for a small index: Frieza's roster index
appeared nowhere, no pointers into the name text, and the HUD element names are
strings, not value structs. That search was looking in the wrong structure.

1. **The HUD name-plate builder.** `FUN_089f728c` resolves the HUD elements
   `chara_name_01` / `chara_name_02` / `f_name_01` / `f_name_02` by name and checks a
   character index stored at `*(int*)(iVar9 + 4)` against a 70-bit unlock bitmask at
   `DAT_08a7f708 + 0x184` (`uVar6 != 0x46`, `< 0x46`). That proved a small character
   index exists and where the HUD consumes it, but the HUD's own object chain was not
   needed in the end.
2. **The name lookup itself.** References to the two HUD element strings pointed at
   `FUN_089f728c`; references to the 69-entry table `0x08a72100` pointed at
   `FUN_089e6604` and `FUN_089e5d54` (a battle/vs panel). `FUN_089e6604` reads:

   ```c
   iVar6 = FUN_08852b58(*(undefined4 *)((&DAT_08b61178)[*(int *)(*(int *)(param_1 + 0x6c) + 0x2c)] + 8));
   iVar8 = (&DAT_08a72100)[iVar6];
   ...
   uVar4 = FUN_0883ee74(iVar8, 0xffffffff);
   FUN_08832530(uVar10, local_70, local_6c, uVar4);
   ```

   and `FUN_08852b58` is `return (&DAT_08a69720)[param_1];` — the 161-byte char-id to
   variant byte table, while `FUN_0883ee74` is the message resolver already documented
   in the log (its table pointer array is `0x08a78ef8`, language `0x08a78f38`).
3. **What the definition actually is.** `DAT_08b61178` is an 8-entry pointer table. In
   battle each entry is a definition struct with `+4 == 0x101`, `+8` = character id,
   `+0xC` = the fighter slot. `FUN_089e6604` indexes it by `entity + 0x2c`, which is
   not the fighter slot struct's `+0x2c` (that read 0 in every measured slot) — the
   definition array is a separate battle-module table, which is why scanning the
   fighter slot struct for an id never found one.
4. **Message enumeration.** Resolving the message table directly (same arithmetic as
   `FUN_0883ee74`) showed the name block: ids 1050..1095 are the 46 fighter names in
   the RAM display-table order (Goku, Kid Gohan, … Broly), 1096..1108 are forms, and
   1109..1154 are the same 46 fighters in the battle/roster order (Goku, Kid Gohan,
   … Android #19, Dr. Gero, Cell, Cell Jr., Demon King Dabura, Majin Buu, Super Buu,
   Kid Buu, Broly). The recorded "843 Goku" ordinals from the earlier log are not
   these ids (and were already marked UNVERIFIED): the resolver's table here has 6209
   entries, and ids 843/848/854/876/883/891 resolve to unrelated strings
   (`'ｲ+ｪ'`, `'Unique Action'`, an item description, `'Details'`, a save-failure
   warning, `'Cancel Save?'`). Reaffirming the earlier retraction: do not cite the
   843-based roster map; the 1050/1109 blocks are what the running table contains.

## Live verification (PPSSPP 1.20.4 over the debugger, frozen dumps)

Dumps were taken frozen (`cpu.stepping`, dump, `cpu.resume`) so the state is stable;
each dump is main RAM `0x08800000..0x0A000000`. The real adapter was then run over
each dump with `scripts/dbztt-live-proof.cpp`.

| dump | screen / mode | defs in `0x08B61178` | adapter output |
|---|---|---|---|
| `battle2.bin` | Free Battle 2v2, live fight (1P Vegeta, 2P Dr. Gero, enemy Android #19) | (34,18,slot0) (104,57,slot1) (103,56,slot2) | "Your team: Vegeta and Dr. Gero. Enemy team: Android #19. 60 seconds left." |
| `battle3.bin` | Free Battle 2v2 again, after changing 1P to Goku | (3,0,slot0) (104,57,slot1) (103,56,slot2) | "Your team: Goku and Dr. Gero. Enemy team: Android #19. 59 seconds left." |
| `train1.bin` | Training 2v2 (1P Vegeta, 2P Dr. Gero, random enemies) | (34,18,slot0) (104,57,slot1) (84,42,slot2) (79,37,slot3) | "Your team: Vegeta and Dr. Gero. Enemy team: Dodoria and Saibamen. No time limit." |
| `res1.bin` | WIN result screen of the `battle3` battle (state 7) | same defs still live | "Result. You win. Your team: Goku and Dr. Gero. Enemy team: Android #19. Health 91 percent. …" |
| `f2.bin` | Free Battle LOBBY summary (menu, between battles) | pool objects without the `0x101` marker (stale) | "Lobby. OK?, 5 of 5." — no names leak from the stale pool |

Cross-checks against what the screen showed:

- **LOBBY summary** (screenshots `c4`/`s15`): Free Battle #2 showed `1P Vegeta`,
  `2P CPU A Dr. Gero`, `4P CPU B Android #19`; Training showed `1P Vegeta`,
  `2P CPU:Stand A Dr. Gero` and `?` for 3P/4P (random) — while the defs named those
  two slots Dodoria and Saibamen, which the battle confirmed.
- **Battle HUD name plate**: screenshot `b2` showed `Android #19` locked (Free Battle);
  after pressing R in Training (`tr1`), the HUD name plate read `Saibamen` — matching
  slot 3's resolved def (79→37→1132). That is the game's own resolved name text, not a
  list from the archive.
- **Result**: `res1` is the WIN screen of the same battle and still has the fighter
  array (HP 15410/30000 etc., manager target 2,2) and the definitions, so the result
  line names both teams from the same read.

Modes covered: Free Battle (two entries), Training, and the result screen. **Story
battle is a scoped negative** — the overworld was not flown to an encounter this
session; the mechanism is the battle module's own and works in both other modes.

## Traps hit on the way (worth remembering)

- **Do not search the fighter slot struct for the character id.** It is not there
  (checked u8/u16/u32 across the whole `0x1A90` struct for the measured ids and their
  small variants). The definition lives in the separate battle-character table indexed
  by the UI entity's `+0x2c`.
- **A small value's shape is not a locator.** Scanning heap for `56`/`57`/`18..20`
  clusters produced hundreds of unrelated hits; the table entry is only meaningful once
  the definition's marker and slot fields are read.
- **The same pointer table is reused by menu UI objects.** In the LOBBY the eight
  slots at `0x08B61178` held unrelated UI objects (garbage at `+4`, `+8`, `+C`). The
  `+4 == 0x101` marker plus the battle/result phase gate is what keeps menu garbage
  from being read as a fighter — the adapter only calls `ReadLineup()` in the battle,
  paused and result branches, and refuses any def without the marker.
- **The HUD's character index is the variant index, not the character id.** The chain
  needs the char id → variant byte table `0x08A69720` in between; feeding the char id
  straight into `0x08A72100` names the wrong character (e.g. 104 would index past the
  69-entry table).
- **The message resolver's table is loaded RAM, not static.** Read
  `R32(0x08A78EF8)` at runtime; the language index (`0x08A78F38`, 1 here) selects the
  base-index word at `+8 + lang*4`. Validate the id range (`+2` min, `+4` max) and
  that the string bytes are printable before speaking.

## Adapter behaviour and refusals

- Names are read only in battle/paused/result phases; the lineup is attached to each
  `Snapshot` per frame (cheap: a few word reads and a short string decode).
- Every occupied slot is named: match-start line, Where Am I, Status, lock-on change,
  below-half / critical / knocked-out cues, partner down, and the result line (both
  teams). Unresolved slots speak `Fighter N`.
- Refusals (host-tested with synthetic RAM): unknown character id (>= 161), variant
  255, out-of-range variant, out-of-range message id, missing/invalid message table
  pointer, invalid language index, missing `0x101` marker (stale table), wild def
  pointer, empty def slot, duplicate slot definitions, and a stale named table outside
  a battle (no names leak outside battle/result). Failures never invent a character.

## Artifacts

- Probe tool: `scripts/psp-tt-lineup.mjs` (read-only; walks the def table and prints
  slot/charId/variant/messageId/name for a running PPSSPP, optionally `--dump FILE`
  to check a saved RAM dump).
- Dumps/screenshots are in `C:/Users/Public/tts/` and `C:/Users/Public/shots/` on the
  research machine (not repo assets).
- Host tests: `Core/dbztt_adapter_test.cpp` section 16 (names, cues, result, refusals).
