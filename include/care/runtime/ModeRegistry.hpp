#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <care/rom/WordView.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::runtime {

inline constexpr std::uint32_t ModeTableWord = 0x2C9B4;
inline constexpr std::size_t ModeCount = 39;
inline constexpr std::size_t ModeRecordWords = 10;

struct ModeRegistryRecord final {
    std::size_t table_index{};
    std::uint32_t record_word{};
    ModeId mode{};
    std::uint32_t primary_spawn_list_word{};
    std::optional<std::uint32_t> secondary_far_pointer{};
    std::uint16_t flags{};
    std::uint16_t field6{};
    std::uint16_t field7{};
    std::uint16_t field8{};
    std::uint16_t field9{};
};

struct ModeRegistry final {
    std::array<ModeRegistryRecord, ModeCount> records{};
};

[[nodiscard]] constexpr std::optional<ModeRegistry>
parse_mode_registry(
    const rom::WordView& rom,
    std::uint32_t table_word = ModeTableWord
) noexcept {
    ModeRegistry registry{};
    std::array<bool, ModeCount> seen_ids{};

    for (std::size_t index = 0; index < ModeCount; ++index) {
        const auto p = table_word + static_cast<std::uint32_t>(index * ModeRecordWords);

        std::array<std::uint16_t, ModeRecordWords> words{};
        for (std::size_t field = 0; field < ModeRecordWords; ++field) {
            const auto value = rom.word(p + static_cast<std::uint32_t>(field));
            if (!value) {
                return std::nullopt;
            }
            words[field] = *value;
        }

        const auto mode_value = static_cast<std::size_t>(words[0]);
        if (mode_value >= ModeCount || seen_ids[mode_value]) {
            return std::nullopt;
        }
        seen_ids[mode_value] = true;

        const auto secondary = (words[3] != 0 || words[4] != 0)
            ? std::optional<std::uint32_t>{rom::far_word_address(words[3], words[4])}
            : std::nullopt;

        registry.records[index] = {
            .table_index = index,
            .record_word = p,
            .mode = static_cast<ModeId>(words[0]),
            .primary_spawn_list_word = rom::far_word_address(words[1], words[2]),
            .secondary_far_pointer = secondary,
            .flags = words[5],
            .field6 = words[6],
            .field7 = words[7],
            .field8 = words[8],
            .field9 = words[9],
        };
    }

    return registry;
}

struct SpawnRecord final {
    std::uint32_t record_word{};
    std::uint16_t descriptor_word{};
    std::uint16_t arg0{};
    std::uint16_t arg1{};
    std::optional<std::uint32_t> arg_far_pointer_candidate{};
};

enum class SpawnListError : std::uint8_t {
    None,
    OutsideRom,
    RecordLimit,
};

struct SpawnList final {
    std::vector<SpawnRecord> records{};
    SpawnListError error{SpawnListError::None};

    [[nodiscard]] bool ok() const noexcept {
        return error == SpawnListError::None;
    }
};

[[nodiscard]] inline SpawnList
parse_spawn_list(
    const rom::WordView& rom,
    std::uint32_t start_word,
    std::size_t max_records = 128
) {
    SpawnList result{};
    if (start_word == 0) {
        return result;
    }

    auto p = start_word;
    for (std::size_t i = 0; i < max_records; ++i, p += 3U) {
        const auto descriptor = rom.word(p);
        const auto arg0 = rom.word(p + 1U);
        const auto arg1 = rom.word(p + 2U);
        if (!descriptor || !arg0 || !arg1) {
            result.error = SpawnListError::OutsideRom;
            return result;
        }
        if (*descriptor == 0) {
            return result;
        }

        std::optional<std::uint32_t> candidate{};
        if (*arg0 <= 0x003FU) {
            const auto address = rom::far_word_address(*arg0, *arg1);
            if (address < rom.word_count()) {
                candidate = address;
            }
        }

        result.records.push_back({
            .record_word = p,
            .descriptor_word = *descriptor,
            .arg0 = *arg0,
            .arg1 = *arg1,
            .arg_far_pointer_candidate = candidate,
        });
    }

    result.error = SpawnListError::RecordLimit;
    return result;
}

} // namespace care::runtime
