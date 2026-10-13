# C++26 faithful reconstruction

This tree is the source-level reconstruction of **Care Bears: A Lesson in Caring**.

It is intentionally evidence-first: code is added here only after the corresponding ROM behavior is sufficiently recovered to give it a stable semantic name. Unknown fields and events remain numeric or explicitly generic until they are proven.

This is **not** claimed to be the developer's verbatim original source. Names, comments, file layout, and types that were stripped by compilation cannot be recovered literally. The goal is a clean, behaviorally faithful C++26 reconstruction whose important values and state transitions can be traced back to the µ'nSP ROM.

## Language level

The project targets **C++26**. Use the newest practical conforming toolchain rather than freezing the reconstruction to an older compiler.

## Current reconstructed surface

### Runtime and flow

- complete typed runtime mode domain `0x00..0x26`, with unresolved/internal modes named conservatively;
- typed semantic class IDs for the proven root/menu/feedback/audio-test/activity controller classes;
- a C++ parser for the retail class-descriptor format, including constructor/destructor slots, explicit null handler pairs, and event-dispatch lookup;
- a word-addressed ROM view plus the exact 39 × 10-word runtime mode registry and zero-terminated three-word spawn-list parser;
- the public-mode-ID → non-ordered registry record → per-mode resource-table join used by the retail mode loader;
- the `B4D4` five-word menu header, six-word choice records, far-pointer target lists, and `N=0` special-action representation;
- the `B448` five-entry Learning Adventure selector state and its proven activity/completion/mode-family mapping;
- opaque retail object handles and proven object services `0x212CC` create, `0x212BB` bulk teardown, and `0x21338` owned-child release, without guessing the handle-table encoding;
- instance-preserving per-mode object slots, construction manifests, in-memory object sets, event-dispatch plans, release/destruction plans, and full old-mode → new-mode transition plans while keeping retail handle bits opaque;
- shared event-dispatch service `0x1C278` represented with payload words intentionally raw until its register/stack ABI is proven;
- raw `0x2034` targeted-command contract (target key + unresolved subcommand/state), including observed menu values 4/5/6 without assigning a premature semantic event name;
- exact V.Smile button-code → runtime-event decoding and the Learning Zone IOC5 gate at `0x2B8A3` / GPIO Port C `0x3D0B & 0x20`;
- shared `0x2014/0x2015` activation state and the verified hot-event receiver census;
- Learning Zone selector routing, including resolved Number Matching `0x18` single-player / `0x19` two-player selection from persistent bit `0x0002`;
- a source-level `BB62` transition phase model and an end-to-end transition execution plan joining old-object release, destructor targets, root-only `0x0102/0x0100` boundaries, new-mode construction, and final `0x201A` broadcasts;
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
- conservative startup/system-ROM resource VM decoder for the opcodes with proven operand widths; unresolved opcode contracts stop decoding rather than guessing stream length.

### Activities

- Friend Bear Matching: dedicated runtime contract, `9 / 15` pairs, exact globals `0x0028/0x002A`, and exact completion compare at `0x21A96`;
- Share Bear: dedicated procedural runtime contract for `0x1129B -> 0x11609/0x117DF -> B500`, recovered `12 / 18` kite objective, raw `0x0080/0x0081/0x0093` state, and proven emitted events;
- Tenderheart Bear: dedicated runtime contract, `4 / 6` missing colors, `BD91/B5AB/B6BD`, and shared state block `0x0008..0x0011`;
- Bedtime Bear: dedicated runtime contract, exact `0x1E5C4` requested-number generator, global `0x0057`, and `8..10 / 11..20` ranges;
- Funshine Bear: dedicated runtime contract for modes `0x06/0x08`, controller `BAEA`, target global `0x0020`, and `12 / 16` letters;
- Alphabet Adventure: dedicated runtime contract for `BD1F` / initializer `0x2AD74`, `10 / 15` target, and one/two-player `0x008A/0x008B` progress slots;
- Number Matching: dedicated runtime contract for `BA2C/BBC2`, initializer `0x25316`, player setup `0x2536E`, `6 / 9` pairs, and resolved `0x18` one-player / `0x19` two-player routing;
- Color Champion: dedicated runtime contract with difficulty init `0x17E39`, exact `0x0034 == 0x0033` comparison at `0x181A2`, continuation event `0x200F`, completion path `0x18469`, paired player state, and `0x0045 = 4 / 1` initialization;
- exact mode families for all nine retail learning activities;
- exact Learning Zone rating formulas and common `0x295B9` code-to-rating-mode mapper for Alphabet, Number Matching, Shape Sorter, and Color Champion;
- exact per-mode resource pointer-table decoding and both serialized object loader formats (`0x4443` compact-head and `0x4643` seven-word), preserving resource type, X/Y placement, config/state, unresolved field 4, and class descriptor.

Shape Sorter now has a source-level runtime-family model: modes `0x14..0x17`, common initializer `0x2B4B5`, one `BE45` companion plus four `BAB8` falling objects, and still-raw events `0x2004/0x2010`. Their narrower event semantics remain intentionally unresolved.

### Audio

- exact 27-sequence / 298-voice-SFX / 325-entry combined pointer-table model;
- 35 instrument/sample objects plus one ToneMaker object;
- 100-slot runtime audio-service count;
- hidden-test `0x8000..0x801A` sequence-ID mapping;
- hidden sound-test music row maps every `0x8000..0x801A` ID directly to its exact retail SunMidi byte span through the combined pointer table;
- faithful standard mono IMA ADPCM decoder, low nibble first, zero predictor/index;
- `SunplusTech.02.` voice header parser with the mirrored-size invariant and exact `0x28` payload boundary;
- whole-bank voice/SFX locator validating the complete 298-object physical chain;
- exact 27 retail sequence byte ranges;
- a faithful SunMidi/SunMidiAr structural parser preserving unresolved upper-byte/DT fields;
- checked-in corpus invariants: 7,979 notes, 3,053 durations, 144 program changes, 27 tempos, zero unknown words, observed channels `{0,1,2,3,4,5,9}`, and program selectors `0..13`.

## Graphics

- typed SPG2xx Page 1/Page 2, blend/fade/TV, segment, sprite, IRQ, and DMA register addresses;
- exact page BPP, dimensions, flip, palette, enable, bitmap/wallpaper/register-set, row-scroll, compression, HiColor, blend, priority, and sprite-control masks;
- exact segment-register → graphics-word-base conversion and tile → scanline word-address calculation;
- MSB-first 2/4/6/8-bpp indexed pixel decoding, including cross-byte 6-bpp;
- exact SPG2xx RGB555 palette format: bit 15 transparency, R=14..10, G=9..5, B=4..0, plus hardware 5→8-bit channel expansion;
- packed-index → aligned palette index → RGB555/RGB888/transparency decoding;
- exact four-level 25/50/75/100% 5-bit-channel blend behavior and transparent-pixel compositing;
- exact 4-word sprite records, center-relative/direct coordinate modes, dimensions, priority, palette, flips and blending;
- exact per-tile extended-attribute layout (palette, X/Y flip, blend), 512×256 page tile addressing, signed row-scroll behavior, wallpaper lookup, and Page1 → Page2 → sprites composition order for priorities 0..3;
- executable 320-pixel transparent scanline composition with 9-bit horizontal wrapping/clipping;
- end-to-end Page 1/Page 2/sprite scanline rendering from tilemaps, packed per-tile attributes, logical graphics bytes, palette RAM, sprite RAM, and the proven four-priority hardware composition order;
- the indexed tile-page renderer explicitly rejects bitmap, HiColor, horizontal-compression, and vertical-compression modes until their distinct hardware fetch semantics are reconstructed, preventing plausible-but-wrong fallback rendering;
- source-level scene address manifests for the proven `DS=0x3F:[0xFFC2..0xFFC4]` palette-table/graphics roots, including exact palette descriptor slot addresses, proven offset/segment descriptor order, and tile ROM spans;
- proven full 256-word palette upload and 16-word palette-bank upload plans;
- exact 256-word scroll-RAM clear operation;
- proven Page 1/Page 2 initial control values, enable/disable behavior, and video-shutdown zero state.

## Still intentionally unresolved

- the narrower source-level name and remaining payload/action contract for event `0x2034`; the BB92 resource-type → receiver-key mapping and menu target keys are now proven;
- gameplay events such as `0x2004`, `0x2010`, `0x2016`, `0x2028`, and `0x200B`;
- exact Share/Funshine variant-selection semantics beyond the already-proven mode families;
- the full Shape Sorter state machine;
- exact semantic names for hidden sound-test namespaces `0x2000..0x218C` and `0xC000..0xC01F`;
- remaining SunMidi command-field semantics and the candidate program-to-instrument remap (a dedicated xref proof probe now targets the candidate table at LOW `0x1017D8`);
- exact live Care Bears scene-to-ROM manifests: the SPG2xx address/render pipeline and palette-descriptor offset/segment order are reconstructed, but the active V.Smile bank values behind `DS=0x3F:[0xFFC2..0xFFC4]` and the game-side data-driven page/tilemap/sprite bindings still need proof;
- complete runtime object implementations and per-class event-handler bodies.

## Linked native implementations (October 12, 2026)

The CMake `care_runtime` target is now a **STATIC** library rather than an
`INTERFACE`-only collection of C++ headers. Real linked implementations live
in `src/graphics/RetailGraphicsServices.cpp` and
`src/activities/ShapeSorterRuntime.cpp`.

The current bounded original-routine reconstructions include:

- `0x1A107` word fill; `0x1A10F` 256-color palette transfer; `0x1A127`
  16-color palette-bank transfer, with segmented 16-bit source offset wrapping;
- `0x1A388` palette transparent-bit write; `0x1A396` palette word write;
  `0x1A3A4` / `0x1A3B5` Page 1/2 disable;
  `0x1A3D0` / `0x1A3DF` Page 2/1 priority-bit update;
- the verified register-level portion of `0x25C9F` video IRQ disable/ack;
  the confirmed subset of `0x1A145` video initialization;
  and the **post-DMA register state** of `0x286D5` (not its DMA wait);
- `BAB8` handler `0x27F77` child-handle field copy, `0x27E98`'s
  proven `0x2010` payload emission, and `B8E1` handler `0x232BD`'s
  indexed coordinator-word write.

These are executable native C++ operations, **not** a complete replacement
for the original µ'nSP functions wherever a routine has additional as-yet
unresolved register effects. In particular, the `0x2010` event's two-word
routing context remains unknown; the native handler only consumes its proven
four-word payload.

`retail_graphics_services_tests` and `shape_sorter_handler_tests` exercise
the linked objects separately from the existing `runtime_model_tests`.
ROM constants and function addresses were checked against the known-good
LOW/HIGH hashes; a complete CMake/CTest run must still be reported separately
from static code and ROM checks.

**Progress accounting:** recording a routine or compiling one bounded handler
does not imply every instruction and side effect of the original routine is
recovered. Maintain separate counts for observed entrypoints, decompiled
functions, implemented function bodies, linked native functions, and
retail-behavior-verified functions. No full-cartridge completion percentage is
inferred from those categories.

### Bulk original-function evidence extraction

The new `tools/build_function_packets.py` uses the verified LOW chip, known
class-descriptor methods, and reachable direct-call targets to produce a
deterministic function work queue. It writes bounded `shard-*.json` files
plus an indexed `manifest.json`, keeping all µ'nSP word addresses and raw
instruction bytes available for later decompiler/C++ cross-reference.

```bash
python tools/build_function_packets.py \
  "Care Bears - A Lesson in Caring 92180(US) [TWO CHIP] LOW.bin" \
  --out build/care-functions --shard-size 48
```

A direct ROM-side independent check found **95 class descriptors**, **645
distinct constructor/destructor/handler entrypoints**, and **565 distinct
raw far-call targets** in the classified window. Their combined set with
three bootstrap roots contains 1,202 candidate entries *before reachable-CFG
filtering*. Raw matches may include data and are not automatically accepted as
functions. Packet generation, Ghidra pseudocode conversion, source-body
reconstruction, linking, and behavioral validation remain distinct stages.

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
