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


struct ShapeSorterSerializedObject final {
    std::uint16_t resource_type_id{};
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint16_t config_state{};
    std::uint16_t field4{};
    std::uint16_t marker{};
};

struct ShapeSorterManifestView final {
    care::runtime::ModeId mode{};
    ShapeSorterSerializedObject companion{};
    std::array<ShapeSorterSerializedObject, ShapeSorterFallingObjectCount> falling{};
};

[[nodiscard]] inline std::optional<ShapeSorterManifestView>
shape_sorter_manifest_view(
    care::runtime::ModeId mode,
    const care::runtime::ModeObjectConstructionManifest& manifest
) {
    if (!is_shape_sorter_mode(mode)) {
        return std::nullopt;
    }

    std::optional<ShapeSorterSerializedObject> companion{};
    std::vector<ShapeSorterSerializedObject> falling{};

    const auto inspect = [&](const care::runtime::ResourceObjectConstructionPlan& object) {
        const ShapeSorterSerializedObject serialized{
            .resource_type_id = object.resource_type_id,
            .x = object.x,
            .y = object.y,
            .config_state = object.config_state,
            .field4 = object.field4,
            .marker = object.marker,
        };

        if (object.object.descriptor_word == ShapeSorterCompanionDescriptorWord) {
            if (companion.has_value()) {
                return false;
            }
            companion = serialized;
            return true;
        }

        if (object.object.descriptor_word == ShapeSorterFallingDescriptorWord) {
            falling.push_back(serialized);
        }
        return true;
    };

    for (const auto& object : manifest.regular_4443) {
        if (!inspect(object)) {
            return std::nullopt;
        }
    }
    for (const auto& object : manifest.section_4643) {
        if (!inspect(object)) {
            return std::nullopt;
        }
    }

    if (!companion.has_value() || falling.size() != ShapeSorterFallingObjectCount) {
        return std::nullopt;
    }

    ShapeSorterManifestView view{
        .mode = mode,
        .companion = *companion,
    };
    for (std::size_t i = 0; i < ShapeSorterFallingObjectCount; ++i) {
        view.falling[i] = falling[i];
    }
    return view;
}

[[nodiscard]] inline bool
shape_sorter_manifest_matches_retail_topology(
    care::runtime::ModeId mode,
    const care::runtime::ModeObjectConstructionManifest& manifest
) {
    return shape_sorter_manifest_view(mode, manifest).has_value();
}

} // namespace care::activities
