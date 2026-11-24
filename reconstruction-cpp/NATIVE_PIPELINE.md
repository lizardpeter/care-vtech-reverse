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
python tools/test_native_source_registry.py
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

### Native audio playback, lifecycle and special-resource sequences

The opt-in `care::audio::retail::State::native_registers` path now
connects the scheduler at 0x0258EA to 0x01C578's physical allocator,
0x00A572's sample start, 0x00A5B6's SPG2xx register configuration,
and the existing source-backed bank and staging-buffer routines.
The legacy external playback callbacks remain available but are not
used in this mode. The native implementation requires a mapped logical
word space, including the channel mask table and original sample banks.

| Original word address | Implemented behavior |
| --- | --- |
| 0x00A572 | Select channel and sample pointer, calculate gain, load 20-word header, configure channel |
| 0x00A5B6 | Write format flags, sample address, envelope and phase registers |
| 0x01C578 | Candidate full allocator: validate descriptor, choose/free/replace slot, resolve sample, start |
| 0x01C442 | Initialize audio hardware and clear physical slots and selected handle |
| 0x01C496 | Stop all physical effects and release selected handle |
| 0x01C68A | Signed 0..127 gain clamp on all matching physical voices |
| 0x025A33 | Advance all four special-resource sequences, including completion, signed states, -2 skip and -1 termination |

The descriptor decoder resolves both 0x4000..0x7FFF and
0xC000..0xFFFE ranges through the original nested tables, with an
explicit segment-8 fixed table for the high range when selected.
0xFFFF is reserved. The gain multiplication in 0x00A7B1 truncates
before shifting, matching the original 16-bit calculation.
The phase expression is a literal translation of Ghidra's packed
integer operations; it still requires hardware trace comparison.
The sequence routine preserves the signed FFF4 state written by
the -2 command rather than guessing that it is a positive delay.
Native replacement propagates the old physical voice ID and clears
the first matching logical sequence. The high-resource cancellation
loop commits earlier cancellations before later priority checks.

Focused regression binaries built and passed with GCC 14.2 C++26
Release and ASan/UBSan for the sample-playback and sequence suites.
The playback suite exercises all 65,536 descriptor values, all 65,536
sample-rate words, 16 channel indices, four format-flag combinations,
cross-bank headers, priority replacement, and callback-free start/stop.
The sequence suite additionally checks original initialization,
multi-match gain updates across all 16 channels, signed countdowns,
sample-chain advancement and termination, replacement invalidation,
shutdown, and invalid host memory or arity.

This is a native logical register model, **not** a PCM synthesizer,
an interrupt timing implementation, or hardware replay. 0x01C578 has
a warning in the original decompilation, so its candidate source is
reported separately and not promoted to completed native-source coverage.
Physical completion is supplied by the modeled hardware status register;
it is not fabricated by the scheduler. Full CMake/CTest remains
unverified until the integrated gate runs successfully.

### Definition-only coverage inventory

`tools/native_source_registry.py` is shared by the source audit and
Ghidra generator. It distinguishes actual function definitions from
calls, declarations, comments and forwarding-only bodies, and explicitly
registers descriptive original-address symbols in the new audio files.
Partial candidates are reserved against duplicate generation, but the
audit records their module separately and leaves them unresolved.
No source count is interpreted as compiled or hardware-verified coverage.

### Executable-first native startup and closed-call compiler

The new `care_native` executable is a diagnostic target linked against
`care_runtime`, not a playable game or an emulator. Build and run with
the verified two-chip image:

```bash
python tools/build_rom.py LOW.bin HIGH.bin build/care.bin
cmake -S reconstruction-cpp -B build/native-cpp26 -DBUILD_TESTING=ON
cmake --build build/native-cpp26 --parallel
build/native-cpp26/care_native --boot-probe build/care.bin
```

On Windows use the executable under the generator's configuration
directory (e.g. `build/native-cpp26/Release/care_native.exe`).
The loader checks image size, not checksum; use the verifying ROM
assembler above. The mapped image is a logical word-space model,
with the first 0x8000 words reserved for near RAM/MMIO. It does not
execute the original CPU reset vector or a hardware-accurate BIOS.
The probe follows the recovered 0x02B9A5 startup body, preserves the
original initialization order and root class 0xBB62 creation arguments,
and reports the first failed/unimplemented native entrypoint and
its parent (including nested 0x0287DE calls). It always returns nonzero
until actual playable startup is implemented. Reaching 0x0240CA is
reported explicitly without running the unresolved unbounded event loop.

Candidate startup table replays 0x0287E3 and 0x0287F0 read the original
DS=2 tables at word 0x2880E and 0x28875. The first uses zero-terminated
(destination,value) pairs; the second uses
(destination,repeat count,word count,payload) records. The implementation
validates complete input before writing, preserves overlapping destination
write order, rejects zero/negative or out-of-range counts, and rejects
writes that change the selected data segment. The near-destination and
flat-MMIO assumptions need original instruction/trace verification.
Both are opt-in via the startup router mode and recorded as partial,
not completed native source coverage.

The new `tools/generate_ghidra_call_cpp.py` compiler emits only complete
scalar caller bodies with known by-value signatures and directly linked
callees. It supports ordered calls, returned words, conditional branches,
local definite assignment, and fixed word RAM reads/writes. An explicit
dedicated binding table and a topological fixed-point pass close generated
call chains without invoking a CPU interpreter or generic success callbacks.
It rejects unknown/recursive callees, incorrect arities, pointer/register
ambiguity, non-dominating assignments and unproven mixed-sign arithmetic.
The generated registry records exact arity and return-value metadata for
certified bodies; the native router enforces it. Legacy generated routines
without certified ABI metadata retain their existing compatibility path.
Forwarding-only wrappers can be promoted only when all callees are linked;
the manifest records each direct edge and original source SHA-256.

Focused verification: the exact committed boot-probe header, startup-table
header, and corresponding test files passed GCC 14 C++26 optimized and
ASan/UBSan tests. The boot test uses a call recorder to check every failed
prefix and the root creation argument words; the startup-table test uses
controlled fixtures, not the retail ROM. The exact committed call compiler
and Python tests passed locally with the relevant scalar expression parser;
a generated three-function synthetic chain passed all 65,536 input words
and bounds-failure checks in optimized and sanitizer builds. Full-corpus
generation, complete linked CMake/CTest, and actual ROM startup remain
separate unverified gates.

### Shared logical RAM startup, heap and bounded event-loop frontier

The executable now expands the original 0x01D785 and 0x02405D startup
chains and reports a nested failing address. The former's two 0xF000
iteration delay loops have no exported RAM effects and are omitted in the
logical register model; this is not peripheral timing equivalence.
The latter initializes the original heap, both event queues (0x1BA4,
0x1A43), registry, scheduler, 100 sixteen-word records and video-control
prefix. Its 0x025C91 call stores 0x11 at 0x220B before calling 0x025C33.
The Ghidra body of 0x025C33 appears to have no effects; do not promote
that function to a verified no-op without the original instruction
evidence. The probe fails there if the address has not been implemented.
The remaining video, BIOS resource, root object and event handler ABI
calls are explicit and not bypassed. This is a source-level predicted
frontier, not a successful boot of a real cartridge image.

New shared-memory candidates in RetailStartupCore.hpp and
RetailRawRegistry.hpp:

| Original entry | Native logical operation |
| --- | --- |
| 0x01750B | Bounded word fill |
| 0x01BD3D | Clear a queue at its actual near pointer |
| 0x023CAD | Clear auxiliary 512-bit identity bitmap |
| 0x020F26 | Reset 100-record five-word registry and iterator |
| 0x00DD30 | Reset 100 sixteen-word records and two buffers |
| 0x01C1FE | Pop seven-word event, wrap read cursor, clear empty headers |
| 0x00AB7D | Controller register initialization and default RAM state |
| 0x023CC1 | Reserve auxiliary identity with original cursor and retry |
| 0x02103D | Sorted 32-bit creation-key lookup |
| 0x02111E | First broadcast or targeted handler slot |
| 0x0211FF | Continue broadcast handler slot iteration |

The moving object heap can now attach to an existing initialized shared
RAM span without copying or clearing it. Native 0x023D5C, 0x023DC4,
0x023E46, 0x023E9B, 0x023E69, 0x023EC3, 0x023EF3, 0x023FBF,
0x023FE6 and 0x024001 route to this shared model in opt-in startup mode.
It validates the next-header chain, reserved handle bit, duplicate IDs
and bitmap consistency before dereferencing an object. A locked object
payload can be exposed as a bounded word span. The existing host heap
allocation policy, especially exact-fit and one-word residual handling,
is still a model, not proven original allocator parity. The distinct
auxiliary identity allocator does not establish the unresolved full
32-bit creation-key ABI at 0x020F58/0x02BA83.

RetailEventStep.hpp implements the bounded prefix of 0x0240CA: resume a
broadcast first, then dequeue the main event, run the three original
idle operations if no handler is found, then dequeue input. On a
handler selection it resolves the actual far-pointer slot and locks the
shared heap object. It returns HandlerReady and the blocked original
handler address, without claiming the indirect function executed.
The caller must not advance again until the selected handler has
actually executed and the object is unlocked. The CLI only attempts
this prefix after startup reports that the event loop has been reached.
The raw registry uses the validated descriptor count rather than the
ambiguous inclusive Ghidra loop bound; scratch flags, targeted argument
placement and indirect-call ABI still require original trace evidence.

Validation on this branch: five focused C++26 test programs passed
GCC 14 optimized (-Wall -Wextra -Werror) and ASan/UBSan builds. The
eleven corresponding source/header/test files were checked against the
committed Git blob hashes. The startup progress and event-step tests
were compiled against a minimal matching delegate ABI declaration
and test adapters, not the full Router. Tests cover 2,500 queue head/count
combinations, all 511 eligible auxiliary identity indices, all 100
registry entries, both startup platform branches, shared-memory heap
relocation, corrupt pointer rejection, targeted and broadcast event
selection, and failure at real original addresses. An additional
retail_native_startup_router_tests CTest target exercises the full
Router, but it and the complete CMake/CTest gate have not been executed
in the local environment. Original ROM boot and rendered menu remain
unverified. No completion credit is granted merely for partial source.

### Independent native main-menu diagnostic and scene-header prefix

The new `care_menu_probe` target is a real native C++26 command-line
executable. It does not depend on the unfinished care_runtime library.
It reads the assembled image, validates all 39 mode IDs and original
spawn descriptors, finds the B4D4 main-menu controller with constructor
0x0186EE and config at 0x2D0C1, and executes the recovered scalar
constructor, cursor initialization, direction-release and navigation
state. Confirmation resolves the original ROM action-list target;
the first choice branches on saved settings bit 0x0100. A multi-target
action is rejected until its original random/selector input is known.
The executable reports the target resource address and spawn constructor
addresses, and stops before mode loading. This is a diagnostic entry at
the main menu, NOT execution of the cartridge boot sequence or graphical
menu. Input is supplied from stdin; sound and display side effects are
not executed. The cursor bounds are conservative until the original
carry-based inclusive limit is traced. The loader checks size and table
contracts rather than a cryptographic image hash.

Build without the other native modules (GCC 14 or newer):

```bash
g++ -std=c++26 -O2 -Ireconstruction-cpp/include \
  reconstruction-cpp/src/app/care_menu_probe.cpp -o care_menu_probe
python tools/build_rom.py LOW.bin HIGH.bin build/care.bin
./care_menu_probe build/care.bin
python tools/test_native_menu_probe.py ./care_menu_probe
```

Or use CMake's target `care_menu_probe` and CTest's
`retail_native_menu_probe_cli` and `retail_menu_native_tests`.
The commands up/down/left/right, confirm, saved, new and quit exercise
the cursor and confirmation branches. The executable explicitly labels
the pending audio ID and stops rather than inventing a destination
scene. Fixture tests are not evidence that the original retail image
has booted.

RetailModeResourcePrefix.hpp reads the literal 44-word resource header
loaded by 0x00C021. It recovers both page attribute/control ORs,
tilemap and attribute-map words, tile dimensions, and the three raw
segment input pairs. The first RAM prefix ends before 0x02B930
division; the full scene loader still needs original arithmetic ABI,
tile/palette transfer and graphics binding. The root constructor prefix
0x024D27 assumes the settings service 0x0294D8 has completed; it writes
the exact recovered object fields and arguments and resolves the mode
record at index zero (not necessarily public mode ID zero). It does
not run the full constructor or create children.

Focused local validation: GCC 14.2 C++26 optimized and ASan/UBSan
executables passed six CLI fixture scenarios, three malformed-data
rejections, all 65,536 settings words, all 65,536 attribute words for
each page (paired complementary attributes), 393,216 direction-mask/
style/selection combinations and original root-prefix field checks.
The locally compiled source hashes match the committed blobs.
The full native runtime executable and original ROM boot are still
unverified. The previous full CI job failed without step logs.

### Native frame export and scene-memory transfer

The native graphics renderer now consumes the same logical word RAM layout
as the startup/event router. RetailFrameBinding.hpp binds PPU state
(0x2810..0x2822, 0x282A, 0x2842), the enabled pages' near tile and packed
attribute maps, the full 256-word palette and 1,024-word sprite RAM.
RetailBoundRenderer.hpp hands those views to the existing frame renderer
without fabricating a missing layer or an initialized scene. The binding
rejects missing RAM, unsupported row-scroll mapping, maps outside ordinary
near RAM and a snapshot with no enabled layer. The renderer continues to
reject unsupported bitmap, compression, HiColor and out-of-bounds graphics.

The new `care_frame_probe` executable loads a verified assembled 6/8 MiB
cartridge image and a separate 64 KiB snapshot of logical addresses
0x0000..0x7FFF (little-endian words). It overlays snapshot bytes on the
reserved low ROM window so RAM-resident tiles use current runtime memory.
It renders a 320x256 logical PPM image (transparent pixels become black),
not a TV crop or a claim of full hardware color/timing equivalence. It
refuses to overwrite an existing file and does not produce an image on a
binding or renderer error.

The independent diagnostics configuration bypasses the unfinished runtime
library and Ghidra code-generation gate:

```bash
cmake -S reconstruction-cpp -B build/diagnostics -DCARE_DIAGNOSTICS_ONLY=ON -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/diagnostics --parallel
ctest --test-dir build/diagnostics --output-on-failure
build/diagnostics/care_menu_probe build/care.bin
build/diagnostics/care_frame_probe build/care.bin snapshot.bin frame.ppm
```

The full-runtime configuration (default) also builds both independent
diagnostics, plus the original startup probe. That startup probe now
accepts `--ram-out snapshot.bin` to export its real near RAM even on a
failed startup prefix. A snapshot before successful scene loading may
not be renderable; the snapshot option does not change the boot result.

RetailSceneTransfer.hpp implements the geometry-only subset of 0x00C021
for both pages, including tile-grid dimensions and the four PPU map
address writes; 0x00C809's camera/scroll prefix; 0x00BF93's sequential
far-to-near copy with offset carry; and a normalized 0x00C982 wrapped
rectangle transfer. The latter requires explicit source/destination
extents and origins rather than guessing the original implicit DMA
registers. The quotient/remainder model for 0x02B93D still needs the
instruction-level carry-boundary comparison. None of these candidates
claims that the full original loader has run. In particular, resolve
0x02BA5D graphics-segment arguments, the original table offsets and
DMA register bindings, and 0x00C809's initial palette source before
claiming the original main-menu frame has been produced.

Local verification: GCC 14.2 C++26 optimized and ASan/UBSan builds
passed 720,896 quotient/remainder inputs, 13,440 wrapped-map rectangle
cases, all 65,536 frame-binding attribute words, and two complete
81,920-pixel synthetic frames (two pages plus transparent overlay and
sprite, then RAM-resident graphics). Five invalid/unsupported snapshots
were rejected without generating an image. The independent CMake 3.31.6
configuration was exercised on a local staged source set with all
five CTest tests passing (-Wall -Wextra -Werror). New source/test blobs
and existing menu probe/test blobs match the repository hashes. The
12 existing renderer headers were staged as a whitespace/comment-
normalized dependency bundle; all normalized contents match the
committed renderer (31,553 normalized characters, FNV-1a64
a203faae67a1faab after the explicit sprite-coordinate narrowing fix).
This is a focused build, not a complete repository checkout or the full
native library gate. Retail image and original scene snapshot validation
remain outstanding; the ROM is intentionally not committed.

### Verified retail ROM: first native graphical menu session

The two source chips were recovered from the connected Care folder. Both
match the recorded CRC32 and SHA-1 values in tools/build_rom.py. The
assembled 8 MiB image SHA-256 is
e310ba8ad439da6bb07d5edfea9248b9d305bd27df2dd54ce9884c2c9c27323e.
The cartridge is not committed or distributed in the repository.

RetailBackgroundLoad.hpp decodes the 44-word scene header at the pointer
selected by 0xADA7 and the 256-word palette at resource+0x2C. All 39
verified mode resources use zero-origin single rectangles or empty pages.
Relative low/high offsets at header words 0x24..0x27 resolve the two
tilemaps; the rectangle count and inclusive pixel bounds precede the
tile words. The page dimensions determine source stride, and the initial
512x256 map window is copied into the original near-RAM destinations.
Graphics segment pairs at words 6..11 are low/high and divided by 64
to obtain PPU segment units. This is a direct initial scene model of
0x00C021/0x00C809, not a completed translation of those routines.
All 39 background exports completed against the actual ROM.

RetailMenuSprites.hpp resolves the graphic group using 0xADF5
(0x00F062), the sequence and frame offsets (0x00EF45), and the
11-word frame header and four-word sprite entries (0x00DE9C).
The main-menu BB92 constructor 0x026AD5 reads its serialized arguments
AFTER the descriptor/0x4643 marker, so the following record contains
the coordinates and animation ID for the current constructor, including
the final terminator record. Group 0x46 provides the original title,
labels, decorative sprites, bears and selection hearts (animation 0x42).
The native model copies frame zero into sprite RAM with the original
camera center (0xA0,0x81) and uses the exact RGB555 conversion from
0x01FEFD for the selected and deselected label palette words. No
replacement artwork is involved. The same model works for public modes
0x1D, 0x0F, 0x10, 0x1A, 0x20, giving eleven rendered selection states.
Continuous animation, sprite priority/insertion parity, original object
allocator and original timer/controller/audio dispatch remain unverified.

The portable frame exporter accepts an optional selection argument.
The Linux X11 care_menu_window is an interactive direct-menu diagnostic:
it displays the 320x240 visible crop at 2x size and uses the native menu
state functions on arrow key presses. Enter on the main menu enters
the original destination mode. Backspace returns, S toggles the
diagnostic saved-progress bit, Escape exits. Entry into submenus
starts at selection zero; confirmation beyond those submenus is
deliberately not implemented. This is NOT an original boot, full
gameplay, persistent-save implementation or Windows executable test.

```bash
python tools/build_rom.py LOW.bin HIGH.bin build/care.bin
cmake -S reconstruction-cpp -B build/diagnostics -DCARE_DIAGNOSTICS_ONLY=ON -DBUILD_TESTING=ON -DCARE_RETAIL_ROM="$(pwd)/build/care.bin" -DCMAKE_BUILD_TYPE=Release
cmake --build build/diagnostics --parallel
ctest --test-dir build/diagnostics --output-on-failure
build/diagnostics/care_scene_probe build/care.bin 1d main-menu.ppm 0
build/diagnostics/care_menu_window build/care.bin
```

The X11 target is optional (CARE_X11_MENU_WINDOW) and requires X11
development libraries. No full runtime library or CPU interpreter
is required by the diagnostic targets. The real-ROM CTest is optional
and checksum-gates the local image before testing; it checks the four
main-menu routes, all 39 background exports, and all eleven composited
menu frame SHA-256 baselines. Release and ASan/UBSan scene-probe runs
passed on the verified image. These baselines are for the reconstructed
renderer, not an independent hardware screenshot comparison.
The locally staged diagnostics-only CMake build (including the X11 target)
passed all six CTest suites, including the optional verified-ROM gate.
The locally built X11 executable was driven through its actual key
event path under Xvfb. Nine captured window frames were byte-identical
in RGB to the corresponding 2x nearest-neighbor visible crop of the
native exported frames, covering all four main-menu destinations,
selection movement and return. Full original startup remains unverified.
The retail initialization tables contain 51 pairs and four repeat-block
records totaling 1,792 words. ROM at 0x025C33 contains actual instructions
and must not be promoted to a no-op based on Ghidra's empty body.

### Extended retail menu session, selector visuals and activity entry

RetailMenuFlow.hpp now connects the original mode-specific confirm/back
paths for new/continue, both difficulty screens, one/two-player screens,
music settings, Learning Zone action lists and the five-bear B448
selector. Settings are in-memory only; the IOC5 capability and
random/variant selector are explicit host inputs, not original hardware
state. The ordinary X11 window supplies a deterministic variant selector
zero. B99C's new-game confirm sets 0x0100 and enters mode 0x05; the
original save service has not yet been linked.

RetailAnimation.hpp resolves the original animation header fields used
by 0x00F330, including duration, signed-word displacement, audio/event
metadata and next-frame index. It can advance loop frames in scheduler
units without running original CPU instructions. The live window's P
key explicitly enables an animation preview at a host 17 ms tick:
this is not the original event scheduler or verified frame timing.
The original BB92 handler excludes certain types from autoplay; the
preview deliberately advances valid loops regardless of those gates.
Sound and event metadata are exposed but not dispatched.

Original LOW instruction evidence now resolves the selector visuals:
the 0x260CB switch at 0xB697 identifies the five bear slots, and
0x262D0's two switch tables at 0xB6B3 and 0xB6B8 identify the
selected/deselected animations with and without completion bits.
The Learning Zone title update follows 0x18D19/28/37/3F and BB92
kind-six event 0x2034, selecting animation 2, 0x3B, 0x4F or 8/10
(platform variant). The default host path uses 8. These are cartridge
sprites, not new overlays. Full original event timing, prompts and
individual icon animation start/stop remain unresolved.

RetailCameraScene.hpp reconstructs the initial camera map alignment
and scroll subset of 0x014568 and 0x00C809, and Color Champion
controller 0x017DF8's scalar initialization prior to child creation.
The five serialized B3A8 objects resolve group 0x34 through the same
animation/frame path. The new-game BC1B sprite uses group 0x49, and
the Adventure BBAA sprites use group 0x13. The new MenuSession enters
all 28 modes in the range 0x05..0x20: nine B4D4 menus, the Adventure
selector, new-game transition, Color Champion constructor prefix,
and sixteen activity backgrounds. It does not claim these backgrounds
are playable. The post-activity menu can be displayed but its
replay/selector confirm choice ordering remains unresolved. The
window labels activity backgrounds and Color Champion's prefix.
No full original startup, gameplay round, dynamic save, or Windows
execution is claimed.

Local GCC 14.2 C++26 optimized and ASan/UBSan checks on the verified
retail ROM passed all 28 direct entries, the connected menu routes,
all 160 bear-selection/completion states (including 120 animation
units each), twelve sprite scenes at 120 ticks each, and all 65,536
settings words for the Color Champion prefix. The previously verified
zero-camera menu frame-memory baselines still match. Live X11 events
under Xvfb reached all five bear selections, four Learning Zone
titles, and the Color Champion initial scene. The staged diagnostics
CMake configuration passed 7/7 CTest tests, including the original
real-ROM frame digest gate. The full runtime library and original
boot are still unverified.

The existing diagnostics build commands remain valid. Use arrow
keys and Enter; Backspace follows menu config or returns from the
activity diagnostic. C toggles the player-count capability, S the
in-memory Continue bit, P the animation preview. No ROM is committed.

### Color Champion: native interactive round-step diagnostic

The verified retail mode 0x13 now exposes its actual 12-cell color
board, target-word sprite and round-meter sprite. RetailColorChampion.hpp
recovers the 0x18271 palette switch (six original RGB555 triplets),
0x27453 target palette (yellow uses 0x7FE6), 0x181DE/0x1821B
nonrepeating target and balanced board assignment, 0x14FE7 grid
reservation/wrap, 0x1541F correct-color scoring prefix, and 0x18469
feedback thresholds. The 0x153B7 Ghidra output omits the correct-color
scoring branch; the original instruction branch and switch table
0xB96B were examined instead. The raw 0x17F5A timer branch reveals
the second page with sixteen nine-pixel vertical scroll steps.

RetailRandomPermutation.hpp transcribes the 0x271C0 LFSR step,
0x27370 initialization, 0x2720A traversal, and bounded 0x272F6
unique-index selection. The hardware seed is an explicit host input
and the iterator is deliberately limited to one count-sized batch:
the restart-after-exhaustion behavior is not claimed. Exhaustive
permutation invariants do not constitute a retail CPU trace comparison.

RetailColorSession.hpp connects these pieces to original sprite groups
0x34 (characters), 0x35 (BE15 target), and 0x36 (BC2F round meter).
Easy has six rounds and three cells per each of four colors; Difficult
has ten rounds and two cells per each of six colors. The host harness
provides reveal and settle events, and uses grid destinations directly,
rather than pretending the original B9D8/ballistic movement/audio/NPC
scheduler is complete. The original result category resolves a feedback
mode ID, but does not yet dispatch the feedback scene. Scores are
in-memory. No original CPU instructions execute.

In care_menu_window, navigate Learning Zone -> difficulty ->
Color Champion. Enter begins the round-step diagnostic, arrow keys
move player one, IJKL move player two when enabled, Enter settles
the round and another Enter advances it, G restarts, Backspace
returns. The sixteen reveal events use the explicit host preview
clock. Other characters are not autonomous yet. This is an interactive
gameplay diagnostic, not a retail-equivalent complete minigame.

The locally staged diagnostics-only CMake build passed 8/8 CTest
suites with the verified ROM, including the new retail_color_champion
test. Focused optimized and ASan/UBSan runs before the final palette
correction passed 327,680 seeded permutations, 262,144 generated
rounds, every grid origin/direction, collision reservation, feedback
thresholds, and 32 rendered rounds covering both difficulty and
player-count settings. The final yellow palette correction was
retested against all six original target palette pairs and the
complete eight-suite CTest gate. A live X11 key-event test reached
the actual Color Champion scene from the main menu, moved to a
matching tile, awarded a point, and generated the next board.
The prior menu/scene digest and selector tests still pass.
The full original runtime, Windows build, audio/timer integration and
independent retail-equivalence validation remain outstanding.

### Color Champion automatic timeline and shared feedback previews

RetailColorRules.hpp and RetailColorState.hpp separate the existing
round logic from graphics. RetailColorTimeline.hpp adds a host-driven
event sequence using delay literals verified in the original LOW ROM:
0x183CC (140), 0x18389/90 (5000 + remainder 3500), 0x180B4 (3000),
0x180EA (4200), 0x180D8 (5400), 0x1815F (2700), 0x18172 (5800),
and 0x152F3/9 (1300 + remainder 600). Delay conversion follows
0x026D55's shift-right-two and clamp. Movement is locked independently
of the later judgement and next-round boundaries. NPC policy follows
0x1530E's stop-on-match, randomized four-direction enumeration,
reverse exclusion and reservation checks. The original ballistic
motion, NPC event handles, music output, board retraction, and
exact hardware tick period are not implemented by this controller.

RetailFeedbackRecords.hpp decodes both serialized sections of modes
0x21, 0x22, 0x23 and 0x26: 17, 14, 15 and 13 records respectively.
All 59 original BC6B records resolve the group 0x4B frame-zero
entries (constructor call at 0x29729). The proposed feedback
renderer previews all serialized objects; conditional 4443
visibility and B99C prompt/event timing are not established.
Post-activity choice zero returns to the activity selector and
choice one replays the known last activity, following the
0x18B21..0x18B39 branch. The window now defaults to the timed
diagnostic (M at the idle activity selects manual), and the
provisional host scheduler unit is 4 ms, independent of key presses.
The target is blank during reveal and the silent music-wait period.

Verification in this turn: both original chip SHA-1/CRC32 values
were independently checked against the local Drive copies.
GCC 14.2 -std=c++26 -O2 -DNDEBUG -Wall -Wextra -Werror and
ASan/UBSan builds passed both new standalone test programs.
The timeline API test used a test double for 1,024 sessions and
8,192 rounds, checked the ten literal words in LOW, and validated
all 59 feedback records and their frame-zero sprite counts.
The separate actual ColorRoundState/RandomPermutation integration
test executed 1,024 sessions, 8,192 rounds, and 61,315 observed NPC
movement changes without occupancy or score mismatches. It checks
the movement lock and one-time settlement. All six tested headers
and two test sources were checked by Git blob hashes against the
repository; these are focused standalone builds, not a full checkout.
The updated graphical MenuSession/X11 integration and new optional
retail_timed_scene CTest have been committed but not yet compiled
or run in this turn. The repository cannot be cloned from this
working container; the connector was used for source changes.
Do not claim the complete CTest gate or live feedback rendering
has passed until the integrated build is executed.

### Verified automatic graphical Color Champion, jumping and native PCM

The diagnostics checkout at 541f4b5 was materialized from the repository
and built locally against the verified cartridge. The previously untested
integrated graphical session passed all 11 existing CTest tests. The new
source adds a twelfth real-ROM test, and all 12 passed after rebuilding.

RetailColorJump.hpp transcribes the discrete ballistic initializer and
step arithmetic (0x28362/0x28411/0x28373). The timed session advances
original group 0x34 jump animations and renders intermediate positions,
blocks repeated input while airborne, and preserves grid reservations.
The original gravity word RAM[2307] initialization is still unresolved:
gravity 2 and a four-unit host motion period are provisional. Edge
wrap positioning and exact sprite event cadence remain unverified.

RetailPcm.hpp follows the original sequence/voice pointer table,
program ranges at 0x80BEB, key zones at 0x80BFA and sample/alias records
at 0x80C19. All 27 tracks (7,979 notes), all 298 voice objects
(3,151,280 decoded samples), and all 397 grouped effect lists (1,601
entries) resolve from the original cartridge. The native mixer handles
PCM8, IMA ADPCM, PCM16 loops, note scheduling, pitch, pan and pause/resume.
Its envelope, ADPCM initial predictor and physical voice allocation are
provisional; no audio waveform equivalence to the original hardware is
claimed. HostSdlAudio only transports already-decoded 48 kHz stereo PCM
through optional dynamically loaded SDL2 on Linux. No external codec
or original CPU instruction execution is involved.

RetailColorAudio.hpp selects the seven original gameplay tracks from
the table at BD4C, plays the original target-color prompts, pauses music
for the recovered 900 ms interval, resumes it and issues board reveal,
cutoff and blocked-movement effects. Host timing and the correspondence
of all cues to original dispatch events still need hardware comparison.

Validation: GCC 14.2 C++26 diagnostics build, 12/12 CTest passed,
focused ASan/UBSan PCM and timed-scene suites passed; 96 jump
trajectories, intermediate rendered pixel changes, and actual ROM cue
transitions checked. The integrated session completes 32 rounds across
all four difficulty/player-count settings, including feedback/replay.
The X11 keyboard smoke test completed six Easy rounds and replayed
the activity after an original feedback-art preview; the final run
recorded 10 music starts and 25 effect dispatches with SDL dummy audio.
This is a real X11 event-loop test using an accelerated diagnostic
clock, not an audible speaker test or a retail timing comparison.

Run the live test with Xvfb, python-xlib and SDL2 available:

    python tools/test_native_timed_window.py build/care_menu_window retail.rom

All eleven changed build/test source blobs match the locally tested
files by Git object hash. The full original startup/runtime build,
Windows frontend and independent retail-hardware trace are not verified.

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

Near-term high-value targets are original ABI and MMIO trace validation of
the newly connected sample path, music resource and sequencer decoding,
actual PCM output, and end-to-end menu/activity execution.
