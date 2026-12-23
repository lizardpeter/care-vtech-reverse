#pragma once

#include <care/runtime/RetailStartupCore.hpp>
#include <care/runtime/RetailSystemRom.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>

namespace care::runtime::startup {

struct VideoStartupResult final {
    bool ok{};
    bool system_version_match{};
    std::uint32_t copied_descriptors{};
    std::uint32_t copied_words{};
};

// 01A565: compare the system-ROM supplied RAM pointer against the 21-word
// cartridge signature at DS=1:A591. The CSB3 pointer is near and the two
// sources retain their independently selected data segments.
[[nodiscard]] inline Word system_signature_01A565(
    std::span<const Word> memory) noexcept {
    const Word pointer = GameCompatibleSystemRom::read(memory, 0xFFFDA);
    for (std::uint32_t i = 0; i <= 0x14; ++i) {
        const auto lhs = GameCompatibleSystemRom::read_segmented(
            memory, 0x3F, static_cast<Word>(pointer + i));
        const auto rhs = GameCompatibleSystemRom::read_segmented(
            memory, 0x01, static_cast<Word>(0xA591 + i));
        if (lhs != rhs) return 0xFFFF;
    }
    return 0;
}

// 01A68C: system-ROM signature check: FFC1/FFC3 and twelve odd words
// FFC7..FFDD must all have the 0x30 high nibble.
[[nodiscard]] inline Word system_version_check_01A68C(
    std::span<const Word> memory) noexcept {
    const auto valid = [&](std::uint16_t offset) {
        return (GameCompatibleSystemRom::read_segmented(memory, 0x3F, offset) & 0xFFF0) == 0x0030;
    };
    if (!valid(0xFFC1) || !valid(0xFFC3)) return 0xFFFF;
    for (std::uint32_t i = 0; i < 12; ++i)
        if (!valid(static_cast<std::uint16_t>(0xFFC7 + 2 * i))) return 0xFFFF;
    return 0;
}

// 01A1C7: copy the cartridge's segmented descriptor table. Each record is
// {near destination, row count, row width, repeated source row}. The original
// loops copy the same source row once per row-count; a zero destination ends
// the table. This routine deliberately bounds both sides of every copy.
[[nodiscard]] inline CoreResult copy_video_table_01A1C7(
    std::span<Word> memory, std::uint32_t table_word,
    std::uint32_t& descriptors, std::uint32_t& copied_words) noexcept {
    descriptors = copied_words = 0;
    std::uint32_t cursor = table_word;
    for (std::uint32_t record = 0; record < 64; ++record) {
        if (cursor >= memory.size()) return {};
        const Word destination = memory[cursor++];
        if (destination == 0) return {true, 0};
        if (cursor + 2 > memory.size()) return {};
        const Word rows = memory[cursor++];
        const Word width = memory[cursor++];
        const std::uint32_t source = cursor;
        if (rows == 0 || width == 0 ||
            std::uint32_t{rows} * width > 0x10000u ||
            source > memory.size() || width > memory.size() - source ||
            !near_room(memory, destination, std::uint32_t{rows} * width)) return {};
        for (std::uint32_t row = 0; row < rows; ++row)
            std::copy_n(memory.begin() + source, width,
                        memory.begin() + destination + row * width);
        cursor += width;
        ++descriptors;
        copied_words += std::uint32_t{rows} * width;
    }
    return {};
}

[[nodiscard]] inline Word read_sysrom_data_pointer_01A546(
    std::span<const Word> memory, Word signature_result) noexcept {
    const auto offset_word = signature_result != 0
        ? GameCompatibleSystemRom::read(memory, 0xFFFDC)
        : GameCompatibleSystemRom::read(memory, 0xFFFD0);
    const auto segment = signature_result != 0
        ? GameCompatibleSystemRom::read(memory, 0xFFFDD)
        : GameCompatibleSystemRom::read(memory, 0xFFFD1);
    return GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(offset_word + 2));
}

// 01A1EB: read the selected ten-word descriptor from the CSB3 supplied
// table. The dummy profile's descriptor words are zero, yielding 1000/0000.
inline void load_system_descriptor_01A1EB(std::span<Word> memory,
                                           Word index) noexcept {
    const Word offset = static_cast<Word>(memory[0x0013] +
        (static_cast<std::uint32_t>(index & 0x7FFF) * 10u));
    const Word segment = memory[0x0014];
    const Word first = GameCompatibleSystemRom::read_segmented(memory, segment, offset);
    const Word first_segment = GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(offset + 1));
    memory[0x0023] = static_cast<Word>(
        GameCompatibleSystemRom::read_segmented(memory, first_segment, first) | 0x1000);

    const Word second = GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(offset + 2));
    const Word second_segment = GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(offset + 3));
    memory[0x3D2F] = second_segment;
    memory[0x0024] = GameCompatibleSystemRom::read_segmented(
        memory, second_segment, second);
}

// 01A145, called by 0156BC after the original two buffers are cleared.
// All operations below are recovered from the function body and its
// register arguments; only the external system-ROM data is profile-driven.
[[nodiscard]] inline VideoStartupResult initialize_video_01A145(
    std::span<Word> memory, Word buffer_a, Word buffer_b) noexcept {
    VideoStartupResult out{};
    if (!near_room(memory, 0x0025) || !near_room(memory, 0x001A) ||
        !near_room(memory, 0x0013, 6) || !near_room(memory, 0x3D2F) ||
        !near_room(memory, 0x2813, 0x30) ||
        !near_room(memory, buffer_a, 0x300) ||
        !near_room(memory, buffer_b, 0x180)) return out;

    memory[0x0025] = system_signature_01A565(memory);
    memory[0x001A] = system_version_check_01A68C(memory);
    if (memory[0x001A] != 0) { out.ok = true; return out; }

    memory[0x0017] = buffer_a;
    memory[0x0018] = buffer_b;
    memory[0x3D2F] = 0x3F;
    memory[0x0013] = GameCompatibleSystemRom::read(memory, 0xFFFC0);
    memory[0x0014] = GameCompatibleSystemRom::read(memory, 0xFFFC1);
    memory[0x3D2F] = 0x3F;
    memory[0x0015] = GameCompatibleSystemRom::read(memory, 0xFFFC2);
    memory[0x0016] = GameCompatibleSystemRom::read(memory, 0xFFFC3);

    // 01A107(0, 0x2900, 0x100).
    if (!near_room(memory, 0x2900, 0x100)) return {};
    std::fill_n(memory.begin() + 0x2900, 0x100, Word{0});

    memory[0x3D2F] = 0x01;
    if (const auto copied = copy_video_table_01A1C7(
            memory, 0x1A1E3, out.copied_descriptors, out.copied_words); !copied.ok)
        return {};

    std::fill_n(memory.begin() + buffer_a, 0x300, Word{0});
    std::fill_n(memory.begin() + buffer_b, 0x180, Word{0});

    // Original near-pointer and sentinel writes following the fill calls.
    const Word row_pointer = static_cast<Word>((buffer_b + 0x180) >> 1);
    const Word row_end = static_cast<Word>(buffer_b + 0x180 + 0x10);
    if (!near_room(memory, row_pointer) || !near_room(memory, row_end) ||
        !near_room(memory, buffer_b + 1) || !near_room(memory, buffer_a + 0x100)) return {};
    memory[row_pointer] = row_end;
    memory[row_end] = 0x9A90;
    memory[buffer_b + 1] = static_cast<Word>(buffer_a + 0x100);
    memory[buffer_a + 0x100] = 0xFFFF;

    memory[0x2813] &= 0xFFF7;
    memory[0x2819] &= 0xFFF7;
    memory[0x2842] = 1;
    const Word selected = read_sysrom_data_pointer_01A546(memory, memory[0x0025]);
    load_system_descriptor_01A1EB(memory, selected);

    memory[0x3D2F] = 0x3F;
    const Word video_control = GameCompatibleSystemRom::read(memory, 0xFFFC4);
    memory[0x2820] = video_control;
    memory[0x2821] = video_control;
    memory[0x2822] = video_control;
    memory[0x2814] = buffer_a;
    memory[0x281A] = 0x0019;
    out.system_version_match = memory[0x0025] == 0;
    out.ok = true;
    return out;
}

// 015E7E: 015797 increments the wait counter, 0157AC waits for the hardware
// timer to clear it, and 019FEE links the 0x1108 event-list sentinel. The
// host models the completed wait quantum, not its wall-clock duration.
inline CoreResult service_quantum_015E7E(std::span<Word> memory) noexcept {
    if (!near_room(memory, 0x0008) || !near_room(memory, 0x0018)) return {};
    memory[0x0008] = static_cast<Word>(memory[0x0008] + 1);
    memory[0x0008] = 0; // timer completion, not a CPU instruction emulation
    const Word base = memory[0x0018];
    if (!near_room(memory, base, 1) || !near_room(memory, base + 0x10, 1)) return {};
    memory[base] = static_cast<Word>(base + 0x10);
    memory[base + 0x10] = 0x9A90;
    return {true, 0};
}

// 01A5A9: for the dummy profile DAT_000025 is FFFF and the fallback
// table pointer is 3F:FFD4/FFD5. The result is a direct data read.
[[nodiscard]] inline Word system_palette_index_01A5A9(
    std::span<const Word> memory, Word parameter) noexcept {
    const Word signature = memory[0x0025];
    if (signature == 0 && parameter > 0x000C) return 0x805B;
    const Word base = GameCompatibleSystemRom::read(memory, 0xFFFD4);
    const Word segment = GameCompatibleSystemRom::read(memory, 0xFFFD5);
    return GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(base + parameter * 2u + 1u));
}

// 01A266: install the selected palette's scroll/attribute defaults.
inline CoreResult load_video_palette_01A266(std::span<Word> memory,
                                             Word index) noexcept {
    if (!near_room(memory, 0x2816, 4) || !near_room(memory, 0x0013, 2)) return {};
    const Word offset = static_cast<Word>(memory[0x0013] +
        (static_cast<std::uint32_t>(index & 0x7FFF) * 10u));
    const Word segment = memory[0x0014];
    const Word pointer = GameCompatibleSystemRom::read_segmented(memory, segment, offset);
    const Word pointer_segment = GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(offset + 1));
    memory[0x2816] = 0;
    memory[0x2817] = 0;
    memory[0x2818] = GameCompatibleSystemRom::read_segmented(
        memory, pointer_segment, pointer);
    memory[0x3D2F] = GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(offset + 3));
    const Word attr_pointer = GameCompatibleSystemRom::read_segmented(
        memory, segment, static_cast<Word>(offset + 2));
    memory[0x0019] = GameCompatibleSystemRom::read_segmented(
        memory, memory[0x3D2F], attr_pointer);
    memory[0x2819] = 0x000E;
    return {true, 0};
}

// 0157CC returns FFFF for the game-compatible dummy system ROM (its CSB3
// window does not contain the optional "TV 1.0" system-ROM identification).
[[nodiscard]] inline Word system_version_probe_0157CC(
    std::span<const Word> memory) noexcept {
    const Word pointer = GameCompatibleSystemRom::read(memory, 0xFFFDA);
    const Word segment = GameCompatibleSystemRom::read(memory, 0xFFFDB);
    constexpr Word signature[]{0x0054,0x0056,0x0020,0x0031,0x002E,0x0030};
    for (std::uint32_t i = 0; i < std::size(signature); ++i)
        if (GameCompatibleSystemRom::read_segmented(
                memory, segment, static_cast<Word>(pointer + i)) != signature[i])
            return 0xFFFF;
    for (std::uint32_t i = 6; i <= 0x13; ++i)
        if (GameCompatibleSystemRom::read_segmented(
                memory, segment, static_cast<Word>(pointer + i)) != 0)
            return 0xFFFF;
    return 0;
}

// 0156BC: the retail two-chip game follows the ordinary video path when the
// optional external system pointer is absent. The alternate 015707 path is
// rejected until its nonzero external firmware branch is reconstructed.
[[nodiscard]] inline VideoStartupResult initialize_video_0156BC(
    std::span<Word> memory, Word buffer_a, Word buffer_b) noexcept {
    VideoStartupResult out{};
    if (!GameCompatibleSystemRom::compatible(memory) ||
        !near_room(memory, 0x22C1) || !near_room(memory, 0x001F11) ||
        !near_room(memory, buffer_a, 0x300) || !near_room(memory, buffer_b, 0x180))
        return out;
    memory[0x22C1] = memory[0x1F11]; // 024364
    const Word ext_lo = GameCompatibleSystemRom::read(memory, 0xFFFF0);
    const Word ext_hi = GameCompatibleSystemRom::read(memory, 0xFFFF1);
    if ((ext_lo != 0 || ext_hi != 0) && (memory[0x3D0B] & 0x10) != 0)
        return out; // 015707 requires the optional non-dummy firmware path
    std::fill_n(memory.begin() + buffer_a, 0x300, Word{0});
    std::fill_n(memory.begin() + buffer_b, 0x180, Word{0});
    memory[0x0008] = 0;
    out = initialize_video_01A145(memory, buffer_a, buffer_b);
    if (!out.ok) return out;
    memory[0x0009] = 0xFFFF;
    return out;
}

// 015913: the game-compatible dummy-ROM branch initializes the palette to
// white, selects palette entry 0, clears the relevant PPU gate bits and
// performs six logical timer/link quanta. The optional TV 1.0 path is not
// silently substituted for this branch.
[[nodiscard]] inline CoreResult initialize_video_mode_015913(
    std::span<Word> memory) noexcept {
    if (!GameCompatibleSystemRom::compatible(memory) ||
        !near_room(memory, 0x2B00, 0x100) || !near_room(memory, 0x3D20) ||
        !near_room(memory, 0x3D0C)) return {};
    if (system_version_probe_0157CC(memory) == 0) return {};
    const Word fill = memory[0x0012] == 0 ? Word{0x7FFF} : Word{0};
    std::fill_n(memory.begin() + 0x2B00, 0x100, fill); // 01A6B0 / 01A107
    if (!service_quantum_015E7E(memory).ok) return {};
    const Word index = system_palette_index_01A5A9(memory, 0x000C);
    if (index != 0xFFFF && !load_video_palette_01A266(memory, index).ok) return {};
    if (!service_quantum_015E7E(memory).ok) return {};
    memory[0x3D20] &= 0xFFF9;
    for (unsigned i = 0; i < 2; ++i)
        if (!service_quantum_015E7E(memory).ok) return {};
    memory[0x3D0B] = static_cast<Word>(memory[0x3D0C] & 0xFFBF);
    if (!service_quantum_015E7E(memory).ok) return {};
    return {true, 0};
}

[[nodiscard]] inline CoreResult initialize_video_015980(
    std::span<Word> memory) noexcept {
    if (!near_room(memory, 0x0012) || !near_room(memory, 0x3D0B)) return {};
    memory[0x0012] = 0;
    if ((memory[0x3D0B] & 0x10) == 0)
        return initialize_video_mode_015913(memory);
    return {}; // 015BCB is the unimplemented external-firmware branch
}

// 0157B5's ordinary post-video path is a no-op because 0156BC sets DAT_000009
// to FFFF. The 02A56D branch returns a stack address without side effects.
[[nodiscard]] inline CoreResult finish_video_startup_0157B5(
    std::span<Word> memory) noexcept {
    if (!near_room(memory, 0x0009)) return {};
    return {true, 0};
}

// 00ACC3's dummy-CSB3 branch: the optional system-ROM descriptor pointers
// at 31:220A..220F are all null. The retail cartridge's seven FFFF entries
// therefore resolve to the zero-filled CSB3 table and only clear their
// corresponding 20C4 lookup words. Non-null external descriptors are rejected.
[[nodiscard]] inline CoreResult process_dummy_dma_descriptors_00ACC3(
    std::span<Word> memory) noexcept {
    if (!near_room(memory, 0x20B1, 4) || !near_room(memory, 0x20C4, 0x40) ||
        !near_room(memory, 0x20E4, 0x40) || !near_room(memory, 0x2123, 0x22) ||
        !GameCompatibleSystemRom::compatible(memory)) return {};
    const Word system_segment = memory[0x2207];
    const Word system_offset = memory[0x2208];
    if (system_segment != 0x31 || system_offset != 0) return {};
    for (std::uint16_t offset = 2; offset <= 7; ++offset)
        if (GameCompatibleSystemRom::read_segmented(
                memory, system_segment, static_cast<Word>(system_offset + offset)) != 0)
            return {};

    const Word lookup_offset = GameCompatibleSystemRom::read_segmented(
        memory, 0x3F, 0xFFCA);
    const Word lookup_segment = GameCompatibleSystemRom::read_segmented(
        memory, 0x3F, 0xFFCB);
    if (lookup_offset != 0 || lookup_segment != 0x31) return {};

    for (std::uint32_t i = 0; i < 0x1F; ++i) {
        if (memory[0x20E4 + 2 * i] != 0xFFFF) continue;
        const Word id = memory[0x20E5 + 2 * i];
        const Word resolved = GameCompatibleSystemRom::read_segmented(
            memory, lookup_segment, static_cast<Word>(lookup_offset + id));
        memory[0x20B1] = id;
        memory[0x20B2] = resolved;
        memory[0x20B3] = static_cast<Word>(i);
        const Word source_offset = GameCompatibleSystemRom::read_segmented(
            memory, system_segment, static_cast<Word>(system_offset + 2));
        const Word source_segment = GameCompatibleSystemRom::read_segmented(
            memory, system_segment, static_cast<Word>(system_offset + 3));
        if (source_segment != 0) return {};
        const auto source = std::uint32_t{source_offset} + resolved;
        if (source >= memory.size()) return {};
        memory[0x20C4 + i] = memory[source];
        // The remaining two-word write in 00ACC3 targets the system-ROM
        // source window. CSB3 is read-only in this profile, so it has no
        // writable host-memory effect.
    }

    // The second 2123 table has no FFFF entries in the retail cartridge.
    for (std::uint32_t i = 0; i < 0x10; ++i)
        if (memory[0x2123 + 2 * i] == 0xFFFF) return {};
    memory[0x20B3] = GameCompatibleSystemRom::read_segmented(
        memory, system_segment, static_cast<Word>(system_offset + 6));
    memory[0x3D2F] = GameCompatibleSystemRom::read_segmented(
        memory, system_segment, static_cast<Word>(system_offset + 7));
    return {true, 0};
}

// 01C478(1) -> 026866 -> 026A70(3) -> 00AD30. The four 00ACB7
// operations are SPG2xx system-DMA transfers. The host performs the same
// bounded word copies synchronously and leaves the completed register state.
[[nodiscard]] inline CoreResult initialize_video_bank_01C478(
    std::span<Word> memory, Word bank) noexcept {
    if (!GameCompatibleSystemRom::compatible(memory) ||
        !near_room(memory, 0x2178) || !near_room(memory, 0x2207, 2) ||
        !near_room(memory, 0x3E00, 4) || memory.size() < 0x80C7F) return {};
    memory[0x2178] = bank;
    memory[0x3D2F] = 0x3F;
    memory[0x2208] = GameCompatibleSystemRom::read_segmented(memory, 0x3F, 0xFFC6);
    memory[0x2207] = GameCompatibleSystemRom::read_segmented(memory, 0x3F, 0xFFC7);
    if (bank == 0) return {true, 0};
    if (bank != 1 || memory[0x2207] != 0x31 || memory[0x2208] != 0) return {};

    constexpr std::array<Word,4> destinations{0x20B4,0x20C4,0x20E4,0x2123};
    constexpr std::array<Word,4> lengths{0x000F,0x001F,0x001F,0x0010};
    constexpr std::uint32_t source_table = 0x80C77;
    for (std::uint32_t i = 0; i < destinations.size(); ++i) {
        memory[0x3D2F] = 0x0008;
        const Word source_offset = memory[source_table + 2 * i];
        const Word source_segment = memory[source_table + 2 * i + 1];
        const Word destination = destinations[i];
        const Word length = lengths[i];
        if (memory[0x3E02] != 0 || source_segment > 0x003F ||
            !near_room(memory, destination, length)) return {};
        const std::uint32_t source = (std::uint32_t{source_segment} << 16) | source_offset;
        if (source > memory.size() || length > memory.size() - source) return {};
        memory[0x3E00] = source_offset;
        memory[0x3E01] = source_segment;
        memory[0x3E03] = destination;
        memory[0x3E02] = length;
        for (std::uint32_t j = 0; j < length; ++j)
            memory[(destination + j) & 0x3FFF] = memory[source + j];
        const std::uint32_t source_end = source + length;
        memory[0x3E00] = static_cast<Word>(source_end);
        memory[0x3E01] = static_cast<Word>((source_end >> 16) & 0x003F);
        memory[0x3E02] = 0;
        memory[0x3E03] = static_cast<Word>((destination + length) & 0x3FFF);
    }
    return process_dummy_dma_descriptors_00ACC3(memory);
}

} // namespace care::runtime::startup
