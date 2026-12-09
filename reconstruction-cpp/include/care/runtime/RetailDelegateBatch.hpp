#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace care::runtime::delegate {
using Word = std::uint16_t;
using Args = std::array<Word,6>;
struct Invocation { std::uint32_t target_word{}; std::span<const Word> args{}; };
using InvokeCallback = bool (*)(void*,Invocation) noexcept;
struct State { void* user{}; InvokeCallback invoke{}; };
struct Result { bool all_targets_executed{}; std::uint32_t calls_executed{}; std::uint32_t unresolved_target_word{}; };
using Function = Result (*)(State&,Args) noexcept;
struct Entry { std::uint32_t original_word_address{}; Function implementation{}; };
[[nodiscard]] Result fn_00845B(State&,Args) noexcept;
[[nodiscard]] Result fn_00A03E(State&,Args) noexcept;
[[nodiscard]] Result fn_00D7AB(State&,Args) noexcept;
[[nodiscard]] Result fn_00DFF9(State&,Args) noexcept;
[[nodiscard]] Result fn_010126(State&,Args) noexcept;
[[nodiscard]] Result fn_011288(State&,Args) noexcept;
[[nodiscard]] Result fn_012B58(State&,Args) noexcept;
[[nodiscard]] Result fn_0155FE(State&,Args) noexcept;
[[nodiscard]] Result fn_015E7E(State&,Args) noexcept;
[[nodiscard]] Result fn_017497(State&,Args) noexcept;
[[nodiscard]] Result fn_017F34(State&,Args) noexcept;
[[nodiscard]] Result fn_01BD54(State&,Args) noexcept;
[[nodiscard]] Result fn_01FE8D(State&,Args) noexcept;
[[nodiscard]] Result fn_0208E1(State&,Args) noexcept;
[[nodiscard]] Result fn_021B92(State&,Args) noexcept;
[[nodiscard]] Result fn_023C9F(State&,Args) noexcept;
[[nodiscard]] Result fn_024364(State&,Args) noexcept;
[[nodiscard]] Result fn_028349(State&,Args) noexcept;
[[nodiscard]] Result fn_0287DE(State&,Args) noexcept;
[[nodiscard]] Result fn_029DCF(State&,Args) noexcept;
[[nodiscard]] Result fn_02B9DA(State&,Args) noexcept;
[[nodiscard]] std::span<const Entry> functions() noexcept;
inline constexpr std::size_t FunctionCount=21;
} // namespace care::runtime::delegate
