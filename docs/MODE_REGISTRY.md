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

### Identified menu states

Mode **`0x1D`** is the strongest current **main-menu** identification. Its B4D4 config has three choices and no Exit/back mode; its actions route into the Learning Adventure, Learning Zone, and Options flows.

Mode **`0x20`** has two choices, Exit/back target `0x1D`, and matching menu-controller behavior; it is the strongest current **Options / music-setting menu** candidate.

Modes `0x1A`, `0x1B`, and `0x1C` are inside the Learning Zone navigation flow. Exact human-facing labels are still being assigned from their action records and resources.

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
| 1 | `0x0B` or `0x0C`, selected from saved state |
| 2 | `0x0E` |
| 3 | `0x0D` |
| 4 | `0x06` or `0x08`, selected from saved state |

These are the five Learning Adventure branches. The exact mapping of indices 0–4 to Tenderheart, Share, Bedtime, Friend, and Funshine is being proven from their voice/resource IDs rather than guessed from screen position.

## Reproducibility

```bash
python tools/mode_registry.py "...LOW.bin" -o build/modes.json
```
