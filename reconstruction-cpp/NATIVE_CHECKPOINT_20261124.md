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
