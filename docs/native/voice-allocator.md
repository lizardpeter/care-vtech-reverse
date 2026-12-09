# Physical voice allocation evidence — 2026-10-15

Recovered from verified LOW-ROM Ghidra archive.

The original function 0x01C578 has an explicit type propagation warning.
Its channel-selection branch is now implemented as a helper, with free slot
scanning, idle channel reuse and three distinct priority replacement policies.
This does NOT reconstruct the original complete allocator or its resource
bank decoding and playback start sequence.

Original function 0x01C4FD now implements physical voice replacement and
tracks old voice 0x219B, preserving the physical channel across linked
0x01C710 stop and channel record updates.

Original function 0x00A77F implements the original mask predicate with
0x3D2F reset and 16-bit wrapped logical memory-table address.
Correct physical ROM and device memory mapping is still required for
hardware equivalence.

Two addresses are routed through the existing audio backend and unified router.
0x01C578 is deliberately not advertised as a completed original entrypoint.

Focused GCC 14.2 C++26 Release and ASan/UBSan tests passed in a standalone
audio environment, including linked stop/cleanup logic. CMake and router tests
have been added to source but a full integrated build and gameplay replay
have not been verified. Source behavior and exact register ABI remain separate
verification milestones.
