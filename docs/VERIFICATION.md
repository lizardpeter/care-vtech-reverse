# Verification against the cartridge

The native reconstruction is only trusted where it has been compared with the
cartridge's own code. Unit tests written against the C++ alone can agree with a
wrong reconstruction (`0x01670C` had both an off-by-one and an unsigned compare,
and its unit test had been written to the wrong values).

## How a function is verified

`tests/differential/` contains:

- `unsp.hpp/.cpp`: a µ'nSP ISA 1.0 interpreter written for this repository
  (behaviour cross-checked against MAME's GPL core, which is not copied). It
  runs original ROM functions using the game's own calling convention:
  arguments on the stack (first at `[bp+3]` after the prologue), CALL pushes
  PC then SR, result in R1. The stack starts at `0x271F`, as the game sets it
  at ROM `0x00B032`. Unimplemented opcodes stop the run with a fault; writes
  into cartridge space are ignored and counted, as on hardware. Interrupts,
  cycle timing and register side effects are not modelled; the I/O window is
  plain memory, which is also how the native code sees it.
  The SPG24x data-segment register at `0x3D2F` is modelled: writing it
  loads DS, reading it returns DS; each call starts with the caller's DS
  equal to the value stored there (the runtime keeps DS in that word).
  Every call starts with random R1..R4. Routines that take arguments in
  registers (Ghidra's `in_r1`..`in_r4`) get the same values as the C++'s
  `a[0..3]`; any other routine must not depend on them.
- `unsp_selftest.cpp`: hand-assembled programs with results worked out from
  the instruction set (flags, signed/unsigned jumps, shifts through the shift
  buffer, multiply, stack frames, far CALL, DS-relative reads). Needs no ROM.
- `direct_functions_diff.cpp`: every function in the direct, hardware-leaf,
  mass, linked, evidence, extended and resource batches, and the 17 audio
  routines the router sends through the effect scheduler, 1,500 seeded trials of random RAM (a
  third mostly-zero), arguments and registers. The original runs twice in
  the interpreter, with the caller's stack at `0x271F` and at `0x26CF`; the
  C++ runs on the same memory view `NativeHostSession` uses (RAM, then the
  cartridge). All RAM is compared, each address against an original run whose
  stack frame is not there, plus the return value (R1, or R1:R2 for 32-bit
  returns) for functions Ghidra gives a return type, and the C++ must never
  write cartridge space. Set `CARE_DIFF_ONLY=0x01670C` to run one function and
  list every differing word of the failing trial; add `CARE_DIFF_DUMP=2179`
  to print the 64 input words from that address, and `CARE_DIFF_TRACE=1` to
  print every call the original makes with R1..R4 and its stack arguments.
- `delegate_functions_diff.cpp`: for the delegate batch (routines whose body
  is a sequence of calls), 600 trials per function. The original runs with
  every CALL intercepted: it is recorded, not executed, and R1..R4 come back
  random, as an unknown callee would leave them. At each call the callee is
  profiled on a copy of the machine to see which of the words pushed for it
  it actually reads (register saves it never reads are not arguments; the
  interpreter follows the stack from the prologue's `bp = sp + 1`, so
  deferred argument cleanup is handled). The C++ must call the same targets
  in the same order, pass every input the callee reads with the same value
  (pushed words, or Rn for each register the callee takes), and RAM outside
  the original's stack frame must agree at every call (what the callee
  would see) and after the return. Delegates read and write RAM through
  `NearMemory`, the same 16-bit view as the other batches.
- `records/signatures.tsv`: authored corrections, with their evidence, for
  routines whose stack arguments or register inputs Ghidra lost. Both
  harnesses apply them over the generated signature table.

Trials that cannot be compared are skipped, not passed:

- the C++ refuses the input (its host-safety stop: the router halts with a
  report instead of running on);
- the input makes the original overwrite its own saved return address, or
  walk random links past the step limit;
- the two original runs disagree outside their stack frames, so the outcome
  depends on the caller's stack contents (a copy or pointer reaching it).

A function needs at least a third of its trials compared to count.

The reconstruction has no stack, so a trial where the original stores into
its own live stack through a data pointer (a fill or copy whose range reaches
the frame, then reads its clobbered locals back) is not comparable and is
skipped. The interpreter tells that from an out-parameter, a pointer to a
local passed to a callee, by provenance: each register and near word carries
whether its value was derived from SP or BP, and only a store through a
pointer that was not counts. (Comparing a second run with the stack elsewhere
is not enough: a fill long enough to cover both stacks clobbers both runs
alike.)

Random inputs rarely reach the narrow cases (a switch arm for one value of a
field, a flag that must be set). Both harnesses therefore log the original's
own branches (call depth 0) and, after the random trials, keep making trials
from inputs that reached new code, mutating the RAM words the original read
(outside its stack frame) and its arguments: small values, the operands its
own compares use, +-1, single bit flips. Inputs reaching a branch that has
only gone one way are preferred. This stops once every branch seen has gone
both ways (and no jump table is involved), or after 600 trials with nothing
new, at most 6,000. Only runs that return normally count as exploration.
The report's coverage column gives, for the compared trials only, how many
of the branches the original executed went both ways, and how many distinct
jump-table targets were compared. `CARE_DIFF_BRANCHES=1` lists them for one
function (with `CARE_DIFF_ONLY`). Before this, a deliberately wrong arm in
`0x01233A` passed all 600 random trials; it is now caught.

## Lifted functions

`tools/lift` translates the original machine code into structured C++
(`src/lifted`, 1,249 of the 1,264 functions of the Ghidra
corpus and five interrupt handlers it does not list; generated,
never edited: fix the tool and re-run it). It follows the code itself, not
Ghidra's output: each block is evaluated symbolically, parameters, register
inputs, results and preserved registers are solved over the whole program,
and the blocks are put back into `if`, loops and `switch` (with `goto` where
the original's flow does not nest). `care/lifted/Cpu.hpp` is the small
interface the output is written on. The names in it are still addresses.

`lifted_functions_diff.cpp` proves each one on its own. As for the delegates,
the original runs with every CALL intercepted, but here nothing is left out:
target and order of the calls, every stack argument and register the callee
takes, DS, all RAM at each call and after the return, the results callers
use, the registers claimed preserved, and the interrupt enables. Intercepted
callees return random values and change random words of RAM the function
reads. 400 random trials are followed by coverage-steered ones (at most
8,000) until each branch direction seen has been compared at least 24 times
or 1,200 trials bring nothing new; straight-line code gets 200.

The stack starts at zero, because the C++ starts its locals at zero. A third
of the trials run again with leftovers on the stack: a difference there means
a local is used without being set. Where the original does that, the function
is listed in `records/unset_locals.tsv` (34 functions, bug B0008) and any
function not listed fails the test.

1,247 functions match (the five handlers included). The rest, and why:

- `00D9C8`, `01D785`, `0287A9`, `02BA40` wait for an interrupt, which a function
  test does not have, and `02BA36` has no comparable trial; the whole-game
  comparison proves three of these (`00D9C8`, `01D785`, `02BA36`);
- `008110`, `008139` depend on `0080EA`, which is not lifted;
- not lifted (15): `0080EA`, `008387`, `0084CB`, `008520`, `00A06E`,
  `00A239`, `00AFEC`, `00B064`, `01FEF0`, `01FEFB`, `0286D5`, `02A561`,
  `02A565`, `02A569`, `02A56D` (they store SR, use MULS, are the interrupt or
  reset code, or are fragments jumped into from other functions).

What a match does not say: about 450 of 5,160 branches went only one way
in the compared trials (coverage column), and timing and interrupts are not
modelled. What a function test cannot see, because it only knows one function,
the whole-game comparison below does.

### How good is the test

Single errors were planted in 299 lifted functions (a changed constant,
compare, operator, argument or address) and each run through the test: 283
gave a mismatch and 4 an endless loop, reported as `timeout`, which
`records_matches_proven` refuses. 12 passed. 5 of those change nothing
that can be observed (`00B3E0` the length of a delay loop, `02483A` and
`02B986` bits that are then dropped, `02B930` and `02B9DA` a scratch register
the callee does not read). The other 7 are real misses, on paths or values
the trials did not reach: `01A1C7`, `01B823`, `01C68A`, `01CF63`, `01E819`,
`022C70`, `0279FA`. So expect roughly 2% of such errors to go unseen, nearly
all behind branches the coverage column shows as one-way or rare.

## The whole game

`machine_diff` runs the game twice from the cartridge's reset vector, side by
side: the original code in the interpreter (`original_machine.hpp`) and the
native machine (`care::machine::NativeMachine`: the lifted functions plus the
few in `src/machine/HandWritten.cpp`). Each has its own copy of the same
hardware model (`care::machine::Spg24x`: video interrupt, DMA, timebases,
GPIO, UART, ADC, sound processor, joysticks) and gets the same joystick input,
from a script or from a random player (`random:SEED`). At every call either
makes, the target and all memory outside the stack must be equal.

Time is tied to calls, not cycles (`Timing.hpp`): every call costs a fixed
time, a waiting loop runs until the next interrupt, and interrupts are taken
at calls. Both machines follow the same rule, so they can be compared exactly;
neither has the console's exact speed inside a frame.

56 random players (seeds 1 to 56, 9,000 frames or 2.5 minutes each) ran
identically: 366 million calls, 23 of the 39 modes in the registry (among the
values seen in [0x21FE]) and 930 of the 1,270 functions. Six of them run in
CTest and reach 858. What no session reached is not covered by this test:
the other modes, and the functions only they use.

It found what the function tests could not, all in how functions fit together:

- `02B93D` (division) reads its caller's arguments through the caller's BP;
  the callers had not put them in memory;
- the event dispatcher `0240CA` passes five words to a handler, of which the
  lifter had counted three (its pushes are split over two blocks);
- the object constructors walk from a pointer to their first argument to
  arguments they never name; all passed arguments are now in memory for them.

The unset locals (B0008) matter in play: 28 of the 34 functions are
called, and in `01B390` a jump was seen to start from a position left on the stack. Here
those functions get zeroed locals in the original too, so that the rest can be
compared.

`tools/lift` also writes the functions as Rust (`enhanced-rust/crates/lifted`),
on a Rust port of the same hardware model. `rust_machine_diff` is `machine_diff`
with that machine in place of the C++ one, through `enhanced-rust/crates/bridge`,
and compares the sound too: 56 random sessions of 9,000 frames are identical.
Its renderer runs on the graphics card; `care_game --ram yes` saves machines with
the C++ picture of each, and the `pictures` example of `care-client` draws them
again: 573 pictures from three sessions are the same in every pixel. The fixes
of the enhanced builds are tested against the original functions over random
memory: identical except in the case each is for.

`care_game` runs the native machine without a window (pictures, WAV, scripts);
`care_game_windows` is the game itself.

## Results

`records/functions.tsv` holds one status per original function; a function
is `matches` only when the differential tests prove it, and those tests fail
if any `matches` function stops matching. `tools/records.py check` (in CI)
fails if a record claims a C++ reconstruction that does not exist, or a C++
reconstruction has no record. `STATUS.md` is generated from the records. CI
uploads the full per-function report
(`differential-direct-functions.tsv`) with the build evidence.

| batch | functions | match |
|---|---:|---:|
| direct + hardware leaf | 103 | 103 |
| mass | 65 | 65 |
| linked | 6 | 6 |
| evidence | 25 | 25 |
| extended | 7 | 7 |
| resources | 10 | 10 |
| audio | 17 | 17 |
| startup | 14 | 13 |
| delegate | 91 | 91 |

Each is called through the same entry point and arguments the router uses.
Every branch of the original's own code that the trials executed went both
ways in compared trials, except in seven functions:

- `01A68C` (3 branches): it checks the fixed system ROM at `3F:FFC1`, so the
  other direction cannot happen on this hardware.
- `0258EA` (3): `025922` compares a constant 0 and `0259CA`'s other side is
  only reachable after the loop has exited (both dead in the original);
  `0259D8` needs a voice evicted by `01C578` and a sequence record that
  holds that same handle, which the steering has not built.
- `01C578` (3), `01C774`, `025A33`, `023F88`, `026D55` (1 each): not reached
  yet; `CARE_DIFF_BRANCHES=1` lists them.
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
  placeholder that had been copied into C++. It is now rebuilt from the
  disassembly in the delegate batch (it writes RAM between its calls) and
  proven with every branch and all seven distinct table targets compared.
- Object functions: 40 functions were written against a detached `object` view
  while the router passes the original arguments, where the object is a RAM
  pointer. In the live runtime they would have written to a 256-word scratch
  array instead of the object (none is reached by the current game paths,
  which is why nothing failed). They now take the pointer from the original
  argument through `direct::call_with_object`, which views the object in RAM
  and refuses a pointer outside RAM.

- Delegates: 70 of the 91 delegate functions were wrong, all because Ghidra
  lost arguments:
  - 56 object destructors call `021338` (owned-child release) without the
    object's handle; Ghidra gave them no parameter although they read the
    object pointer at `[bp+3]` and pass two handle words from it;
  - 4 event posts through `01C278` passed only the event number and dropped
    its payload (`0236BB` posts mode transition `0x2003` to mode `0x1D`);
  - 9 drop register or stack arguments their callee reads (`00A014`,
    `00A118`, `00AF6B`, `01A6B0`, `00A165`, `02BA5D`, `02BA83`, `02B848`,
    `021816`);
  - `01FEF2` made a call the original does not (a jump read as a call).
  The 70 were removed and are now rebuilt from the disassembly, with the
  delegate interface given the memory view:
  - 51 object releases: `0x021338(obj[k], obj[k+1])` for a fixed field `k`
    (48), or for the pair at `2 * obj[k] + base` in a fixed table (3:
    `0137EB`, `01A900`, `02AF3E`); 5 more release a handle pair at a fixed
    RAM address (`012CD8`, `01B6B1`, `01D21B`, `01E467`, `023207`);
  - the four posts (`0236BB`, `025800`, `0295B9`, `0295EC`) with their full
    seven-word frame, and the nine argument-dropping ones;
  - `01FEF2` is a store, `[a0] = a1`: it jumps into the tail of the routine
    before it. It is in the mass batch.
  The router now runs any delegate it is asked for (none returns a value; a
  value request is refused).

- Near pointers: the original's pointer arithmetic is 16-bit and the
  cartridge ignores writes to its own space. Reconstructions that follow a
  pointer argument now go through `care::runtime::NearMemory`, which does
  exactly that, so they match for every pointer value. Fixed this way:
  `00FA12`, `012E6B`, `016AA3`, `0174AB`, `0174B9`, `01750B`, `01FF22`,
  `0238F6`, `025699`, `01A67B`, `01C42B`, `01C546`.
- `017518` / `017526` (32-bit add through two pointers): the original updates
  the high word before storing the low word; the C++ did it the other way
  round, which differs when the pointers alias.
- `028362`: squares with the signed multiply, compares signed (`JL`) and
  returns `-i`; the C++ used 64-bit unsigned arithmetic with a cap. For some
  targets no 16-bit square is large enough and the original never returns;
  the reconstruction refuses exactly those.
- `00A17B`: a four-way switch on R1 bits 13..12 through the table at
  `0xA177` (Ghidra kept one arm). Arms 0, 2 and 3 are exact; arm 1 calls
  `02B1F1`/`02B1F3`/`008009`, which the mass batch cannot do, so it refuses.
- The linked batch had second copies of `0160B7`, `017518`, `017526` and
  `01FF22` that the router never reached (the mass batch is checked first);
  removed, one implementation per original function.

- Evidence batch: `014543`, `0212AC`, `0232BD`, `0255F4` wrap like the other
  near-pointer cases (`0232BD` also wrote the detached scratch object instead
  of RAM). `01C1A6` copies its seven-word frame in a fixed order (words 1-2,
  0, 3-4, 5-6), re-reading the index each time. `023E46` and `023F88` are
  exact list walks that refuse a cyclic list (the original never ends).
  `026A70` reads the system-ROM table at `3F:(2*a0 - 0x40)`; the C++ read
  bank 0. `02B24A` is a far read `ds:[a0]` with `DS = a1 & 0x3F`; the C++
  returned the scratch object's first word. `0174C7` (shared with the
  resource decoder through `platform::copy_far_source_0174c7`) copies from
  `ds:[src++]`, carrying into DS when the offset wraps, to a near pointer.
- The harness installs the same CSB3 system-ROM compatibility profile the
  runtime installs (`GameCompatibleSystemRom`), so far reads into bank
  `0x30..0x3F` see the same hardware on both sides.

- Data segment: these routines set DS by writing `0x3D2F` and then read
  `ds:[...]`; a copy that writes `0x3D2F` changes the bank for the rest of
  the copy. `platform` far copies (`0174C7`, `025D29`, `01A618`, `025D3B`,
  `00A7CC`) now track that, carry into DS when the offset wraps, and write
  only bank-0 RAM. `NearMemory` reads `0x3D2F` as six bits, as the register
  does.
- More of the Ghidra carry bug: `025D29`/`01A618`/`025D3B` copy `count`
  words, not `count + 1` (the old comment reasoned from Ghidra's carry);
  `00A710` clears 16 sound channels, not 17.
- The divider `02B93D` (behind `02BB0B` and the camera, scene-transfer and
  number-matching code) is now its literal algorithm: shortcuts for 0 and
  equal operands, sixteen restoring steps each clearing bit 6 of `0x2200`,
  and `0xFFFF r a` for a zero divisor (the old version returned
  `0xFFFF r 0xFFFF` and was marked as not parity). `02BB0B` is in the mass
  batch and proven. `01C137` enqueues in the original order and takes its
  new tail from it.
- Resource tables: `02697D`, `0269DF`, `01C4A5` and `resolve_sample_address`
  start from system-ROM entry 4 at `3F:FFC8` (`026A70`), not bank 0, and
  store each pair as the original does (read low, store, read high, store).
  The second word of a pair is a 16-bit increment without DS carry, which
  resolves the boundary case the old code left "intentionally unresolved".

- Audio (17 routines, all now proven):
  - `00A5B6`: with sample flag `0x40` the loop word comes from
    `ds:[payload]` in the sample's own segment, not bank 0. The phase words
    are `[0x3200] = (p >> 24) | ((p & 0xF) << 12)` and `[0x3204] = p >> 8`
    for `p = [0x224A] * 0x1DD`. The channel is masked with 15 and the mask
    word read from `0xA229 + channel`, so the original takes any channel.
  - `01C4FD` takes any slot (16-bit record addresses) and stores the old
    voice in `0x219B` before `01C710` stops it.
  - `01C578` commits the slot (`01C546`/`01C4FD`) and resolves the sample
    before it checks the channel; a reclaimed slot with a channel word above
    15 is stopped and rewritten, then the call returns `0xFFFF` (bug B0005).
    The C++ had checked the channel first. Its own 1,500 trials missed this;
    it surfaced through `025A33`, which calls it.
  - `0258EA`: when no sequence record is free, the original keeps slot
    `0xFFFF` and writes the record at 16-bit addresses anyway (bug B0004);
    the C++ had returned early.
- The router's own startup layer (`care::runtime::startup`, run ahead of the
  batches for its targets) had never been compared. Under the harness as batch
  `startup`, 13 of its 14 functions now match:
  - six matched as written (`023CAD`, `0294D8`, `00AB7D`, `014568`, `00DD30`,
    `020F26`);
  - `01750B`, `01BD3D`, `01C1FE` wrote cartridge space and wrapped wrongly:
    rewritten on `NearMemory`; `01C1FE` also copies each word pair whole
    before storing (the output may overlap the queue) and had limits the
    original does not have;
  - `023CC1` (identity allocator) started at identity 2: it began the scan
    at 1 and compared with `>` where the original has `>=` (the old Ghidra
    carry bug). On the cartridge identities start at 1 (bit 0), as
    `023D14`'s release confirms. Every object key built from an identity
    in the native session is therefore one lower than before (the root's
    `0x8802` is `0x8801`); `retail_boot_original` is updated and the
    session still runs from boot to Color Champion with the same counts;
  - `02103D`, `02111E`, `0211FF` (registry search and event delivery) are
    rewritten from the disassembly: the original keeps its search state in
    RAM (`0x1F05`..`0x1F0A`), clears the event cursor in a set order and
    does not validate the registry.
  - `015E7E` waits for an interrupt (`0157AC`), which the interpreter does
    not have; its earlier `matches` had no test behind it and it is back to
    `compiles`.
 (`0217D5`, `0217F2`, `021886`,
  `021BF0`, `021C11`, `021C56`, `021DDF`, `021DEF`, `021E06`, `021EBC`,
  `021EE8`). Nothing called them, and they had Ghidra's lost-argument ABI
  (callee arguments dropped). They are back to `decompiled` with a note.

## Ghidra carry bug (fixed)

The upstream unSP SLEIGH module (SamuelWAnderson45/ghidra-unSP) sets the
subtract/compare carry as `carry(a, ~b)`, without the `+1` of two's-complement
subtraction. That is only wrong when `a == b`, which is exactly the boundary of
the unsigned tests:

- `JAE` (`a >= b`) decompiled as `a > b`
- `JB` (`a < b`) decompiled as `a <= b`
- `JA` and `JBE` happened to come out right.

It also stepped DS on `ds:[r++]` at signed overflow (`0x7FFF`) rather than at
the 16-bit wrap, and on `ds:[r--]` at `0x8000` rather than at `0`. (The
carry-in forms, ADC and SBC, were right.)

Both are fixed in `lizardpeter/ghidra-unSP` at `9b32102` (`C = a >= b`;
`carry`/wrap for DS), and the corpus is regenerated with it: 189 of 1,264
functions decompile differently, warning comments drop from 85 files to 68.
With the upstream module the same pipeline reproduces the previous corpus byte
for byte. C++ translated from the old corpus can still carry an off-by-one at
equality; the differential harness catches it wherever it runs.

Function signatures (return type, stack arguments, register inputs) come from
`analysis/ghidra_main_rom/signatures.tsv`, generated by
`tools/ghidra_signatures.py` from the committed Ghidra corpus.
