# Instrument/sample object reverse

Care Bears contains **35** `Sunplus Tech.02.` instrument/sample objects in
the HIGH chip.

## Proven physical boundary rule

For every object, header field `u2` is an exact word-count end marker:

```text
object_end = object_start + (u2 * 2)
payload_start = object_start + 0x28
payload_bytes = declared_size rounded down to an even byte count
```

The invariant holds for all 35 objects.

Field `u1` always lies between the 0x28-byte header and `u2`. For the first
19 objects `u1 < u2`; for the final 16 objects `u1 == u2`. This makes
`u1` a strong **loop-start candidate** and `u2` the sample/end position:

- 19 looped candidates
- 16 one-shot candidates

The code path still needs to be traced before `u1` is given a final symbol
name, but the boundary mathematics are exact.

## Packed key/flag field

The 32-bit field at header offset `0x20` decomposes cleanly into:

```text
byte 0: flag
byte 1: key-like value A
byte 2: key-like value B
byte 3: key-like value C
```

Flag census:

| flag | objects |
|---:|---:|
| `0x04` | 16 |
| `0x54` | 3 |
| `0x05` | 16 |

All 16 `0x05` objects have `u1 == u2` and A == B == C. The repeated key
values are 36, 37, 38, 54, 47, 57, 45, 41, 42, 43, 49, 48, 46, 59, 81 and
40 — an unmistakable set of General MIDI percussion pitches.

The sequence corpus independently uses exactly 16 channel-9 sample indices,
0–15, which gives the strong percussion mapping documented in
[`SUNMIDI.md`](SUNMIDI.md).

## Melodic objects

The first 19 objects use flags `0x04` or `0x54` and have non-zero candidate
loop regions. Their key-like bytes frequently form sensible root/range
triples. Several consecutive objects partition keyboard ranges, which strongly
suggests multisample zones.

Examples:

- objects 2–4 cover key ranges 21–60, 61–79 and 80–108 if byte A is the root,
  byte B the high key and byte C the low key;
- objects 8–12 form adjacent zones 53–59, 60–64, 65–72, 73–81 and 82–89.

One object has an ordering that does not fit that interpretation, so the exact
A/B/C field names remain provisional until the playback routine is recovered.

## Sample representation

The existing V.Smile format research treats `Sunplus Tech.02.` instrument
payloads as unsigned 8-bit PCM in the common case. Care Bears' raw sample data
are centered around 0x80 and the `u2` boundary rule gives exact payload
lengths. A final codec/flag interpretation is still being proven per object;
the repo does not silently coerce all flag variants to one format yet.

## Reproduction

```bash
python tools/analyze_instruments.py \
  "Care Bears ... HIGH.bin" \
  --json build/instruments-analysis.json
```
