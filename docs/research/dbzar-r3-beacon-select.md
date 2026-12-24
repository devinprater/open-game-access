# Another Road — R3 beacon target selection (2026-12-24)

Devin's proposal: *"Wonder if we could use dbz Budokai 3 access way of doing it? R3
selects thing for the beacon to focus on. That way, dragon balls and such could be
gotten."*

This is what shipped, what it deliberately did not change, and the honest state of
the Dragon Ball hunt.

## What R3 did before

Nothing a field player could use. On both frontends the right stick click resolves
to the **Menu state** command (`ControllerInput` `Slot.MENU_STATUS` -> command 7).
dbzar's menus answer Menu state when a menu is live; on the field it fell through
every screen handler to the dispatcher's default and was silently ignored. The
target ring existed, but on a pad it was reachable only through the browse chord
(R2 + D-pad) and the on-screen command list — and the ring itself was a
(kind, index) pair into lists that re-sort every poll, so the beacon's target
could change identity underneath the player as distances changed.

## The interaction now

Implemented as the adapter's **Guide** command (raw 41) — the shared enum's own
"cycles the named landmarks and speaks the direction and distance to the one
selected" query, which is exactly this interaction in the other adapters that
have it (A Link to the Past, Kingdom Hearts: Birth by Sleep, Mortal Kombat:
Unchained).

- **Each R3 press steps the beacon's focus to the next target** in one flattened
  cycle: **enemies nearest-first, then cities worst-health-first, then allies
  nearest-first**, wrapping at the end. (Each kind keeps the ring's own order —
  the order the player already knows from stepping the ring.)
- **Every press speaks the new selection** through the existing ring read: the
  target's label (with its health percent where the game exposes one), its
  distance band, and its clock direction relative to the direction of travel —
  including the stale-heading caveats, unchanged.
- **The beacon retargets on the same frame.** `CueSnapshotFill` consults the
  focus before the ring, so the tone the player is steering by is the thing R3
  just named.
- **A selection is pinned by identity (kind + slot), not by ring index.** The
  ring re-sorts every poll (enemies nearest-first); an index could silently
  change which enemy it names as the player flies. The focus follows its slot,
  so a chosen target never drifts to a nearer one.
- **Stepping the ring by hand (MenuNext/MenuPrev) is a selection too** and pins
  the same way. The re-read key (Next waiting ally) still re-reads the ring,
  and an explicit selection moves the ring onto the focus so speech and beacon
  agree.
- **Vanish-advance.** When the focused target leaves the field (enemy beaten,
  city fallen, ally gone), the beacon advances silently to its successor: the
  next target of the same kind (the entry now at the vanished one's place in
  its kind's order), else the head of the next kind with members, else the head
  of the cycle. A beaten enemy hands the beacon to the next enemy; the last
  city falling hands it to the nearest enemy — the same answer the old
  no-selection fallback gave, which the host suite already pinned.
  The advance does **not** move the ring: the ring is the player's spoken
  instrument and keeps its contract (it still refuses an empty selected kind —
  "No cities yet." — instead of guessing).
- **The focus dies with the field.** `CueSnapshotFill` clears it whenever the
  field is not live, and Attach clears it too: a battle, a menu, or a new stage
  starts back on the automatic ring.
- **No press, no change.** With no selection the beacon is exactly the old
  behaviour: the ring's current target, falling back to the nearest enemy when
  the ring's kind is empty.

## How R3 reaches it

dbzar's supported-command list gains **Guide and deliberately not Menu state**
(it never had Menu state). Both pad layers resolve R3 as
`Menu state, falling through to Guide`:

- iOS: `ControllerInput.resolve` — `cmd(.menuState) ?? cmd(.guide)`
- Android: `ControllerInput.resolve` — `cmd(MENU_STATE) ?: cmd(GUIDE)`

An adapter that has both (Kingdom Hearts: Birth by Sleep) keeps Menu state on
R3, unchanged. An adapter with Guide but no Menu state (A Link to the Past)
gains a working R3 where it was previously silent — the stick clicks' house
rule is "never silence", so that is the intended direction. dbzar's Guide also
appears in the on-screen command list on both platforms (Swift
`AdapterCommand.supported`; the generated Android `AdapterLibraryData.kt`,
regenerated with `scripts/gen-android-library.sh`).

Outside the field, dbzar's Guide refuses with "Not in story mode.", the same
answer every other field command gives there; on a menu or in a battle the
screen handlers still own their commands first.

## The Dragon Ball hunt — NOT located (honest negative)

The missions exist: `MSG_AR_CLEAR_02` is "Gather 7 Dragon Balls before time
runs out!", and `MSG_AR_FIELDPLAY` carries the in-level Dragon Ball find
strings. The balls are on the field for those missions. Their live positions
were **not** found in this pass, and no target was faked: the cycle ships over
enemies, cities and allies only.

What was searched:

- **The whole research corpus** (`dbzar-field-mode.md`, `dbzar-field-cue.md`,
  `dbzar-field-remainder.md`, `dbzar-adapter-gaps.md`, the message-resolver
  notes): the object positions were never located by the earlier passes either;
  the gaps doc has carried "Dragon Balls / other mission objects" as open since
  the field-mode work. The known entity map (+0x00/04/08 position, +0x30 team,
  +0x4C unknown u16, +0x5C/60 field health, +0x68 Senzu count, +0x80 in-range
  bit, +0xD1 visible byte) has no object-shaped resident, and the balls are not
  entities — they never enter battles, have no health and no side.
- **The stage-data route.** The `!FLD` stage records in `data_sys_us.afs` are
  the one static source that could carry spawn positions (the Senzu counts live
  there, at record +0x20). The December extraction of the AFS on the Legion's
  Windows side no longer exists (Temp was cleaned), and re-extracting plus
  reverse-engineering the record layout could at best produce *static* spawn
  points: with no live gather-mission field ever reached (story progress on
  every available save stops at chapter 1, whose two nodes both load stage
  492), a static table cannot be tied to the live array the loader copies it
  into, and this project's rule is that an unverifiable address is not spoken.
- **The savestate route.** The surviving field savestates (`field-ours.ppst`
  and friends on the Legion) are chapter 1: no balls on that field, so a
  differential scan has nothing to diff against.

Next leads, in the order I would work them:

1. **Reach a gather field.** Progress a save to the mission whose CLEAR text is
   the Dragon Ball one (mission id 2 via the field-slot table), take two RAM
   dumps — balls present, then one collected — and diff. The collected ball's
   disappearance isolates its record (position + a collected flag) the way the
   Senzu hunt was closed.
2. **The find-message xref.** The `MSG_AR_FIELDPLAY` "Dragon Ball finds"
   strings are loaded by the pickup handler; tracing which function requests
   that message id in the Ghidra project leads straight at the code that runs
   on collection, and the array it just touched is the ball array.
3. **The field loader's other copies.** `FUN_00025f10` loads the Senzu counts
   from the stage record at field start; whatever else it (and the loader
   chain around it) copies out of the `!FLD` record — cities come from there
   too — is the bounded set of candidate arrays, and a gather stage's record
   can be diffed against stage 492's once the AFS is re-extracted.

When the balls are located, they join the cycle as their own kind between
enemies and cities (objectives you fly to, like enemies; cities are defensive
references), spoken as "Dragon Ball" with the ring's distance band and clock
direction, on a distinct beacon timbre — the natural fourth kind beside the
enemy/city/ally timbres the cue synth already has.

## Tests

`scripts/dbzar-adapter-test.sh`: **440 checks, 0 failed** (423 before). The 17
new checks (section 8c) pin: the cycle order and wrap, the spoken labels, the
beacon following each selection (kind, distance, bearing), identity pinning
against a nearest-first re-sort flip (for both R3 and ring steps), the
vanish-advance to the next enemy, the cycle continuing correctly after an
advance, the empty-field refusal and cue silence, and the out-of-field
refusal. The two pre-existing checks that pinned the old fallback contract
(empty selected kind -> nearest-enemy beacon + spoken refusal) still pass
unchanged — that contract is what shaped the advance rule above.

The field-cue render (`scripts/cue-field-capture.sh`) was not re-run: it
proves the synth encoding is audible over gameplay, and this change does not
touch the encoding — the snapshot contract (kind/bearing/distance/elevation)
is unchanged; what changed is which target the snapshot describes, and that is
what the host suite now pins.
