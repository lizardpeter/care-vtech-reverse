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

## Nine-mode activity family

Nine registry records have the same single spawned class, descriptor **`0xB4D4`**, but pass different far configuration pointers:

| mode | B4D4 config | flags |
|---:|---:|---:|
| `0x0F` | `0x2D0F2` | `0x8006` |
| `0x10` | `0x2D0DD` | `0x8006` |
| `0x11` | `0x2D105` | `0x8006` |
| `0x1A` | `0x2D118` | `0x8006` |
| `0x1B` | `0x2D13E` | `0x8001` |
| `0x1C` | `0x2D12B` | `0x8006` |
| `0x1D` | `0x2D0C1` | `0x8003` |
| `0x1E` | `0x2D178` | `0x8006` |
| `0x20` | `0x2D165` | `0x8006` |

This is the strongest current structural candidate for the game's **common nine-activity launch/config layer**, because the retail game contains exactly five Learning Adventure activities and four Learning Zone activities. It is not yet sufficient to assign names such as Tenderheart Bear or Alphabet Adventure to individual mode IDs.

Additional evidence comes from `B4D4` itself:

- its constructor stores and reads the supplied far configuration;
- event `0x201A` explicitly switches on global current-mode word `0x21FE` across the `0x0F..0x20` range;
- other `B4D4` handlers generate mode-dependent events and create shared child class `0xBB92`.

This interpretation remains labeled **candidate** until the nine configuration blocks are tied to specific visible activities/resources.

## Reproducibility

```bash
python tools/mode_registry.py "...LOW.bin" -o build/modes.json
```
