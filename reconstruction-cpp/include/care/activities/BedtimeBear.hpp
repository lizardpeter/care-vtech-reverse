#pragma once

#include <cstdint>

#include <care/activities/ActivityState.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::activities {

inline constexpr care::runtime::ModeId BedtimeMode =
    care::runtime::ModeId::BedtimeNumbers;
inline constexpr std::uint16_t BedtimeControllerDescriptorWord =
    care::runtime::to_underlying(
        care::runtime::ClassId::BedtimeNumbersController
    );

inline constexpr std::uint32_t BedtimeRequestedNumberGeneratorWord = 0x1E5C4;
inline constexpr std::uint16_t BedtimeRequestedNumberGlobal = 0x0057;
inline constexpr std::uint16_t BedtimeRawPopulationStateFirstWord = 0x0064;
inline constexpr std::uint16_t BedtimeRawPopulationStateLastWord = 0x0067;

[[nodiscard]] constexpr std::uint16_t
bedtime_requested_number(
    care::runtime::Difficulty difficulty,
    std::uint16_t random_value
) noexcept {
    return BedtimeNumberState::choose_requested_number(
        difficulty,
        random_value
    );
}

} // namespace care::activities
