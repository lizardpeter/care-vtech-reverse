# Native checkpoint 2026-11-24 — startup and menu audio

The full native C++26 build was tested with the verified 6 MiB two-chip
cartridge (zero-padded to 8 MiB). No original cartridge or system firmware
bytes are added to the repository.

## Startup

- Original `025C33` selects IRQ/FIQ acceptance; the four F140–F143
  instructions are absent from Ghidra's pseudocode. `025C91` disables
  interrupts, exchanges RAM[220B], applies the selected mask and returns
  its previous low word. Adjacent mask/query helpers are native too.
- The native host acceptance state is separate from MMIO; actual interrupt
  delivery, ISR execution and timing are still unresolved.
- Cartridge-only startup reaches `0156BC` (parent `02405D`): 9 outer,
  13 nested, 22 native router calls, zero external calls. It does not
  reach the event loop. The next path references system firmware data at
  segment 3F (FFF0/FFF1 and FFC0–FFDD), absent from the two-chip dump.
  Zero-padding is not evidence of the firmware's actual contents.

## Original menu audio

- `01877B`: grouped entry prompt 2002; `018B5C`: C004/C01B and
  2003/2004/2005; `018973`: confirmation C01C. `0257A3` also issues C01C.
- `025816`: jump table BE9A resolves six literal prompts 2031, 202E,
  202D, 2030, 202F, 2032. Only the first five are selectable. Tests check
  the original jump addresses and literal words directly.
- `025641`: first entry chooses 202B/202C and sets cursor flag bit zero.
  Host parity is explicit (default zero), not the original running counters.
- Direct and grouped effects now occupy independent latest-wins mixer
  lanes. Original volume words are used for menu cues; exact amplitude,
  voice arbitration, rapid-input timing and firmware behavior are not proven.

## Evidence

Full Release C++26 build with GCC 14.2, all 50 CTest entries including the
new original-cartridge startup regression. Native X11 keyboard smoke test:
six timed Color Champion rounds, original feedback and replay; observed
11 music starts, 25 gameplay effects, 9 menu effects, 9 menu prompts.
The SDL dummy PCM sink verifies transport, not audible speaker output.
Windows compilation and WASAPI playback remain unverified: hosted CI
fails before job steps and no Windows cross-toolchain is installed locally.
