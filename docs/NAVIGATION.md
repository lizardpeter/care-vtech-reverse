# Menus and activity navigation

The runtime mode and class systems now expose the game's front-end navigation separately from gameplay.

## Standard controller events

The low-level controller decoder now fixes the front-end event meanings directly:

- **`0x2101` — OK / confirm**
- **`0x2102` — Quit / back**
- **`0x2103` — Help**
- **`0x2104` — ABC button**, used by Care Bears as the Learning Zone shortcut
- **`0x2105` — joystick/directional movement**
- **`0x2107` — input release / neutral**
- **`0x2108` — hidden gesture/test event**, used only by `B4D4` to enter the sound test

There is no validated class handler for `0x2106`.

See [`EVENTS.md`](EVENTS.md) for the lifecycle/event vocabulary and code evidence.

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
- Funshine: parity/status from `[0x3D2C] + [0x3D2D]` selects `0x06` versus `0x08`; even parity selects `0x08`, odd parity selects `0x06`.

### C++26 activity-contract coverage

The native reconstruction now has a shared, source-backed contract for each of the five Learning Adventure entries. It carries the resolved mode, objective kind/range, persistent completion bit, and any activity-specific interstitial:

| activity | objective | Easy | Difficult | completion bit | interstitial |
|---|---|---:|---:|---:|---:|
| Friend | matching pairs | 9 | 15 | `0x08` | `0x02` |
| Share | kites | 12 | 18 | `0x10` | `0x03` |
| Tenderheart | missing colors | 4 | 6 | `0x20` | `0x04` |
| Bedtime | requested number | 8–10 | 11–20 | `0x40` | none |
| Funshine | letters | 12 | 16 | `0x80` | `0x01` |

This is a state/flow contract, not a claim that all five gameplay controller classes have been integrated into the native event router. The direct-entry `MenuSession` remains a menu/visual diagnostic path. Native-host support for class `B448` and the five Learning Adventure gameplay-controller families is still a separate reconstruction task; their handler targets and instance layouts must be recovered before claiming full native playability.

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

The Learning Zone front-end is now fully mapped:

```text
0x1A  Easy / Difficult
  -> optional 0x1C  One Player / Two Players
  -> 0x1B  four-game selector
```

Mode `0x1B` is a four-choice `B4D4` menu.  The choices resolve to:

| choice | activity | runtime mode family |
|---:|---|---|
| 0 | **Alphabet Adventure** | `0x12` |
| 1 | **Number Matching** | `0x18 / 0x19` |
| 2 | **Shape Sorter** | `0x14 / 0x15 / 0x16 / 0x17` |
| 3 | **Color Champion** | `0x13` |

These names are independently checked by gameplay code, not only by menu
order: the initializers reproduce the documented 10/15 Star Buddies, 6/9
pairs, falling-shape variants, and 6/10 Color Champion rounds.

The one-player/two-player selector writes settings bit `0x0002` of global
`0x21FD`.  Learning Zone gameplay then switches between single-player state
and paired player-state paths.

