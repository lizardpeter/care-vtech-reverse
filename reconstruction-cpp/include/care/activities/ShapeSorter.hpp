#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::activities {

inline constexpr std::uint32_t ShapeSorterInitializerWord = 0x2B4B5;
inline constexpr std::uint16_t ShapeSorterCompanionDescriptorWord = 0xBE45;
inline constexpr std::uint16_t ShapeSorterFallingDescriptorWord =
    care::runtime::to_underlying(care::runtime::ClassId::ShapeSorterFallingObject);

inline constexpr std::uint8_t ShapeSorterFallingObjectCount = 4;

// These event IDs are deliberately left semantically raw until the dedicated
// sender/receiver probe proves their narrower contracts.
inline constexpr std::uint16_t ShapeSorterEvent2004 = 0x2004;
inline constexpr std::uint16_t ShapeSorterEvent2010 = 0x2010;

// Shared state read by the falling-object family. The exact field names remain
// unresolved, so addresses stay explicit.
inline constexpr std::uint16_t ShapeSorterSharedStateWord0 = 0x0010;
inline constexpr std::uint16_t ShapeSorterSharedStateWord1 = 0x0011;

inline constexpr std::array<care::runtime::ModeId, 4> ShapeSorterModes{
    care::runtime::ModeId::ShapeSorterA,
    care::runtime::ModeId::ShapeSorterB,
    care::runtime::ModeId::ShapeSorterC,
    care::runtime::ModeId::ShapeSorterD,
};

struct ShapeSorterRuntimeLayout final {
    care::runtime::ModeId mode{};
    std::uint16_t companion_descriptor_word{};
    std::uint16_t falling_descriptor_word{};
    std::uint8_t falling_object_count{};
};

[[nodiscard]] constexpr bool is_shape_sorter_mode(
    care::runtime::ModeId mode
) noexcept {
    for (const auto candidate : ShapeSorterModes) {
        if (candidate == mode) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] constexpr ShapeSorterRuntimeLayout
shape_sorter_runtime_layout(care::runtime::ModeId mode) noexcept {
    return {
        .mode = mode,
        .companion_descriptor_word = ShapeSorterCompanionDescriptorWord,
        .falling_descriptor_word = ShapeSorterFallingDescriptorWord,
        .falling_object_count = ShapeSorterFallingObjectCount,
    };
}

} // namespace care::activities
