#pragma once

#include <array>
#include <cstdint>

#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::activities {

inline constexpr std::array<care::runtime::ModeId, 2> FunshineModes{
    care::runtime::ModeId::FunshineA,
    care::runtime::ModeId::FunshineB,
};

inline constexpr std::uint16_t FunshineControllerDescriptorWord =
    care::runtime::to_underlying(
        care::runtime::ClassId::FunshineLettersController
    );

inline constexpr std::uint16_t FunshineTargetLettersGlobal = 0x0020;
inline constexpr std::uint16_t FunshinePerObjectStateFirstWord = 0x001B;
inline constexpr std::uint16_t FunshinePerObjectStateLastWord = 0x001C;

[[nodiscard]] constexpr std::uint16_t
funshine_target_letters(care::runtime::Difficulty difficulty) noexcept {
    return care::runtime::FunshineLetterRules::target_letters(difficulty);
}

} // namespace care::activities
