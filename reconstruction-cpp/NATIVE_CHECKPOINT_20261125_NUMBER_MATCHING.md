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

## Live original-runtime integration

Modes 18h/19h are now reached through original startup and Learning Zone selection, using their original 14/28 serialized records and seven top-level spawns. B1C1 cursor input, first/cancel/mismatch/match events, BA2C and BBC2 animation routing, 2034 acknowledgements, progress meter, redeal slide, first-finisher celebration, rating, modal pause/resume and original replay/exit paths are connected to the live registry and scheduler. No gameplay-state mutations or injected acknowledgement events in the integration test; the agent reads native board/cursor state and posts normalized keys. Both finishing orders and different mistake counts were exercised.

Local GCC 14 C++26 optimized linked runtime: **18/18 complete Number Matching playthroughs**, 225 correct matches, 42 incorrect matches, 45 redeals, 35,967 dispatched handlers and 1,180,361 native invocations (including rating exits, fresh replays and modal/menu return checks); zero external calls and zero blocked handlers. The tests pause a match animation, verify rendering, nonzero reconstructed PCM and heap integrity, then replay and exit through the original modal. Existing 16/16 Shape Sorter full playthroughs and original Color Champion boot-through-play regression passed after recompiling the modified router.

Actual X11 window with XTest keyboard messages under Xvfb: reached mode 19h, both controller cursors responded, live pixels changed, original pause modal and difficulty return worked. 2,224 quanta, 1,116 handlers, 24,378 native calls, zero external calls, zero PCM bridge errors. The virtual SDL endpoint is not physical audio verification. Original hardware timing, combined-direction cursor switch arms, complete clean build and Windows execution remain unverified. The earlier component-only boundary is superseded for these admitted live paths.
