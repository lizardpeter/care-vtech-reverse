#pragma once

#include <cstdint>

namespace care::runtime {

enum class EventId : std::uint16_t {
    UpdateTick = 0x0001,
    PreUnloadRelease = 0x0101,
    // 0x0103 is intentionally unresolved. Do not invent a semantic name yet.
    Unknown0103 = 0x0103,

    Activate = 0x2014,
    Deactivate = 0x2015,
    ModeEnter = 0x201A,

    OkConfirm = 0x2101,
    QuitBack = 0x2102,
    Help = 0x2103,
    AbcLearningZone = 0x2104,
    DirectionalInput = 0x2105,
    InputRelease = 0x2107,
    HiddenTestGesture = 0x2108,
};

[[nodiscard]] constexpr std::uint16_t to_underlying(EventId value) noexcept {
    return static_cast<std::uint16_t>(value);
}

} // namespace care::runtime
