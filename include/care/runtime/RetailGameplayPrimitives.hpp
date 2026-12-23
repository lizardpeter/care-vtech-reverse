#pragma once

#include <cstdint>
#include <optional>
#include <span>

namespace care::runtime::primitives {
using Word = std::uint16_t;

// Independent implementations of the listed µ'nSP retail word-address bodies.
// Host-side bounds checks avoid undefined memory accesses.
[[nodiscard]] Word zero_0113a0() noexcept;
[[nodiscard]] Word zero_027204() noexcept;
[[nodiscard]] Word one_02b858() noexcept;
[[nodiscard]] std::optional<Word> read_first_02b24a(std::span<const Word>) noexcept;
[[nodiscard]] bool conditional_write_016aa3(Word condition,std::span<Word> dest,Word value) noexcept;
[[nodiscard]] bool clear_feedback_00fa12(std::span<Word> object,Word expected,Word flag) noexcept;
[[nodiscard]] bool advance_state_012e6b(std::span<Word> object) noexcept;
[[nodiscard]] bool push_pair_025699(std::span<Word> object,Word a,Word b,Word index) noexcept;
[[nodiscard]] Word blend_rgb555_01a30b(Word from,Word to,Word step) noexcept;
} // namespace care::runtime::primitives
