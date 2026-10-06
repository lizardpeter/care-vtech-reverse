#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::activities {

inline constexpr care::runtime::ModeId TenderheartMode =
    care::runtime::ModeId::TenderheartColors;

inline constexpr std::uint16_t TenderheartPrimaryDescriptorWord =
    care::runtime::to_underlying(
        care::runtime::ClassId::TenderheartPrimaryController
    );

// Two additional controller classes are independently tied to mode 0x0E but
// do not yet have sufficiently narrow source-facing role names.
inline constexpr std::array<std::uint16_t, 2> TenderheartRelatedDescriptors{
    0xB5AB,
    0xB6BD,
};

inline constexpr std::uint16_t TenderheartSharedStateFirstWord = 0x0008;
inline constexpr std::uint16_t TenderheartSharedStateLastWord = 0x0011;

struct TenderheartRuntimeContract final {
    std::uint16_t missing_color_target{};

    [[nodiscard]] static constexpr TenderheartRuntimeContract
    for_difficulty(care::runtime::Difficulty difficulty) noexcept {
        return {
            .missing_color_target =
                care::runtime::TenderheartColorRules::missing_colors(difficulty),
        };
    }
};

} // namespace care::activities
