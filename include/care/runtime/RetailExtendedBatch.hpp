#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace care::runtime::extended {
using Word = std::uint16_t;
using Args = std::array<Word, 8>;
struct State {
    std::span<Word> object;
    std::span<Word> ram;
};
struct Result {
    bool ok{};
    Word value{};
};
using Function = Result (*)(State&, Args) noexcept;
struct Entry {
    std::uint32_t original_word;
    std::uint8_t arity;
    Function implementation;
};
[[nodiscard]] std::span<const Entry> functions() noexcept;
[[nodiscard]] Result dispatch(std::uint32_t original_word, State&, Args) noexcept;
} // namespace care::runtime::extended
