#pragma once
#include <care/runtime/RetailExtendedBatch.hpp>
namespace care::runtime::resources {
using extended::Word;
using extended::Args;
using extended::State;
using extended::Result;
using extended::Entry;
[[nodiscard]] std::span<const Entry> functions() noexcept;
[[nodiscard]] Result invoke(std::uint32_t address,State&,Args) noexcept;
}
