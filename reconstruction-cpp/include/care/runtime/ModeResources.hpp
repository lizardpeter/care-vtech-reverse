#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <care/rom/WordView.hpp>
#include <care/runtime/ModeRegistry.hpp>

namespace care::runtime {

inline constexpr std::uint32_t ModeResourcePointerTableWord = 0xADA7;
inline constexpr std::size_t ModeResourceObjectAreaOffsetWords = 0x012C;
inline constexpr std::uint16_t ResourceObjectMarker4443 = 0x4443;
inline constexpr std::uint16_t ResourceObjectMarker4643 = 0x4643;
inline constexpr std::size_t SerializedObjectRecordWords = 7;

struct ModeResourcePointerTable final {
    std::array<std::uint32_t, ModeCount> resource_block_words{};
};

[[nodiscard]] constexpr std::optional<ModeResourcePointerTable>
parse_mode_resource_pointer_table(
    const rom::WordView& rom,
    std::uint32_t table_word = ModeResourcePointerTableWord
) noexcept {
    ModeResourcePointerTable table{};
    for (std::size_t mode = 0; mode < ModeCount; ++mode) {
        const auto segment = rom.word(table_word + static_cast<std::uint32_t>(mode * 2U));
        const auto offset = rom.word(table_word + static_cast<std::uint32_t>(mode * 2U + 1U));
        if (!segment || !offset) {
            return std::nullopt;
        }
        table.resource_block_words[mode] = rom::far_word_address(*segment, *offset);
    }
    return table;
}

struct SerializedResourceObject final {
    std::uint32_t record_word{};
    std::uint16_t resource_type_id{};
    std::uint16_t x{};
    std::uint16_t y{};
    std::uint16_t config_state{};
    std::uint16_t field4{};
    std::uint16_t descriptor_word{};
    std::uint16_t marker{};
};

[[nodiscard]] constexpr bool descriptor_known(
    std::span<const std::uint16_t> descriptors,
    std::uint16_t descriptor
) noexcept {
    return std::find(descriptors.begin(), descriptors.end(), descriptor) != descriptors.end();
}

[[nodiscard]] constexpr std::optional<SerializedResourceObject>
parse_serialized_resource_object(
    const rom::WordView& rom,
    std::uint32_t record_word,
    std::uint16_t expected_marker,
    std::span<const std::uint16_t> known_descriptors
) noexcept {
    std::array<std::uint16_t, SerializedObjectRecordWords> raw{};
    for (std::size_t i = 0; i < SerializedObjectRecordWords; ++i) {
        const auto value = rom.word(record_word + static_cast<std::uint32_t>(i));
        if (!value) {
            return std::nullopt;
        }
        raw[i] = *value;
    }

    if (raw[6] != expected_marker || !descriptor_known(known_descriptors, raw[5])) {
        return std::nullopt;
    }

    return SerializedResourceObject{
        .record_word = record_word,
        .resource_type_id = raw[0],
        .x = raw[1],
        .y = raw[2],
        .config_state = raw[3],
        .field4 = raw[4],
        .descriptor_word = raw[5],
        .marker = raw[6],
    };
}

struct ResourceSection4443 final {
    std::uint32_t start_word{};
    std::uint16_t count{};
    std::uint16_t compact_field0{};
    std::uint16_t compact_field1{};
    std::uint16_t compact_descriptor_word{};
    std::vector<SerializedResourceObject> regular_records{};
    std::array<std::uint16_t, 2> trailer_words{};
};

struct ResourceSection4643 final {
    std::uint32_t start_word{};
    std::uint16_t count{};
    std::vector<SerializedResourceObject> records{};
    std::uint32_t terminator_word{};
    std::array<std::uint16_t, SerializedObjectRecordWords> terminator{};
};

struct ModeResourceObjects final {
    std::uint32_t resource_block_word{};
    std::optional<ResourceSection4443> section_4443{};
    ResourceSection4643 section_4643{};
};

[[nodiscard]] inline std::optional<ModeResourceObjects>
parse_mode_resource_objects(
    const rom::WordView& rom,
    std::uint32_t resource_block_word,
    std::span<const std::uint16_t> known_descriptors
) {
    auto p = resource_block_word
        + static_cast<std::uint32_t>(ModeResourceObjectAreaOffsetWords);

    std::optional<ResourceSection4443> section_4443{};
    const auto maybe_marker_4443 = rom.word(p + 4U);
    if (!maybe_marker_4443) {
        return std::nullopt;
    }

    if (*maybe_marker_4443 == ResourceObjectMarker4443) {
        const auto field0 = rom.word(p + 0U);
        const auto field1 = rom.word(p + 1U);
        const auto count = rom.word(p + 2U);
        const auto descriptor = rom.word(p + 3U);
        if (!field0 || !field1 || !count || !descriptor
            || !descriptor_known(known_descriptors, *descriptor)) {
            return std::nullopt;
        }

        ResourceSection4443 section{
            .start_word = p,
            .count = *count,
            .compact_field0 = *field0,
            .compact_field1 = *field1,
            .compact_descriptor_word = *descriptor,
        };

        auto q = p + 5U;
        for (std::uint16_t i = 1; i < *count; ++i) {
            const auto record = parse_serialized_resource_object(
                rom, q, ResourceObjectMarker4443, known_descriptors
            );
            if (!record) {
                return std::nullopt;
            }
            section.regular_records.push_back(*record);
            q += static_cast<std::uint32_t>(SerializedObjectRecordWords);
        }

        const auto trailer0 = rom.word(q);
        const auto trailer1 = rom.word(q + 1U);
        if (!trailer0 || !trailer1) {
            return std::nullopt;
        }
        section.trailer_words = {*trailer0, *trailer1};
        q += 2U;

        section_4443 = std::move(section);
        p = q;
    }

    const auto first = parse_serialized_resource_object(
        rom, p, ResourceObjectMarker4643, known_descriptors
    );
    if (!first) {
        return std::nullopt;
    }

    ResourceSection4643 section_4643{
        .start_word = p,
        .count = first->config_state,
        .records = {*first},
    };

    auto q = p + static_cast<std::uint32_t>(SerializedObjectRecordWords);
    for (std::uint16_t i = 1; i < section_4643.count; ++i) {
        const auto record = parse_serialized_resource_object(
            rom, q, ResourceObjectMarker4643, known_descriptors
        );
        if (!record) {
            return std::nullopt;
        }
        section_4643.records.push_back(*record);
        q += static_cast<std::uint32_t>(SerializedObjectRecordWords);
    }

    section_4643.terminator_word = q;
    for (std::size_t i = 0; i < SerializedObjectRecordWords; ++i) {
        const auto value = rom.word(q + static_cast<std::uint32_t>(i));
        if (!value) {
            return std::nullopt;
        }
        section_4643.terminator[i] = *value;
    }
    if (section_4643.terminator[5] != 0 || section_4643.terminator[6] != 0) {
        return std::nullopt;
    }

    return ModeResourceObjects{
        .resource_block_word = resource_block_word,
        .section_4443 = std::move(section_4443),
        .section_4643 = std::move(section_4643),
    };
}

} // namespace care::runtime
