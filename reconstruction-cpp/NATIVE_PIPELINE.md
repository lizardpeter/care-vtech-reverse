# Accelerated native C++26 reconstruction pipeline

This is the single entrypoint for compiling the **entire** native library,
attesting successfully compiled Ghidra-generated functions, auditing the
remaining original addresses, scheduling larger source-backed work batches,
and running **all** CTest regressions. No per-function manual test harness
can substitute for this gate.

## Run in a full local checkout

```bash
python tools/test_native_batch_planner.py
python tools/test_native_pipeline.py
python tools/run_native_pipeline.py --configuration Release --parallel 8
```

Required: Python 3.12 or newer, CMake >=3.31, a practical C++26 compiler
(e.g. GCC 14), and preferably Ninja. The original 1,264-function
`analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz` must be present.
The command is cross-platform except `--sanitizers` requires a compiler
that supports ASan/UBSan.

For a separate sanitizer build (use a **different** binary directory):

```bash
python tools/run_native_pipeline.py --configuration Debug --sanitizers \
  --build-dir build/care-sanitizers --reports build/care-sanitizer-report
```

Each command writes `build-gate.json` and a full log per phase:
configure, build, audit, batch-plan, and ctest. After successful compilation
and before the audit, it also writes `generated-compiled.json`, an attestation
containing the exact source SHA-256, manifest SHA-256, and original addresses
of generated functions present in the compiled translation unit. This is
passed to the native coverage audit, so generated functions already compiled
in the library are not scheduled again as unresolved work. Any failed phase terminates with a
nonzero exit code. A successful run is full source/build/CTest evidence,
**not** proof of original cartridge gameplay equivalence. The summary
separately records `complete_build_passed`, `all_ctest_passed`,
`retail_equivalence_verified` (always false without a hardware replay),
and the number of compiler-admitted generated simple functions.

## Second-pass C++26 Ghidra translation

`tools/generate_ghidra_simple_cpp.py` now invokes
`tools/generate_ghidra_scalar_cpp.py` after its original strict pass
rejects a function. This adds source-proven support for braced nested
conditionals, simple local scalar definitions and assignments, boolean
and signed 16-bit function arguments, direct 16-bit logical-memory
writes, and fully parenthesized original C operator precedence.
Every emitted function retains the original Ghidra function SHA-256.

The second pass rejects unresolved pointer arguments, implicit registers,
general loops (except the proven idiom below), other original-function calls,
decompiler warnings, unbounded shift
amounts, uninitialized scalar locals, and signedness-ambiguous RAM
comparisons. A rejected original address is **not** counted as rebuilt.

`tools/test_ghidra_scalar_compiler.py` extracts the original
`0x00DCF2`, `0x014C09`, and `0x025CB9` pseudocode from the committed
corpus, regenerates them, and compiles/runs release and sanitizer C++26
regressions. Those three addresses already have other native implementations
and are examples validating **translator behavior**, not three new
original-address coverage entries. New original addresses admitted by the
generator appear in its manifest and only count as compiled after the
full CMake gate and compilation attestation succeed.

### Bounded indexed word-store loops

The scalar fallback also accepts a narrowly matched, constant-stride Ghidra
do/while induction idiom with explicit carry testing. It proves the
16-bit increment cannot wrap and every indexed destination is within
the logical word space, then preserves the original store order. No
arbitrary pointer ABI, arbitrary loops, or hardware timing is inferred.

The committed original `0x028758` is a positive regression: 257 iterations
with indices `0..0x400`, four stores per iteration, for 1,028 words in
`0x2C00..0x3003` inclusive. The four stores are in their original
0, 3, 2, 1 offset order. The final four words must not be silently
truncated to a conventional 1,024-word bank. This is a flat logical
memory reconstruction, not validation of SPG2xx MMIO side effects.
The generator records the full original source hash and exact word
footprint, and rejects insufficient memory before any store. Tests also
reject altered carry tests, wrapping increments or addresses, oversized
values, and unmodeled indices. Compiler admission and native coverage
are still contingent on the integrated gate.

A separate original-source audit of the existing `0x026D55` scheduler
corrects its RAM counter at `0x200E`: it starts at zero, increments only
after a nonmatching slot, and retains the break index. The head at
`0x1F12` advances before each slot test. Tests exercise all 2,500
combinations of the 50 possible heads and 50 possible break counts.

### Native original-function call chains

Eight original entrypoints in `RetailEvidenceBatch.cpp` now call real
linked C++ bodies rather than unresolved callbacks. The original Ghidra
corpus is the source of each call sequence and scalar branch.

| Original word address | Recovered behavior | Native callees |
| --- | --- | --- |
| 0x01C8E0 | Selected handle status; inactive state cleanup | 0x00A655 |
| 0x01C91C | Selected handle level write, signed clamp 0..127 | 0x01C904, 0x00A7C2 |
| 0x01C93E | Selected handle level read or 0xFFFF | 0x00ACB3 |
| 0x01C954 | Release current handle and clear globals | 0x00A3E4 |
| 0x01C968 | Selected handle conditional channel-mask operation | 0x00A3A7 |
| 0x01C97B | Selected handle conditional hardware control | 0x00A3CD |
| 0x01C997 | Global level clamp 1..127, preserve upper register bits | 0x01C904 |
| 0x02B8AB | Ordered logical SPG2xx initialization | 0x02B88B |

The first six selected-handle routines preserve word equality and the
0xFFFF inactive sentinel. Callee failures propagate; no simulated-success
external callback is used. The new entries have exact arities in the
evidence table, and the native router enforces those arities. Some original
call sites show extra arguments despite Ghidra's void parameter list (e.g.
0x01C954); these are not used to infer an undocumented register ABI.
The legacy delegate path and actual hardware/MMIO timing still require
reconciliation and replay evidence. No claim of audio-output equivalence.

Focused GCC 14 C++26 release and ASan/UBSan checks of the eight bodies
and their relevant callees passed, including all 65,536 input words
for each of the two clamp paths. The repository contains the expanded
evidence-batch and router regression tests; the entire repository
CMake/CTest gate was not run locally.

### Segmented resource and event runtime reconstruction

Six additional original-address native entries are implemented:

| Entry | Source-backed operation |
| --- | --- |
| 0x01A60E | Select explicit segment and return word at offset |
| 0x01A618 | Far-to-near copy with inclusive terminal index |
| 0x01A68C | Validate 14 descriptor words in segment 0x3F |
| 0x025D29 | Far-to-near copy with inclusive terminal index |
| 0x025D3B | Near-to-far copy with inclusive terminal index |
| 0x01C278 | Post all seven explicit words to the main event ring |

Five previously linked functions (0x0174C7, 0x00A7CC, 0x02697D,
0x0269DF, 0x01C4A5) formerly ignored source segment operands or the
high words in indirect pointer pairs. They now use the established
22-bit logical word-space model: segment low six bits, 16-bit offset.
The fixed audio table in 0x01C4A5 explicitly selects segment 8.
0x00A7CC uses the saved segment at 0x2256 and source offset at 0x2257.
The raw address-specific copy APIs interpret the original carry-tested
last index as inclusive; the platform copy helper APIs retain their
normalized word-count contract. Unmapped memory and unresolved adjacent
pair access at offset 0xFFFF fail rather than falling back to bank zero.
The 0x026A70 near-table reads still use the existing segment-zero
convention, and original hardware/DS carry and MMIO side effects need
trace verification; this is not a physical memory-bus implementation.

The main event post shares 0x01C137's linked enqueue logic, preserving
the original outer interrupt-bit changes even when the 50-slot ring is
full. The new address router can also return original result words,
including a 32-bit value, via `invoke_value`. Its initial 14-entry
signature allowlist is deliberately strict; completion of void functions
or external bool-only callbacks cannot masquerade as original return
values. The legacy delegate manifest contains four one-argument
0x01C278 call sites and a one-argument 0x025D3B site. Those lack the
necessary register/stack ABI evidence and are not silently zero-padded.

Validation: the checked-in resource-decoder and extended-batch test files
and implementation files were copied locally with matching Git blob hashes.
Both suites passed GCC 14.2 C++26 release builds and ASan/UBSan builds.
Tests include nonzero banks, cross-bank copies, all fourteen descriptor
mismatch positions, aliasing, the 22-bit boundary, and a complete 50-slot
event-ring fill/wrap/full test. The expanded native-router tests are
checked in but the full integrated CMake/CTest gate and original hardware
replay have not been run.

## Batch scheduling

A native coverage audit is generated first by
`tools/audit_ghidra_native_coverage.py`. The new
`tools/plan_native_batches.py` then parses each original Ghidra function,
builds a direct-call graph, and writes deterministic `batch-001.json`,
`batch-002.json`, etc. By default, the planner selects the first 240
unresolved original-function candidates in **five groups of 48**.

Each candidate includes its original ROM word address, pseudocode SHA-256,
source size, decompiler warning status, callers, unresolved callees, and
a priority estimate. Calls to already-native routines decrease remaining
dependencies. Low-dependency routines are queued first, followed by
high-impact shared dependencies.

`ready_to_translate` only means all **observed direct calls** already
have native-source records and there is no Ghidra warning. It does **not**
mean that complex RAM dereferences, registers, loops, or the ABI are proven.
Review the original function and register/segment layout before translating.

The planner does **not** create speculative C++ implementations, count
forwarding-only delegates as native bodies, or mark candidate work as linked.
Compiling and validating the generated C++ remains a separate gate.


### Migration of original functions out of generated code

The `retail_bulk_generated_tests` regression now inspects its actual
generated-address table. Tests for original addresses moved into dedicated
native C++ modules belong with those modules; e.g. `0x01A3C6` is tested
through `RetailLinkedPrimitives`, not a generator header that excludes it.
This removes a compile-time test dependency on a source file that no longer
declares the symbol.

## CI and infrastructure caveat

`.github/workflows/reconstruction-cpp.yml` triggers this gate on pushes to
`main`, relevant pull requests, and manually. It installs GCC 14 / Ninja /
CMake 3.31+ and uploads all logs and reports.

Previously, hosted Actions jobs in this private repository failed
**before a runner was allocated**. If that remains the case, a queued or
failed GitHub Actions job is **not** evidence that the source compiled.
Run the command on any local checkout with GCC 14/CMake 3.31 to get a real
result. Do not mark the complete build verified until an actual run finishes.

## Next implementation frontiers

Use each candidate packet as a **work queue**, not a completion metric.
Parallel workstreams can claim disjoint packets for generic runtime helpers,
SPG2xx graphics, original sound playback, and activity object handlers.
Merge only after the same full native gate passes, or clearly identify any
upstream infrastructure blocker and retain partial verification status.

Near-term high-value integration targets remain full source-bank/segment
translation for `0x01C578`, physical audio start via `0x00A572` and
`0x00A5B6`, and end-to-end menu/activity execution.
