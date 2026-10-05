# Runtime mode registry

The root runtime controller contains a fixed **39-entry mode registry** at µ'nSP word **`0x2C9B4`** (LOW byte `0x59368`).

This is now proven from code, not inferred from table shape. Routine `0x24EBD` starts from far pointer `0x0002:0xC9B4`, multiplies the selected registry index by **10 words**, copies exactly **10 words** into local state, and then interprets fields from that copied record.

## Registry shape

All 39 records are 10 words long. Their public mode-ID field is a permutation containing **every value from `0x00` through `0x26` exactly once**.

The fields currently have these proven/partially proven roles:

```text
+0  public/current mode ID
+1  primary spawn-list segment
+2  primary spawn-list offset
+3  optional second far-pointer segment
+4  optional second far-pointer offset
+5  mode flags/state word
+6  common field (usually 0x0028)
+7  auxiliary field
+8  auxiliary field
+9  usually 0xFFFF
```

Fields +3..+9 still need final semantic names.

## Primary spawn lists

The far pointer in fields +1/+2 is parsed as a zero-terminated list of **3-word object-construction records**:

```text
class_descriptor, constructor_arg0, constructor_arg1
```

Each record is passed to the central object creator `0x212CC`.

This explains many class instantiations that never appear as a constant immediately before a direct `call 0x212CC`: the descriptor comes from the mode table instead.

## Reusable menu/navigation controller `0xB4D4`

Nine registry records spawn class **`0xB4D4`** with different far configuration blocks. Follow-up handler analysis proves that this is a reusable **menu/navigation controller**, not a nine-game gameplay wrapper.

Its configuration begins with five words:

```text
+0  menu style/state field
+1  help/instruction audio/event ID
+2  Learning Zone shortcut target mode (or 0xFFFF)
+3  Exit/back target mode (or 0xFFFF)
+4  selectable-item count
```

Those five words are followed by `count` six-word selectable-entry records. Each entry contains four selection/display fields plus a far pointer to an action descriptor.

The behavioral evidence is direct:

- event `0x2105` consumes directional-input bits and changes the selected item;
- event `0x2102` reads config field +3 and routes to that mode — **Exit/back**;
- event `0x2104` reads config field +2 and routes to that mode — **Learning Zone shortcut**;
- event `0x2103` uses config field +1 through the shared audio/event service;
- the constructor reads config field +4 as the number of menu choices.

The nine B4D4 modes are therefore menu/settings/navigation states.

### Action target-list format

The far pointer at the end of each six-word choice record does **not** point to an opcode stream. Its first word is a candidate count `N`, followed by `N` runtime-mode IDs:

```text
N, target_0, target_1, ... target_(N-1)
```

For `N > 0`, event `0x2101` selects a target using the runtime remainder helper; `N=1` is therefore deterministic and `N=4` selects one of four variants. `N=0` enters menu/mode-specific special handling. `tools/menu_configs.py` reproduces this decoding.

The nine B4D4 modes are therefore menu/settings/navigation states.

### Identified menu states

Mode **`0x1D`** is the strongest current **main-menu** identification. Its B4D4 config has three choices and no Exit/back mode; its actions route into the Learning Adventure, Learning Zone, and Options flows.

Mode **`0x20`** is now proven to be the final **Music On/Off** menu. Its confirm branch at `0x18AF9` sets or clears bit **`0x0004`** in global settings word `0x21FD`; both visible choices then use the same deterministic target list returning to mode `0x1D`.

Mode **`0x0F`** is the Learning Adventure **Easy/Difficult** selector. Its mode-specific confirm branch at `0x18AB6` writes bit **`0x0001`** of `0x21FD`, the same bit later read by the gameplay initializers for all proven difficulty-dependent target counts.

Mode **`0x1A`** is the corresponding Learning Zone **Easy/Difficult** selector. It initializes its selected row from the same `0x0001` bit and its confirm branch at `0x18A89` sets/clears that bit before entering the Learning Zone setup flow.

Modes **`0x11`** and **`0x1C`** are two-choice **one-player/two-player** selectors backed by settings bit **`0x0002`**. Both initialize the selected row from that bit and both reach the shared confirmation branch at `0x18ADF`, which clears it for selection 0 and sets it for selection 1. Gameplay independently proves the semantic name: when the bit is set, Learning Zone activities use paired adjacent player-state counters instead of the single-player path.

For Learning Zone, mode `0x1A` probes helper `0x2B8A3` before continuing. That helper reads `[0x3D0B] & 0x20` (GPIO Port C IOC5). A clear result skips player-count mode `0x1C` and goes directly to game selector `0x1B`; a set result permits `0x1C`. IOC5 is therefore a platform/capability gate in this flow, although its exact physical hardware meaning remains intentionally unnamed.

Mode **`0x10`** is the **Learning Adventure New Game / Continue** menu. This is proven by the routing around the main menu and by its two deterministic choices:

- at `0x18A19`, the main-menu Learning Adventure path tests saved-state bit `0x0100` in `0x21FD`;
- when the bit is clear, it goes directly to mode `0x0F` (choose Easy/Difficult for a new game);
- when the bit is set, it goes to mode `0x10`;
- mode `0x10` choice 0 targets `0x0F`, while choice 1 targets `0x05` (the five-bear selector).

Mode **`0x1F`** is the new-game transition after choosing difficulty. Its `B99C` handler at `0x28B09` sets saved-state bit **`0x0100`** and then routes to selector mode `0x05`. The bit therefore means that Learning Adventure progress/continue state has been established.

Mode **`0x25`** is **not** part of the ordinary Options flow. It is a hidden
audio/sound-test mode reached from the main menu through unique event
`0x2108` after a low-level joystick sequence. It spawns class `B6E1`,
provides three bounded test-ID rows, and returns directly to `0x1D`.
The first row is exactly `0x8000..0x801A` (27 IDs), matching the 27 recovered
SunMidi/SunMidiAr streams and routing through sequence playback `0x1C7D1`.
See [`HIDDEN_AUDIO_TEST.md`](HIDDEN_AUDIO_TEST.md).

The Learning Zone setup chain is therefore: `0x1A` Easy/Difficult -> optional `0x1C` one-player/two-player -> `0x1B` four-game selector.

## Shared B99C transition / feedback screens

A second reusable screen controller, class **`B99C`**, owns several
non-gameplay runtime modes.

Direct handler analysis proves:

- mode `0x00` transitions to main menu `0x1D`;
- mode `0x1F` transitions to Learning Adventure selector `0x05` and sets
  settings bit `0x0100`;
- mode `0x24` is the special **all five Learning Adventure activities completed** feedback screen and then transitions to main menu `0x1D`;
- modes `0x21`, `0x22`, `0x23`, and `0x26` are the four common
  end-of-activity feedback modes selected by result mapper `0x295B9`.

The exact result mapping is:

```text
0 -> 0x22
1 -> 0x23
2 -> 0x21
3 -> 0x26
```

Those four feedback modes then route toward common post-game mode `0x1E`.

Modes `0x01..0x04` also use `B99C` with a separate shared constructor
argument family.  They are confirmed transition/interstitial states, but their
precise user-facing labels remain open; they should not be guessed from their
numeric IDs.

### Learning Adventure completion-bit field

Bits **3..7** (`0x00F8`) of saved settings word `0x21FD` form a five-bit
Learning Adventure completion field.

The selector independently validates the bit order. Around `0x26174`, the code
shifts `0x21FD` right by three and tests compact masks `1,2,4,8,16`; the five
successful branches assign selector indices `0,1,2,3,4` respectively. Those
indices are the already-mapped Friend, Share, Tenderheart, Bedtime, and
Funshine slots. This makes the bear-to-bit mapping direct code evidence rather
than elimination.

Helper `0x29614` preserves the rest of `0x21FD`, ORs a one-hot
five-bit activity mask into the compact field, shifts it into bits 3..7,
persists the word through `0x1610D`, and then performs the requested
transition.

Four activity families call it with the following proven masks:

| activity | compact mask | saved bit | helper transition mode |
|---|---:|---:|---:|
| Friend Bear | `0x01` | `0x08` | `0x02` |
| Share Bear | `0x02` | `0x10` | `0x03` |
| Tenderheart Bear | `0x04` | `0x20` | `0x04` |
| Funshine Bear | `0x10` | `0x80` | `0x01` |

The remaining completion bit is `0x40` (compact mask `0x08`) and belongs to
Bedtime Bear; the relevant completion family writes that bit directly instead
of going through `0x29614`.

Helper `0x295EC` tests:

```text
([0x21FD] & 0x00F8) == 0x00F8
```

If true, it routes to mode `0x24`; otherwise it routes to normal post-game
mode `0x1E`. Because all five one-hot completion bits must be set for
`0x24`, and `0x24` then returns to the main menu, `0x24` is the
all-five-adventures-completed final feedback screen.

Modes `0x01..0x04` are therefore not generic unknown interstitials anymore:
they are the four activity-specific `B99C` completion/transition screens
requested by Funshine, Friend, Share, and Tenderheart respectively. Bedtime
uses the direct-bit path and proceeds through the common completion check
without one of these four mode IDs.

## Post-game menu `0x1E`

Mode `0x1E` uses `B4D4` with two choices.  Its confirm code uses saved
runtime state to either:

- return to selector `0x05` (Learning Adventure) or `0x1B` (Learning Zone);
- replay/continue the saved current activity mode held in global `0x21FA`.

This is the common menu reached after the four `B99C` rating screens.

## Five-choice Learning Adventure selector

Mode **`0x05`** does **not** use B4D4. It spawns class **`0xB448`**, whose handlers prove that it is the five-choice Learning Adventure character/game selector:

- it initializes and manages exactly **five selectable entries**;
- event `0x2105` moves the selection through indices `0..4`;
- event `0x2102` exits to mode `0x1D` (main menu);
- event `0x2104` jumps to mode `0x1A` (Learning Zone flow);
- event `0x2103` invokes the selector's help/instruction audio;
- event `0x2101` confirms the selected index and routes it into one of five gameplay-mode families.

The currently proven selection-to-mode routing is:

| selector index | initial gameplay mode/family |
|---:|---|
| 0 | `0x0A` |
| 1 | `0x0B` or `0x0C`, selected from saved difficulty bit `[0x21FD] & 1` |
| 2 | `0x0E` |
| 3 | `0x0D` |
| 4 | `0x06` or `0x08`, selected from platform parity/status (`[0x3D2C] + [0x3D2D]`) |

These are the five Learning Adventure branches. Cross-checking the selector topology against the retail five-bear screen and then validating the resulting branches against exact Easy/Difficult gameplay constants resolves the mapping:

| selector index | bear / activity | mode family | independent code check |
|---:|---|---|---|
| 0 | Friend Bear — Matching | `0x0A` | controller selects **9 / 15** pairs |
| 1 | Share Bear — Shapes and Colors | `0x0B / 0x0C` | branch contains live **12 / 18** gameplay-state values |
| 2 | Tenderheart Bear — Colors | `0x0E` | controller selects **4 / 6** missing colors |
| 3 | Bedtime Bear — Numbers and Counting | `0x0D` | helper `0x1E5C4` generates **8..10** Easy and **11..20** Difficult target numbers |
| 4 | Funshine Bear — Letters | `0x06 / 0x08` | shared family selects **12 / 16** letters |

Friend, Tenderheart, Funshine, and Bedtime are now independently identified by exact gameplay constants/ranges. Share is the remaining `0x0B/0x0C` branch and additionally contains live 12/18 gameplay-state constants matching the kite objective.

## Four-choice Learning Zone selector

Mode **`0x1B`** is the four-choice Learning Zone game-selection menu. Its four B4D4 action records resolve as:

| choice | action | resolved game |
|---:|---|---|
| 0 | deterministic target `0x12` | **Alphabet Adventure** |
| 1 | special path selecting `0x18` or `0x19` | **Number Matching** |
| 2 | four-target family `0x14,0x15,0x16,0x17` | **Shape Sorter** |
| 3 | deterministic target `0x13` | **Color Champion** |

These names are not based only on menu order. The gameplay initializers independently reproduce the retail difficulty targets:

- `0x12` writes **10 / 15** — Alphabet Adventure's Star Buddy counts.
- `0x18/0x19` writes **6 / 9** — Number Matching's pair counts.
- `0x14..0x17` share the same falling-object engine — Shape Sorter variants.
- `0x13` writes **6 / 10** rounds and initializes Easy with **4 colors** — Color Champion.

See [`GAME_FLOW.md`](GAME_FLOW.md) for the consolidated activity map.

## Reproducibility

```bash
python tools/mode_registry.py "...LOW.bin" -o build/modes.json
```
