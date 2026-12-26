# Dissidia 012 routing spike: field walkability for wall-aware routing

Task t_3d59a1b3, 2026-12-25. Report only: no adapter behavior changes, no phone install.

## Answer

Yes. Dissidia 012 keeps the active world-map field's collision mesh in RAM: points, planes and
faces, with walkability flagged on the faces. The adapter can read it live for the current map
without extracting anything from disc, and it already does.

- Commit `56947b6` ("Dissidia 012: routes on foot round the world map's mountains", addendum
  128) added mesh reading and a grid path search to Where Am I. It routes to gateways around
  mountains and speaks the route as length on foot, first stretch and next turn.
- The R3 Guide and field beacon added in `e299edd` (addendum 147) were written separately and
  still use a straight-line bearing. That is the compass Devin heard; it never calls the route
  code. Wiring them together is the remaining build, not a data question.
- A fresh proof-of-concept read on the prologue field confirmed the mesh on a second map:
  5,114 points, 6,149 planes, 7,177 faces, 4,651 ground faces. A Python rebuild of the
  adapter's algorithm found 19,149 walkable cells and produced routes to the open gateway and
  to the five nearest light orbs.

## The walkability data

### Where it lives

The field's world object hangs off the world manager at `0x09AEF8D8`. Its u32 at `+0x210`
selects the object:

- `0xFFFFFFFF`: the manager itself (`0x09AEF8D8`).
- `0`: the second object at `0x09AEF8D8 + 0x108`.
- anything else: no world object; fail closed.

Offsets in the selected world object:

| Offset | Type | Meaning |
|---|---|---|
| `+0x04` | pointer | Collision header |
| `+0x08` | pointer | Points table |
| `+0x0C` | pointer | Planes table (not needed for routing) |
| `+0x14` | pointer | Faces table |

Header fields:

| Offset | Type | Meaning |
|---|---|---|
| `+0x10` | f32 | Minimum X of the mesh |
| `+0x18` | f32 | Minimum Z |
| `+0x1C` | f32 | Maximum X |
| `+0x24` | f32 | Maximum Z |
| `+0x34` | u32 | Point count |
| `+0x38` | u32 | Plane count |
| `+0x40` | u32 | Face count |

Tables:

- Point, 16 bytes: f32 X, f32 Y, f32 Z, f32 1.0.
- Plane, 16 bytes: f32 normal X, Y, Z, f32 distance.
- Face, 24 bytes: u16 flags, u16 unused, u16 shape (`1` triangle, `2` four-sided), u16 plane
  index, then three or four u16 point numbers from `+8`. A triangle carries `0xFFFF` after its
  third point.

### What marks walkable ground

The high byte of a face's flags names its kind. On both measured maps the ground faces are
`0x2Dxx` (grass and roads): 3,732 of 5,647 faces on the Sage's Path map, 4,651 of 7,177 on the
prologue map. Mountains, cliffs and water are other kinds (`0x0C`, `0x0D`, `0x01`, and low
counts of others); places with no face are not on the mesh at all.

This is the game's own classification, not an adapter guess: the game's ground query at
`0x088978C4`, through `0x0889C708`, walks the same points and faces tables (addendum 128).

### Measured on two maps

| | Sage's Path map (addendum 128) | Prologue field (this spike) |
|---|---|---|
| Mesh bounds X | -0.5 .. 377.75 | -24.0 .. 352.5 |
| Mesh bounds Z | -0.5 .. 336.0 | -42.0 .. 147.0 |
| Points | 4,708 | 5,114 |
| Planes | 5,472 | 6,149 |
| Faces | 5,647 | 7,177 |
| Ground faces (`0x2Dxx`) | 3,732 | 4,651 |

The mesh pointers are heap addresses and change between visits. In the fresh prologue state
they were: header `0x095EFEA0`, points `0x095EFEF0`, planes `0x09603E90`, faces `0x096224E0`;
field controller `0x08B83714`; player object `0x0976B250`; player position at the gameplay row
`+0x80` was `(114.56, -0.294, -24.22)`.

## Reading it at runtime

Already implemented in `Core/dissidia012_adapter.cpp`, lines 990-1180 (`Routes on foot`,
addendum 128):

- `WalkGrid` draws the `0x2D` faces into a grid of one-unit cells, splitting quads into two
  triangles. It caches the grid while the mesh pointers and counts are unchanged.
- `WalkSearch` runs an eight-direction BFS from the player's cell, refusing to cut corners
  between cells.
- `WalkRoute` walks the search back to the target, pulls the path straight between corners,
  and reports total length, the first stretch's heading and length, and the next turn.
- Gateways the search cannot reach keep their straight-line line and add "no way on foot". A
  bad pointer, count, shape or bound fails closed to the straight-line output.

Measured live on the Sage's Path map (addendum 128): at `(323, 280)` Where Am I said "Sage's
Path Gateway, 109 units on foot: ahead 62 units, then bear left; Gateway of Fools and Hope,
141 units on foot: ..." and a script that followed only the first stretch reached the gateway
in 18 asks, about 1,200 frames. Rerun at the gate, at the mountain wall `(344, 234)` and at
three points on the way, the lines matched the way walked. Addendum 136 later kept the side
word when the camera pitched, at `(312, 172)`: "10 units on foot: left 5 units, then bear
right", verified by stick pushes into the gateway panel.

### Fresh proof-of-concept read

A headless driver loaded the 100% save, started the prologue world map from a fresh boot, and
dumped RAM at `(114.56, -24.22)`. A standalone Python script parsed the dump and rebuilt the
adapter's algorithm:

- Grid 378 x 190; 19,149 walkable cells; rebuilt in about 40 ms; BFS in about 35 ms on the
  WSL desktop in Python. These are not phone measurements; treat them as an order of magnitude
  and benchmark the C++ path on device.
- Open gateway, key 2 at `(76.50, 72.00)`: straight-line 103.5 units; 108.2 units on foot,
  first stretch 32.8 units at 126 degrees, then a bend of about 31 degrees.
- Five nearest light orbs within 60 units: the nearest at `(97, -4)`, 26.8 units straight and
  26.8 on foot with no bend; the others bent, for example `(103, 9)` read 35.2 straight but
  42.8 on foot, first stretch 32.8 units at 126 degrees. So orbs route through the same mesh as
  gateways.

The prologue route was computed from the mesh but not walked in-game here; the walking
validation is the Sage's Path session in addendum 128.

## What was ruled out

- `CTRL_CELL_X/Y` at controller `+0x38` / `+0x40` are not map cells. They read `8` and `-1`
  on both the Sage's Path map and the fresh prologue dump and never changed across a wide roam.
  There is no tile grid stored there.
- No separate tile-flag or walkability bitfield is needed or was found. The collision mesh is
  the game's own answer to "can this position stand here".
- Gateway boards are not this mesh. In board states the controller state is 20 or 21 and the
  field player pointer (`controller + 0x6D0`) reads 0; board movement is a graph of discs that
  the adapter already reads separately. Routing therefore applies to world-map fields, not
  boards. Battle arenas were not checked.
- The mesh's disc file format was not traced. It is loaded into RAM when the map loads, and
  runtime reading already works, so shipping or generating per-map data is unnecessary.

## Limits and risks

- Live in-game walking was verified on one world map, the Crescent Lake / Sage's Path region.
  This spike adds a second map's mesh read, the prologue field, but did not walk that route.
  Other chapters and world maps should be checked before promising coverage.
- One-unit cells can close a passage narrower than a cell. The grid is a 2D X-Z projection,
  so a bridge or tunnel with two height levels would merge into one surface; that has not
  been observed yet, but it is the main geometric risk.
- Fixed bounds fail closed: a mesh wider or deeper than 511 units, or with more than 20,000
  points or faces, falls back to straight lines. Both measured maps fit comfortably.
- Routing depends on the trusted position (`g_pose.trusted`). If the position readout is
  stalled, routing and the beacon should stay silent.
- Building the grid and BFS costs tens of milliseconds on desktop Python. A beacon that
  recomputed on every frame would be wasteful; see the design below.

## Proposed routing design for Guide and the beacon

The data and pathfinder exist; the build is wiring them into Guide (R3) and the beacon.

1. Share the route preparation. Lift the route setup Where Am I uses into a helper that both
   commands call. Compute the route from the current player cell to the selected Guide target,
   whether gateway or orb.
2. Cache the search. Keep the BFS result from the player's cell and invalidate it only when
   the mesh key or the player's cell changes. Recompute at most when she moves to a new cell,
   not every frame.
3. Guide speech. Use the same route wording as Where Am I: "Sage's Path Gateway, 109 units on
   foot: ahead 62 units, then bear left." For an orb: "Orb, 43 units on foot: ahead left 33
   units, then bear right." If the target is unreachable, say "no way on foot" with its
   straight-line distance. With no readable mesh, keep today's straight-line line.
4. Beacon geometry. Send bearing from the first stretch's heading relative to the walking
   camera, not the straight line to the target. Send distance from the first stretch, or from
   the remaining route; the first stretch matches what Guide says. Keep the existing kind 2 for
   destinations and kind 4 for interactables. As she walks past a corner, recompute and let
   the bearing follow the next stretch. If she is unreachable or off-mesh, fall back to the
   straight-line beacon but speak "no way on foot" so the warning is not lost.
5. Costs. Adapter code only, roughly 100-250 lines plus tests and live checks. No new RAM
   reads beyond the existing mesh and pose, no per-map assets, and the grid stays the existing
   static buffers, about 1.5 MB. The real cost to measure is BFS time on the phone and how
   often the beacon triggers a recompute. Add host tests for routing to orbs, unreachable
   targets, and beacon bearings along a bending route.

## Recommendation

Feasible, and partly built already. The question "does Dissidia keep walkability the adapter
can use" is yes, proven both in RAM and by walking a route on the disc. The next card should
wire the existing route into Guide and the beacon for gateways and orbs, add the route cache,
and verify on a second world map and on the phone.
