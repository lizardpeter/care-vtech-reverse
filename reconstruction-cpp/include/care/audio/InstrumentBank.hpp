#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <vector>

#include <care/audio/AudioIds.hpp>
#include <care/audio/SunplusInstrumentObject.hpp>

namespace care::audio {

inline constexpr std::array<std::uint8_t, 12> ToneMakerSignature{
    'S','P','_','T','o','n','e','M','a','k','e','r',
};

enum class InstrumentPointerKind : std::uint8_t {
    Instrument,
    ToneMaker,
    Unknown,
};

struct InstrumentPointerResolution final {
    InstrumentFarPointerEntry pointer{};
    InstrumentPointerKind kind{InstrumentPointerKind::Unknown};
};

[[nodiscard]] constexpr bool
has_tone_maker_signature(std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() < ToneMakerSignature.size()) {
        return false;
    }
    for (std::size_t i = 0; i < ToneMakerSignature.size(); ++i) {
        if (bytes[i] != ToneMakerSignature[i]) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] constexpr InstrumentPointerKind
classify_instrument_pointer_target(
    std::span<const std::uint8_t> high_image,
    const InstrumentFarPointerEntry& pointer
) noexcept {
    if (!pointer.high_offset || *pointer.high_offset >= high_image.size()) {
        return InstrumentPointerKind::Unknown;
    }

    const auto target = high_image.subspan(*pointer.high_offset);
    if (has_sunplus_instrument_signature(target)) {
        return InstrumentPointerKind::Instrument;
    }
    if (has_tone_maker_signature(target)) {
        return InstrumentPointerKind::ToneMaker;
    }
    return InstrumentPointerKind::Unknown;
}

[[nodiscard]] inline std::vector<InstrumentPointerResolution>
resolve_instrument_pointer_entries(
    std::span<const InstrumentTableEntry> table,
    std::span<const std::uint8_t> high_image
) {
    std::vector<InstrumentPointerResolution> resolved;
    for (const auto& entry : table) {
        const auto* pointer = std::get_if<InstrumentFarPointerEntry>(&entry);
        if (pointer == nullptr) {
            continue;
        }
        resolved.push_back({
            .pointer = *pointer,
            .kind = classify_instrument_pointer_target(high_image, *pointer),
        });
    }
    return resolved;
}

struct InstrumentBankClosure final {
    std::size_t pointer_entries{};
    std::size_t instruments{};
    std::size_t tone_makers{};
    std::size_t unknown{};
    std::size_t unique_target_offsets{};

    [[nodiscard]] constexpr bool matches_retail_census() const noexcept {
        return pointer_entries == InstrumentObjectCount + ToneMakerObjectCount
            && instruments == InstrumentObjectCount
            && tone_makers == ToneMakerObjectCount
            && unknown == 0
            && unique_target_offsets == pointer_entries;
    }
};

[[nodiscard]] inline InstrumentBankClosure
instrument_bank_closure(
    std::span<const InstrumentPointerResolution> resolved
) {
    InstrumentBankClosure closure{
        .pointer_entries = resolved.size(),
    };

    std::set<std::size_t> offsets;
    for (const auto& entry : resolved) {
        switch (entry.kind) {
        case InstrumentPointerKind::Instrument:
            ++closure.instruments;
            break;
        case InstrumentPointerKind::ToneMaker:
            ++closure.tone_makers;
            break;
        case InstrumentPointerKind::Unknown:
            ++closure.unknown;
            break;
        }

        if (entry.pointer.high_offset) {
            offsets.insert(*entry.pointer.high_offset);
        }
    }
    closure.unique_target_offsets = offsets.size();
    return closure;
}

[[nodiscard]] inline bool
validate_retail_instrument_bank(
    std::span<const InstrumentTableEntry> table,
    std::span<const std::uint8_t> high_image
) {
    const auto resolved = resolve_instrument_pointer_entries(table, high_image);
    return instrument_bank_closure(resolved).matches_retail_census();
}

} // namespace care::audio
