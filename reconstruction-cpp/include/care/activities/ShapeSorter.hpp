#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <care/runtime/ObjectRuntime.hpp>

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


inline constexpr std::uint32_t ShapeSorterSpawnListWord = 0x2CB67;
inline constexpr std::uint16_t ShapeSorterCompanionArg0 = 0x0101;
inline constexpr std::uint16_t ShapeSorterCompanionArg1 = 0x0000;

struct ShapeSorterSpawnView final {
    care::runtime::ModeId mode{};
    care::runtime::SpawnObjectConstructionPlan companion{};
    std::array<
        care::runtime::SpawnObjectConstructionPlan,
        ShapeSorterFallingObjectCount
    > falling{};
};

[[nodiscard]] inline std::optional<ShapeSorterSpawnView>
shape_sorter_spawn_view(
    care::runtime::ModeId mode,
    const care::runtime::ModeObjectConstructionManifest& manifest
) {
    if (!is_shape_sorter_mode(mode)
        || manifest.top_level_spawns.size()
            != static_cast<std::size_t>(ShapeSorterFallingObjectCount) + 1U) {
        return std::nullopt;
    }

    const auto& companion = manifest.top_level_spawns[0];
    if (companion.object.descriptor_word != ShapeSorterCompanionDescriptorWord
        || companion.constructor_arg0 != ShapeSorterCompanionArg0
        || companion.constructor_arg1 != ShapeSorterCompanionArg1) {
        return std::nullopt;
    }

    ShapeSorterSpawnView view{
        .mode = mode,
        .companion = companion,
    };

    for (std::size_t i = 0; i < ShapeSorterFallingObjectCount; ++i) {
        const auto& falling = manifest.top_level_spawns[i + 1U];
        if (falling.object.descriptor_word != ShapeSorterFallingDescriptorWord
            || falling.constructor_arg0 != i
            || falling.constructor_arg1 != 0) {
            return std::nullopt;
        }
        view.falling[i] = falling;
    }

    return view;
}

[[nodiscard]] inline bool
shape_sorter_manifest_matches_retail_topology(
    care::runtime::ModeId mode,
    const care::runtime::ModeObjectConstructionManifest& manifest
) {
    return shape_sorter_spawn_view(mode, manifest).has_value();
}

} // namespace care::activities
