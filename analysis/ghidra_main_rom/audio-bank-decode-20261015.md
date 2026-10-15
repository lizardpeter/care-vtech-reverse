# VTech Care Bears: original resource bank and channel-mask reconstruction

Source: 1,264-function LOW-ROM Ghidra corpus,
`analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz`.
All five original word addresses were verified against individual decompiled
cartridge function bodies. No forwarding-only placeholders are counted.

## Reconstructed native C++ original-address entries

| Address | Original behavior |
| --- | --- |
| `0x00A5A2` | Clear the original SPG2xx voice/channel bit mask from register `0x3400`, set `0x3D2F=0` |
| `0x00A7CC` | Copy exactly 20 source words into the playback command staging area `0x2242` |
| `0x01C4A5` | Decode a sound/resource pair using the dynamic or fixed `0x0BE5` bank table selected by `0x2178` |
| `0x02697D` | First-stage indirect two-word resource pair lookup through the base returned by `0x026A70(4)` |
| `0x0269DF` | Second-stage indirect resource lookup via original `0x02697D(2)`, masking the index to 14 bits |

Source is `reconstruction-cpp/src/runtime/RetailResourceDecode.cpp`.
The five entries use the existing strict 8-word invocation ABI, and
`RetailNativeRouter` dispatches their original addresses before its
external fallback. Functions are linked to `care_runtime` in CMake,
and `retail_resource_decode_tests` is registered in CTest.

## Evidence and caveats

- Ghidra's `0x026A70(4)` indexes `4*2-0x40`. We interpret this as the
  wrapped 16-bit **logical word address** `0xFFC8`; the native host RAM span
  must include the original ROM/bank window. The second word of the pair
  represents a segment/bank register that Ghidra derives but does not use
  in those specific C-like bodies. Actual segmented addressing and
  runtime bank switching remain unverified.
- The original code at `0x00A7CC` tests the `0xFFFF` source pointer for
  a segment crossing. The decompiler's updated local segment variable is
  otherwise dead; the host intentionally rejects out-of-bounds copies
  instead of attempting unverified cross-bank execution.
- `0x01C4A5` derives the dynamic resource table via `0x026A70(4)`.
  When `RAM[0x2178]!=0`, it uses the recovered fixed `0x0BE5` table.
- The new routines are source-backed **functional native translations**,
  not a proof of retail register/stack ABI, peripheral timing or complete
  sound playback.
- `0x00A572` still calls hardware descriptor initialization
  `0x00A5B6` and `0x00A7CC`; it is **not** counted as complete.
  The parent allocator `0x01C578` still requires a coherent resource-bank
  mapping and SPG2xx playback-start sequence.

## Validation performed locally

The new module and regression source were compiled using GCC 14.2,
`-std=c++26 -Wall -Wextra -Werror -pedantic`.

- Focused optimized release tests: passed.
- Focused AddressSanitizer/UndefinedBehaviorSanitizer tests: passed.
- Prior extended native batch release regression: passed.

Fixtures exercise both dynamic/fixed banks, both indirect lookup layers,
two-word result order, 14-bit masking, hardware voice stop masking,
command staging, invalid pointers, and truncated memory spans.

The complete repository build, GitHub Actions, full CTest suite,
and original retail game replay have **not** been verified.
