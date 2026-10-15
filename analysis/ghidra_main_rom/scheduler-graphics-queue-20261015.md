# Care Bears V.Smile — scheduler, graphics, event queue, extended ABI batch (2026-10-15)

## Evidence
All five original µ'nSP word addresses were inspected directly in the verified
LOW-ROM Ghidra C-like corpus at
`analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz`
(archive SHA-256 `13b8266ef5196cef52b84ae7bb866ed7c1c7dd683107e936e7a9f9f946661cb8`).
This is derived decompiler output, **not** retail source code.

## New compiled native original-address bodies

| Entry | Original operations represented | Contract |
| --- | --- | --- |
| `0x00A710` | Initialize seventeen video descriptors, including sparse secondary fields; set SPG2xx hardware register startup values and mode-specific flags | 1 argument |
| `0x026E69` | Insert timed work in original 50-slot audio scheduler and scan for next free slot, preserving wrap and IRQ bit transition | 4 arguments |
| `0x00CFD5` | Signed 16-bit rectangle intersection with inclusive boundary, using all eight original arguments | **8 arguments** |
| `0x01A642` | Append five words and a sentinel into the command stream, advance the overlapping record pointer by five words | **5 arguments** |
| `0x01C137` | Copy an original seven-word frame into the event queue, update ring occupancy and tail, and transition IRQ bit | 2 pointer arguments |

These are implemented in `RetailExtendedBatch.cpp`, linked into
`care_runtime`, and routed before external fallbacks in `RetailNativeRouter`.
The new table preserves exact original addresses and checks exact invocation arity
rather than silently dropping the fifth through eighth arguments.

## Local verification

The standalone module and test source were compiled in this session using
GCC 14.2 / C++26 with `-Wall -Wextra -Werror -pedantic`.
Both the `-O2` release binary and the
`-fsanitize=address,undefined -fno-omit-frame-pointer` binary **passed**
the focused regression suite.

The tests exercise all five entries, graphics-descriptor initialization,
scheduler insertion/wrap/occupied-slot skipping, positive/negative and
edge-touching rectangle intersection, command-stream sentinel and stride,
event FIFO full/wrap behavior, invalid pointers, and bounds failures.

A CTest entry and integrated native-router regression source are also committed.
**The complete repository CMake build, all CTest suites and physical cartridge
equivalence are not yet verified.**

## Limitations and next frontiers

- `0x01C137` has an indirect call to `0x02BB0B`, whose Ghidra output delegates
  to `0x02B93D` and receives a remainder in an implicit machine register.
  We model the 50-entry ring wrap as `(tail+1)%50`. Hardware-level proof of
  the original division/remainder register contract remains necessary.
- `0x01A642` uses a RAM-word-pointer interpretation for
  `DAT_000018`; exact segmented pointer semantics require a full system-ROM
  memory mapping. Invalid host pointer ranges fail explicitly.
- Even when an original body is implemented, its input argument register/stack
  convention and timing are not assumed completely proven.
- `0x01C578` (audio allocator), complete SPG2xx raster timing, full cartridge
  lifecycle, and retail behavior validation remain outstanding. These five
  functions must not be counted as complete game subsystems.

Addresses here were checked for absence from the previously linked direct,
hardware leaf, mass, bulk, and evidence modules. This adds five unique
original-address native routing entries, **not** five newly decompiled
functions.
