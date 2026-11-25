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

// Fresh ROM-backed handler decode narrows 0x2010 substantially without yet
// assigning a player-facing name:
// - BAB8 0x0103 handler 0x27E98 sends 0x2010;
// - payload word 0 is BAB8 instance field +4;
// - BAB8 0x201E handler 0x27F77 copies payload[0] (side) into +4;
// - the sole 0x2010 receiver is B8E1 handler 0x232BD;
// - B8E1 performs: this[0x1A + payload0] = 1.
inline constexpr std::uint32_t ShapeSorterBab8AudioReleasedHandlerWord = 0x27E98;
inline constexpr std::uint32_t ShapeSorterBab8ConfigureHandlerWord = 0x27F77;
inline constexpr std::uint16_t ShapeSorterBab8ChildHandleOffset = 0x0001;
inline constexpr std::uint16_t ShapeSorterBab8FeedbackHandleOffset = 0x0004;

inline constexpr std::uint16_t ShapeSorterCoordinatorDescriptorWord = 0xB8E1;
inline constexpr std::uint32_t ShapeSorterEvent2010ReceiverHandlerWord = 0x232BD;
inline constexpr std::uint16_t ShapeSorterCoordinatorReadyBaseOffset = 0x001A;

[[nodiscard]] constexpr std::uint16_t
shape_sorter_event2010_write_offset(std::uint16_t payload0) noexcept {
    return static_cast<std::uint16_t>(
        ShapeSorterCoordinatorReadyBaseOffset + payload0
    );
}

struct ShapeSorterEvent2010Effect final {
    // Legacy member name: this is the side payload, not a sprite handle.
    std::uint16_t child_handle{};
    std::uint16_t coordinator_word_offset{};
    std::uint16_t value{};
};

[[nodiscard]] constexpr ShapeSorterEvent2010Effect
shape_sorter_event2010_effect(std::uint16_t child_handle) noexcept {
    return {
        .child_handle = child_handle,
        .coordinator_word_offset =
            shape_sorter_event2010_write_offset(child_handle),
        .value = 1,
    };
}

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

// B8E1's tail state is now structurally proven from constructor/mode-enter/
// update code. These names stay intentionally mechanical where the
// player-facing meaning is still open.
inline constexpr std::uint16_t ShapeSorterCoordinatorReady0Offset = 0x001A;
inline constexpr std::uint16_t ShapeSorterCoordinatorReady1Offset = 0x001B;
inline constexpr std::uint16_t ShapeSorterCoordinatorGenerated0Offset = 0x001C;
inline constexpr std::uint16_t ShapeSorterCoordinatorGenerated1Offset = 0x001D;
inline constexpr std::uint16_t ShapeSorterCoordinatorReference0Offset = 0x001E;
inline constexpr std::uint16_t ShapeSorterCoordinatorReference1Offset = 0x001F;
inline constexpr std::uint16_t ShapeSorterCoordinatorDirection0Offset = 0x0020;
inline constexpr std::uint16_t ShapeSorterCoordinatorDirection1Offset = 0x0021;
inline constexpr std::uint16_t ShapeSorterCoordinatorState22Offset = 0x0022;
inline constexpr std::uint32_t ShapeSorterCoordinatorPairUpdateWord = 0x2324A;

[[nodiscard]] constexpr std::int16_t
shape_sorter_direction_compare(
    std::int16_t generated,
    std::int16_t reference
) noexcept {
    if (generated > reference) {
        return 1;
    }
    if (generated < reference) {
        return -1;
    }
    return 0;
}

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


inline constexpr std::uint16_t ShapeSorterTargetDescriptorWord = 0xB97E;
inline constexpr std::uint16_t ShapeSorterInputDescriptorWord = 0xB27E;
inline constexpr std::uint16_t ShapeSorterDecorationDescriptorWord = 0xBEEA;
inline constexpr std::uint16_t ShapeSorterCursorDescriptorWord = 0xBF02;
inline constexpr std::uint16_t ShapeSorterScoreDescriptorWord = 0xBEF6;
inline constexpr std::uint16_t ShapeSorterIndicatorDescriptorWord = 0xBDE5;

struct ShapeSorterSceneView final {
    ShapeSorterSpawnView spawn{};
    std::uint16_t streamed_4443_count{};
    std::uint16_t immediate_4643_count{};
    std::size_t coordinator_index{};
    std::size_t target_index{};
    std::uint16_t input_objects_4443{};
    std::uint16_t input_objects_4643{};
};

[[nodiscard]] inline std::optional<ShapeSorterSceneView>
shape_sorter_scene_view(
    care::runtime::ModeId mode,
    const care::runtime::ModeObjectConstructionManifest& manifest
) {
    using namespace care::runtime;
    const auto spawn = shape_sorter_spawn_view(mode, manifest);
    if (!spawn || !manifest.compact_4443_head
        || manifest.compact_4443_head->object.descriptor_word != ShapeSorterScoreDescriptorWord
        || manifest.compact_4443_head->marker != ResourceObjectMarker4443
        || manifest.compact_4443_head->raw_field0 != 0x0160
        || manifest.compact_4443_head->raw_field1 != 0x0110) {
        return std::nullopt;
    }

    const bool variant_b = mode == ModeId::ShapeSorterB;
    const unsigned expected_4443 = variant_b ? 9U : 8U;
    const unsigned expected_4643 = variant_b ? 13U : 14U;
    const unsigned expected_target_state = mode == ModeId::ShapeSorterA ? 1U
        : mode == ModeId::ShapeSorterB ? 0U
        : mode == ModeId::ShapeSorterC ? 3U : 2U;
    if (manifest.regular_4443.size() + 1U != expected_4443
        || manifest.section_4643.size() != expected_4643) {
        return std::nullopt;
    }

    auto count = [](const auto& records, std::uint16_t descriptor) {
        return static_cast<unsigned>(std::count_if(records.begin(), records.end(),
            [descriptor](const auto& record) {
                return record.object.descriptor_word == descriptor;
            }));
    };
    const auto compact = manifest.compact_4443_head->object.descriptor_word;
    const unsigned score4443 = 1U + count(manifest.regular_4443, ShapeSorterScoreDescriptorWord);
    const unsigned indicators4443 = count(manifest.regular_4443, ShapeSorterIndicatorDescriptorWord);
    const unsigned targets4443 = count(manifest.regular_4443, ShapeSorterTargetDescriptorWord);
    const unsigned inputs4443 = count(manifest.regular_4443, ShapeSorterInputDescriptorWord);
    if (compact != ShapeSorterScoreDescriptorWord || score4443 != 3U
        || indicators4443 != 3U || targets4443 != 1U
        || inputs4443 != (variant_b ? 2U : 1U)) {
        return std::nullopt;
    }

    const auto& records = manifest.section_4643;
    auto find_one = [&](std::uint16_t descriptor) -> std::optional<std::size_t> {
        std::optional<std::size_t> found;
        for (std::size_t i = 0; i < records.size(); ++i) {
            if (records[i].object.descriptor_word != descriptor) continue;
            if (found) return std::nullopt;
            found = i;
        }
        return found;
    };
    const auto coordinator = find_one(ShapeSorterCoordinatorDescriptorWord);
    const auto target = find_one(ShapeSorterTargetDescriptorWord);
    if (!coordinator || !target) return std::nullopt;
    const auto& c = records[*coordinator];
    const auto& t = records[*target];
    if (c.resource_type_id != 0xFFFF || c.x != 0x00A0 || c.y != 0x0021
        || c.config_state != 2 || c.field4 != 0
        || t.resource_type_id != 0xFFFF || t.x != 0x00A0 || t.y != 0x0038
        || t.config_state != expected_target_state || t.field4 != 0) {
        return std::nullopt;
    }
    const unsigned inputs4643 = count(records, ShapeSorterInputDescriptorWord);
    if (inputs4643 != (variant_b ? 2U : 3U)
        || count(records, ShapeSorterDecorationDescriptorWord) != 2U
        || count(records, ShapeSorterCursorDescriptorWord) != 1U
        || count(records, ShapeSorterScoreDescriptorWord) != 3U
        || count(records, ShapeSorterIndicatorDescriptorWord) != 3U
        || count(records, ShapeSorterCoordinatorDescriptorWord) != 1U
        || count(records, ShapeSorterTargetDescriptorWord) != 1U) {
        return std::nullopt;
    }

    return ShapeSorterSceneView{
        .spawn = *spawn,
        .streamed_4443_count = static_cast<std::uint16_t>(expected_4443),
        .immediate_4643_count = static_cast<std::uint16_t>(expected_4643),
        .coordinator_index = *coordinator,
        .target_index = *target,
        .input_objects_4443 = static_cast<std::uint16_t>(inputs4443),
        .input_objects_4643 = static_cast<std::uint16_t>(inputs4643),
    };
}

[[nodiscard]] inline bool shape_sorter_scene_matches_retail(
    care::runtime::ModeId mode,
    const care::runtime::ModeObjectConstructionManifest& manifest
) {
    return shape_sorter_scene_view(mode, manifest).has_value();
}

[[nodiscard]] inline bool
shape_sorter_manifest_matches_retail_topology(
    care::runtime::ModeId mode,
    const care::runtime::ModeObjectConstructionManifest& manifest
) {
    return shape_sorter_spawn_view(mode, manifest).has_value();
}

} // namespace care::activities
