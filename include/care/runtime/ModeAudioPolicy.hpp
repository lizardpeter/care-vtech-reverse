#pragma once

#include <cstdint>

#include <care/runtime/PersistentState.hpp>

namespace care::runtime {

inline constexpr std::uint32_t ModeBackgroundMusicGateWord = 0x24EFD;
inline constexpr std::uint32_t SequencePlaybackServiceWord = 0x1C7D1;

struct ModeBackgroundMusicPlan final {
    bool playback_enabled{};
    std::uint32_t playback_service_word{};
};

[[nodiscard]] constexpr ModeBackgroundMusicPlan
mode_background_music_plan(const PersistentState& persistent) noexcept {
    return {
        .playback_enabled = persistent.music_enabled(),
        .playback_service_word = SequencePlaybackServiceWord,
    };
}

} // namespace care::runtime
