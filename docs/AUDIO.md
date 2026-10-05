# Audio reverse engineering

## Complete object census in HIGH

Signature and header parsing finds:

- **35** `Sunplus Tech.02.` instrument/sample objects;
- **298** `SunplusTech.02.` voice/SFX objects;
- **1** `SP_ToneMaker` object;
- **27** SunMidi/SunMidiAr sequence streams located via the game's pointer table.

All 298 voice objects report a sample rate of **11,025 Hz** in their headers. The final voice object extends essentially to the end of the 2 MiB HIGH chip, which is strong structural evidence that the voice bank has been bounded correctly.

## Sequence + voice pointer table

LOW raw offset **`0x1012B6`** begins a contiguous monotonic table of **325 little-endian 32-bit µ'nSP word pointers**:

- entries `0–26`: 27 music/event sequence streams;
- entries `27–324`: 298 voice/SFX objects.

Every one of the 298 voice pointers resolves exactly to one discovered `SunplusTech.02.` header, and every discovered voice header is represented exactly once. This is therefore not just a heuristic signature list; it is the game's complete indexed voice lookup table.

### Sequence boundaries

The pointer immediately following each sequence gives its exact end. All 27 streams terminate with little-endian word `0x2000` exactly at their boundary.

| id | HIGH start | HIGH end | bytes |
|---:|---:|---:|---:|
| 0 | `0x06F230` | `0x06F720` | 1264 |
| 1 | `0x06F720` | `0x06FB1C` | 1020 |
| 2 | `0x06FB1C` | `0x06FF7E` | 1122 |
| 3 | `0x06FF7E` | `0x070378` | 1018 |
| 4 | `0x070378` | `0x070764` | 1004 |
| 5 | `0x070764` | `0x070D08` | 1444 |
| 6 | `0x070D08` | `0x070F7E` | 630 |
| 7 | `0x070F7E` | `0x072F7C` | 8190 |
| 8 | `0x072F7C` | `0x07336E` | 1010 |
| 9 | `0x07336E` | `0x074CBA` | 6476 |
| 10 | `0x074CBA` | `0x074FB8` | 766 |
| 11 | `0x074FB8` | `0x075D14` | 3420 |
| 12 | `0x075D14` | `0x076156` | 1090 |
| 13 | `0x076156` | `0x076FA6` | 3664 |
| 14 | `0x076FA6` | `0x07725A` | 692 |
| 15 | `0x07725A` | `0x078248` | 4078 |
| 16 | `0x078248` | `0x078546` | 766 |
| 17 | `0x078546` | `0x0789EE` | 1192 |
| 18 | `0x0789EE` | `0x07939A` | 2476 |
| 19 | `0x07939A` | `0x079EE4` | 2890 |
| 20 | `0x079EE4` | `0x07A6BC` | 2008 |
| 21 | `0x07A6BC` | `0x07AE7C` | 1984 |
| 22 | `0x07AE7C` | `0x07B42E` | 1458 |
| 23 | `0x07B42E` | `0x07B880` | 1106 |
| 24 | `0x07B880` | `0x07BC86` | 1030 |
| 25 | `0x07BC86` | `0x07C10C` | 1158 |
| 26 | `0x07C10C` | `0x07C698` | 1420 |

`tools/extract_sequences.py` reproduces these boundaries and performs a conservative command census. Current parsing recognizes program changes, tempo-like commands, duration/hold commands, note-like events, extended/pitch-like commands, and the `0x2000` end marker. Some command semantics are still intentionally labeled unknown rather than guessed.

## Instrument / ToneMaker table

A second table occupies approximately LOW `0x101832–0x1018ED`. Unlike the sequence/voice table, it stores far pointers as two 16-bit words:

```text
[segment_word, offset_word]
```

Interspersed `0xFFFF` + small-value records appear to be metadata/selectors, but their exact semantics are not yet proven.

The pointer entries themselves resolve **all 35 instrument/sample headers plus the one ToneMaker object**, with no discovered instrument header left unreferenced. `tools/map_audio_tables.py` validates this closure.

## Instrument sample rates

| Hz | count |
|---:|---:|
| 11,025 | 4 |
| 11,160 | 1 |
| 14,880 | 3 |
| 15,625 | 1 |
| 16,000 | 12 |
| 16,447 | 1 |
| 16,500 | 3 |
| 18,382 | 1 |
| 22,050 | 1 |
| 22,321 | 7 |
| 31,250 | 1 |

## Next audio work

1. decode the `SunplusTech.02.` voice codec to WAV and verify sample counts;
2. fully specify the SunMidi/SunMidiAr command stream;
3. map sequence program numbers through the segmented instrument table;
4. identify which game screens/characters invoke each sequence/voice ID from code xrefs;
5. name voice/SFX entries from decoded audio and call sites.
