# Care Bears 80-092180 — original physical-voice linkage (2026-10-15)

## Source and original entrypoints

The 4 MiB LOW ROM has SHA-1 \`a27f105fe32c3bfeb0ac4d745faafe1a12859045\`.
The verified \`analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz\`
(SHA-256 \`13b8266ef5196cef52b84ae7bb866ed7c1c7dd683107e936e7a9f9f946661cb8\`)
contains the original Ghidra pseudocode:

- \`functions/01C710.c\`: physical voice stop
- \`functions/01C774.c\`: physical voice status/completion
- \`functions/01C42B.c\`: five-field channel record release (linked already)
- \`functions/01C578.c\`: allocator still unresolved (Ghidra type-propagation warning)

### Native implementation

\`reconstruction-cpp/src/audio/RetailPhysicalVoices.cpp\` now reconstructs two
**additional original-address function bodies**. \`RetailEffectScheduler::dispatch\`
and \`RetailNativeRouter\` resolve both when the existing effect-audio state is
connected. They do not require the external fallback callback.

Both routines find physical slot \`i\` using \`RAM[0x2189+i] == 0\` and
\`RAM[0x2185+i] == voice\`. The saved descriptor lives at \`0x2179+i\` and
the hardware voice/channel handle at \`0x2181+i\`. The shared Ghidra \`CARRY2\`
guard excludes descriptors in \`0x0000..0x3FFF\` and \`0x8000..0xBFFF\`;
the other two ranges proceed.

- \`0x01C710(0xFFFF)\`: no-op. \`0x01C710(0x000F)\` stops populated
  physical **slots 1 through 3** with those indices and clears their five
  state fields. A normal identified voice uses its saved hardware handle.
- \`0x01C774(0xFFFF/0x000F)\` returns \`0xFFFF\`. Missing or excluded
  slots return \`0\`. Active playback returns \`1\`. Completed playback
  runs the original linked \`0x01C42B\` cleanup and returns \`0\`.

The backend callbacks stand in for \`0x00A5A2\` (hardware stop) and
\`0x00A77F\` (completion status). The existing host \`active\` callback uses
the opposite polarity from \`0x00A77F\` (true means *still playing*).
A missing or failing callback returns an explicit \`ok=false\`, not
invented successful device behavior. Memory is bounds-checked before
normal channel operations.

## Verification

A standalone C++26 harness compiled under GCC 14.2 with
\`-Wall -Wextra -Werror -pedantic\`, ASan and UBSan and passed its
regression cases. This harness substitutes the previously verified
\`0x01C42B\` helper solely for standalone linkage.

Integrated repository CTest cases \`retail_physical_voice_tests\` and
\`retail_native_router_tests\` use the actual linked helper. Run these
through the repository build/CI; success of the isolated harness
does **not** yet establish full CMake build success or retail parity.

## Deliberate limitations

- The highly complex \`0x01C578\` allocator still calls through the
  backend from \`0x0258EA\`. Do not claim the allocator is recovered.
- The preexisting scheduler's internal \`0x025B1F\`/\`0x025B3F\` paths
  still use the compatibility callbacks rather than invoking the two
  physical bodies automatically; their original-address entrypoints
  are available through the router. Caller integration remains next.
- No SPU/IRQ timing, audio DMA, synthesized PCM, real device output,
  system ROM, or hardware behavioral trace is reconstructed here.
- Two decompiled and C++-linked source bodies are not a complete playable
  V.Smile cartridge recompile.
