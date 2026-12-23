#pragma once
// The enhanced build's changes to the game itself. Each function here replaces
// the original at its address; records/patches.tsv says what and why, and
// enhanced-rust/crates/game/src/patches.rs has the same ones.
#include <care/machine/NativeMachine.hpp>

namespace care::enhanced {
[[nodiscard]] std::span<const machine::HandWritten> patches();
}
