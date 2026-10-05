# C++26 faithful reconstruction

This tree is the source-level reconstruction of **Care Bears: A Lesson in Caring**.

It is intentionally evidence-first: code is added here only after the corresponding ROM behavior is sufficiently recovered to give it a stable semantic name. Unknown fields and events remain numeric or explicitly generic until they are proven.

This is **not** claimed to be the developer's verbatim original source. Names, comments, file layout, and types that were stripped by compilation cannot be recovered literally. The goal is a clean, behaviorally faithful C++26 reconstruction whose important values and state transitions can be traced back to the µ'nSP ROM.

## Language level

The project targets **C++26**. Use the newest practical conforming toolchain rather than freezing the reconstruction to an older compiler.

## Current reconstructed surface

### Runtime and flow

- complete typed runtime mode domain `0x00..0x26`, with unresolved/internal modes named conservatively;
- proven shared lifecycle/input event IDs and the exact five-event mode-transition lifecycle;
- typed `0x2003` mode-transition request while its control-bit semantics remain raw;
- persistent settings/progress word `0x21FD`: difficulty, one/two-player, music, Continue, and five Adventure completion bits;
- main-menu Learning Adventure / Learning Zone / Options routing;
- New Game / Continue routing and progress establishment;
- Adventure and Learning Zone difficulty mutations;
- Learning Zone one/two-player selection and the IOC5-backed platform gate;
- music On/Off mutation and return to main menu;
- exact Learning Adventure completion-bit writes and activity-specific `0x01..0x04` interstitial ordering;
- four shared result/rating categories and feedback-mode mapping;
- exact directional input masks;
- hidden audio-test entry guard and exact row ranges.

### Activities

- Friend Bear Matching: `9 / 15` pairs and exact live-vs-target completion;
- Share Bear: recovered `12 / 18` kite objective;
- Tenderheart Bear: `4 / 6` missing colors;
- Bedtime Bear: exact `8..10 / 11..20` requested-number generator;
- Funshine Bear: `12 / 16` letters;
- Alphabet Adventure: `10 / 15` target and one/two-player progress slots;
- Number Matching: `6 / 9` pairs and one/two-player setup passes;
- Color Champion: `6 / 10` rounds, exact completion equality, paired player state, and `0x0045 = 4 / 1` initialization;
- exact mode families for all nine retail learning activities.

Shape Sorter is mapped to its four runtime variants and falling-object controller family, but its full state machine is still being reconstructed.

### Audio

- exact 27-sequence / 298-voice-SFX / 325-entry combined pointer-table model;
- 35 instrument/sample objects plus one ToneMaker object;
- 100-slot runtime audio-service count;
- hidden-test `0x8000..0x801A` sequence-ID mapping;
- faithful standard mono IMA ADPCM decoder, low nibble first, zero predictor/index;
- `SunplusTech.02.` voice header parser with the mirrored-size invariant and exact `0x28` payload boundary.

## Still intentionally unresolved

- the narrower source-level name and complete payload contract for event `0x2034`;
- gameplay events such as `0x2004`, `0x2010`, `0x2016`, `0x2028`, and `0x200B`;
- exact Share/Funshine variant-selection semantics beyond the already-proven mode families;
- the full Shape Sorter state machine;
- exact semantic names for hidden sound-test namespaces `0x2000..0x218C` and `0xC000..0xC01F`;
- remaining SunMidi command-field semantics and the candidate program-to-instrument remap;
- graphics/runtime object implementations and complete per-class event handlers.

## Build

~~~bash
cmake -S reconstruction-cpp -B build/reconstruction-cpp -DBUILD_TESTING=ON
cmake --build build/reconstruction-cpp --parallel
ctest --test-dir build/reconstruction-cpp --output-on-failure
~~~

The GitHub Actions workflow is currently manual-only because hosted jobs for this private repository are failing before GitHub assigns a runner. Local C++26 smoke builds are being used in the meantime.

## Traceability rule

Every reconstructed behavior should preserve this chain:

~~~text
retail address / structure
    -> recovered behavior
    -> evidence/confidence
    -> semantic C++ type or function
~~~

If any link is missing, keep the retail identifier raw until it is proven.
