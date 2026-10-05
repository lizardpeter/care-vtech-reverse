# SunMidi / SunMidiAr sequence reverse

The 27 music/event sequences in the Care Bears cartridge now have a complete
**structural** parse: every byte in every sequence is consumed by the grammar
below and every stream ends exactly on its final `0x2000` word.

This does not mean every parameter has a final semantic name yet. Two bytes in
the six-byte note record are deliberately retained as unknown parameters until
the player routine proves their meaning.

## Corpus result

Across all 27 sequences (54,376 bytes):

| event family | count |
|---|---:|
| note | 7,979 |
| duration / hold | 3,053 |
| program change | 144 |
| tempo | 27 |
| end | 27 |
| unclassified | **0** |

Observed note channels are 0, 1, 2, 3, 4, 5 and 9. Program changes occur only
on channels 0–5. Channel 9 therefore behaves as the dedicated percussion
channel (zero-based MIDI channel 10).

## Word grammar

Words are little-endian in ROM.

### Program change — 2 bytes

A word whose high byte is `0x00..0x0f`.

- high byte: channel
- low byte: program

This game uses program values **0 through 13**.

### Extended 0x10 family — 4 bytes

The public V.Smile notes describe this family as pitch-bend/extended state.
The parser preserves both words when encountered. The current 27 Care Bears
streams do not need this family.

### End — 2 bytes

`0x2000`, stored as `00 20`.

Every sequence ends with this exact word at the boundary supplied by the next
pointer in the cartridge's sequence/voice table.

### Tempo — 2 bytes

Opcode high byte `0x28..0x2f`, low byte parameter. Care Bears uses
**`0x28` only**, once at the beginning of every sequence.

### Duration / hold — 2 bytes

High byte `0x40`, low byte parameter.

### Note — 6 bytes

The first word has high byte `0x80..0xff`; Care Bears actually uses top
nibbles **8** and **9** only.

The current field decomposition is:

```text
word 0: [ class nibble ][ DT byte ][ channel nibble ]
word 1: [ parameter 1 ][ note/sample byte ]
word 2: [ parameter 2 ][ volume byte ]
```

The `DT`, channel, note/sample and volume positions agree with the existing
public SunMidi observations. `parameter 1`, `parameter 2`, and the exact
meaning of class 8 versus 9 remain runtime-reverse targets rather than guesses.

## Percussion closure

Channel 9 note events use **every integer sample index 0 through 15 and no
others**. There are exactly **16** one-shot instrument objects in HIGH with:

- instrument flag `0x05`;
- `u1 == u2` (no loop region);
- all three embedded key bytes equal.

Those embedded keys are recognizable General MIDI percussion pitches. In
object order they are:

| seq sample | instrument | encoded key | GM percussion name | note events |
|---:|---:|---:|---|---:|
| 0 | 19 | 36 | Bass Drum 1 | 223 |
| 1 | 20 | 37 | Side Stick | 318 |
| 2 | 21 | 38 | Acoustic Snare | 272 |
| 3 | 22 | 54 | Tambourine | 212 |
| 4 | 23 | 47 | Low-Mid Tom | 4 |
| 5 | 24 | 57 | Crash Cymbal 2 | 5 |
| 6 | 25 | 45 | Low Tom | 22 |
| 7 | 26 | 41 | Low Floor Tom | 2 |
| 8 | 27 | 42 | Closed Hi-Hat | 139 |
| 9 | 28 | 43 | High Floor Tom | 7 |
| 10 | 29 | 49 | Crash Cymbal 1 | 1 |
| 11 | 30 | 48 | Hi-Mid Tom | 1 |
| 12 | 31 | 46 | Open Hi-Hat | 9 |
| 13 | 32 | 59 | Ride Cymbal 2 | 11 |
| 14 | 33 | 81 | Open Triangle | 2 |
| 15 | 34 | 40 | Electric Snare | 137 |

That one-to-one structure is strong evidence that channel-9's low note byte is
a **drum sample index**, not the final MIDI pitch. The runtime player xref is
still needed to turn that structural conclusion into a named code path.

## Reproduction

```bash
python tools/analyze_sunmidi.py \
  "Care Bears ... LOW.bin" \
  "Care Bears ... HIGH.bin" \
  --json build/sunmidi-analysis.json
```

The tool fails closed if any sequence leaves an unclassified opcode or does not
end exactly at its pointer-delimited `0x2000` marker.
