# Menus and activity navigation

The runtime mode and class systems now expose the game's front-end navigation separately from gameplay.

## Standard menu events

Two independent menu classes, `B4D4` and `B448`, establish several event meanings with high confidence:

- **`0x2102` — Exit/back button action.** B448 routes it to mode `0x1D`; B4D4 reads its configured Exit/back target.
- **`0x2104` — Learning Zone button action.** B448 routes it to mode `0x1A`; B4D4 reads its configured Learning Zone target.
- **`0x2105` — joystick/directional navigation.** Both classes decode direction bits and change a selection index.

Other `0x210x` events remain named only where their behavior is separately proven.

## B4D4: reusable menu controller

`B4D4` is used by nine runtime modes. It was initially tempting to associate those nine modes with the nine documented learning games, but handler analysis disproves that interpretation: B4D4 is a reusable front-end menu/navigation controller.

Its menu config format and action descriptors are decoded by `tools/menu_configs.py`.

## Main menu and Options

Mode `0x1D` has a three-choice B4D4 configuration and no Exit/back target. Its choices feed the Learning Adventure, Learning Zone, and Options flows. This matches the retail main menu.

Mode `0x20` is a two-choice B4D4 screen whose Exit/back target is `0x1D`; it matches the Options screen that selects background music On/Off.

The official VTech manual is used only to attach human-facing labels after the ROM navigation structure is proven:
https://www.vtechkids.com/assets/data/products/%7BD6D693E5-D13C-4B1C-999D-214BD91CB814%7D/manuals/Smartridge_CareBears.pdf

## Learning Adventure selector: B448 / mode 0x05

Mode **`0x05`** spawns class **`0xB448`**. This class is the five-choice Learning Adventure selector:

- it stores five selectable child handles;
- directional event `0x2105` maintains a selection index in the exact domain `0..4`;
- left/right traverse that five-item sequence;
- up/down establish a **three-item upper row plus two-item lower row** topology;
- `0x2102` exits to main-menu mode `0x1D`;
- `0x2104` enters Learning Zone mode `0x1A`;
- the confirm path sends the selected index into five distinct gameplay-mode families.

The official manual's labeled Learning Adventure screen has the same three-over-two arrangement. Correlating the proven code topology with that labeled screen gives:

| B448 index | Care Bear | gameplay mode/family | curriculum |
|---:|---|---|---|
| 0 | **Friend Bear** | `0x0A` | Matching |
| 1 | **Share Bear** | `0x0B` or `0x0C` according to saved state | Shapes and Colors |
| 2 | **Tenderheart Bear** | `0x0E` | Colors |
| 3 | **Bedtime Bear** | `0x0D` | Numbers and Counting |
| 4 | **Funshine Bear** | `0x06` or `0x08` according to saved/platform state | Letters |

The branch conditions are also explicit:

- Share: saved-state bit `[0x21FD] & 1` selects `0x0B` versus `0x0C`.
- Funshine: parity/status from `[0x3D2C] + [0x3D2D]` selects `0x06` versus `0x08`.

### Voice-prompt corroboration

The selector maps its five indices to speech/event IDs:

| index | event |
|---:|---:|
| 0 | `0x2031` |
| 1 | `0x202E` |
| 2 | `0x202D` |
| 3 | `0x2030` |
| 4 | `0x202F` |

The shared event/audio service masks the `0x2000` bit and indexes the segment-8 event table. These resolve to short resource sequences:

- `0x202D -> C0B7, C0BB`
- `0x202E -> C0B8, C0BB`
- `0x202F -> C0B9, C0BB`
- `0x2030 -> C0BA, C0BB`
- `0x2031 -> C0BC, C0BB`

This independently shows that the five selector entries each have a dedicated spoken-name component plus a shared second component.

## Learning Zone navigation

Mode `0x1B` is a four-choice B4D4 menu and is the current Learning Zone game-selector candidate. Its four action descriptors divide into four gameplay families:

1. direct mode `0x12`;
2. dynamic/special action (type 0);
3. a four-way family `0x14, 0x15, 0x16, 0x17`;
4. direct mode `0x13`.

Modes `0x18` and `0x19` form another paired Learning Zone gameplay family and are the leading target for the dynamic type-0 action. Exact mapping to Alphabet Adventure, Number Matching, Shape Sorter, and Color Champion is still being proven from control behavior and resources rather than assigned by list order.
