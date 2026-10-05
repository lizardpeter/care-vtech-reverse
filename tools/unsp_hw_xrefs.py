#!/usr/bin/env python3
"""Recover direct µ'nSP references to SPG2xx hardware registers.

This is intentionally conservative: it follows the same validated control-flow
decoder as tools/unsp_cfg.py and reports only direct-memory operands whose
16-bit address falls in a known SPG2xx hardware/RAM window. Indirect accesses
are not inferred.
"""
from __future__ import annotations

import argparse
import json
from collections import Counter, deque
from pathlib import Path

from unsp_cfg import decode_control, decode_switch_targets, decode_switch_targets

REGIONS = (
    ("ppu", 0x2800, 0x28FF),
    ("scroll_hcomp", 0x2900, 0x2AFF),
    ("palette", 0x2B00, 0x2BFF),
    ("sprite", 0x2C00, 0x2FFF),
    ("spu", 0x3000, 0x37FF),
    ("io_dma", 0x3D00, 0x3EFF),
)

PPU_NAMES = {
    0x2810: "page1_x_scroll",
    0x2811: "page1_y_scroll",
    0x2812: "page1_attributes",
    0x2813: "page1_control",
    0x2814: "page1_tile_address",
    0x2815: "page1_attribute_address",
    0x2816: "page2_x_scroll",
    0x2817: "page2_y_scroll",
    0x2818: "page2_attributes",
    0x2819: "page2_control",
    0x281A: "page2_tile_address",
    0x281B: "page2_attribute_address",
    0x281C: "y_compression_value",
    0x281D: "y_compression_y_offset",
    0x281E: "y_compression_step",
    0x2820: "page1_segment_address",
    0x2821: "page2_segment_address",
    0x2822: "sprite_segment_address",
    0x282A: "blend_level_control",
    0x2830: "fade_effect_control",
    0x2836: "irq_position_v",
    0x2837: "irq_position_h",
    0x283C: "tv_control_1",
    0x283D: "tv_control_2",
    0x2842: "sprite_control",
    0x2862: "video_irq_enable",
    0x2863: "video_irq_status_ack",
    0x2870: "sprite_dma_source",
    0x2871: "sprite_dma_destination",
    0x2872: "sprite_dma_status_length",
}

IO_NAMES = {
    0x3D2F: "data_segment",
}

def region_name(address: int) -> str | None:
    for name, lo, hi in REGIONS:
        if lo <= address <= hi:
            return name
    return None

def discover_seeds(words: list[int], start: int, end: int) -> list[int]:
    seeds = {0x8009, 0x8056}
    for pc in range(max(0, start), min(end, len(words) - 1)):
        ins = decode_control(words, pc)
        if (
            ins.valid
            and ins.kind == "call"
            and ins.target is not None
            and start <= ins.target < end
        ):
            seeds.add(ins.target)
    return sorted(seeds)

def recover(words: list[int], seeds: list[int], max_linear: int = 20000) -> dict:
    todo = deque((seed, seed) for seed in seeds)
    seen_owner: dict[int, int] = {}
    refs: list[dict] = []
    stops = Counter()

    while todo:
        start, owner = todo.popleft()
        if not (0 <= start < len(words)):
            continue
        pc = start

        for _ in range(max_linear):
            if not (0 <= pc < len(words)):
                stops["outside_rom"] += 1
                break
            if pc in seen_owner:
                break

            switch_targets = decode_switch_targets(words, pc)
            if switch_targets is not None:
                seen_owner[pc] = owner
                for target in switch_targets:
                    todo.append((target, owner))
                stops["switch"] += 1
                break

            ins = decode_control(words, pc)
            if not ins.valid:
                stops[ins.kind] += 1
                break

            seen_owner[pc] = owner
            op = words[pc]
            op0 = op >> 12
            op1 = (op >> 6) & 7
            op_n = (op >> 3) & 7

            # Direct-memory source/destination encodings carry the 16-bit
            # address in the extension word.
            if op0 < 14 and op1 == 4 and op_n in (2, 3) and pc + 1 < len(words):
                address = words[pc + 1]
                region = region_name(address)
                if region is not None:
                    access = "write" if op_n == 3 else "read"
                    refs.append({
                        "pc_word": pc,
                        "pc_byte": pc * 2,
                        "function_word": owner,
                        "function_byte": owner * 2,
                        "address": address,
                        "region": region,
                        "access": access,
                        "register_name": PPU_NAMES.get(address) or IO_NAMES.get(address),
                        "opcode": op,
                    })

            if ins.kind == "call":
                if ins.target is not None and 0 <= ins.target < len(words):
                    todo.append((ins.target, ins.target))
                pc += ins.words
                continue
            if ins.kind == "goto":
                if ins.target is not None and 0 <= ins.target < len(words):
                    todo.append((ins.target, owner))
                break
            if ins.kind.startswith("j"):
                if ins.target is not None and 0 <= ins.target < len(words):
                    todo.append((ins.target, owner))
                if ins.kind == "jmp":
                    break
                pc += ins.words
                continue
            if ins.kind in ("retf", "reti"):
                stops[ins.kind] += 1
                break

            pc += ins.words
        else:
            stops["linear_limit"] += 1

    summary = {}
    for name, lo, hi in REGIONS:
        rows = [r for r in refs if lo <= r["address"] <= hi]
        summary[name] = {
            "references": len(rows),
            "reads": sum(r["access"] == "read" for r in rows),
            "writes": sum(r["access"] == "write" for r in rows),
            "functions": len({r["function_word"] for r in rows}),
        }

    ppu_rows = [r for r in refs if r["region"] == "ppu"]
    by_addr = Counter(r["address"] for r in ppu_rows)
    by_func = Counter(r["function_word"] for r in ppu_rows)

    return {
        "method": "direct-memory hardware xrefs over recursive µ'nSP CFG",
        "limitations": [
            "indirect hardware accesses are not reported",
            "common bounded load-pc jump tables are recovered; arbitrary indirect branches remain unresolved",
            "function ownership follows first-reached CFG ownership for shared blocks",
        ],
        "seed_count": len(seeds),
        "instruction_starts": len(seen_owner),
        "reference_count": len(refs),
        "stops": dict(stops),
        "regions": summary,
        "ppu_registers": [
            {
                "address": addr,
                "name": PPU_NAMES.get(addr),
                "references": count,
                "reads": sum(r["access"] == "read" for r in ppu_rows if r["address"] == addr),
                "writes": sum(r["access"] == "write" for r in ppu_rows if r["address"] == addr),
            }
            for addr, count in by_addr.most_common()
        ],
        "ppu_functions": [
            {
                "function_word": fn,
                "function_byte": fn * 2,
                "references": count,
            }
            for fn, count in by_func.most_common()
        ],
        "references": refs,
    }

def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="LOW dump or logical cartridge image")
    ap.add_argument("--scan-start", type=lambda x: int(x, 0), default=0x8000)
    ap.add_argument("--scan-end", type=lambda x: int(x, 0), default=0x2BC00)
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    data = args.rom.read_bytes()
    words = [
        int.from_bytes(data[i:i + 2], "little")
        for i in range(0, len(data) - 1, 2)
    ]
    seeds = discover_seeds(words, args.scan_start, args.scan_end)
    report = recover(words, seeds)
    encoded = json.dumps(report, indent=2) + "\n"

    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")

if __name__ == "__main__":
    main()
