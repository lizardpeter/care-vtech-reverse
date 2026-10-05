#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <care/runtime/ClassDescriptor.hpp>
#include <care/runtime/ModeRegistry.hpp>
#include <care/runtime/ModeResources.hpp>

namespace care::runtime {

// Retail 0x212CC returns an object identity/handle used by later event and
// ownership paths. Its numeric encoding/table slot layout is not yet proven,
// so the reconstruction keeps the value strongly typed but opaque.
struct ObjectHandle final {
    std::uint16_t raw{};

    friend constexpr bool operator==(ObjectHandle, ObjectHandle) noexcept = default;
};

inline constexpr std::uint32_t ObjectCreateServiceWord = 0x212CC;
inline constexpr std::uint32_t BulkObjectTeardownServiceWord = 0x212BB;
inline constexpr std::uint32_t ReleaseOwnedObjectServiceWord = 0x21338;

inline constexpr ObjectHandle NullObjectHandle{0};

[[nodiscard]] constexpr bool valid_object_handle(ObjectHandle handle) noexcept {
    return handle != NullObjectHandle;
}

struct OwnedObjectReleaseRequest final {
    ObjectHandle handle{};
    std::uint32_t service_word{ReleaseOwnedObjectServiceWord};

    [[nodiscard]] constexpr bool valid() const noexcept {
        return valid_object_handle(handle)
            && service_word == ReleaseOwnedObjectServiceWord;
    }
};

[[nodiscard]] constexpr std::optional<OwnedObjectReleaseRequest>
owned_object_release_request(ObjectHandle handle) noexcept {
    if (!valid_object_handle(handle)) {
        return std::nullopt;
    }
    return OwnedObjectReleaseRequest{.handle = handle};
}

struct ClassCatalog final {
    std::vector<ClassDescriptor> descriptors{};

    [[nodiscard]] const ClassDescriptor*
    find(std::uint16_t descriptor_word) const noexcept {
        for (const auto& descriptor : descriptors) {
            if (descriptor.descriptor_word == descriptor_word) {
                return &descriptor;
            }
        }
        return nullptr;
    }
};

[[nodiscard]] inline ClassCatalog
make_class_catalog(std::vector<ClassDescriptor> descriptors) {
    return ClassCatalog{.descriptors = std::move(descriptors)};
}

struct ObjectCreateRequest final {
    std::uint16_t descriptor_word{};
    std::uint16_t constructor_arg0{};
    std::uint16_t constructor_arg1{};
};

struct ObjectCreateResult final {
    ObjectHandle handle{};
    std::uint16_t descriptor_word{};
    std::uint16_t instance_words{};
    std::uint32_t constructor_target_word{};
};

struct ObjectConstructionPlan final {
    std::uint16_t descriptor_word{};
    std::uint16_t instance_words{};
    std::uint32_t constructor_target_word{};
    std::uint32_t destructor_target_word{};
};

[[nodiscard]] inline std::optional<ObjectConstructionPlan>
object_construction_plan(
    const ClassCatalog& catalog,
    std::uint16_t descriptor_word
) noexcept {
    const auto* descriptor = catalog.find(descriptor_word);
    if (descriptor == nullptr) {
        return std::nullopt;
    }

    return ObjectConstructionPlan{
        .descriptor_word = descriptor_word,
        .instance_words = descriptor->instance_words,
        .constructor_target_word = descriptor->constructor_target_word,
        .destructor_target_word = descriptor->destructor_target_word,
    };
}

struct SpawnObjectConstructionPlan final {
    ObjectConstructionPlan object{};
    std::uint16_t constructor_arg0{};
    std::uint16_t constructor_arg1{};
};

[[nodiscard]] inline std::optional<ObjectCreateResult>
object_create_result_contract(
    const ClassCatalog& catalog,
    ObjectCreateRequest request,
    ObjectHandle returned_handle
) noexcept {
    if (!valid_object_handle(returned_handle)) {
        return std::nullopt;
    }

    const auto plan = object_construction_plan(catalog, request.descriptor_word);
    if (!plan) {
        return std::nullopt;
    }

    return ObjectCreateResult{
        .handle = returned_handle,
        .descriptor_word = request.descriptor_word,
        .instance_words = plan->instance_words,
        .constructor_target_word = plan->constructor_target_word,
    };
}

[[nodiscard]] inline std::optional<SpawnObjectConstructionPlan>
spawn_object_construction_plan(
    const ClassCatalog& catalog,
    const SpawnRecord& spawn
) noexcept {
    const auto object = object_construction_plan(catalog, spawn.descriptor_word);
    if (!object) {
        return std::nullopt;
    }

    return SpawnObjectConstructionPlan{
        .object = *object,
        .constructor_arg0 = spawn.arg0,
        .constructor_arg1 = spawn.arg1,
    };
}

struct ResourceObjectConstructionPlan final {
    ObjectConstructionPlan object{};
    std::uint16_t resource_type_id{};
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint16_t config_state{};
    std::uint16_t field4{};
    std::uint16_t marker{};
};

[[nodiscard]] inline std::optional<ResourceObjectConstructionPlan>
resource_object_construction_plan(
    const ClassCatalog& catalog,
    const SerializedResourceObject& resource
) noexcept {
    const auto object = object_construction_plan(catalog, resource.descriptor_word);
    if (!object) {
        return std::nullopt;
    }

    return ResourceObjectConstructionPlan{
        .object = *object,
        .resource_type_id = resource.resource_type_id,
        .x = resource.x,
        .y = resource.y,
        .config_state = resource.config_state,
        .field4 = resource.field4,
        .marker = resource.marker,
    };
}

struct EventDispatchPlan final {
    std::uint16_t descriptor_word{};
    std::uint16_t event_id{};
    std::uint32_t handler_target_word{};
};

[[nodiscard]] inline std::optional<EventDispatchPlan>
event_dispatch_plan(
    const ClassCatalog& catalog,
    std::uint16_t descriptor_word,
    std::uint16_t event_id
) noexcept {
    const auto* descriptor = catalog.find(descriptor_word);
    if (descriptor == nullptr) {
        return std::nullopt;
    }

    const auto* handler = find_event_handler(*descriptor, event_id);
    if (handler == nullptr || !handler->target_word) {
        return std::nullopt;
    }

    return EventDispatchPlan{
        .descriptor_word = descriptor_word,
        .event_id = event_id,
        .handler_target_word = *handler->target_word,
    };
}

struct CompactResourceObjectConstructionPlan final {
    ObjectConstructionPlan object{};
    std::uint16_t raw_field0{};
    std::uint16_t raw_field1{};
    std::uint16_t marker{};
};

[[nodiscard]] inline std::vector<EventDispatchPlan>
broadcast_event_plans(
    const ClassCatalog& catalog,
    std::span<const std::uint16_t> active_descriptor_words,
    std::uint16_t event_id
) {
    std::vector<EventDispatchPlan> dispatches;
    for (const auto descriptor_word : active_descriptor_words) {
        const auto dispatch = event_dispatch_plan(
            catalog, descriptor_word, event_id
        );
        if (dispatch) {
            dispatches.push_back(*dispatch);
        }
    }
    return dispatches;
}

struct ModeObjectConstructionManifest final {
    std::vector<SpawnObjectConstructionPlan> top_level_spawns{};
    std::optional<CompactResourceObjectConstructionPlan> compact_4443_head{};
    std::vector<ResourceObjectConstructionPlan> regular_4443{};
    std::vector<ResourceObjectConstructionPlan> section_4643{};
};

[[nodiscard]] inline std::optional<ModeObjectConstructionManifest>
build_mode_object_manifest(
    const ClassCatalog& catalog,
    const SpawnList& spawns,
    const ModeResourceObjects& resources
) {
    if (!spawns.ok()) {
        return std::nullopt;
    }

    ModeObjectConstructionManifest manifest{};
    manifest.top_level_spawns.reserve(spawns.records.size());
    for (const auto& spawn : spawns.records) {
        const auto plan = spawn_object_construction_plan(catalog, spawn);
        if (!plan) {
            return std::nullopt;
        }
        manifest.top_level_spawns.push_back(*plan);
    }

    if (resources.section_4443) {
        manifest.regular_4443.reserve(
            resources.section_4443->regular_records.size()
        );

        // The compact head is a real object too, but its shorter encoding only
        // proves two raw fields + descriptor. Do not borrow field semantics
        // from the ordinary seven-word envelope.
        const auto compact_object = object_construction_plan(
            catalog, resources.section_4443->compact_descriptor_word
        );
        if (!compact_object) {
            return std::nullopt;
        }
        manifest.compact_4443_head = CompactResourceObjectConstructionPlan{
            .object = *compact_object,
            .raw_field0 = resources.section_4443->compact_field0,
            .raw_field1 = resources.section_4443->compact_field1,
            .marker = ResourceObjectMarker4443,
        };

        for (const auto& resource : resources.section_4443->regular_records) {
            const auto plan = resource_object_construction_plan(catalog, resource);
            if (!plan) {
                return std::nullopt;
            }
            manifest.regular_4443.push_back(*plan);
        }
    }

    manifest.section_4643.reserve(resources.section_4643.records.size());
    for (const auto& resource : resources.section_4643.records) {
        const auto plan = resource_object_construction_plan(catalog, resource);
        if (!plan) {
            return std::nullopt;
        }
        manifest.section_4643.push_back(*plan);
    }

    return manifest;
}

// C++ surrogate for the descriptor-sized instance allocation performed by
// retail object creator 0x212CC. Retail handle/index metadata stays separate
// until that allocator/table ABI is proven.
struct ObjectInstanceStorage final {
    std::uint16_t descriptor_word{};
    std::vector<std::uint16_t> words{};
};

[[nodiscard]] inline std::optional<ObjectInstanceStorage>
allocate_instance_storage(
    const ClassCatalog& catalog,
    std::uint16_t descriptor_word
) {
    const auto plan = object_construction_plan(catalog, descriptor_word);
    if (!plan) {
        return std::nullopt;
    }
    return ObjectInstanceStorage{
        .descriptor_word = descriptor_word,
        .words = std::vector<std::uint16_t>(plan->instance_words),
    };
}

} // namespace care::runtime
