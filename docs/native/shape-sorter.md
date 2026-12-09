# Native Shape Sorter checkpoint — 2026-11-25

## Implemented paths

- Original modes 0x14–0x17 through boot, main menu, Learning Zone, mode initialization, sprite/heap ownership, live scheduler, rating and post-game menu.
- Native shape launch, falling animation, catcher movement, correct/incorrect collision, score changes, target transitions and original completion rating.
- ROM-backed paired sprite rectangles for the admitted sprite families; explicit rejection of unsupported swept/wrapped/multi-box geometry. All four scene collision geometry counts are zero. This is not a general collision-engine completion claim.
- One- and two-controller logical input dispatch, including rating input. Host capability is explicitly opted in; UART controller discovery is not reconstructed.

## Reproducible validation

Configure with BUILD_TESTING and CARE_RETAIL_ROM pointing at the assembled cartridge, then run the shape_sorter_live_runtime CTest. The test boots a fresh runtime for each of four boards, two difficulties and two player counts. A deterministic logical hardware-counter fixture selects each board at the menu; after confirmation the input agent only inspects native object/sprite state and posts normalized controller events. No injected collisions, score events or gameplay state writes. The test checks real scoring-handler counter changes, sprite staging changes, heap integrity, correct rating and zero blocked/external calls.

| Configuration | Completed runs | Correct catches | Errors | Rating mode |
|---|---:|---:|---:|---|
| Easy, one player | 4 | 40 | 0 | 0x21 |
| Hard, one player | 4 | 60 | 0 | 0x21 |
| Easy, two players | 4 | 80 | 16 | 0x22 |
| Hard, two players | 4 | 120 | 0 | 0x23 |
| Total | 16 | 300 | 16 | |

Boot through rating entry: 65,708 dispatched handlers and 2,396,624 native calls. The test also checks all 16 rating exits, four fresh replays and twelve selector returns. Counts deliberately exclude these post-rating transitions.

Local GCC 14 C++26 linkage of the runtime source and generated functions succeeded. The prior Color Champion boot/replay regression also passed (29,169 handlers, 1,049,812 native calls). The collision geometry and native scene focused tests were separately checked with ASan/UBSan.

## Remaining boundaries

The host test uses a logical system ROM, logical video waits and normalized controller events; it does not claim hardware-cycle parity or a physical audio/controller driver. The Shape Sorter B7DD modal pause/back/zone flow remains unadmitted. General sprite collision geometry and unsupported animation cases remain bounded explicitly. The existing interactive Windows front end and complete packaged executable have not been verified by this checkpoint; a full-project CMake/CTest build was not performed in the partial source checkout.
