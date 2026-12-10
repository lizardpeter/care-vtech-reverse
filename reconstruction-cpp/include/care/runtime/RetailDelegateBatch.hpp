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
// memory: the whole word space (RAM, registers, then the cartridge) as
// NativeHostSession provides it, for routines that read or write RAM around
// their calls. Accessed through care::runtime::NearMemory, so addresses are
// 16-bit and cartridge writes are ignored, as on the hardware.
struct State { void* user{}; InvokeCallback invoke{}; std::span<Word> memory{}; };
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
[[nodiscard]] Result fn_00F914(State&,Args) noexcept;
[[nodiscard]] Result fn_010118(State&,Args) noexcept;
[[nodiscard]] Result fn_012062(State&,Args) noexcept;
[[nodiscard]] Result fn_014DF4(State&,Args) noexcept;
[[nodiscard]] Result fn_016BD3(State&,Args) noexcept;
[[nodiscard]] Result fn_017F26(State&,Args) noexcept;
[[nodiscard]] Result fn_01AF4E(State&,Args) noexcept;
[[nodiscard]] Result fn_01F204(State&,Args) noexcept;
[[nodiscard]] Result fn_01F5C0(State&,Args) noexcept;
[[nodiscard]] Result fn_01FAFB(State&,Args) noexcept;
[[nodiscard]] Result fn_0218B4(State&,Args) noexcept;
[[nodiscard]] Result fn_02215B(State&,Args) noexcept;
[[nodiscard]] Result fn_024431(State&,Args) noexcept;
[[nodiscard]] Result fn_0247FC(State&,Args) noexcept;
[[nodiscard]] Result fn_025081(State&,Args) noexcept;
[[nodiscard]] Result fn_025633(State&,Args) noexcept;
[[nodiscard]] Result fn_025EE4(State&,Args) noexcept;
[[nodiscard]] Result fn_02620C(State&,Args) noexcept;
[[nodiscard]] Result fn_026410(State&,Args) noexcept;
[[nodiscard]] Result fn_02672E(State&,Args) noexcept;
[[nodiscard]] Result fn_026CEF(State&,Args) noexcept;
[[nodiscard]] Result fn_027435(State&,Args) noexcept;
[[nodiscard]] Result fn_027678(State&,Args) noexcept;
[[nodiscard]] Result fn_02790E(State&,Args) noexcept;
[[nodiscard]] Result fn_027B72(State&,Args) noexcept;
[[nodiscard]] Result fn_0280E4(State&,Args) noexcept;
[[nodiscard]] Result fn_02866B(State&,Args) noexcept;
[[nodiscard]] Result fn_028F62(State&,Args) noexcept;
[[nodiscard]] Result fn_0293B6(State&,Args) noexcept;
[[nodiscard]] Result fn_029A7A(State&,Args) noexcept;
[[nodiscard]] Result fn_029AF3(State&,Args) noexcept;
[[nodiscard]] Result fn_029CAD(State&,Args) noexcept;
[[nodiscard]] Result fn_029DC1(State&,Args) noexcept;
[[nodiscard]] Result fn_02A32A(State&,Args) noexcept;
[[nodiscard]] Result fn_02A6C2(State&,Args) noexcept;
[[nodiscard]] Result fn_02A8A8(State&,Args) noexcept;
[[nodiscard]] Result fn_02A9BF(State&,Args) noexcept;
[[nodiscard]] Result fn_02AB54(State&,Args) noexcept;
[[nodiscard]] Result fn_02AC57(State&,Args) noexcept;
[[nodiscard]] Result fn_02AD56(State&,Args) noexcept;
[[nodiscard]] Result fn_02B105(State&,Args) noexcept;
[[nodiscard]] Result fn_02B1A6(State&,Args) noexcept;
[[nodiscard]] Result fn_02B3C0(State&,Args) noexcept;
[[nodiscard]] Result fn_02B5CF(State&,Args) noexcept;
[[nodiscard]] Result fn_02B673(State&,Args) noexcept;
[[nodiscard]] Result fn_02B6F1(State&,Args) noexcept;
[[nodiscard]] Result fn_02B782(State&,Args) noexcept;
[[nodiscard]] Result fn_02B810(State&,Args) noexcept;
[[nodiscard]] Result fn_0137EB(State&,Args) noexcept;
[[nodiscard]] Result fn_01A900(State&,Args) noexcept;
[[nodiscard]] Result fn_02AF3E(State&,Args) noexcept;
[[nodiscard]] Result fn_00A014(State&,Args) noexcept;
[[nodiscard]] Result fn_00A118(State&,Args) noexcept;
[[nodiscard]] Result fn_00A165(State&,Args) noexcept;
[[nodiscard]] Result fn_00AF6B(State&,Args) noexcept;
[[nodiscard]] Result fn_012CD8(State&,Args) noexcept;
[[nodiscard]] Result fn_01A6B0(State&,Args) noexcept;
[[nodiscard]] Result fn_01B6B1(State&,Args) noexcept;
[[nodiscard]] Result fn_01D21B(State&,Args) noexcept;
[[nodiscard]] Result fn_01E467(State&,Args) noexcept;
[[nodiscard]] Result fn_021816(State&,Args) noexcept;
[[nodiscard]] Result fn_023207(State&,Args) noexcept;
[[nodiscard]] Result fn_0236BB(State&,Args) noexcept;
[[nodiscard]] Result fn_025800(State&,Args) noexcept;
[[nodiscard]] Result fn_0295B9(State&,Args) noexcept;
[[nodiscard]] Result fn_0295EC(State&,Args) noexcept;
[[nodiscard]] Result fn_02B848(State&,Args) noexcept;
[[nodiscard]] Result fn_02BA5D(State&,Args) noexcept;
[[nodiscard]] Result fn_02BA83(State&,Args) noexcept;
[[nodiscard]] Result fn_01233A(State&,Args) noexcept;
[[nodiscard]] std::span<const Entry> functions() noexcept;
inline constexpr std::size_t FunctionCount=91;
} // namespace care::runtime::delegate
