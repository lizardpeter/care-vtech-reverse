#pragma once

#include <optional>
#include <vector>

#include <care/rom/WordView.hpp>
#include <care/runtime/ModeObjectLifecycle.hpp>
#include <care/runtime/ModeRuntimePlan.hpp>
#include <care/runtime/ModeTransition.hpp>
#include <care/runtime/RootRuntime.hpp>

namespace care::runtime {

// Source-level representation of the proven retail transition choreography:
//
//   0x2003 request
//   -> 0x0101 broadcast to old objects
//   -> 0x212BB bulk teardown / per-class destructors
//   -> 0x0102 root-only notification
//   -> load target mode/resource/object set
//   -> 0x0100 root-only notification
//   -> 0x201A broadcast to new objects
//
// The exact allocator handle-table mechanics remain intentionally outside this
// plan until 0x212CC/0x212BB storage metadata is fully recovered.
struct RuntimeTransitionPlan final {
    ModeTransitionRequest request{};

    // Root BB62 receives the transition request directly.
    std::uint32_t request_mode_transition_handler_word{};

    std::vector<EventDispatchPlan> old_mode_pre_unload{};
    std::vector<ObjectDestructionPlan> old_mode_destruction{};

    // Instance-preserving forms of the same old-mode work. These retain
    // manifest ordinal/source identity without assuming retail handle bits.
    std::vector<ObjectEventDispatchPlan> old_mode_pre_unload_instances{};
    std::vector<ObjectInstanceDestructionPlan> old_mode_destruction_instances{};

    // Root-only notification after bulk teardown.
    std::uint32_t mode_objects_unloaded_handler_word{};

    ModeRuntimePlan new_mode{};

    // Root-only notification after graphics/resources/new objects are ready.
    std::uint32_t mode_resources_loaded_handler_word{};

    // 0x25005 then broadcasts ModeEnter to the complete new object set.
    std::vector<EventDispatchPlan> new_mode_enter{};
    std::vector<ObjectEventDispatchPlan> new_mode_enter_instances{};
};

[[nodiscard]] inline std::optional<RuntimeTransitionPlan>
build_runtime_transition_plan(
    const rom::WordView& rom,
    const ModeRegistry& registry,
    const ModeResourcePointerTable& resource_table,
    const ClassCatalog& classes,
    const ModeObjectConstructionManifest& old_mode_manifest,
    ModeTransitionRequest request
) {
    const auto old_lifecycle = build_mode_object_lifecycle_plan(
        classes,
        old_mode_manifest
    );
    const auto old_destruction = bulk_destruction_plans(
        classes,
        old_mode_manifest
    );
    const auto old_pre_unload_instances = broadcast_event_object_plans(
        classes,
        old_mode_manifest,
        to_underlying(EventId::PreUnloadRelease)
    );
    const auto old_destruction_instances = bulk_instance_destruction_plans(
        classes,
        old_mode_manifest
    );

    const auto new_mode = build_mode_runtime_plan(
        rom,
        registry,
        resource_table,
        classes,
        request.target
    );
    if (!new_mode) {
        return std::nullopt;
    }

    const auto new_lifecycle = build_mode_object_lifecycle_plan(
        classes,
        new_mode->objects
    );
    const auto new_enter_instances = broadcast_event_object_plans(
        classes,
        new_mode->objects,
        to_underlying(EventId::ModeEnter)
    );

    return RuntimeTransitionPlan{
        .request = request,
        .request_mode_transition_handler_word =
            root_runtime_handler(EventId::RequestModeTransition),
        .old_mode_pre_unload = old_lifecycle.pre_unload_release,
        .old_mode_destruction = old_destruction,
        .old_mode_pre_unload_instances = old_pre_unload_instances,
        .old_mode_destruction_instances = old_destruction_instances,
        .mode_objects_unloaded_handler_word =
            root_runtime_handler(EventId::ModeObjectsUnloaded),
        .new_mode = *new_mode,
        .mode_resources_loaded_handler_word =
            root_runtime_handler(EventId::ModeResourcesLoaded),
        .new_mode_enter = new_lifecycle.mode_enter,
        .new_mode_enter_instances = new_enter_instances,
    };
}

} // namespace care::runtime
