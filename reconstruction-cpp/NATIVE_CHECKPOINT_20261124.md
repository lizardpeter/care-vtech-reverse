# PCM playback on the original native event window

The X11 original-event window now uses NativeRuntimeAudio to observe
successful 0258EA effect dispatches and explicit stop/reset calls; music
selection, loop, gain and pause state come from the original RAM registers.
The observer does not alter native return values, gameplay RAM or external
fallback counts. PCM assets are decoded by the existing native bank and
mixed to stereo 48 kHz; SDL2 transports PCM only. Audio can be unavailable
without preventing gameplay. Same-ID restart, gain/mute, pause/resume,
accepted/rejected effects and lane stop have focused cartridge-backed tests.

Full local Release CTest: 54/54 passed. The separate real X11 integration
test with SDL dummy device completed six rounds, feedback and replay:
9585 handlers, 341320 native invocations, zero external fallbacks, frontier
zero. It recorded 11 music starts, 10 stops, 7 pauses, 7 resumes, 28 direct
effects, 11 grouped announcements, 13 rejected requests and zero bridge
errors. Dummy-device transport and nonzero PCM are verified, not physical
speaker output or retail audio waveform parity. Rejected requests are
not played; the logical allocator's completion/priority behavior still
needs audit. The two latest-wins lanes do not reconstruct original voice
arbitration, internal cancellation, or exact audio timing. Windows, original
hardware timing, gravity and additional activities remain outstanding.
A combined boot/audio regression compile timed out; the unchanged gameplay
regression and separate new audio regression passed instead.

---

# Original native event window (X11)

The new care_native_window target is distinct from the older MenuSession
preview. It boots the assembled cartridge through the reconstructed native
event router, advances the logical scheduler, posts normalized original
controller events, and renders the actual near-RAM PPU bindings in a
640x480 X11 window. Arrows move/select, Enter confirms, Backspace returns
where supported, H and Z post the corresponding controller buttons, and
Escape exits. The current playable activity is Color Champion single-player.
Unsupported original paths stop explicitly rather than switching to a preview.

Build with the full C++26 configuration and CARE_X11_MENU_WINDOW enabled:
    cmake --build <build> --target care_native_window
    <build>/care_native_window <assembled cartridge image>

The separate Xvfb/xtest integration test requires python-xlib:
    python tools/test_native_runtime_window.py <build>/care_native_window <assembled cartridge image>

The test passed real X11 navigation, all six normal rounds, rating, replay,
rendered pixel variety and movement input on the replay. 9562 handlers,
339784 native invocations, nine accepted keyboard events, zero external
invocations, frontier zero. Accelerated logical timing was used for the
test. The normal host mapping is nominally 4 ms per logical quantum and
is not retail calibrated. PCM output is not connected to this executable.
The compatibility ROM and provisional gravity 2 remain explicit assumptions.
This new target was built and exercised on Linux; Windows is not verified.

---

# Color Champion: completed single-player feedback and replay loop

The original mode-22 rating scene now constructs nine immediate BC6B
children and a five-record streamed table. The conditional 0465..046C
objects post targeted 0101 destruction in single-player mode, and
00CEA0 marks their stream entries consumed. B99C requests the original
rating cue and 7000-unit timer; timer expiry or confirm opens mode 1E.
The streamed heap is reclaimed before scene teardown. Rating-mode
resources use the original music ID 800E. The native menu saves the
activity in 21FA (18A80), and raw 18B21..18B3C establishes index zero
replay and index one return to the selector, unlike the earlier preview.

The original-cartridge regression now completes six normal rounds, the
rating timer and replay menu, six additional replay rounds, skips the
second rating via the original controller event, returns to Learning
Zone and the main menu, selects advanced difficulty, and completes all
ten advanced rounds with six colors and two cells per color. All 22
rounds run in one continuous native session. 29,169 completed handlers,
1,049,812 native router calls, zero external fallbacks, frontier zero.
53/53 local Release tests and 3/3 targeted ASan/UBSan tests pass.

Only fixed-camera streamed feedback records are admitted; other streamed
scenes, two-player scoring, other rating outcomes, and other activities
need further validation. The original gravity initializer remains
unresolved, host timing is logical, PCM playback is not connected here,
and Windows remains unverified. The older preview's choice-order
semantics are unchanged in this batch.

---

# Interactive menu and Learning Zone checkpoint

The original B4D4 menu entry, input handlers and BB92 selection-marker
constructors are connected to the registry, sprite allocator, palette,
scheduler and event queues. The normalized host input adapter admits
direction, release, confirm and help events; it does not reconstruct
physical GPIO controller polling. Timed transitions release the prior
menu, marker and scene objects, stop the old audio resource where
required, and load the next original resource and object table.

The original-cartridge test navigates all three main-menu choices,
checks release latching and palette/marker updates, confirms Learning
Zone, waits for the original delayed mode-change request, traverses
mode 1A into mode 1B under the neutral compatibility profile, and
confirms Color Champion (mode 13). Mode 13 itself is not entered by
this test. The optional difficulty branch and other admitted menu
modes have not received the same end-to-end validation.

Reproduce the selector snapshot with:

    care_native --boot-probe care.bin --compatible-system --logical-video --opening-quanta 1020 --zone-probe --ram-out zone.bin
    care_frame_probe care.bin zone.bin zone.ppm

The diagnostic reached mode 1B with Color Champion highlighted, 1222
logical timer quanta, 922 completed event handlers, 15020 native router
calls, 25 registered objects, no event frontier and zero external calls.
Release CTest 53/53 passed; targeted ASan/UBSan 3/3 passed.
The explicit logical-clock and compatibility-profile limitations remain.
Audible playback, physical controller polling, native activity entry
and a Windows executable have not been verified.

---

# Original title-to-main-menu transition

The native cold-start path now executes the opening animation and its original
timer-triggered transition into mode 0x1D. Raw 020F66..020F72 establishes the
object identity key as (descriptor << 10) | reserved identity: the previously
used 0x0F73 was a return address, not a descriptor. This corrects the root
key to 02ED8802, first title child to 02F1AC03 and intro to 02E67013, including
the original sorted broadcast order.

026EE0, 00F23F and 00F330 implement the admitted opening timer and silent
animation paths. The intro's 028A45 timer, 028B41 and the 024D59/024DE6 root
transition release all sixteen title sprites and the intro object, cancel
their timers, compact sprite tables, remove registry identities and free the
heap allocations. The mode-1D path loads both page rings and 21 original
BB92 serialized children, creates the B4D4 menu object and performs the
original entry fade. The next unresolved handler is 01877B (menu selection
initialization); it retains its lock. This is not yet a playable menu.

Run the diagnostic with:
care_native --boot-probe <assembled image> --compatible-system --logical-video --opening-quanta 1001 --ram-out <new file>
The CLI completed 257 handlers and 9294 native router invocations, with
zero external calls and 23 registry objects at the final frontier. Render
the resulting snapshot with care_frame_probe to obtain the 320x256 main menu.
The regression uses additional early video steps to check exact animation
frame boundaries (261 completed handlers, 9326 router invocations).
Full local Release CTest 53/53, targeted ASan/UBSan 3/3.

Both paths explicitly use the host compatibility profile and logical clock;
the CLI advances one video quantum per four scheduler quanta. This ratio,
neutral input, and synchronous fades are diagnostic policies, not verified
original interrupt/controller timing. Audible music in this path and a
Windows executable remain unverified.

---

# Opening scene: completed cold root and first original event

Explicit opt-in `--compatible-system --logical-video` admits the finite
video waits using logical counter quanta rather than the original hardware
interrupt timing. The strict boot path still stops at 00D9C8. The original
opening music request 01C7D1(8003,0028,7FF0,3) is now restored, including
the bank-table pointers and initial audio register state, but PCM playback
is not yet connected to this boot path.

Both 512-word page rings are copied from ROM, event 0100 is posted,
the top-level B99C intro object is registered, the spawn-key list is
allocated and the root returns/unlocks. With the explicit logical-clock
policy the cartridge reaches 0240CA with 138 native invocations, zero
external calls, 18 registered objects and 19 unlocked heap handles.
The first real root event 025005 completes its original palette fade
and staged sprite upload, then posts broadcast 201A. The next child
handler 02974D is unresolved and retains its lock; further dispatch
fails closed. The first rendered PPU snapshot visibly shows the Care
Bears title screen (320x256), not a replacement screen. Hardware timing,
continuous gameplay and Windows build verification remain outstanding.

Full local C++26 Release CTest: 53/53 passed, including independent
strict and logical-clock original-cartridge assertions for all palette
words, both page rings, the complete sprite transfer and lock states.

---

# Opening scene: all sixteen original children constructed

The original 00F062 sprite allocator now admits a populated owner list,
inserts after equal priorities and moves both parallel tables backward.
00DE9C copies the actual animation/frame header and sprite words, applies
the raw strict activation-bound comparisons and world/screen coordinates,
and marks the pending sprite upload. All sixteen BC6B / 02964C opening
scene constructors return and unlock. The root remains locked while
00C021 waits at 00D9C8 (counter 1408 must change). The native boot has
17 registry objects, 160 reserved sprite slots, 36 populated tile entries,
126 native router calls and zero external calls.

The original-cartridge regression independently checks every child
payload and each active sprite entry against the resolved ROM frame.
Additional cases cover differing and equal priorities, backward movement,
strict edge rejection, screen-space sprites, and capacity rejection.
Full local C++26 Release CTest: 53/53 passed. This is staging RAM only;
no hardware sprite upload, completed root constructor, original event
loop or verified Windows executable is claimed.

---

# First native scene-child constructor follow-up

The original root now performs its first nested 0212CC registration for
descriptor BC6B, with argument 4:8132. Registry insertion preserves the
original active-iterator adjustment. The 02964C constructor reads its
actual resource record, takes the FFFF no-sound branch, allocates sprite
group 4B at (24,72), reserves ten sprite entries and resolves animation
26/frame 0 to 07C844. Both root and child remain locked. The deepest
unresolved call is now 00DFF9, parent 02964C, before the 00DE9C sprite
frame transfer. No rendered frame, completed child constructor, or
completed event-loop startup is claimed.

The empty-owner-list allocation path is admitted; subsequent priority-list
insertions are not yet implemented. Local full C++26 Release CTest:
53/53 passed. Targeted ASan/UBSan original boot, camera and event dispatch:
3/3 passed. Windows remains unverified.

---

# Camera and scene-entry follow-up

The original 014568 camera routine now computes both page positions, aligned
ring origins, previous/current camera centers, activation rectangles, and the
outer bounds. Unsigned branch comparisons were checked against raw instructions;
the second-page edge clamp deliberately uses the first-page tile height, as
the original 147B6..147D9 does. Zero divisors and out-of-domain tile dimensions
are rejected rather than guessed. This is native arithmetic, not an instruction
interpreter.

The cold constructor proceeds through 00C3C6..00C685, resolving resource-relative
metadata, page rectangle and tilemap pointers and PPU attributes. All 39 original
scene headers pass the initial camera and cold scene-entry checks. The opening
resource contains 16 immediate seven-word object records, with first descriptor
BC6B at 048131 and constructor 02964C. The exact next frontier is the first
0212CC child registration in 00C021; no scene child has yet been allocated by
this path. Nonempty optional metadata/old-scene teardown remain unsupported.
Stack-local DMA reads are decoded as ROM data; their hardware timing is not
claimed. The root remains locked and the event loop is not reached.

Local full Release CTest: 53/53 passed, including the new independent camera
position test with boundary rejection, frozen page state and edge correction.
Windows remains unverified.

---

# Correction and follow-up: root constructor and bounded event dispatch

Raw cartridge instructions at 021310..02131A establish that 0212CC
invokes the far constructor addressed by descriptor[2], not a combined
descriptor[2:3] pointer. The earlier event-loop claim below is superseded:
the constructor had been skipped. Native registration now keeps the
allocated root locked while executing the recovered 024D27 prefix,
cold settings store, first mode selection, and 00C021 geometry/segment
setup. The recovered map scan and camera initialization prefix now advance the
actual cartridge-backed frontier to 014568, parent 0141D4,
with 10 outer calls, 17 nested startup calls, 30 native router calls and
zero external calls. The explicit CSB3 compatibility profile is still
required; it is not original firmware.

The isolated initialized-root fixture exercises real BB62 handler
slots, native 01C278 event enqueue, event selection, payload locking,
024DC9 scheduling, the delayed branch of 024D59, and the nonmatching
timer branch of 024DE6. Matching timers stop at the unresolved mode
transition, retain the lock and prevent subsequent dispatch. This
fixture is not a completed cold boot or continuous event loop.

The original rectangle scan reads all 39 scene headers (11 empty second
pages, eight extended scene bounds), preserves the original cross-axis
per-page divisions, and initializes the 50-word camera block. Malformed
relative offsets are rejected before committing rectangle state. Dynamic
camera setup, subsequent resource loading and full root completion remain
unresolved.

Full local Release CTest: 52/52 passed. Targeted ASan/UBSan: 2/2 passed.
Windows remains unverified.

---

# Native checkpoint 2026-11-24 — original startup reaches the event loop

The full native C++26 build was tested with the verified 6 MiB two-chip
cartridge, assembled into the 8 MiB logical µ'nSP address space. No original
cartridge or system-firmware bytes are added to the repository. No CPU
interpreter or third-party runtime DLL is used by the native reconstruction.

## Startup: retail cartridge now reaches 0x0240CA

- Original `025C33` selects IRQ/FIQ acceptance; the four F140–F143
  instructions are absent from Ghidra's pseudocode. `025C91` disables
  interrupts, exchanges RAM[220B], applies the selected mask and returns
  its previous low word. Adjacent mask/query helpers are native too.
- The two-chip dump has no CSB3 system-ROM data. The boot test therefore
  explicitly installs a **title-specific host compatibility profile** in
  the separate 1M-word CSB3 window at `0x300000..0x3FFFFF`. It zero-fills
  that window and supplies the `0x31` marker words checked by `01A68C`
  through `3F:FFDD`. This is not a BIOS dump, does not reproduce the
  optional `TV 1.0` firmware, and is not inserted into the cartridge file.
- `0156BC` and `01A145` now reproduce the ordinary video-startup path:
  CSB3 signature checks, the cartridge descriptor copy at `1:A1E3`,
  768-word sprite initialization at `2C00..2EFF`, scroll/buffer clears,
  pointer/sentinel setup and PPU register defaults.
- `015980` / `015913` install the dummy-profile palette defaults and
  PPU gates. Timer waits are represented as completed logical service
  quanta; their physical wall-clock timing is not claimed.
- `01C478` reconstructs the four original DMA transfers from the pointer
  table at `8:0C77`: 15, 31, 31 and 16 words into `20B4`, `20C4`, `20E4`
  and `2123` respectively. The host performs bounded synchronous copies
  and records the completed DMA register state. `00ACC3` handles the
  seven null-CSB3 descriptor entries for this profile; non-null external
  firmware descriptors remain unsupported.
- `0212CC(BB62,0,0)` now registers the original root task. The native
  registry contains one validated descriptor entry, identity 2, sort key
  `0x003DCC02`, and heap handle 1.
- The original-cartridge boot probe now reaches the **event-loop entry**
  `0x0240CA`: 10 outer startup calls, 17 nested startup calls, at least
  32 native router invocations, and zero external calls. It deliberately
  stops before executing the unbounded event loop or any indirect handler.

## Original menu audio

- `01877B`: grouped entry prompt 2002; `018B5C`: C004/C01B and
  2003/2004/2005; `018973`: confirmation C01C. `0257A3` also issues C01C.
- `025816`: jump table BE9A resolves six literal prompts 2031, 202E,
  202D, 2030, 202F, 2032. Only the first five are selectable. Tests check
  the original jump addresses and literal words directly.
- `025641`: first entry chooses 202B/202C and sets cursor flag bit zero.
  Host parity is explicit (default zero), not the original running counters.
- Direct and grouped effects occupy independent latest-wins mixer lanes.
  Original volume words are used for menu cues; exact amplitude, physical
  voice arbitration and rapid-input timing remain unverified.

## Evidence

- GCC 14.2, C++26 Release build, full CTest: **51/51 passed**.
- The new original-cartridge boot regression verifies raw interrupt opcodes,
  CSB3 profile, graphics/sprite setup, all four DMA completions, root-task
  registration and the exact `0x0240CA` frontier.
- Native X11 keyboard smoke test: six timed Color Champion rounds, original
  feedback and replay; observed 11 music starts, 25 gameplay effects,
  9 menu effects and 9 menu prompts. SDL dummy PCM verifies transport, not
  audible speaker output.
- Windows compilation and WASAPI playback remain unverified. Hosted GitHub
  Actions jobs still fail before any step executes; no Windows cross-toolchain
  is installed locally.

## Reference cross-checks

The CSB3 address window and DMA word-count behavior were cross-checked against
public SPG2xx hardware implementations for analysis only; neither is a build
or runtime dependency:

- https://github.com/sp1187/veesem/blob/master/src/core/spg200/extmem.cc
- https://github.com/sp1187/veesem/blob/master/src/core/spg200/dma.cc
- https://github.com/mamedev/mame/blob/master/src/devices/machine/spg2xx_sysdma.cpp

# Shape Sorter source reconstruction checkpoint

The four original mode variants 14..17 now have a ROM-backed scene manifest.
It validates the shared BE45 + four BAB8 top-level spawn list, the 4443
streamed section (8,9,8,8 records), and the 4643 immediate section
(14,13,14,14 records). It identifies the B8E1 coordinator at (A0,21),
B97E target object at (A0,38), and the variant-specific target state
(1,0,3,2), as well as the exact counts of B27E, BEEA, BF02, BEF6 and BDE5
support objects. The test verifies original class constructor/destructor
and event-handler pointers, not just descriptor names.

A review of the seven-word event ABI corrected a previous Shape Sorter
assumption: BAB8 027F77 writes its +4 field from handler param_2, which is
routing_context[0], not from its child handle at +1. Its +5 field receives
payload[0]. BAB8's 2010 emission carries +4 as routing_context[0], and
B8E1 0232BD indexes +0x1A with that same routing word. Tests now assert
this distinction. B8E1 pause/resume latches (023238/023241), timer gate
for 0232CA, constructor state prefixes, and the movement/retarget prefix
from 0232CA/02324A are also transcribed. The two random modulo results
are explicit inputs; the candidate selection/spawn policy is not claimed
complete.

Local C++26 Release CTest: 55/55 passed. New Shape Sorter scene and event
tests also passed ASan/UBSan: 2/2. The activity has not yet been entered
through the native window. Resource constructors, streamed-object lifecycle,
B8E1 candidate selection, BAB8 falling/landing, and B97E scoring remain
the next implementation tasks. No Shape Sorter gameplay is claimed.

---
