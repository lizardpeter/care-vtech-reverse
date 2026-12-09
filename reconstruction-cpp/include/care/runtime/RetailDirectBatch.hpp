#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <optional>
namespace care::runtime::direct {
using Word=std::uint16_t;
using Args=std::array<Word,4>;
struct State {std::span<Word> object; std::span<Word> ram;};
// Bounds checking is an intentional host-safety difference from retail.
struct Result {bool ok{};Word value{};};
using Fn = Result (*)(State&,Args) noexcept;
// In the original, an object is a near RAM pointer passed as an argument. A
// function written against State::object is called through this: the object
// is the RAM at args[pointer_arg] (the same memory the original touches), and
// the body gets the other arguments in order (or all of them, keep_pointer).
[[nodiscard]] Result call_with_object(State& s,Args a,unsigned pointer_arg,bool keep_pointer,Fn body) noexcept;
inline constexpr std::size_t ObjectWindowWords=256;
inline constexpr std::size_t RamWords=0x8000; // RAM plus the SPG24x register window
struct Entry {std::uint32_t original_word_address;const char* category;Fn implementation;};
[[nodiscard]] Result fn_00A382(State&,Args) noexcept;
[[nodiscard]] Result fn_00A655(State&,Args) noexcept;
[[nodiscard]] Result fn_00A772(State&,Args) noexcept;
[[nodiscard]] Result fn_00A7C2(State&,Args) noexcept;
[[nodiscard]] Result fn_00ACB3(State&,Args) noexcept;
[[nodiscard]] Result fn_00CB29(State&,Args) noexcept;
[[nodiscard]] Result fn_00D9D4(State&,Args) noexcept;
[[nodiscard]] Result fn_00D9DC(State&,Args) noexcept;
[[nodiscard]] Result fn_00DA01(State&,Args) noexcept;
[[nodiscard]] Result fn_00DCF2(State&,Args) noexcept;
[[nodiscard]] Result fn_011005(State&,Args) noexcept;
[[nodiscard]] Result fn_013FF4(State&,Args) noexcept;
[[nodiscard]] Result fn_0149BD(State&,Args) noexcept;
[[nodiscard]] Result fn_014A46(State&,Args) noexcept;
[[nodiscard]] Result fn_014A4E(State&,Args) noexcept;
[[nodiscard]] Result fn_014A5E(State&,Args) noexcept;
[[nodiscard]] Result fn_014C09(State&,Args) noexcept;
[[nodiscard]] Result fn_014C30(State&,Args) noexcept;
[[nodiscard]] Result fn_014F43(State&,Args) noexcept;
[[nodiscard]] Result fn_0156B4(State&,Args) noexcept;
[[nodiscard]] Result fn_015797(State&,Args) noexcept;
[[nodiscard]] Result fn_0157A1(State&,Args) noexcept;
[[nodiscard]] Result fn_016D2A(State&,Args) noexcept;
[[nodiscard]] Result fn_016E61(State&,Args) noexcept;
[[nodiscard]] Result fn_0174DC(State&,Args) noexcept;
[[nodiscard]] Result fn_0174ED(State&,Args) noexcept;
[[nodiscard]] Result fn_018B53(State&,Args) noexcept;
[[nodiscard]] Result fn_01A94B(State&,Args) noexcept;
[[nodiscard]] Result fn_01B6A8(State&,Args) noexcept;
[[nodiscard]] Result fn_01B6E2(State&,Args) noexcept;
[[nodiscard]] Result fn_01C709(State&,Args) noexcept;
[[nodiscard]] Result fn_01C904(State&,Args) noexcept;
[[nodiscard]] Result fn_01C98E(State&,Args) noexcept;
[[nodiscard]] Result fn_01D238(State&,Args) noexcept;
[[nodiscard]] Result fn_01D77D(State&,Args) noexcept;
[[nodiscard]] Result fn_01E9BE(State&,Args) noexcept;
[[nodiscard]] Result fn_01ED63(State&,Args) noexcept;
[[nodiscard]] Result fn_01F9CA(State&,Args) noexcept;
[[nodiscard]] Result fn_01FBEE(State&,Args) noexcept;
[[nodiscard]] Result fn_020D74(State&,Args) noexcept;
[[nodiscard]] Result fn_021EB3(State&,Args) noexcept;
[[nodiscard]] Result fn_0225DC(State&,Args) noexcept;
[[nodiscard]] Result fn_022A55(State&,Args) noexcept;
[[nodiscard]] Result fn_022A5E(State&,Args) noexcept;
[[nodiscard]] Result fn_022EF1(State&,Args) noexcept;
[[nodiscard]] Result fn_023238(State&,Args) noexcept;
[[nodiscard]] Result fn_023241(State&,Args) noexcept;
[[nodiscard]] Result fn_023601(State&,Args) noexcept;
[[nodiscard]] Result fn_023988(State&,Args) noexcept;
[[nodiscard]] Result fn_02469C(State&,Args) noexcept;
[[nodiscard]] Result fn_0252C4(State&,Args) noexcept;
[[nodiscard]] Result fn_0256C7(State&,Args) noexcept;
[[nodiscard]] Result fn_025C9F(State&,Args) noexcept;
[[nodiscard]] Result fn_025CB9(State&,Args) noexcept;
[[nodiscard]] Result fn_025CD2(State&,Args) noexcept;
[[nodiscard]] Result fn_025CD9(State&,Args) noexcept;
[[nodiscard]] Result fn_025E2B(State&,Args) noexcept;
[[nodiscard]] Result fn_0265AF(State&,Args) noexcept;
[[nodiscard]] Result fn_026E62(State&,Args) noexcept;
[[nodiscard]] Result fn_027C51(State&,Args) noexcept;
[[nodiscard]] Result fn_027E63(State&,Args) noexcept;
[[nodiscard]] Result fn_0280F2(State&,Args) noexcept;
[[nodiscard]] Result fn_02818B(State&,Args) noexcept;
[[nodiscard]] Result fn_0282AE(State&,Args) noexcept;
[[nodiscard]] Result fn_02835B(State&,Args) noexcept;
[[nodiscard]] Result fn_028A27(State&,Args) noexcept;
[[nodiscard]] Result fn_028CD2(State&,Args) noexcept;
[[nodiscard]] Result fn_029469(State&,Args) noexcept;
[[nodiscard]] Result fn_029D32(State&,Args) noexcept;
[[nodiscard]] Result fn_02A4EB(State&,Args) noexcept;
[[nodiscard]] Result fn_02A5E2(State&,Args) noexcept;
[[nodiscard]] Result fn_02AA42(State&,Args) noexcept;
[[nodiscard]] Result fn_02AFA2(State&,Args) noexcept;
[[nodiscard]] Result fn_02B2AD(State&,Args) noexcept;
[[nodiscard]] Result fn_02B85E(State&,Args) noexcept;
[[nodiscard]] Result fn_02B86B(State&,Args) noexcept;
[[nodiscard]] Result fn_02B88B(State&,Args) noexcept;
[[nodiscard]] Result fn_02B897(State&,Args) noexcept;
[[nodiscard]] Result fn_02B8A3(State&,Args) noexcept;
[[nodiscard]] std::span<const Entry> functions() noexcept;
// Dispatch an original 16-bit word-address function through the native C++ registry.
// Feed the resolved handler_target_word from a retail class descriptor here.
[[nodiscard]] std::optional<Result> invoke_original(std::uint32_t original_word_address,State&,Args) noexcept;
inline constexpr std::size_t FunctionCount=79;
}
