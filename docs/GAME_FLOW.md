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
- mode **`0x05`**: Learning Adventure five-bear selection screen, class `0xB448`.

The reusable `0xB4D4` class is a **menu/navigation controller**, not a nine-game activity wrapper.

## Learning Adventure: complete mode mapping

Class `0xB448` manages five indices. Its navigation and per-index highlight events match the retail screen arrangement:

```text
index 0  Friend Bear       -> mode 0x0A
index 1  Bedtime Bear      -> mode 0x0B / 0x0C
index 2  Tenderheart Bear  -> mode 0x0E
index 3  Share Bear        -> mode 0x0D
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

### Share Bear — mode `0x0D`

Primary class: `0xB7B9`.

This branch contains the ordered-object collection machinery and the Easy path explicitly builds 12-item structures. It is the remaining lower-left bear in the proven selector layout and matches Share Bear's **12 / 18 kite** objective. Further naming below this controller is still in progress.

### Bedtime Bear — modes `0x0B/0x0C`

These two modes are selected from the center-bear index according to saved runtime state and share the same setup family. With Friend/Tenderheart/Share/Funshine independently resolved above, this is the Bedtime branch. The two mode IDs are internal variants rather than two different bears.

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

This exactly matches the manual's **6 / 9 pairs** for Number Matching. The choice between `0x18` and `0x19` is controlled by another saved-state bit, not the Easy/Difficult bit.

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
