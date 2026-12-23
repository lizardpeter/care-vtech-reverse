#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <care/rom/WordView.hpp>
#include <care/runtime/ModeLoading.hpp>
#include <care/runtime/ObjectRuntime.hpp>

namespace care::runtime {

struct ModeRuntimePlan final {
    ModeLoadPlan load{};
    SpawnList top_level_spawns{};
    ModeResourceObjects resources{};
    ModeObjectConstructionManifest objects{};
};

[[nodiscard]] inline std::optional<ModeRuntimePlan>
build_mode_runtime_plan(
    const rom::WordView& rom,
    const ModeRegistry& registry,
    const ModeResourcePointerTable& resource_table,
    const ClassCatalog& classes,
    ModeId mode
) {
    const auto load = build_mode_load_plan(registry, resource_table, mode);
    if (!load) {
        return std::nullopt;
    }

    const auto spawns = parse_spawn_list(rom, load->primary_spawn_list_word);
    if (!spawns.ok()) {
        return std::nullopt;
    }

    std::vector<std::uint16_t> descriptor_words;
    descriptor_words.reserve(classes.descriptors.size());
    for (const auto& descriptor : classes.descriptors) {
        descriptor_words.push_back(
            static_cast<std::uint16_t>(descriptor.descriptor_word)
        );
    }

    const auto resources = parse_mode_resource_objects(
        rom,
        load->resource_block_word,
        descriptor_words
    );
    if (!resources) {
        return std::nullopt;
    }

    const auto objects = build_mode_object_manifest(
        classes,
        spawns,
        *resources
    );
    if (!objects) {
        return std::nullopt;
    }

    return ModeRuntimePlan{
        .load = *load,
        .top_level_spawns = spawns,
        .resources = *resources,
        .objects = *objects,
    };
}

} // namespace care::runtime
