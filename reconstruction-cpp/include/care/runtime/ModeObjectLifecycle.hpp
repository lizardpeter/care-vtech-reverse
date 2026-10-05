#pragma once

#include <cstdint>
#include <vector>

#include <care/runtime/EventId.hpp>
#include <care/runtime/ObjectRuntime.hpp>

namespace care::runtime {

[[nodiscard]] inline std::vector<std::uint16_t>
active_descriptor_words(const ModeObjectConstructionManifest& manifest) {
    std::vector<std::uint16_t> descriptors;

    const auto count =
        manifest.top_level_spawns.size()
        + (manifest.compact_4443_head.has_value() ? 1U : 0U)
        + manifest.regular_4443.size()
        + manifest.section_4643.size();
    descriptors.reserve(count);

    for (const auto& object : manifest.top_level_spawns) {
        descriptors.push_back(object.object.descriptor_word);
    }
    if (manifest.compact_4443_head) {
        descriptors.push_back(
            manifest.compact_4443_head->object.descriptor_word
        );
    }
    for (const auto& object : manifest.regular_4443) {
        descriptors.push_back(object.object.descriptor_word);
    }
    for (const auto& object : manifest.section_4643) {
        descriptors.push_back(object.object.descriptor_word);
    }

    return descriptors;
}

struct ModeObjectLifecyclePlan final {
    std::vector<EventDispatchPlan> mode_enter{};
    std::vector<EventDispatchPlan> pre_unload_release{};
};

[[nodiscard]] inline ModeObjectLifecyclePlan
build_mode_object_lifecycle_plan(
    const ClassCatalog& catalog,
    const ModeObjectConstructionManifest& manifest
) {
    const auto active = active_descriptor_words(manifest);
    return {
        .mode_enter = broadcast_event_plans(
            catalog,
            active,
            to_underlying(EventId::ModeEnter)
        ),
        .pre_unload_release = broadcast_event_plans(
            catalog,
            active,
            to_underlying(EventId::PreUnloadRelease)
        ),
    };
}

struct ObjectDestructionPlan final {
    std::uint16_t descriptor_word{};
    std::uint32_t destructor_target_word{};
};

[[nodiscard]] inline std::vector<ObjectDestructionPlan>
bulk_destruction_plans(
    const ClassCatalog& catalog,
    const ModeObjectConstructionManifest& manifest
) {
    const auto active = active_descriptor_words(manifest);
    std::vector<ObjectDestructionPlan> plans;
    plans.reserve(active.size());

    // 0x212BB tears down the active object set. The exact retail storage walk
    // remains unresolved, but every class descriptor already proves the
    // destructor target that must be invoked for an object of that class.
    for (const auto descriptor_word : active) {
        const auto object = object_construction_plan(catalog, descriptor_word);
        if (!object) {
            continue;
        }
        plans.push_back({
            .descriptor_word = descriptor_word,
            .destructor_target_word = object->destructor_target_word,
        });
    }
    return plans;
}

} // namespace care::runtime
