#pragma once
#include <care/runtime/RetailExtendedBatch.hpp>
#include <optional>
namespace care::runtime::resources {
using extended::Word;
using extended::Args;
using extended::State;
using extended::Result;
using extended::Entry;
// Native callers with stack-local pointer outputs need not allocate fake
// cartridge RAM addresses. The descriptor follows 0x01C578's two bank paths.
struct SampleAddress {Word segment{},offset{};};
[[nodiscard]] std::optional<SampleAddress> resolve_sample_address(
    std::span<const Word> ram,Word descriptor) noexcept;
[[nodiscard]] std::span<const Entry> functions() noexcept;
[[nodiscard]] Result invoke(std::uint32_t address,State&,Args) noexcept;
}
