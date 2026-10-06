#!/usr/bin/env python3
"""Conservative control-flow recovery for little-endian 16-bit µ'nSP ROM code."""

from __future__ import annotations

import argparse
import json
from collections import Counter, deque
from dataclasses import dataclass
from pathlib import Path

BAD_KEYS = {
    0x05,0x15,0x25,0x35,0x45,0x55,0x65,0x75,0x85,0x95,0xA5,0xB5,0xC5,0xD5,
    0x07,0x17,0x27,0x37,0x47,0x57,0x67,0x77,0x87,0x97,0xA7,0xB7,0xC7,0xD7,
    0x1D,0x5D,0x6D,0x20,0x21,0x22,0x23,0x24,0x26,0x28,0x2A,0x2B,0x2C,
}
ALU_OPS = {0,1,2,3,4,6,8,9,10,11,12}
JUMPS = ["jb","jae","jge","jl","jne","je","jpl","jmi","jbe","ja","jle","jg","jvc","jvs","jmp"]


@dataclass(frozen=True)
class Insn:
    address: int
    words: int
    kind: str
    target: int | None = None
    valid: bool = True


def decode_control(words: list[int], pc: int) -> Insn:
    op = words[pc]
    op0 = op >> 12
    reg_a = (op >> 9) & 7
    op1 = (op >> 6) & 7
    op_n = (op >> 3) & 7
    reg_b = op & 7
    imm6 = op & 0x3F

    needs_extension = (
        (op0 < 14 and op1 == 4 and op_n in (1, 2, 3))
        or (op0 == 15 and op1 in (1, 2))
    )
    length = 2 if needs_extension else 1

    if op in (0x0000, 0xFFFF):
        return Insn(pc, 1, "padding", valid=False)

    # Local jumps wrap inside the current 64K-word program bank.
    if op0 < 15 and reg_a == 7 and op1 in (0, 1):
        bank = pc & 0x3F0000
        next_low = (pc + 1) & 0xFFFF
        target_low = (
            (next_low + imm6) & 0xFFFF
            if op1 == 0
            else (next_low - imm6) & 0xFFFF
        )
        return Insn(pc, 1, JUMPS[op0], bank | target_low)

    # µ'nSP code frequently spells an absolute in-bank jump as
    #   load pc, #imm16
    # (encoding 0x9F0F + extension word).  Treating this as a normal ALU
    # instruction causes the CFG to walk unreachable fall-through bytes and
    # merge unrelated functions.
    if (
        op0 == 9 and reg_a == 7 and op1 == 4 and op_n == 1 and reg_b == 7
        and pc + 1 < len(words)
    ):
        bank = pc & 0x3F0000
        return Insn(pc, 2, "goto", bank | words[pc + 1])

    key = (op1 << 4) | op0

    # Any remaining load into PC from indirect memory is a computed transfer.
    # The common bounded switch idiom is recovered separately by
    # decode_switch_targets(); arbitrary forms must stop linear fall-through.
    if op0 == 9 and reg_a == 7 and op1 == 3:
        return Insn(pc, 1, "indirect_goto")

    # µ'nSP pop can restore a register range including PC.  This is used by
    # the runtime for indirect constructor/handler invocation.  Once PC is in
    # the restored range there is no valid sequential fall-through.
    if key == 0x29 and reg_a + 1 < 8 and reg_a + op_n < 8:
        if reg_a + op_n >= 7:
            return Insn(pc, 1, "indirect_goto")

    if key in BAD_KEYS:
        return Insn(pc, length, "invalid", valid=False)

    # Cross-bank direct control flow.
    if op0 == 15 and op1 == 1 and reg_a == 0 and pc + 1 < len(words):
        return Insn(pc, 2, "call", (imm6 << 16) | words[pc + 1])
    if op0 == 15 and op1 == 2 and reg_a == 7 and pc + 1 < len(words):
        return Insn(pc, 2, "goto", (imm6 << 16) | words[pc + 1])

    if op == 0x9A90:
        return Insn(pc, 1, "retf")
    if op == 0x9A98:
        return Insn(pc, 1, "reti")

    # Constrained encodings that are definitely invalid.
    if key == 0x29 and not (reg_a + 1 < 8 and reg_a + op_n < 8):
        return Insn(pc, 1, "invalid", valid=False)
    if key == 0x2D and not (reg_a + 1 >= op_n and reg_a < op_n + 7):
        return Insn(pc, 1, "invalid", valid=False)
    if op0 in ALU_OPS and op1 == 4 and op_n in (1, 2):
        if op0 in (4, 12, 6, 9) and reg_a != reg_b:
            return Insn(pc, 2, "invalid", valid=False)
    if op0 in ALU_OPS and op1 == 4 and op_n == 3:
        if op0 in (4, 12) or (op0 in (6, 9) and reg_a != reg_b):
            return Insn(pc, 2, "invalid", valid=False)
    if key == 0x4D and not (op_n == 3 and reg_a == reg_b):
        return Insn(pc, 2, "invalid", valid=False)

    return Insn(pc, length, "normal")


def decode_switch_targets(
    words: list[int],
    pc: int,
    code_lo: int = 0x8000,
    code_hi: int = 0x2BC00,
) -> list[int] | None:
    """Recover the common bounded local jump-table idiom.

    Care Bears frequently compiles switches as:

        ... normalize index in rN ...
        cmp rN, #MAX
        jbe in_range
        goto default
    in_range:
        add rN, #TABLE
        load pc, [rN]

    TABLE contains low 16-bit in-bank code addresses.  Only this strongly
    validated shape is recovered; arbitrary indirect PC loads remain unknown.
    """
    if not (0 <= pc < len(words)):
        return None

    op = words[pc]
    op0 = op >> 12
    reg_a = (op >> 9) & 7
    op1 = (op >> 6) & 7
    op_n = (op >> 3) & 7
    reg_b = op & 7

    # load pc, [rN] with no post/pre increment.
    if not (op0 == 9 and reg_a == 7 and op1 == 3 and (op_n & 3) == 0):
        return None
    index_reg = reg_b

    # Immediately preceding two-word instruction must be:
    #   add rN, #TABLE
    add_pc = pc - 2
    if add_pc < 0:
        return None
    add = words[add_pc]
    a0 = add >> 12
    aa = (add >> 9) & 7
    a1 = (add >> 6) & 7
    an = (add >> 3) & 7
    ab = add & 7
    if not (a0 == 0 and aa == index_reg and a1 == 4 and an == 1 and ab == index_reg):
        return None
    table = words[add_pc + 1]

    # Find the nearby upper-bound comparison on the same normalized index.
    bound = None
    for q in range(add_pc - 1, max(-1, add_pc - 10), -1):
        cmpop = words[q]
        c0 = cmpop >> 12
        ca = (cmpop >> 9) & 7
        c1 = (cmpop >> 6) & 7
        cn = (cmpop >> 3) & 7
        cb = cmpop & 7

        # cmp rN, #imm6
        if c0 == 4 and ca == index_reg and c1 == 1:
            bound = cmpop & 0x3F
            break

        # cmp rN, #imm16
        if (
            q + 1 < add_pc
            and c0 == 4 and ca == index_reg and c1 == 4
            and cn == 1 and cb == index_reg
        ):
            bound = words[q + 1]
            break

    if bound is None or bound > 0x100:
        return None
    if table + bound >= len(words):
        return None

    bank = pc & 0x3F0000
    targets = [bank | words[table + i] for i in range(bound + 1)]
    if not all(code_lo <= target < code_hi for target in targets):
        return None

    return targets


def walk(
    words: list[int],
    seeds: list[int],
    max_linear: int = 20000,
    include_instruction_words: bool = False,
) -> dict:
    todo = deque(seeds)
    starts = set(seeds)
    seen: set[int] = set()
    edges: list[tuple[int, int | None, str]] = []
    stops = Counter()

    while todo:
        start = todo.popleft()
        if start in seen or not (0 <= start < len(words)):
            continue
        pc = start

        for _ in range(max_linear):
            if pc in seen:
                break
            if not (0 <= pc < len(words)):
                stops["outside_rom"] += 1
                break

            switch_targets = decode_switch_targets(words, pc)
            if switch_targets is not None:
                seen.add(pc)
                for target in switch_targets:
                    edges.append((pc, target, "switch"))
                    todo.append(target)
                stops["switch"] += 1
                break

            ins = decode_control(words, pc)
            if not ins.valid:
                stops[ins.kind] += 1
                break

            seen.add(pc)

            if ins.kind == "call":
                edges.append((pc, ins.target, "call"))
                if ins.target is not None and 0 <= ins.target < len(words):
                    starts.add(ins.target)
                    todo.append(ins.target)
                pc += ins.words
                continue

            if ins.kind == "goto":
                edges.append((pc, ins.target, "goto"))
                if ins.target is not None and 0 <= ins.target < len(words):
                    todo.append(ins.target)
                break

            if ins.kind == "indirect_goto":
                edges.append((pc, None, "indirect_goto"))
                stops["indirect_goto"] += 1
                break

            if ins.kind.startswith("j"):
                edges.append((pc, ins.target, ins.kind))
                if ins.target is not None and 0 <= ins.target < len(words):
                    todo.append(ins.target)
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

    report = {
        "seed_words": seeds,
        "instruction_starts": len(seen),
        "function_or_call_targets": len(starts),
        "min_word": min(seen) if seen else None,
        "max_word": max(seen) if seen else None,
        "min_byte": min(seen) * 2 if seen else None,
        "max_byte": max(seen) * 2 if seen else None,
        "stops": dict(stops),
        "targets": sorted(starts),
        "edges": [{"from": a, "to": b, "kind": kind} for a, b, kind in edges],
    }
    if include_instruction_words:
        report["instruction_words"] = sorted(seen)
    return report


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("rom", type=Path, help="6 MiB populated or 8 MiB padded logical image")
    ap.add_argument(
        "--seed",
        action="append",
        default=None,
        help="µ'nSP word address; repeatable (defaults: 0x8009 and 0x8056)",
    )
    ap.add_argument(
        "--scan-calls",
        metavar="START:END",
        help="also seed direct-call targets that fall inside this word-address range",
    )
    ap.add_argument("-o", "--output", type=Path)
    args = ap.parse_args()

    data = args.rom.read_bytes()
    words = [
        int.from_bytes(data[i:i + 2], "little")
        for i in range(0, len(data) - 1, 2)
    ]

    seeds = [int(value, 0) for value in (args.seed or ["0x8009", "0x8056"])]

    if args.scan_calls:
        lo_text, hi_text = args.scan_calls.split(":", 1)
        lo, hi = int(lo_text, 0), int(hi_text, 0)
        found = set(seeds)
        for pc in range(max(0, lo), min(hi, len(words) - 1)):
            ins = decode_control(words, pc)
            if (
                ins.kind == "call"
                and ins.target is not None
                and lo <= ins.target < hi
            ):
                found.add(ins.target)
        seeds = sorted(found)

    report = walk(words, seeds)
    encoded = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(encoded, encoding="utf-8")
    else:
        print(encoded, end="")


if __name__ == "__main__":
    main()
