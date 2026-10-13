#pragma once
#include <array>
#include <cstdint>
#include <span>
namespace care::runtime::activity {
using Word=std::uint16_t;
using Arguments=std::array<Word,4>;
struct External{
 void* user{};
 bool (*invoke)(void*,std::uint32_t,std::span<const Word>,Word*) noexcept{};
};
struct State{std::span<Word> object{};External external{};};
struct Result{bool completed{};std::uint32_t completed_calls{};std::uint32_t unresolved_target{};};
using Function=Result (*)(State&,Arguments) noexcept;
struct Entry{std::uint32_t original_word_address{};Function implementation{};};
// Address-specific implementations, not no-op stubs. Missing callees fail.
[[nodiscard]] Result fn_0217D5(State&,Arguments) noexcept;
[[nodiscard]] Result fn_0217F2(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021886(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021BF0(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021C11(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021C56(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021DDF(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021DEF(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021E06(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021EBC(State&,Arguments) noexcept;
[[nodiscard]] Result fn_021EE8(State&,Arguments) noexcept;
[[nodiscard]] std::span<const Entry> functions() noexcept;
inline constexpr std::size_t FunctionCount=11;
} // namespace care::runtime::activity
