#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace care::runtime::evidence {
using Word = std::uint16_t;
using Args = std::array<Word,4>;
struct State { std::span<Word> object; std::span<Word> ram; };
struct Result { bool ok{}; Word value{}; };
using Fn = Result (*)(State&, Args) noexcept;
struct Entry { std::uint32_t original_word; Fn implementation; std::uint8_t arity; };
[[nodiscard]] std::span<const Entry> functions() noexcept;
[[nodiscard]] Result dispatch(std::uint32_t original_word, State&, Args) noexcept;
} // namespace care::runtime::evidence
