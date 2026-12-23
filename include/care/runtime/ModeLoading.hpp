#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include <care/runtime/ModeId.hpp>
#include <care/runtime/ModeRegistry.hpp>
#include <care/runtime/ModeResources.hpp>

namespace care::runtime {

[[nodiscard]] constexpr const ModeRegistryRecord*
find_mode_record(const ModeRegistry& registry, ModeId mode) noexcept {
    for (const auto& record : registry.records) {
        if (record.mode == mode) {
            return &record;
        }
    }
    return nullptr;
}

[[nodiscard]] constexpr std::optional<std::uint32_t>
resource_block_for_mode(
    const ModeResourcePointerTable& resources,
    ModeId mode
) noexcept {
    const auto mode_index = static_cast<std::size_t>(
        static_cast<std::uint16_t>(mode)
    );
    if (mode_index >= resources.resource_block_words.size()) {
        return std::nullopt;
    }
    return resources.resource_block_words[mode_index];
}

struct ModeLoadPlan final {
    ModeId mode{};
    std::size_t registry_index{};
    std::uint32_t registry_record_word{};
    std::uint32_t primary_spawn_list_word{};
    std::optional<std::uint32_t> secondary_far_pointer{};
    std::uint16_t flags{};
    std::uint32_t resource_block_word{};
};

[[nodiscard]] constexpr std::optional<ModeLoadPlan>
build_mode_load_plan(
    const ModeRegistry& registry,
    const ModeResourcePointerTable& resources,
    ModeId mode
) noexcept {
    const auto* record = find_mode_record(registry, mode);
    const auto resource_block = resource_block_for_mode(resources, mode);
    if (record == nullptr || !resource_block) {
        return std::nullopt;
    }

    return ModeLoadPlan{
        .mode = mode,
        .registry_index = record->table_index,
        .registry_record_word = record->record_word,
        .primary_spawn_list_word = record->primary_spawn_list_word,
        .secondary_far_pointer = record->secondary_far_pointer,
        .flags = record->flags,
        .resource_block_word = *resource_block,
    };
}

} // namespace care::runtime
