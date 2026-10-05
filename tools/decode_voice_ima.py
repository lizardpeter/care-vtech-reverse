#!/usr/bin/env python3
"""Decode V.Smile SunplusTech.02. voice/SFX objects to mono WAV.

Care Bears' 298 voice/SFX objects use the standard IMA ADPCM interpretation
used by vgmstream's TXTH codec=IMA: mono, low nibble first, with zero initial
predictor and step index.
"""
from __future__ import annotations
import argparse
import struct
import wave
from pathlib import Path

SIGNATURE = b"SunplusTech.02.\x00"
HEADER_SIZE = 0x28

INDEX_TABLE = (-1,-1,-1,-1,2,4,6,8)
STEP_TABLE = (
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,
    73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,
    449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,
    2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,
    7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,
    24623,27086,29794,32767,
)

def scan(data: bytes):
    pos = 0
    index = 0
    while True:
        off = data.find(SIGNATURE, pos)
        if off < 0:
            return
        if off + HEADER_SIZE > len(data):
            raise ValueError(f"truncated header at 0x{off:X}")

        rate, declared_size, u1, u2, u3, u4 = struct.unpack_from("<6I", data, off + 0x10)
        if u1 != u2:
            raise ValueError(f"voice {index}: u1/u2 mismatch at 0x{off:X}")

        end = off + u1 * 2
        if end < off + HEADER_SIZE or end > len(data):
            raise ValueError(f"voice {index}: invalid physical end 0x{end:X}")

        yield {
            "id": index,
            "offset": off,
            "end": end,
            "sample_rate": rate,
            "declared_size": declared_size,
            "fields": (u1, u2, u3, u4),
        }
        index += 1
        pos = off + 1

def decode_ima(payload: bytes) -> list[int]:
    predictor = 0
    step_index = 0
    samples: list[int] = []

    for byte in payload:
        # vgmstream coding_IMA: even sample = low nibble, odd = high nibble.
        for nibble in (byte & 0x0F, byte >> 4):
            step = STEP_TABLE[step_index]
            diff = step >> 3
            if nibble & 1:
                diff += step >> 2
            if nibble & 2:
                diff += step >> 1
            if nibble & 4:
                diff += step

            predictor = predictor - diff if nibble & 8 else predictor + diff
            predictor = max(-32768, min(32767, predictor))
            step_index = max(0, min(88, step_index + INDEX_TABLE[nibble & 7]))
            samples.append(predictor)

    return samples

def write_wav(path: Path, rate: int, samples: list[int]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(rate)
        wav.writeframes(struct.pack(f"<{len(samples)}h", *samples))

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("high", type=Path, help="known-good HIGH chip dump")
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--id", type=int, action="append", help="decode only selected voice IDs; repeatable")
    args = ap.parse_args()

    data = args.high.read_bytes()
    selected = set(args.id or [])
    decoded = 0

    rows = list(scan(data))
    if len(rows) != 298:
        raise SystemExit(f"expected 298 voice/SFX objects, found {len(rows)}")

    for row in rows:
        voice_id = row["id"]
        if selected and voice_id not in selected:
            continue

        payload = data[row["offset"] + HEADER_SIZE : row["end"]]
        samples = decode_ima(payload)
        path = args.out / f"voice_{voice_id:03d}_{row['offset']:06x}.wav"
        write_wav(path, row["sample_rate"], samples)
        print(
            f"{voice_id:03d}: off=0x{row['offset']:06X} end=0x{row['end']:06X} "
            f"rate={row['sample_rate']} payload={len(payload)} samples={len(samples)}"
        )
        decoded += 1

    print(f"decoded {decoded} object(s)")

if __name__ == "__main__":
    main()
