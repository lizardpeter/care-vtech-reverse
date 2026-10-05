# Reconstruction and modernization targets

This repository separates reverse-engineering evidence from two future source-level outputs.

## 1. Faithful C++ reconstruction

The reconstruction target is **C++26**.

Goals:

- reproduce the retail game's observable behavior and data flow as faithfully as practical;
- preserve the recovered runtime architecture where that improves traceability:
  modes, class descriptors, event handlers, object factories, save/progress state,
  activity controllers, graphics/audio resources, and timing;
- replace anonymous reverse-engineering names with semantic C++ names only when
  the evidence is strong enough;
- retain source-address annotations so reconstructed code can always be traced
  back to ROM words/bytes and decompilation evidence;
- use modern C++26 facilities where they improve correctness/readability without
  obscuring the original behavior;
- build with the newest practical C++26-capable compiler/toolchain available at
  implementation time rather than freezing the project to an old compiler.

The C++ tree should be a **behaviorally faithful reconstruction**, not a claim
that original developer source text, comments, identifiers, or build files were
recovered verbatim.

Suggested eventual layout:

```text
reconstruction-cpp/
  CMakeLists.txt
  src/
    runtime/
    modes/
    activities/
    graphics/
    audio/
    input/
    persistence/
  include/
  tests/
  evidence/
```

## 2. Modern Rust/Vulkan rewrite

A second implementation will be a deliberate modern rewrite rather than a
source-faithful translation.

Language/toolchain policy:

- **latest stable Rust** available when the implementation is built;
- newest stable Rust edition available at that time;
- pin the exact compiler in `rust-toolchain.toml` for reproducible builds,
  while periodically advancing that pin after CI/tests pass;
- avoid nightly-only language features unless a concrete need justifies them.

Rendering/API policy:

- target **Vulkan 1.4**;
- use the latest Vulkan 1.4 registry/SDK patch available when dependencies are
  updated;
- use modern synchronization, resource management, descriptor, pipeline,
  shader, and debugging facilities where supported;
- preserve retail rendering semantics first, then allow optional enhanced
  rendering paths behind clearly separate code/settings.

For this V.Smile title, there is no DirectX API to translate. The original game
targets SunPlus SPG2xx video hardware, so the Rust/Vulkan renderer will
reimplement the recovered SPG2xx semantics on Vulkan 1.4.

For future reverse-engineered PC titles that use obsolete DirectX/OpenGL or
other legacy graphics APIs, the modernization rule is:

```text
original rendering semantics / assets / shaders
            ↓
source-neutral recovered render model
            ↓
modern Vulkan 1.4 backend
```

Do not preserve an obsolete graphics API merely for historical fidelity unless
it is useful as a reference/oracle implementation.

Suggested eventual layout:

```text
rewrite-rust/
  Cargo.toml
  rust-toolchain.toml
  crates/
    game/
    runtime/
    renderer/
    assets/
    audio/
    input/
    persistence/
    platform/
  shaders/
  tests/
```

## Shared rule: evidence before invention

Both implementations should consume the same reverse-engineering knowledge.

Every reconstructed system should maintain a chain such as:

```text
ROM offset / µ'nSP address
  -> decoded structure/function/event
  -> semantic name + evidence
  -> C++26 reconstruction
  -> Rust/Vulkan rewrite
```

If semantics are uncertain, keep the numeric/original identifier and mark the
field/function unresolved rather than inventing a name.

## Validation strategy

The C++ reconstruction is the primary behavioral reference for source-level
recovery. The Rust version is allowed to modernize implementation details but
must preserve game behavior.

Validation should eventually include:

- mode-transition equivalence;
- activity objective/difficulty constants;
- deterministic object/factory table decoding;
- save/progress bit behavior;
- audio event/sequence selection;
- graphics-resource identity and palette/tile/sprite behavior;
- input semantics;
- frame/timing-sensitive state transitions;
- screenshot/image comparisons where deterministic;
- scripted gameplay traces against emulator/reference captures.

This keeps the two codebases distinct:

**C++26 = faithful reconstruction.**

**Rust + Vulkan 1.4 = modern native rewrite.**
