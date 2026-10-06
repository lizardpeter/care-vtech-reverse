#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/ClassId.hpp>

namespace care::activities {

inline constexpr std::uint32_t ShareBearSetupWord = 0x1129B;
inline constexpr std::uint32_t ShareBearGeneratorWord0 = 0x11609;
inline constexpr std::uint32_t ShareBearGeneratorWord1 = 0x117DF;

inline constexpr std::uint16_t ShareBearDynamicObjectDescriptorWord =
    care::runtime::to_underlying(
        care::runtime::ClassId::ShareDynamicGameplayObject
    );

inline constexpr std::uint16_t ShareBearStateBlockFirstWord = 0x0080;
inline constexpr std::uint16_t ShareBearStateBlockLastWord = 0x0095;

// These three locations are proven structurally, but their player-facing
// names remain open. 0x0080/0x0081 are zeroed then incremented by the
// procedural generator family; 0x0093 is consumed as a bitmask by B500.
inline constexpr std::uint16_t ShareBearRawState0080 = 0x0080;
inline constexpr std::uint16_t ShareBearRawState0081 = 0x0081;
inline constexpr std::uint16_t ShareBearEventMaskWord = 0x0093;

inline constexpr std::array<std::uint16_t, 4> ShareBearB500EmittedEvents{
    0x201D,
    0x201E,
    0x201F,
    0x2034,
};

struct ShareBearRuntimeState final {
    std::uint16_t target_kites{};
    std::uint16_t raw_0080{};
    std::uint16_t raw_0081{};
    std::uint16_t event_mask{};

    [[nodiscard]] static constexpr ShareBearRuntimeState
    for_difficulty(care::runtime::Difficulty difficulty) noexcept {
        return {
            .target_kites = care::runtime::ShareBearRules::target_kites(difficulty),
            .raw_0080 = 0,
            .raw_0081 = 0,
            .event_mask = 0,
        };
    }

    constexpr void generator_increment_0080() noexcept {
        ++raw_0080;
    }

    constexpr void generator_increment_0081() noexcept {
        ++raw_0081;
    }
};

[[nodiscard]] constexpr bool
share_bear_b500_emits(std::uint16_t event_id) noexcept {
    for (const auto candidate : ShareBearB500EmittedEvents) {
        if (candidate == event_id) {
            return true;
        }
    }
    return false;
}

} // namespace care::activities
