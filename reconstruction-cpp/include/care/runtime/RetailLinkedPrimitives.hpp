#pragma once
#include <array>
#include <cstdint>
#include <span>
namespace care::runtime::linked {
using Word = std::uint16_t;
struct State { std::span<Word> ram; };
using Args = std::array<Word, 4>;
struct Result { bool ok{}; Word value{}; };
using Function = Result (*)(State&, Args) noexcept;
struct Entry { std::uint32_t word; Function function; };
[[nodiscard]] Result fn_0160B7(State&, Args) noexcept;
[[nodiscard]] Result fn_017518(State&, Args) noexcept;
[[nodiscard]] Result fn_017526(State&, Args) noexcept;
[[nodiscard]] Result fn_01A388(State&, Args) noexcept;
[[nodiscard]] Result fn_01A396(State&, Args) noexcept;
[[nodiscard]] Result fn_01A3C6(State&, Args) noexcept;
[[nodiscard]] Result fn_01A67B(State&, Args) noexcept;
[[nodiscard]] Result fn_01C42B(State&, Args) noexcept;
[[nodiscard]] Result fn_01C546(State&, Args) noexcept;
[[nodiscard]] Result fn_01FF22(State&, Args) noexcept;
[[nodiscard]] std::span<const Entry> functions() noexcept;
[[nodiscard]] Result invoke(std::uint32_t word, State&, Args) noexcept;
} // namespace care::runtime::linked
