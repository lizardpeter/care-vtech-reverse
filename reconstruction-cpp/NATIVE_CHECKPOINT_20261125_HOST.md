# Native host checkpoint — 2026-11-25

- Introduced a common live native session for X11 and Win32, with original-event startup, receiver-scoped input, held directions, repeated-key suppression, focus release, original framebuffer rendering and decoded PCM.
- Reconstructed Shape Sorter B7DD Continue/Exit modal and seven original handlers, with native object/sprite creation and destruction, original queued pause/resume messages, controller receiver registration, and Back/Zone return targets.
- All 16 board/difficulty/player-count configurations passed host movement, modal, registry/heap, pixel and PCM tests. Back exit returns to the Learning Zone selector; Zone exit returns to difficulty selection. Confirm Continue and cancellation restore gameplay input.
- All 16 complete original Shape Sorter playthroughs still passed: 300 successful catches, 16 incorrect catches, 65,708 dispatched handlers, 2,396,624 native invocations, zero external fallback. Rating exit, replay, and return checks retained.
- Actual X11 window tested under Xvfb with real XTest keypress/key-release events, two simultaneous controllers, focus loss, pause/resume and confirmed Zone exit. Final smoke: 2,540 quanta, 1,365 handlers, 28,410 native invocations, 0 external calls, frontier 0, PCM bridge errors 0. SDL dummy endpoint, not physical speaker output.
- New Windows target boots the same runtime; Windows workflow now builds and packages it alongside the independent direct-entry diagnostic. Windows compile and Win32 execution remain unverified locally.

Local verification used a partial source checkout, original verified assembled cartridge and generated corpus sources. A full clean CMake/CTest build and Windows packaging run remain outstanding. No cartridge bytes were added to the repository. Logical clock and compatibility ROM are not original hardware-cycle equivalence.
