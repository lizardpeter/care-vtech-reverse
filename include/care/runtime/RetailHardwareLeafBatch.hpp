#pragma once
#include <care/runtime/RetailDirectBatch.hpp>
#include <array>
#include <cstdint>
#include <span>
namespace care::runtime::leaf {
using Word=direct::Word;
using Args=direct::Args;
using State=direct::State;
using Result=direct::Result;
using Fn=Result (*)(State&,Args) noexcept;
struct Entry {std::uint32_t original_word;Fn implementation;};
[[nodiscard]] Result fn_00A3CD(State&,Args) noexcept;
[[nodiscard]] Result fn_00A3E4(State&,Args) noexcept;
[[nodiscard]] Result fn_00A792(State&,Args) noexcept;
[[nodiscard]] Result fn_00A7B1(State&,Args) noexcept;
[[nodiscard]] Result fn_00AC0E(State&,Args) noexcept;
[[nodiscard]] Result fn_00D9E4(State&,Args) noexcept;
[[nodiscard]] Result fn_01670C(State&,Args) noexcept;
[[nodiscard]] Result fn_017566(State&,Args) noexcept;
[[nodiscard]] Result fn_01BD3D(State&,Args) noexcept;
[[nodiscard]] Result fn_01FEC0(State&,Args) noexcept;
[[nodiscard]] Result fn_01FED6(State&,Args) noexcept;
[[nodiscard]] Result fn_02181C(State&,Args) noexcept;
[[nodiscard]] Result fn_02436B(State&,Args) noexcept;
[[nodiscard]] Result fn_024393(State&,Args) noexcept;
[[nodiscard]] Result fn_025B92(State&,Args) noexcept;
[[nodiscard]] Result fn_025BD6(State&,Args) noexcept;
[[nodiscard]] Result fn_025E17(State&,Args) noexcept;
[[nodiscard]] Result fn_025E20(State&,Args) noexcept;
[[nodiscard]] Result fn_02AD74(State&,Args) noexcept;
[[nodiscard]] Result fn_02B209(State&,Args) noexcept;
[[nodiscard]] Result fn_02B224(State&,Args) noexcept;
[[nodiscard]] Result fn_02B2D8(State&,Args) noexcept;
[[nodiscard]] Result fn_02B878(State&,Args) noexcept;
[[nodiscard]] Result fn_02BAB9(State&,Args) noexcept;
[[nodiscard]] std::span<const Entry> functions() noexcept;
inline constexpr unsigned FunctionCount=24;
}
