# C++26 faithful reconstruction

This tree is the source-level reconstruction of **Care Bears: A Lesson in Caring**.

It is intentionally evidence-first: code is added here only after the
corresponding ROM behavior is sufficiently recovered to give it a stable
semantic name. Unknown fields and events stay numeric in the reverse-engineering
documents until they are proven.

This is **not** claimed to be the developer's verbatim original source. Names,
comments, file layout, and types that were stripped by compilation cannot be
recovered literally. The goal is a clean, behaviorally faithful C++26 source
reconstruction whose important values and state transitions can be traced back
to the µ'nSP ROM.

## Language level

The project targets **C++26** and requires a compiler/toolchain with C++26
language mode. The exact compiler version is not frozen permanently; use the
newest practical conforming toolchain and keep CI reproducible.

## Current reconstructed surface

The initial source model already contains:

- exact runtime mode IDs;
- named controller/lifecycle event IDs that have been proven from send/receive
  paths;
- the persistent settings/progress word at retail global `0x21FD`;
- Easy/Difficult, one-/two-player, music-enabled, Continue, and all five
  Learning Adventure completion bits;
- the four-tier common activity rating-mode mapping;
- proven Easy/Difficult objective constants for Friend, Tenderheart, Bedtime,
  Funshine, Alphabet Adventure, Number Matching, and Color Champion;
- typed state for Friend progress, Bedtime requested-number selection,
  Alphabet paired-player progress, and Color Champion round progress.

Systems are deliberately not filled with placeholders merely to make the tree
look complete.

## Build

```bash
cmake -S reconstruction-cpp -B build/reconstruction-cpp -DBUILD_TESTING=ON
cmake --build build/reconstruction-cpp
ctest --test-dir build/reconstruction-cpp --output-on-failure
```

## Traceability

Examples:

- `PersistentState::DifficultyMask == 0x0001` corresponds to retail global
  `0x21FD` and is read by the proven activity difficulty branches.
- `FriendMatchingState::current_pair_index` corresponds to global
  `0x0028`; `target_pairs` corresponds to `0x002A`.
- `ColorChampionState::completed_rounds` corresponds to `0x0034` and is
  compared directly to target `0x0033` at µ'nSP word `0x181A2`.
- `EventId::AudioSlotReleased == 0x0103` is emitted by the recovered
  audio-slot release path and consumed throughout queued narration/effect
  state machines.

See the repository's `docs/` and `analysis/92180-us/` for the evidence
behind each reconstructed subsystem.
