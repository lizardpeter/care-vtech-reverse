#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include <care/runtime/ModeObjectLifecycle.hpp>

namespace care::runtime {

struct SpawnObjectSourceData final {
    std::uint16_t constructor_arg0{};
    std::uint16_t constructor_arg1{};
};

struct CompactResourceSourceData final {
    std::uint16_t raw_field0{};
    std::uint16_t raw_field1{};
    std::uint16_t marker{};
};

struct ResourceObjectSourceData final {
    std::uint16_t resource_type_id{};
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint16_t config_state{};
    std::uint16_t field4{};
    std::uint16_t marker{};
};

using RuntimeObjectSourceData = std::variant<
    SpawnObjectSourceData,
    CompactResourceSourceData,
    ResourceObjectSourceData
>;

struct RuntimeObjectInstance final {
    ModeObjectSlot slot{};
    ObjectConstructionPlan construction{};
    ObjectInstanceStorage storage{};

    // Unassigned is represented by std::nullopt rather than by inventing a
    // numeric null/sentinel value for the retail handle ABI.
    std::optional<ObjectHandle> retail_handle{};

    RuntimeObjectSourceData source{};
};

struct RuntimeObjectSet final {
    std::vector<RuntimeObjectInstance> objects{};

    [[nodiscard]] RuntimeObjectInstance*
    find_ordinal(std::size_t ordinal) noexcept {
        if (ordinal >= objects.size()) {
            return nullptr;
        }
        return &objects[ordinal];
    }

    [[nodiscard]] const RuntimeObjectInstance*
    find_ordinal(std::size_t ordinal) const noexcept {
        if (ordinal >= objects.size()) {
            return nullptr;
        }
        return &objects[ordinal];
    }
};

[[nodiscard]] inline RuntimeObjectSet
materialize_mode_object_set(
    const ModeObjectConstructionManifest& manifest
) {
    RuntimeObjectSet set{};
    const auto slots = mode_object_slots(manifest);
    set.objects.reserve(slots.size());

    std::size_t ordinal = 0;

    const auto append = [&](
        const ObjectConstructionPlan& construction,
        RuntimeObjectSourceData source
    ) {
        set.objects.push_back(RuntimeObjectInstance{
            .slot = slots[ordinal],
            .construction = construction,
            .storage = ObjectInstanceStorage{
                .descriptor_word = construction.descriptor_word,
                .words = std::vector<std::uint16_t>(construction.instance_words),
            },
            .retail_handle = std::nullopt,
            .source = std::move(source),
        });
        ++ordinal;
    };

    for (const auto& spawn : manifest.top_level_spawns) {
        append(
            spawn.object,
            SpawnObjectSourceData{
                .constructor_arg0 = spawn.constructor_arg0,
                .constructor_arg1 = spawn.constructor_arg1,
            }
        );
    }

    if (manifest.compact_4443_head) {
        append(
            manifest.compact_4443_head->object,
            CompactResourceSourceData{
                .raw_field0 = manifest.compact_4443_head->raw_field0,
                .raw_field1 = manifest.compact_4443_head->raw_field1,
                .marker = manifest.compact_4443_head->marker,
            }
        );
    }

    for (const auto& resource : manifest.regular_4443) {
        append(
            resource.object,
            ResourceObjectSourceData{
                .resource_type_id = resource.resource_type_id,
                .x = resource.x,
                .y = resource.y,
                .config_state = resource.config_state,
                .field4 = resource.field4,
                .marker = resource.marker,
            }
        );
    }

    for (const auto& resource : manifest.section_4643) {
        append(
            resource.object,
            ResourceObjectSourceData{
                .resource_type_id = resource.resource_type_id,
                .x = resource.x,
                .y = resource.y,
                .config_state = resource.config_state,
                .field4 = resource.field4,
                .marker = resource.marker,
            }
        );
    }

    return set;
}

[[nodiscard]] inline bool
assign_retail_handle(
    RuntimeObjectSet& set,
    std::size_t ordinal,
    ObjectHandle handle
) noexcept {
    auto* object = set.find_ordinal(ordinal);
    if (object == nullptr) {
        return false;
    }
    object->retail_handle = handle;
    return true;
}

[[nodiscard]] inline std::optional<ObjectEventDispatchPlan>
runtime_object_event_plan(
    const ClassCatalog& catalog,
    const RuntimeObjectInstance& object,
    std::uint16_t event_id
) noexcept {
    const auto dispatch = event_dispatch_plan(
        catalog,
        object.slot.descriptor_word,
        event_id
    );
    if (!dispatch) {
        return std::nullopt;
    }
    return ObjectEventDispatchPlan{
        .object = object.slot,
        .dispatch = *dispatch,
    };
}

} // namespace care::runtime
