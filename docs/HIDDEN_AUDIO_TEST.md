# Hidden audio / sound test

Runtime mode **`0x25`** is a hidden audio/test screen.  It is not part of the
ordinary Options flow.

## Entry path

Class `B4D4` has a unique handler for event **`0x2108`** at
`0x18EE8`.  That handler only accepts the hidden transition when the current
runtime mode is main-menu mode `0x1D`.  Event argument `2` then requests
mode `0x25`.

The low-level input service beginning at **`0x24A1C`** generates this event.
It requires the internal joystick word `0x21E1` to satisfy:

```text
[0x21E1] & 0x0520 == 0x0520
```

The input decoder initializes the neutral field with `0x0500`; the additional
`0x0020` bit is the already-recovered **Down** direction.  While Down is
active, the routine advances hidden sequence state through counters
`0x22ED/0x22EE` and tables around `0xBA47..0xBA5B`.  Only after the
expected low-level joystick-state sequence is completed does it emit
`0x2108`; one successful path supplies argument `2`, which is the path the
main menu converts into mode `0x25`.

The exact physical joystick gesture represented by the low-nibble sequence is
still being refined.  The code-level facts are sufficient to prove that the
screen is deliberately hidden and cannot be reached through normal menu
choices.

## Controller class

Mode `0x25` creates class **`B6E1`**.

Its important handlers are:

| event | handler | role |
|---:|---:|---|
| `0x201A` | `0x2357A` | initialize/test-screen state |
| `0x2101` | `0x235C3` | activate/audition current selection |
| `0x2105` | `0x2360A` | directional navigation |
| `0x2102` | `0x236BB` | exit to main menu `0x1D` |
| `0x2103` | `0x236D9` | auxiliary/help-style action |
| `0x2104` | `0x23704` | randomized/effect action |

`B6E1` maintains three independently bounded test-ID rows.  Its constructor
at `0x2350D` initializes the exact inclusive ranges:

```text
row 0: 0x8000 .. 0x801A   (27 IDs)
row 1: 0x2000 .. 0x218C   (397 IDs)
row 2: 0xC000 .. 0xC01F   (32 IDs)
```

The navigation handler clamps/wraps within those per-row bounds.

## Music-row proof

The 27-entry first row is independently corroborated by the cartridge audio
corpus: Care Bears contains exactly **27 SunMidi/SunMidiAr sequences**.

When row 0 is activated, `B6E1`:

1. calls **`0x1C954`**, which stops/resets the currently tracked sequence;
2. passes the selected `0x8000..0x801A` ID to **`0x1C7D1`**, the sequence
   playback path.

This one-to-one cardinality plus the playback call chain makes row 0 a proven
**music-sequence audition row**.

Rows 1 and 2 use the service around **`0x258EA`** after resetting the
corresponding runtime slot through `0x25B3F`.  They are therefore
event/effect/audio-resource audition ranges; their exact category names remain
open until the `0x258EA` ID namespaces are fully split.

## Visible selector objects

The mode's resource block begins at word `0x4C024`.  Its serialized object
manifest contains:

- 8 shared `BB92` UI objects;
- **19 `BED2` selector/display objects**.

`BED2` constructor `0x2AB72` maps resource/type IDs
**`0x046E..0x0480`** through a jump table to indices **0..18**.  Those 19
objects form the visible indexed test controls used by `B6E1`.

## Interpretation

Mode `0x25` should therefore be labeled **hidden audio/sound test** in the
reverse-engineering model.

It is not claimed to be part of the retail user-facing feature set.  A useful
cross-check is that other V.Smile cartridges are independently known to contain
hidden/test-mode audio players, but the Care Bears identification above is
based on this ROM's own trigger, ID ranges, and playback call chain.

## Next audio-test work

- finish naming the `0x2000..` and `0xC000..` namespaces;
- translate the low-level secret input-state sequence into the exact physical
  joystick gesture;
- map every `0x8000..` test ID to the already-delimited sequence stream;
- map effect/test IDs to the 298 voice/SFX objects where applicable.
