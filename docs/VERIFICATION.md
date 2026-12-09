# Verification against the cartridge

The native reconstruction is only trusted where it has been compared with the
cartridge's own code. Unit tests written against the C++ alone can agree with a
wrong reconstruction (`0x01670C` had both an off-by-one and an unsigned compare,
and its unit test had been written to the wrong values).

## How a function is verified

`reconstruction-cpp/tests/differential/` contains:

- `unsp.hpp/.cpp`: a µ'nSP ISA 1.0 interpreter written for this repository
  (behaviour cross-checked against MAME's GPL core, which is not copied). It
  runs original ROM functions using the game's own calling convention:
  arguments on the stack (first at `[bp+3]` after the prologue), CALL pushes
  PC then SR, result in R1. The stack starts at `0x271F`, as the game sets it
  at ROM `0x00B032`. Unimplemented opcodes stop the run with a fault; writes
  into cartridge space are ignored and counted, as on hardware. Interrupts,
  cycle timing and register side effects are not modelled; the I/O window is
  plain memory, which is also how the native code sees it.
  Every call starts with random R1..R4. Routines that take arguments in
  registers (Ghidra's `in_r1`..`in_r4`) get the same values as the C++'s
  `a[0..3]`; any other routine must not depend on them.
- `unsp_selftest.cpp`: hand-assembled programs with results worked out from
  the instruction set (flags, signed/unsigned jumps, shifts through the shift
  buffer, multiply, stack frames, far CALL, DS-relative reads). Needs no ROM.
- `direct_functions_diff.cpp`: for every function in the direct and
  hardware-leaf batches, 1,500 seeded trials of random RAM (a third
  mostly-zero) and arguments. The original runs in the interpreter, the C++
  runs on the same memory view `NativeHostSession` uses (RAM, then the
  cartridge). All RAM outside the original's own stack frame and the return
  value (for functions Ghidra gives a return type) must agree, and the C++
  must never write cartridge space.

A trial the C++ refuses (its host-safety bounds checks) is skipped, not
compared, as is a trial whose object overlaps the original's stack frame (that
depends on the call site). A function needs at least a third of its trials
compared to count.

## Results

`records/differential-matches.txt` lists every function proven to match. The
`differential_direct_functions` test fails if any of them stops matching. CI
uploads the full per-function report
(`differential-direct-functions.tsv`) with the build evidence.

| batch | functions | match |
|---|---:|---:|
| direct + hardware leaf | 103 | 103 |

Each is called through the same entry point and arguments the router uses.
Every function compares at least 800 of its 1,500 trials; the rest are
refusals (an object pointer outside RAM, a queue index the game's own code
never produces) or objects overlapping the caller's stack frame.

## What the harness found

- `0x01670C`: off by one for every value from 15 up, and an unsigned compare
  where the ROM uses a signed `JG` (0x8000 and above must give 1). Its unit
  test had been written to the wrong values.
- `0x016D2A`: the ROM turns 2 into 1 as well as 3 and 15. See the Ghidra carry
  bug below.
- `0x01233A`: not a field setter. After clearing `p[2]` it jumps through an
  11-entry table at ROM `0xB0C0` for `p[0]` = 15..25 and posts events through
  the dispatch service `0x01C278` (`0x2034`, `0x2003`), calls `0x028411` and
  reads persistent bit `0x21FD & 1`. Ghidra lost the jump table and left a
  placeholder that had been copied into C++. The wrong version is removed from
  the direct batch, so the router stops at it with a report instead of running
  it; it needs a real reconstruction.
- Object functions: 40 functions were written against a detached `object` view
  while the router passes the original arguments, where the object is a RAM
  pointer. In the live runtime they would have written to a 256-word scratch
  array instead of the object (none is reached by the current game paths,
  which is why nothing failed). They now take the pointer from the original
  argument through `direct::call_with_object`, which views the object in RAM
  and refuses a pointer outside RAM.

## Ghidra carry bug

The unSP SLEIGH module used for the Ghidra corpus
(SamuelWAnderson45/ghidra-unSP) sets the subtract/compare carry as
`carry(a, ~b)`, without the `+1` of two's-complement subtraction. That is only
wrong when `a == b`, which is exactly the boundary of the unsigned tests:

- `JAE` (`a >= b`) decompiles as `a > b`
- `JB` (`a < b`) decompiles as `a <= b`
- `JA` and `JBE` happen to come out right.

Any reconstruction translated from the corpus can carry an off-by-one at
equality there. The differential harness catches it wherever it runs. The real
fix is in the processor module (`C_flag = a >= b` for SUB/CMP, and the SBC
form), followed by regenerating the corpus.

Function signatures (return type, stack arguments, register inputs) come from
`analysis/ghidra_main_rom/signatures.tsv`, generated by
`tools/ghidra_signatures.py` from the committed Ghidra corpus.
