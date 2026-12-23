#pragma once

#include <cstdint>
#include <optional>

#include <care/runtime/EventId.hpp>

namespace care::runtime {

inline constexpr std::uint32_t ControllerDecodeServiceWord = 0x24A1C;
inline constexpr std::uint32_t OkEventLoadWord = 0x24B10;
inline constexpr std::uint32_t QuitEventLoadWord = 0x24B14;
inline constexpr std::uint32_t HelpEventLoadWord = 0x24B18;
inline constexpr std::uint32_t AbcEventLoadWord = 0x24B1C;
inline constexpr std::uint32_t DirectionalEventLoadWord = 0x24B63;
inline constexpr std::uint32_t InputReleaseEventLoadWord = 0x24AA4;
inline constexpr std::uint32_t HiddenGestureEventLoadWord = 0x24A80;

enum class ControllerButtonCode : std::uint16_t {
    Ok = 1,
    Quit = 2,
    Help = 3,
    Abc = 4,
};

[[nodiscard]] constexpr std::optional<EventId>
controller_button_event(ControllerButtonCode code) noexcept {
    switch (code) {
    case ControllerButtonCode::Ok:
        return EventId::OkConfirm;
    case ControllerButtonCode::Quit:
        return EventId::QuitBack;
    case ControllerButtonCode::Help:
        return EventId::Help;
    case ControllerButtonCode::Abc:
        return EventId::AbcLearningZone;
    }
    return std::nullopt;
}

[[nodiscard]] constexpr std::optional<EventId>
controller_button_event(std::uint16_t code) noexcept {
    if (code < 1 || code > 4) {
        return std::nullopt;
    }
    return controller_button_event(static_cast<ControllerButtonCode>(code));
}


enum class DirectionMask : std::uint16_t {
    Left  = 0x0001,
    Right = 0x0002,
    Up    = 0x0010,
    Down  = 0x0020,
};

[[nodiscard]] constexpr std::uint16_t to_underlying(DirectionMask value) noexcept {
    return static_cast<std::uint16_t>(value);
}

[[nodiscard]] constexpr bool has_direction(
    std::uint16_t encoded_directions,
    DirectionMask direction
) noexcept {
    return (encoded_directions & to_underlying(direction)) != 0;
}

} // namespace care::runtime
