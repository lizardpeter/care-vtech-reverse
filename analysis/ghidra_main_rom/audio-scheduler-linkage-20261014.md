# Care Bears 92180 — native effect-audio linker increment (2026-10-14)

This increment uses real Ghidra source for LOW-ROM word addresses
`0x01C709`, `0x0258EA`, `0x0258C6`, `0x025B1F`, and `0x025B3F`.

## Source artifacts

- `reconstruction-cpp/include/care/audio/RetailEffectScheduler.hpp`
- `reconstruction-cpp/src/audio/RetailEffectScheduler.cpp`
- `reconstruction-cpp/tests/retail_effect_scheduler_tests.cpp`
- `reconstruction-cpp/src/runtime/RetailNativeRouter.cpp` (integration)
- `reconstruction-cpp/tests/retail_native_router_tests.cpp` (integration)

Original `0x0258C6` reset behavior already existed in the mass batch and is
**not** a new unique-function count. The other four addresses are new
dedicated native implementations, backed by conditional host-safe memory
updates rather than empty stubs or blind call forwarding.

The Ghidra decompiler output for `0x0258EA` explicitly contains
*unreachable-block removal warnings*. This C++ is a bounded, service-callback
reconstruction of recoverable branches, **not a claim of byte-for-byte or
retail-behavioral equivalence**.

## Tested this turn

Standalone module built on GCC 14 with `-std=c++2c -Wall -Wextra -Werror
-pedantic`, and its CTest suite passed. A separate Debug build passed
AddressSanitizer and UndefinedBehaviorSanitizer.

Regression scenarios: four-slot reset, voice status, stop and stop-all,
regular ID dispatch, high-resource resolution, priority-mode 1 strict
preemption, priority-mode 2 replacement, invalid backend/resource failures,
bounds checks, and 4,000 deterministic randomized ordinary-play cases.

The **full repository CMake build and integrated router test have not been
run in this environment**, although the source is integrated in GitHub.

## Remaining dependency frontier

- `0x01C578`: retail sound allocator and channel-ownership handling;
- `0x01C710`: physical voice stop and hardware mask clearing;
- `0x01C774`: physical voice activity;
- high-resource far-pointer interpretation for `0x0258EA`;
- IRQ/PPU-SPU scheduling semantics, native audio output, full behavioral trace.

The router now exposes these original addresses when an actual
`care::audio::retail::State` backend is connected; an absent backend does
not magically perform playback. Never count generated pseudocode,
forwarding-only symbols, or successful compilation as retail verification.
