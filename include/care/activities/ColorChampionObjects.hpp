#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ClassId.hpp>

namespace care::activities {

inline constexpr std::uint32_t ColorChampionObjectStateServiceWord = 0x0EF45;

struct ColorChampionPlacementEvidence final {
    std::uint16_t resource_type_id{};
    std::uint16_t x{};
    std::uint16_t y{};
};

// B3A8 constructor evidence plus the serialized mode-0x13 data proves these
// four placement records. The fifth B3A8 record in the mode remains
// intentionally unclassified.
inline constexpr std::array<ColorChampionPlacementEvidence, 4>
ColorChampionProvenPlacements{{
    {0x0431, 0x0060, 0x0050},
    {0x0432, 0x00A0, 0x0050},
    {0x0433, 0x00E0, 0x0050},
    {0x0434, 0x0120, 0x0050},
}};

[[nodiscard]] constexpr bool
is_proven_color_champion_resource_type(std::uint16_t resource_type_id) noexcept {
    for (const auto& placement : ColorChampionProvenPlacements) {
        if (placement.resource_type_id == resource_type_id) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] constexpr const ColorChampionPlacementEvidence*
color_champion_placement(std::uint16_t resource_type_id) noexcept {
    for (const auto& placement : ColorChampionProvenPlacements) {
        if (placement.resource_type_id == resource_type_id) {
            return &placement;
        }
    }
    return nullptr;
}

static_assert(
    care::runtime::to_underlying(care::runtime::ClassId::ColorChampionResourceObject)
    == 0xB3A8
);

} // namespace care::activities
