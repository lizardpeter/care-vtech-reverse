# Audio reverse engineering

## Complete object census in HIGH

Signature and header parsing finds:

- **35** `Sunplus Tech.02.` instrument/sample objects;
- **298** `SunplusTech.02.` voice/SFX objects;
- **1** `SP_ToneMaker` object;
- **27** SunMidi/SunMidiAr sequence streams located via the game's pointer table.

All 298 voice objects report a sample rate of **11,025 Hz**.

## Voice/SFX physical format and decoder

The voice bank is now bounded exactly rather than heuristically. For every one of the **298** `SunplusTech.02.` objects, the two 32-bit header fields at offsets `0x18` and `0x1C` are equal and satisfy:

```text
object_end = object_start + (u1 * 2)
u1 == u2
```

That invariant lands each object exactly on the following voice header, and the final object lands exactly at HIGH `0x200000`. It also explains odd `declared_size` values: the physical payload is word-aligned even when the declared field is odd.

The payload starts at object offset `0x28`. The codec is standard mono **IMA ADPCM**, low nibble first, with zero initial predictor and step index. This matches the public V.Smile TXTH interpretation (`codec = IMA`) and vgmstream's `coding_IMA` nibble order.

`tools/decode_voice_ima.py` converts the complete bank directly to 16-bit mono WAV files. It refuses to run if the 298-object census or the per-object size invariants fail.

Example:

```bash
python tools/decode_voice_ima.py "... HIGH.bin" --out build/voices
python tools/decode_voice_ima.py "... HIGH.bin" --out build/voices --id 0 --id 17
```

Representative decoded durations from the known-good dump are about 1.219 s for voice 0, 1.031 s for voice 1, and 25.891 s for voice 297.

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

`tools/extract_sequences.py` now parses every byte of all 27 streams structurally. The corrected note family is `0x8...–0xF...` (not only `0x80–0x8F`), with the channel in the low nibble of the first word. Tempo commands are `0x28..–0x2F..`. Across the complete bank the parser sees **7,979 notes, 3,053 duration/hold commands, 144 program changes, 27 tempo commands, and 27 end markers, with zero unknown words**. Observed channels are 0–5 and 9; program selectors span exactly 0–13.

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

## Program-selection lead

Immediately after the sequence/voice pointer area is a 14-entry `u16` table at LOW `0x1017D8`. Its values are `1, 2, 4, 7, 8, 9, 15, 21, 22, 24, 27, 28, 29, 31`. The SunMidi corpus uses exactly 14 program selectors (`0..13`), and every table value is a valid index within the 35-object instrument bank. This is therefore the leading candidate for the program→instrument remap, but it remains labeled **high-confidence / not yet code-xref-proven** until the playback routine that consumes it is identified.

## Runtime audio slot service

The shared runtime service around `0xF330` maintains up to **100 indexed
audio slots** using tables rooted at `0x0655..0x0661`.

The service can dispatch SunMidi/music through `0x1C7D1` and effect/event
audio through `0x258EA`. When a slot becomes free it broadcasts runtime event
**`0x0103`**. Forced slot teardown at `0xF525` generates the same event
before clearing the slot metadata to `0xFFFF`.

This event is now named **audio_slot_released**. 62 of the 64 unique class
handlers subscribed to it call back into `0xF330`, tying the notification
directly to queued narration/effect progression across the game.

## Hidden audio/sound test

A hidden cartridge test screen is now recovered as runtime mode **`0x25`**.

The screen is entered from main-menu mode `0x1D` through otherwise-unique
event `0x2108` after a low-level Down/joystick-state sequence.  It is not a
normal documented Options page.

Controller class `B6E1` exposes three bounded test-ID rows:

| row | ID range | count | activation path |
|---:|---:|---:|---|
| 0 | `0x8000..0x801A` | **27** | stop/reset `0x1C954`, then sequence play `0x1C7D1` |
| 1 | `0x2000..0x218C` | **397** | `0x258EA` ID service |
| 2 | `0xC000..0xC01F` | **32** | `0x258EA` alternate ID path |

The first row's 27 IDs match the independently recovered **27
SunMidi/SunMidiAr streams exactly**, and its activation handler calls the
sequence playback path.  This makes the music-test interpretation direct code
evidence rather than a UI guess.

`0x258EA` receives the selected row-1/row-2 ID as its first argument and
branches on the ID namespace (including bit `0x2000`).  The exact semantic
split of those two namespaces is the current audio-runtime target.

Mode `0x25` also contains 19 `BED2` selector/display objects. Their
constructor maps resource IDs `0x046E..0x0480` to indices `0..18`.

See [`HIDDEN_AUDIO_TEST.md`](HIDDEN_AUDIO_TEST.md) and
`tools/hidden_audio_test.py`.

## Next audio work

1. prove the 14-entry program→instrument remap through playback-code xrefs;
2. determine the remaining SunMidi field semantics (`DT`, note-word upper byte, volume-word upper byte, and tempo scaling);
3. use the hidden sound-test namespaces to map `0x8000..0x801A`, `0x2000..0x218C`, and `0xC000..0xC01F` onto concrete sequence/voice/effect resources;
4. name voice/SFX entries from decoded audio and call sites;
5. determine the exact instrument object payload/header semantics and convert instruments losslessly.
