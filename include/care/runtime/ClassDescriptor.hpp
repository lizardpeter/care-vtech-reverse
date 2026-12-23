#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <care/rom/WordView.hpp>

namespace care::runtime {

inline constexpr std::uint32_t ClassDescriptorScanStart = 0xB000;
inline constexpr std::uint32_t ClassDescriptorScanEnd = 0xC000;
inline constexpr std::uint32_t FunctionPointerSlotStart = 0xB000;
inline constexpr std::uint32_t FunctionPointerSlotEnd = 0xD000;
inline constexpr std::uint32_t RuntimeCodeStart = 0x8000;
inline constexpr std::uint32_t RuntimeCodeEnd = 0x2BC00;
inline constexpr std::uint16_t MaxClassHandlerCount = 32;

inline constexpr std::uint32_t ObjectCreateWord = 0x212CC;
inline constexpr std::uint32_t BulkObjectTeardownWord = 0x212BB;

struct EventHandlerBinding final {
    std::uint16_t event_id{};
    std::uint16_t slot_word{};
    std::optional<std::uint32_t> target_word{};
    bool is_null{};
};

struct ClassDescriptor final {
    std::uint32_t descriptor_word{};
    std::uint16_t instance_words{};
    std::uint16_t handler_count{};

    std::uint16_t constructor_slot_word{};
    std::uint32_t constructor_target_word{};

    std::uint16_t destructor_slot_word{};
    std::uint32_t destructor_target_word{};

    std::vector<EventHandlerBinding> handlers{};
};

[[nodiscard]] constexpr bool in_word_range(
    std::uint32_t value,
    std::uint32_t begin,
    std::uint32_t end
) noexcept {
    return value >= begin && value < end;
}

[[nodiscard]] constexpr std::optional<std::uint32_t>
far_function_target(const rom::WordView& rom, std::uint32_t slot_word) noexcept {
    const auto segment = rom.word(slot_word);
    const auto offset = rom.word(slot_word + 1U);
    if (!segment || !offset) {
        return std::nullopt;
    }
    return rom::far_word_address(*segment, *offset);
}

[[nodiscard]] inline std::optional<ClassDescriptor>
parse_class_descriptor(
    const rom::WordView& rom,
    std::uint32_t descriptor_word,
    std::uint32_t slot_start = FunctionPointerSlotStart,
    std::uint32_t slot_end = FunctionPointerSlotEnd,
    std::uint32_t code_start = RuntimeCodeStart,
    std::uint32_t code_end = RuntimeCodeEnd,
    std::uint16_t max_handlers = MaxClassHandlerCount
) {
    const auto instance_words = rom.word(descriptor_word + 0U);
    const auto handler_count = rom.word(descriptor_word + 1U);
    const auto constructor_slot = rom.word(descriptor_word + 2U);
    const auto destructor_slot = rom.word(descriptor_word + 3U);

    if (!instance_words || !handler_count || !constructor_slot || !destructor_slot) {
        return std::nullopt;
    }
    if (*instance_words == 0 || *instance_words > 0x0100U
        || *handler_count == 0 || *handler_count > max_handlers) {
        return std::nullopt;
    }
    if (!in_word_range(*constructor_slot, slot_start, slot_end)
        || !in_word_range(*destructor_slot, slot_start, slot_end)) {
        return std::nullopt;
    }

    const auto constructor_target = far_function_target(rom, *constructor_slot);
    const auto destructor_target = far_function_target(rom, *destructor_slot);
    if (!constructor_target || !destructor_target
        || !in_word_range(*constructor_target, code_start, code_end)
        || !in_word_range(*destructor_target, code_start, code_end)) {
        return std::nullopt;
    }

    ClassDescriptor descriptor{
        .descriptor_word = descriptor_word,
        .instance_words = *instance_words,
        .handler_count = *handler_count,
        .constructor_slot_word = *constructor_slot,
        .constructor_target_word = *constructor_target,
        .destructor_slot_word = *destructor_slot,
        .destructor_target_word = *destructor_target,
    };
    descriptor.handlers.reserve(*handler_count);

    auto p = descriptor_word + 4U;
    for (std::uint16_t i = 0; i < *handler_count; ++i, p += 2U) {
        const auto event_id = rom.word(p);
        const auto slot_word = rom.word(p + 1U);
        if (!event_id || !slot_word) {
            return std::nullopt;
        }

        if (*event_id == 0 && *slot_word == 0) {
            descriptor.handlers.push_back({
                .event_id = 0,
                .slot_word = 0,
                .target_word = std::nullopt,
                .is_null = true,
            });
            continue;
        }

        if (!in_word_range(*slot_word, slot_start, slot_end)) {
            return std::nullopt;
        }
        const auto target = far_function_target(rom, *slot_word);
        if (!target || !in_word_range(*target, code_start, code_end)) {
            return std::nullopt;
        }

        descriptor.handlers.push_back({
            .event_id = *event_id,
            .slot_word = *slot_word,
            .target_word = *target,
            .is_null = false,
        });
    }

    return descriptor;
}

[[nodiscard]] inline const EventHandlerBinding*
find_event_handler(const ClassDescriptor& descriptor, std::uint16_t event_id) noexcept {
    for (const auto& handler : descriptor.handlers) {
        if (!handler.is_null && handler.event_id == event_id) {
            return &handler;
        }
    }
    return nullptr;
}

[[nodiscard]] inline std::vector<ClassDescriptor>
scan_class_descriptors(
    const rom::WordView& rom,
    std::uint32_t scan_start = ClassDescriptorScanStart,
    std::uint32_t scan_end = ClassDescriptorScanEnd
) {
    std::vector<ClassDescriptor> descriptors;
    for (auto word = scan_start; word < scan_end; ++word) {
        const auto descriptor = parse_class_descriptor(rom, word);
        if (descriptor) {
            descriptors.push_back(*descriptor);
        }
    }
    return descriptors;
}

} // namespace care::runtime
