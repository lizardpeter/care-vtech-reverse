# Activity internals

The top-level mode mapping is now complete enough to reverse each of the nine
retail activities independently.  This document records the first proven
activity-level state variables and controller classes.

## Learning Adventure

| activity | runtime mode(s) | main recovered controller(s) | proven state |
|---|---|---|---|
| Friend Bear — Matching | `0x0A` | `B5D3` | global `0x002A` is the target pair count: **9 Easy / 15 Difficult** |
| Share Bear — Shapes and Colors | `0x0B/0x0C` | procedural setup `0x1129B`; dynamically spawned `B500` gameplay objects | gameplay global block `0x0080–0x0095` |
| Tenderheart Bear — Colors | `0x0E` | `BD91`, `B5AB`, `B6BD` | `BD91` instance field +1 is **4 / 6** missing colors; globals `0x0008–0x0011` are shared rainbow/color state |
| Bedtime Bear — Numbers and Counting | `0x0D` | `B7B9` | global `0x0057` is the requested number: **8..10 Easy / 11..20 Difficult** |
| Funshine Bear — Letters | `0x06/0x08` | `BAEA` | global `0x0020` is the target letter count: **12 / 16**; globals `0x001B/0x001C` are repeatedly written per spawned letter/object |

### Friend Bear

Difficulty setup at `0x219B3` writes the objective directly:

```text
Easy      -> [0x002A] = 9
Difficult -> [0x002A] = 15
```

Class `B5D3` directly creates `BE55`, `BCE3`, and `B8C1` children.

The progression routine at `0x21A90` proves that global **`0x0028` is the
live current progress/pair index**: it compares `[0x0028]` directly against
target `[0x002A]`, and takes the completed/exhausted path when they are equal.
The same value is then used to index the current board/object entry.  Globals
`0x002E/0x002F` are subsequently rewritten as active spawn/display state and
are not the pair counter.

### Share Bear

Modes `0x0B/0x0C` have no ordinary primary spawn list; callback `0x1129B`
initializes the gameplay family instead.  Static recovery now proves that this
family creates **class `B500` at `0x111A6`**.

`B500` is a 12-word, 9-event **dynamically spawned gameplay-object class**,
not yet proven to be the activity root controller.  The procedural Share setup
and generation family remains centered on `0x1129B` / `0x11609` /
`0x117DF`.  `B500` consumes shared state from `0x0080–0x0095` and emits
events `0x201D`, `0x201E`, `0x201F`, and `0x2034`.

Within the shared block, `0x0080` and `0x0081` are initialized to zero and
incremented by the procedural object-generation path, while `0x0093` is used
as a bitmask by `B500`'s event logic.  Their exact player-facing names remain
open; the important correction is that the hidden dynamic object class is now
identified without over-labeling it as the sole controller.

### Tenderheart Bear

At `0x27826`, `BD91` reads difficulty bit `[0x21FD] & 1` and places
either **4** or **6** into its activity state.  The same controller initializes
the rainbow/color state and creates `BE55` and `BB32`.

`B5AB` and `B6BD` form additional activity subcontrollers and use shared
globals `0x000A–0x0011`.

### Bedtime Bear

Helper `0x1E5C4` writes global `0x0057`:

- Easy: random remainder 0..2 + 8 -> **8..10**
- Difficult: random remainder 0..9 + 11 -> **11..20**

That value then directly controls population/object construction.  `B7B9`
heavily uses `0x0064/0x0065` and creates `BE55` and `BB1A`.

### Funshine Bear

The setup at `0x1F069` selects the objective count from difficulty and stores
it in global **`0x0020`**: 12 on Easy, 16 on Difficult.

`BAEA` creates `BE55`, `BCCF`, repeated `B9F4` children, and `BC43`.
The repeated `B9F4` class is therefore a strong candidate for the individual
letter/gameplay objects.

## Learning Adventure completion persistence

The per-activity completion flags are now proven against the five selector
indices and the shared persistence helper:

| activity | persistent bit | completion path |
|---|---:|---|
| Friend | `0x08` | `B5D3` calls `0x29614` with compact flag `1`, target mode `0x02` |
| Share | `0x10` | Share-family `BA10` calls `0x29614` with compact flag `2`, target mode `0x03` |
| Tenderheart | `0x20` | `B5AB` calls `0x29614` with compact flag `4`, target mode `0x04` |
| Bedtime | `0x40` | inline completion merge, then `0x295EC` |
| Funshine | `0x80` | Funshine-family completion object calls `0x29614` with compact flag `16`, target mode `0x01` |

Routine `0x26174` independently reads the completion field as compact masks
`1,2,4,8,16` for selector indices `0..4`, which locks the saved-bit
ordering to Friend, Share, Tenderheart, Bedtime, and Funshine.

## Learning Zone

| activity | runtime mode(s) | recovered controller(s) | proven state |
|---|---|---|---|
| Alphabet Adventure | `0x12` | `BD1F`, setup `0x2AD74` | **10 / 15** Star Buddies |
| Number Matching | `0x18/0x19` | `BA2C`, `BBC2`, setup `0x25316` | **6 / 9** pairs |
| Shape Sorter | `0x14..0x17` | four `BAB8` objects + common setup `0x2B4B5` | moving/falling object controller; events `0x2004` and `0x2010` |
| Color Champion | `0x13` | `B9D8` | global `0x0033` is **6 / 10** round target; Easy initializes related color state `0x0045` to 4 |

### Color Champion

At `0x17E39` the difficulty branch writes:

```text
Easy:
  [0x0033] = 6
  [0x0045] = 4

Difficult:
  [0x0033] = 10
  [0x0045] = 1
```

The comparison at `0x181A2` now proves **`0x0034` is the live completed-round
count**: the code compares `[0x0034]` against target `[0x0033]`.  Equality
takes the completion path through `0x18469`; otherwise the game emits event
`0x200F` to continue the activity.  `0x0035` is a separate one-word state
flag and `0x0042` remains a frequently used activity-state field.

### Number Matching multiplayer setup

Number Matching gives an additional direct proof for settings bit `0x0002`.
Initializer `0x25316` always performs one player-state setup through
`0x2536E`. It then tests `[0x21FD] & 0x0002`; when the bit is set it calls
`0x2536E` **a second time for the second player**. When the bit is clear, the
second setup is skipped.

This matches the resource manifests independently: mode `0x19` contains
roughly doubled `BEA2/BEAE` gameplay populations compared with mode `0x18`.
The convergence is now strong enough to resolve the variant mapping:
**`0x18` = one player; `0x19` = two players**.

## Learning Zone rating formulas

Fresh decode of the authoritative 92180-US LOW image closes the four Learning
Zone result formulas. All four compute a small rating code and call common
mapper `0x295B9`, which requests a normal `0x0804` mode transition:

| code | rating mode |
|---:|---:|
| `3` | `0x26` |
| `2` | `0x21` |
| `1` | `0x23` |
| other / `0` | `0x22` |

The metric fields stay numerically named where their player-facing meaning is
not yet proven.

**Number Matching** (`0x13F50`, P1 `0x0016`, P2 `0x0017`):
one-player `<=1→2`, `2..4→1`, `>4→0`; two-player
`P1<P2→2`, equal `→1`, `P1>P2→0`.

**Shape Sorter** (`0x22884`, P1 `0x0031`, P2 `0x003F`):
one-player `<=4→2`, `5..10→1`, `>10→0`; two-player
`P1<P2→2`, equal `→1`, `P1>P2→0`.

**Alphabet Adventure** (`0x1942B`, P1 `0x008A`, P2 `0x008B`):
one-player Easy `<=4→0`, `5..7→1`, `>7→2`; Difficult
`<=6→0`, `7..11→1`, `>11→2`. In two-player mode, if both
players are at or below the joint threshold (4 Easy / 6 Difficult), code
`3` is produced; otherwise `P1>P2→2`, equal `→1`, `P1<P2→0`.

**Color Champion** (`0x184E0`, P1 `0x0043`, P2 `0x0044`):
one-player Easy `<=2→0`, `3..4→1`, `>4→2`; Difficult
`<=4→0`, `5..7→1`, `>7→2`. In two-player mode, if both are at
or below the joint threshold (2 Easy / 3 Difficult), code `3` is produced;
otherwise `P1<P2→0`, equal `→1`, `P1>P2→2`.

## Global settings bits

The generic menu controller has now separated two superficially similar
two-choice screens:

- modes `0x0F` (Learning Adventure) and `0x1A` (Learning Zone)
  write **bit 0 (`0x0001`)** of `0x21FD`; this is the Easy/Difficult bit.
- modes `0x11` and `0x1C` write **bit 1 (`0x0002`)**; this is the
  **two-player flag**. Alphabet Adventure and Color Champion independently
  switch from single progress-state paths to paired adjacent player-state
  counters when this bit is set.
- mode `0x20` writes **bit 2 (`0x0004`)** of `0x21FD`; this is the
  **music-enabled flag**. The mode loader at `0x24EFD` skips the background
  sequence call when the bit is clear and reaches `0x1C7D1` when it is set;
  both menu choices return to main-menu mode `0x1D`.

The Learning Zone difficulty path uses helper `0x2B8A3` to test SPG2xx GPIO
Port C bit IOC5. If the probe is clear, player-count mode `0x1C` is skipped;
if set, the one-player/two-player screen is shown. This is treated as a
platform/capability gate; IOC5's exact physical meaning remains unresolved.

Mode `0x25` is separate from Options: it is the hidden audio/sound test,
entered only through secret event `0x2108` while on main-menu mode `0x1D`.
Its first audition range is the exact 27-ID music-sequence namespace
`0x8000..0x801A`.

## Reproducibility

```bash
python tools/activity_state_map.py "...LOW.bin" -o build/activity_state.json
```

This generated report is intended to grow as counters and event IDs receive
semantic names.
