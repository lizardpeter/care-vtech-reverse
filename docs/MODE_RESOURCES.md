# Per-mode resource blocks and serialized object manifests

The game's 39 runtime modes now have a proven one-to-one relationship with 39
resource blocks and 39 serialized object groups.

This closes an important whole-cartridge gap: a runtime mode can now be joined
not only to its top-level spawn list and callback, but also to the full
serialized object/factory payload stored in its resource block.

## The two 39-entry tables

The runtime mode registry lives at word `0x2C9B4`.  It has 39 ten-word
records, but the records are **not stored in public mode-ID order**.

A second table at word **`0xADA7`** contains 39 two-word far pointers into
segment 4:

```text
mode 0x00 -> 0x04:8000 -> word 0x48000
mode 0x01 -> 0x04:81A3 -> word 0x481A3
mode 0x02 -> 0x04:837E -> word 0x4837E
...
mode 0x26 -> 0x04:C214 -> word 0x4C214
```

This second table is indexed by **public mode ID directly**, not by the
registry's storage index.

## Code proof of the join

The relationship is explicit in the main mode-entry routine:

1. `0x24EBD` copies the selected ten-word mode record to local storage.
2. The first copied word is the record's public/current mode ID.
3. At **`0x24F5B`**, the code loads that first word and pushes it.
4. At **`0x24F5D`**, it calls resource loader **`0xC021`**.
5. `0xC021` stores the incoming value in global **`0x2052`**.
6. It doubles the index (two words per far pointer), adds base
   **`0xADA7`**, and loads the segment/offset pair for that mode's resource
   block.

So the mapping is not based on matching table lengths or nearby addresses.  It
is the game's own resource-selection path.

## Serialized objects inside each block

The object area begins at resource-relative word offset `0x12C`.

The complete parser now recognizes **two loader sections**:

- an optional `0x4443` section in 17 modes containing **287 objects**;
- a mandatory `0x4643` section in all 39 modes containing **476 objects**.

That is **763 serialized mode-resource objects total**.

The `0x4443` section uses a compact first entry followed by
`count - 1` ordinary seven-word records and a two-word trailer.  The
`0x4643` section uses seven-word records throughout; its first record embeds
the exact count in field +3 and a zero-class seven-word terminator follows the
last object.

This gives a stronger invariant:

```text
public mode ID
    -> resource pointer 0xADA7[mode]
    -> object area at block + 0x12C
    -> optional 0x4443 section + mandatory 0x4643 section
    -> every embedded count/stride validates exactly
```

See [`OBJECT_TABLES.md`](OBJECT_TABLES.md) for the full encoding and the
currently proven field semantics.
## Selected gameplay manifests

| mode | role | resource block | object group | objects | dominant / notable classes |
|---:|---|---:|---:|---:|---|
| `0x05` | Learning Adventure selector | `0x488F3` | `0x48A1F` | 21 | `BBAA ×21` |
| `0x06` | Funshine family | `0x48AB9` | `0x48C40` | 2 | `B101`, `BC7F` |
| `0x08` | Funshine family | `0x48DCE` | `0x48F4E` | 2 | `B101`, `BC7F` |
| `0x0A` | Friend Bear | `0x490CE` | `0x491FA` | 1 | `B141` |
| `0x0B` | Share Bear variant | `0x49208` | `0x4951E` | 7 | `B500 ×2`, `BA10`, `B31E`, `B705`, `B623`, `B06C` |
| `0x0C` | Share Bear variant | `0x49556` | `0x498EA` | 9 | `B500 ×3`, `BA10`, `B31E`, `B705`, `B2BA`, `B623`, `B06C` |
| `0x0D` | Bedtime Bear | `0x49930` | `0x49AF6` | 2 | `B771`, `B201` |
| `0x0E` | Tenderheart Bear | `0x49B0B` | `0x49C61` | 3 | `B52C`, `B181`, `B821` |
| `0x12` | Alphabet Adventure | `0x4A127` | `0x4A2A7` | 12 | `B801 ×5`, `B8A1 ×4`, `B332 ×2`, `BDD5` |
| `0x13` | Color Champion | `0x4A302` | `0x4A42E` | 5 | `B3A8 ×5` |
| `0x14..0x17` | Shape Sorter variants | `0x4A458..0x4A9BF` | four groups | 13–14 each | shared `B27E/BEF6/BDE5/BEEA/BF02/B8E1/B97E` family |
| `0x18` | Number Matching variant | `0x4AB8C` | `0x4ACB8` | 14 | `BEA2 ×6`, `BEAE ×6`, `B1C1`, `BEBA` |
| `0x19` | Number Matching variant | `0x4AD21` | `0x4AE4D` | 28 | doubled `BEA2/BEAE` population plus `B1C1/BEBA` |

The object manifests independently reinforce several earlier mode-family
assignments.  For example, all four Shape Sorter modes have nearly identical
class families, while the two Number Matching variants have the same class
composition at different multiplicities.

## Complete mode/object structure

The remaining modes are no longer anonymous resource blobs:

- modes `0x01..0x04` each contain large `B2F6` populations and are the
  four activity-specific Adventure completion/interstitial screens;
- menu modes `0x0F`, `0x10`, `0x11`, `0x1A`, `0x1B`, `0x1C`,
  `0x1D`, `0x1E`, and `0x20` contain `BB92` populations;
- shared rating modes `0x21`, `0x22`, `0x23`, and `0x26` contain
  `BC6B` populations;
- mode `0x24`, the all-five-Adventure-complete feedback state, contains one
  `BC1B` record;
- mode `0x25`, the **hidden audio/sound test**, contains 19 `BED2` indexed
  selector/display records and 8 `BB92` shared UI records.

## Reproducibility

```bash
python tools/mode_resources.py "...LOW.bin" -o build/mode_resources.json
```

The ordinary seven-word envelope is now partly named: field +0 is a
resource/object type ID, fields +1/+2 are X/Y placement coordinates, and
field +3 is a per-object configuration/state value.  Field +4 remains the
main unresolved envelope field.


## Hidden sound-test resource block

Mode `0x25` is reached only through the hidden main-menu event `0x2108`.
Its unusual 27-object resource manifest now has a direct semantic explanation:
the 19 `BED2` objects map resource IDs `0x046E..0x0480` to test indices
`0..18`, while `B6E1` maintains three selectable audio/effect ID rows.
See [`HIDDEN_AUDIO_TEST.md`](HIDDEN_AUDIO_TEST.md).
