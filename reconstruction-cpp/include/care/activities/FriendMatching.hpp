#pragma once

#include <cstdint>

#include <care/activities/ActivityState.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::activities {

inline constexpr care::runtime::ModeId FriendMatchingMode =
    care::runtime::ModeId::FriendMatching;
inline constexpr std::uint16_t FriendMatchingControllerDescriptorWord =
    care::runtime::to_underlying(
        care::runtime::ClassId::FriendMatchingController
    );

inline constexpr std::uint16_t FriendMatchingProgressWord = 0x0028;
inline constexpr std::uint16_t FriendMatchingTargetWord = 0x002A;
inline constexpr std::uint32_t FriendMatchingCompletionCompareWord = 0x21A96;

[[nodiscard]] constexpr FriendMatchingState
friend_matching_initial_state(
    care::runtime::Difficulty difficulty
) noexcept {
    return FriendMatchingState::for_difficulty(difficulty);
}

} // namespace care::activities
