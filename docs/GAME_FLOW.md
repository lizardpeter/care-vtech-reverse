# Care Bears game-flow map

This document separates **proven runtime flow** from names inferred by matching exact gameplay constants/controls against the retail manual.

## Input/navigation encoding

The generic menu controller `0xB4D4` proves the internal direction masks used by the UI.

For the known three-choice main menu, config style bit 0 selects masks `0x10` and `0x20`; the handler decrements the selection for `0x10` and increments it for `0x20`. The retail manual states that this menu is navigated with **up/down**, establishing:

- `0x10` = up
- `0x20` = down

The complementary masks used by the five-bear selector are therefore the horizontal pair:

- `0x01` = left
- `0x02` = right

This makes the `B448` selector topology correspond to the retail five-bear layout rather than an arbitrary index list.

## Main menu and settings

- mode **`0x1D`**: main menu — three choices, matching Learning Adventure / Learning Zone / Options.
- mode **`0x20`**: Options/music menu — two choices and exit target `0x1D`.
- mode **`0x10`**: Learning Adventure **New Game / Continue** menu.
- mode **`0x0F`**: Learning Adventure Easy/Difficult selector.
- mode **`0x11`**: Adventure-side one-player/two-player selector present in the runtime; its ordinary entry path is still being traced.
- mode **`0x1A`**: Learning Zone Easy/Difficult selector.
- mode **`0x1C`**: Learning Zone one-player/two-player selector; a platform-capability probe can skip it and go directly to `0x1B`.
- mode **`0x1F`**: new-game setup transition that marks Learning Adventure progress as established, then enters `0x05`.
- mode **`0x05`**: Learning Adventure five-bear selection screen, class `0xB448`.

The reusable `0xB4D4` class is a **menu/navigation controller**, not a nine-game activity wrapper.

## One-player / two-player state

Bit **`0x0002`** of saved settings word `0x21FD` is now identified as the
game's **two-player flag**.

The identification is based on behavior, not only menu shape:

- `B4D4` modes `0x11` and `0x1C` initialize their two-choice cursor from
  `[0x21FD] & 0x0002` and set/clear that exact bit on confirmation;
- Alphabet Adventure uses a single live counter path when the bit is clear and
  a paired `0x008A/0x008B` player-state path when it is set;
- Color Champion similarly switches from one-player state to paired
  `0x0043/0x0044` state when the bit is set;
- the other Learning Zone controller families independently test the same bit.

Mode `0x1C` is therefore the Learning Zone **one-player/two-player** setup
screen. Mode `0x11` implements the same saved setting on the Adventure side,
although its normal entry transition is still being traced.

The Learning Zone setup first uses mode `0x1A` for Easy/Difficult. Its confirm
path calls `0x2B8A3`, which returns `[0x3D0B] & 0x20` — SPG2xx GPIO Port C
bit IOC5. When that platform probe is clear, the runtime skips `0x1C` and
continues directly to selector `0x1B`; otherwise it presents the player-count
screen. The exact physical meaning of IOC5 is intentionally left unresolved:
the ROM uses it as a **platform/capability gate**, but current public hardware
documentation does not justify naming IOC5 itself as a controller-presence bit.

## Learning Adventure persistent completion state

Global `0x21FD` contains both settings and persistent Learning Adventure
progress:

- bit `0x0001`: Easy/Difficult;
- bit `0x0002`: **two-player mode**; clear = single-player state paths,
  set = paired player-state paths;
- bit `0x0004`: **music enabled**; clear skips background-music playback, set reaches sequence playback;
- bits `0x0008..0x0080`: five one-hot Learning Adventure completion flags;
- bit `0x0100`: Learning Adventure has established progress / Continue is
  available.

The main-menu Learning Adventure path at `0x18A19` checks bit `0x0100`.
With no saved progress it goes directly to difficulty mode `0x0F`; with
saved progress it opens mode `0x10`, whose two choices are exactly New Game
(`0x0F`) and Continue (`0x05`). After choosing difficulty, mode `0x1F`
sets `0x0100` and enters `0x05`.

The selector routine around `0x26174` independently reads the compact five-bit
field and assigns masks `1,2,4,8,16` to selector indices `0..4`, proving the
following order.

The five completion flags are:

| bear/activity | saved bit |
|---|---:|
| Friend | `0x08` |
| Share | `0x10` |
| Tenderheart | `0x20` |
| Funshine | `0x80` |
| Bedtime | `0x40` |

When all five are set, `0x295EC` routes to final feedback mode `0x24`
instead of the ordinary post-game menu.

### Adventure completion writes and interstitial modes

The activity completion paths now line up exactly with the selector bit order:

| activity | compact flag value | persisted bit in `0x21FD` | completion transition |
|---|---:|---:|---|
| Friend | `1` | `0x08` | delayed helper `0x29614` -> mode `0x02` |
| Share | `2` | `0x10` | delayed helper `0x29614` -> mode `0x03` |
| Tenderheart | `4` | `0x20` | delayed helper `0x29614` -> mode `0x04` |
| Bedtime | `8` | `0x40` | inline mask update -> direct `0x295EC` check |
| Funshine | `16` | `0x80` | delayed helper `0x29614` -> mode `0x01` |

Helper `0x29614` is now decoded as a three-argument completion-transition
service.  It merges the compact one-hot completion flag into bits `3..7`,
persists `0x21FD`, and sends event `0x2003` carrying the requested
interstitial mode and delay.

The four direct helper callers prove the mode mapping:

- Funshine completion -> mode `0x01`;
- Friend completion -> mode `0x02`;
- Share completion -> mode `0x03`;
- Tenderheart completion -> mode `0x04`.

Bedtime is the exception: its `0x40` completion update is inlined and it
immediately invokes `0x295EC`, so it has no `0x01..0x04` interstitial.

Modes `0x01..0x04` therefore form **activity-specific Learning Adventure
completion/interstitial screens**, not four unrelated transition states.

## Learning Adventure: complete mode mapping

Class `0xB448` manages five indices. Its navigation and per-index highlight events match the retail screen arrangement:

```text
index 0  Friend Bear       -> mode 0x0A
index 1  Share Bear        -> mode 0x0B / 0x0C
index 2  Tenderheart Bear  -> mode 0x0E
index 3  Bedtime Bear      -> mode 0x0D
index 4  Funshine Bear     -> mode 0x06 / 0x08
```

The mapping is independently supported by gameplay difficulty constants:

### Friend Bear — mode `0x0A`

Primary gameplay class: `0xB5D3`.

At `0x219B3` the code tests difficulty bit `[0x21FD] & 1` and stores:

- easy: **9**
- difficult: **15**

Those exactly match the manual's Friend Bear objective: collect **9 pairs** on Easy or **15 pairs** on Difficult.

### Tenderheart Bear — mode `0x0E`

One of the mode's controller classes is `0xBD91`.

At `0x27826` the code tests the same difficulty bit and stores:

- easy: **4**
- difficult: **6**

Those exactly match Tenderheart's **4 or 6 missing rainbow colors**.

### Funshine Bear — modes `0x06/0x08`

Primary mode class: `0xBAEA`; the shared initializer also distinguishes internal modes `0x06..0x09`.

At `0x1F069` the difficulty branch selects:

- easy: **12**
- difficult: **16**

Those exactly match Funshine's **12 or 16 letters**.

### Share Bear — modes `0x0B/0x0C`

These two saved-state variants share the large `0x11000..` gameplay family. This branch contains both **12** and **18** as live gameplay-state values, matching Share Bear's **12 / 18 kite** objective. The two mode IDs are internal variants of the same activity.

### Bedtime Bear — mode `0x0D`

Primary class: `0xB7B9`.

The helper beginning at `0x1E5C4` independently identifies this branch as Bedtime's counting game. It reads the Easy/Difficult bit and generates the requested Star-Buddy number range:

- Easy: random remainder over 3, then **+8** -> **8..10**
- Difficult: random remainder over 10, then **+11** -> **11..20**, inside the manual's stated **10..20** difficult range

The generated value is stored in global `0x0057` and drives the subsequent object/population construction. This number-range evidence is stronger than the earlier screen-position inference and is why the two labels were corrected.

## Learning Zone: complete four-game branch map

The four-choice Learning Zone selector does not map each visible choice to one fixed mode. Its action lists encode four different launch strategies.

### Choice 0 — Alphabet Adventure -> mode `0x12`

Initializer `0x2AD74` tests difficulty and writes:

- easy: **10**
- difficult: **15**

This exactly matches the manual's **10 / 15 Star Buddies** for Alphabet Adventure.

### Choice 1 — Number Matching -> mode `0x18` or `0x19`

Initializer `0x25316` tests difficulty and writes:

- easy: **6**
- difficult: **9**

This exactly matches the manual's **6 / 9 pairs** for Number Matching. The variant is now resolved against the independently proven player-count state: **mode `0x18` is the single-player form and mode `0x19` is the two-player form**. Settings bit `0x0002` triggers a second player-state setup through `0x2536E`, while the `0x19` resource manifest contains the correspondingly doubled `BEA2/BEAE` gameplay population.

### Choice 2 — Shape Sorter -> one of modes `0x14..0x17`

The menu action is a four-target list:

```text
4, 0x14, 0x15, 0x16, 0x17
```

The common runtime selects one of those four variants. All four spawn the same `BE45 + 4 x BAB8` object set.

`BAB8` implements moving/falling object behavior, including vertical position updates and bottom-of-playfield thresholds, matching Shape Sorter's falling-shape mechanic. The four mode IDs are therefore variants of **one** Learning Zone game, not four separate games.

### Choice 3 — Color Champion -> mode `0x13`

Class `0xB9D8` tests the difficulty bit at `0x17E39` and writes:

- easy: **6 rounds**
- difficult: **10 rounds**

It also initializes the Easy state with **4** in the associated color-count field. Those values directly match Color Champion: **6/10 rounds**, with Easy using **4 colors**.

## Common completion / rating loop

Multiple independent activity completion paths converge on helper **`0x295B9`**.
The caller reduces its activity-specific performance state to a result category
`0..3`; `0x295B9` maps those categories to four shared runtime modes:

| result category | feedback mode |
|---:|---:|
| 0 | `0x22` |
| 1 | `0x23` |
| 2 | `0x21` |
| 3 | `0x26` |

These four modes all instantiate class `B99C`, use distinct feedback/audio
IDs, and then flow into mode **`0x1E`**.  They are therefore a shared
four-tier end-of-activity feedback/rating family, not four separate games.

Mode **`0x1E`** is the common two-choice post-activity menu.  Its
mode-specific `B4D4` confirm path proves two behaviors:

- one choice returns to the appropriate game selector: mode `0x05` for
  Learning Adventure or mode `0x1B` for Learning Zone, selected from saved
  runtime state;
- the other choice reuses the saved game mode in global `0x21FA`, providing
  the replay/continue-current-activity path.

This establishes the reusable flow:

```text
activity -> performance category -> 0x21/0x22/0x23/0x26
         -> post-game menu 0x1E
         -> replay current activity OR return to the appropriate selector
```

The four callers currently identified at `0x13F50`, `0x184E0`,
`0x1942B`, and `0x22884` compute the shared category from
activity-specific counters before calling `0x295B9`.

## Why the earlier nine-mode interpretation was wrong

Nine modes happen to instantiate `B4D4`, but `B4D4` is the reusable menu class. The actual game activities are reached through several different mode families and object-controller classes.

The activity structure now matches the retail game exactly:

- 5 Learning Adventure branches
- 4 Learning Zone choices
- additional mode IDs for menus, variants, saved-state paths, transitions, and common runtime services

## Reproducible tools

```bash
python tools/mode_registry.py "...LOW.bin" -o build/modes.json
python tools/menu_configs.py "...LOW.bin" -o build/menu_configs.json
python tools/class_descriptors.py "...LOW.bin" -o build/classes.json
python tools/class_graph.py "...LOW.bin" -o build/class_graph.json
```
