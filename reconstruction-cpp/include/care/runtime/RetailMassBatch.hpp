#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace care::runtime::mass {
using Word = std::uint16_t;
using Args = std::array<Word, 4>;
struct State { std::span<Word> ram; };
struct Result { bool ok{}; std::uint32_t value{}; };
using Fn = Result (*)(State&, Args) noexcept;
struct Entry { std::uint32_t original_word; Fn implementation; };
[[nodiscard]] std::span<const Entry> functions() noexcept;
[[nodiscard]] Result dispatch(std::uint32_t word, State&, Args) noexcept;
}
