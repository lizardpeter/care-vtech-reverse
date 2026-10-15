# VTech Care Bears — 17-function native linkage batch (2026-10-15)

All original word addresses below are present in the **actual** 1,264-function
LOW-ROM Ghidra export: `analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz`,
SHA-256 `13b8266ef5196cef52b84ae7bb866ed7c1c7dd683107e936e7a9f9f946661cb8`.
The input LOW chip SHA-1 is `a27f105fe32c3bfeb0ac4d745faafe1a12859045`.

## Distinct new original-address native router entrypoints

| Word address | Modeled native C++ effect |
| --- | --- |
| `00A3A7` | SPG2xx register mask, channel data fill and activation flag |
| `00C007` | Root startup-state reset and recovered code-pointer constant |
| `014543` | Selector-dependent two-word table lookup and output |
| `0174C7` | Original forward word copy, including overlapping source/destination |
| `0174FE` | 1,024-word palette/data bank copy |
| `01C1A6` | Seven-word indexed event-frame extraction |
| `01C6D1` | Four-channel physical voice sample-metadata lookup |
| `0212AC` | Five-word object registry selected-slot lookup |
| `0232BD` | Object field bit/flag write at indexed offset |
| `023D42` | Display/resource linked descriptor-table reset |
| `023E46` | Linked resource lookup and high-bit claimed marker |
| `023E9B` | Read-only marked-resource lookup |
| `023F69` | Linked-list signed flag walk |
| `023F88` | Locate first two available linked-list slots |
| `0255F4` | Initialize paired six-slot activity state, return original word pointer |
| `026A70` | Adjacent indexed source-word pair into caller destinations |
| `02B24A` | Return first instance word |

These are **17 previously absent original-address entries in the main native
router**, rather than 17 new fully independently reverse-engineered game
subsystems. A few operations had already been modeled in the parallel
high-level activity libraries, but were not directly invocable via their
original addresses. Addresses have been checked against the existing
direct, hardware leaf, mass, linked-primitive, and delegation tables.

## Integration and regression tests

- `reconstruction-cpp/src/runtime/RetailEvidenceBatch.cpp` contains the
  original-address dispatch table and bounded C++26 implementations.
- `RetailNativeRouter` searches this table after the existing native tables
  and before its external fallback; it rejects mismatched argument counts,
  so unknown parameter layouts do not silently write memory.
- `retail_evidence_batch_tests` exercises actual memory transformations,
  pointer/list traversal, loop/cycle failure, overlapping copy order,
  invalid inputs, buffer bounds and exact return values.
- `retail_native_router_tests` exercises integrated original-address
  invocation without sending these functions to the external provider.

A local standalone GCC 14.2 C++26 release build and an ASan/UBSan build of
this batch each **passed**. The complete repository's integrated CMake/CTest
build has **not** been run in this environment, so the commits are not
reported as integrated-build verified.

## Scope and limitations

The original µ'nSP program uses word-addressed 16-bit pointers and implicit
register/stack ABIs; this batch models pointers with bounded RAM spans or
an explicit current-object span. The router's `arity` represents this
native invocation contract, **not proof of the exact retail register ABI**.
Hardware register writes retain their resulting values but not cycle timing.
Invalid pointer ranges and cyclic linked structures fail explicitly rather
than emulating undefined cartridge behavior.

The 1,264 decompiled functions are the currently recognized LOW-chip set,
not an exhaustive proof that no other executable functions exist.
A Ghidra function, a bounded native translation, a linked router entry,
and verified retail behavioral equivalence are separate milestones.
Full gameplay is not yet recompiled or proven equivalent.
