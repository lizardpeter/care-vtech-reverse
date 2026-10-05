#pragma once

#include <cstdint>
#include <optional>

#include <care/runtime/ClassId.hpp>
#include <care/runtime/EventId.hpp>
#include <care/runtime/HiddenAudioTest.hpp>
#include <care/runtime/ModeId.hpp>

namespace care::runtime {

inline constexpr std::uint32_t HiddenAudioControllerConstructorWord = 0x2350D;

inline constexpr std::uint32_t HiddenAudioModeEnterHandlerWord = 0x2357A;
inline constexpr std::uint32_t HiddenAudioConfirmHandlerWord = 0x235C3;
inline constexpr std::uint32_t HiddenAudioNavigationHandlerWord = 0x2360A;
inline constexpr std::uint32_t HiddenAudioBackHandlerWord = 0x236BB;
inline constexpr std::uint32_t HiddenAudioHelpHandlerWord = 0x236D9;
inline constexpr std::uint32_t HiddenAudioAbcHandlerWord = 0x23704;

inline constexpr std::uint32_t StopResetSequenceServiceWord = 0x1C954;
inline constexpr std::uint32_t PlaySequenceServiceWord = 0x1C7D1;
inline constexpr std::uint32_t ResetEffectSlotServiceWord = 0x25B3F;
inline constexpr std::uint32_t EffectAudioServiceWord = 0x258EA;

struct HiddenAudioHandlerBinding final {
    EventId event{};
    std::uint32_t target_word{};
};

inline constexpr std::array<HiddenAudioHandlerBinding, 6> HiddenAudioHandlers{{
    {EventId::ModeEnter, HiddenAudioModeEnterHandlerWord},
    {EventId::OkConfirm, HiddenAudioConfirmHandlerWord},
    {EventId::DirectionalInput, HiddenAudioNavigationHandlerWord},
    {EventId::QuitBack, HiddenAudioBackHandlerWord},
    {EventId::Help, HiddenAudioHelpHandlerWord},
    {EventId::AbcLearningZone, HiddenAudioAbcHandlerWord},
}};

enum class HiddenAudioAuditionKind : std::uint8_t {
    MusicSequence,
    EffectAudio,
};

struct HiddenAudioAuditionPlan final {
    HiddenAudioAuditionKind kind{};
    std::uint16_t selected_id{};
    std::uint32_t reset_service_word{};
    std::uint32_t playback_service_word{};
};

[[nodiscard]] constexpr HiddenAudioAuditionPlan
hidden_audio_audition_plan(const HiddenAudioTestState& state) noexcept {
    if (state.row == HiddenAudioTestRow::MusicSequences) {
        return {
            .kind = HiddenAudioAuditionKind::MusicSequence,
            .selected_id = state.selected_id(),
            .reset_service_word = StopResetSequenceServiceWord,
            .playback_service_word = PlaySequenceServiceWord,
        };
    }

    return {
        .kind = HiddenAudioAuditionKind::EffectAudio,
        .selected_id = state.selected_id(),
        .reset_service_word = ResetEffectSlotServiceWord,
        .playback_service_word = EffectAudioServiceWord,
    };
}

[[nodiscard]] constexpr ModeId hidden_audio_back_target() noexcept {
    return ModeId::MainMenu;
}

static_assert(to_underlying(ClassId::HiddenAudioTestController) == 0xB6E1);

} // namespace care::runtime
