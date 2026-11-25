# Native Number Matching checkpoint — 2026-11-25

Reconstructed modes 18h and 19h, initializer 025316, deal routine 02536E,
card position helper 0255B0, frame choices 02992C/0254DE, all four
serialized scene constructors, state-write subset of selection 013C04,
acknowledgement 013EA5, rating classification, and card-slide animation
0138F7/013A33. Raw cartridge tables BD33/BD59, 2:D3CE and 2:D3D8
are used rather than replacement artwork or host random generation.

## Local GCC 14 C++26 verification

- 262,144 complete permutations (all 65,536 seeds for each of 4, 5, 6 and 10 elements).
- 1,179,648 deals across all difficulty/player-count configurations and the three progression stages.
- 7,077,888 card-background resolutions; 165,888 pair classifications.
- 5,376 actual scene constructors across 256 scene initializations.
- 256 bounded progression runs, 2,880 correct matches, 1,920 mismatches,
  576 redeals, 10,176 animation ticks and 6,912 retained sprite-position checks.
- Progression checks also passed ASan/UBSan.
- Previously built Shape Sorter full-playthrough executable rerun successfully:
  16 complete playthroughs, 16 rating exits, four replays and twelve selector returns.

## Boundary

These are cartridge-backed component/progression tests, not complete
interactive Number Matching gameplay. The test supplies cursor indices,
animation acknowledgements and a bounded test router for timers/effects.
Original cursor input, match/highlight object animations, event routing,
mode admission and teardown still need integration. No complete new
Windows build or clean full-project build was executed in this session.

## Match-effect follow-up

Original BA2C highlight and BBC2 two-stage match effect constructors and handlers are reconstructed. In 256 cartridge-backed effect scene runs, 384 highlight lifecycles, 768 paired-stage animations and 384 animation-generated 2034 acknowledgements passed in Release and ASan/UBSan builds. The test invokes recovered handlers with a bounded timer harness; the cursor-to-runtime integration remains outstanding. The Shape Sorter router was separately recompiled and the 16 full-playthrough regression passed again.
