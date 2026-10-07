#pragma once

#include <array>
#include <cstdint>

namespace care::runtime {

// Event 0x2034 is intentionally left numerically named. Fresh sender/receiver
// evidence proves a globally broadcast but receiver-key-targeted command bus.
// The remaining payload words/actions are still intentionally unnamed.
inline constexpr std::uint16_t TargetedResourceCommandEvent2034 = 0x2034;
inline constexpr std::uint32_t Generic2034ReceiverWord = 0x26C78;
inline constexpr std::uint32_t Generic2034ReceiverConstructorWord = 0x26AD5;
inline constexpr std::uint16_t Unmatched2034TargetKey = 0xFFFF;

// Matching receivers observed in this command family route through these
// shared resource/audio/visual services. Their presence is evidence about the
// command family; it does not imply every receiver calls every service.
inline constexpr std::array<std::uint32_t, 5> TargetedCommandRelatedServices{
    0x0EEBE,
    0x0EF45,
    0x0DFF9,
    0x0F23F,
    0x0F525,
};

// BB92 constructor 0x26AD5 maps its resource/object type to a compact target
// key stored in instance field +3. Handler 0x26C78 compares the incoming key
// against that field and returns immediately on mismatch.
[[nodiscard]] constexpr std::uint16_t
bb92_target_key_for_resource_type(std::uint16_t resource_type) noexcept {
    switch (resource_type) {
    case 0x045D: return 0;
    case 0x045E: return 1;
    case 0x0460: return 2;
    case 0x0461: return 3;
    case 0x8000: return 4;
    case 0x8001: return 5;
    case 0x045F: return 6;
    default: return Unmatched2034TargetKey;
    }
}

// B4D4 menu traffic directly supplies keys 4 and 5 and also dynamic keys;
// key 6 is independently present in the BB92 resource-type mapping. These
// values are target keys, not proven command/subcommand values.
inline constexpr std::array<std::uint16_t, 3> ObservedMenu2034TargetKeys{
    4, 5, 6,
};

inline constexpr std::uint16_t Generic2034ResourceHandleOffset = 0x0002;
inline constexpr std::uint16_t Generic2034ReceiverKeyOffset = 0x0003;
inline constexpr std::uint16_t Generic2034ConfiguredCueOffset = 0x0004;
inline constexpr std::uint16_t Generic2034CueActiveOffset = 0x0005;

inline constexpr std::uint32_t Generic2034VisualUpdateServiceWord = 0x0EEBE;
inline constexpr std::uint32_t Generic2034ObjectStateServiceWord = 0x0EF45;
inline constexpr std::uint32_t Generic2034ResourceCommitServiceWord = 0x0DFF9;
inline constexpr std::uint32_t Generic2034CueStartServiceWord = 0x0F23F;
inline constexpr std::uint32_t Generic2034CueStopServiceWord = 0x0F525;

enum class TargetedResourceCommandPath : std::uint8_t {
    CueStopOrStart,       // keys 0..3
    ResourceVisualUpdate, // keys 4..5
    ResourceReset,        // key 6
    Unmatched,
};

[[nodiscard]] constexpr TargetedResourceCommandPath
targeted_resource_command_path(std::uint16_t target_key) noexcept {
    if (target_key <= 3) {
        return TargetedResourceCommandPath::CueStopOrStart;
    }
    if (target_key <= 5) {
        return TargetedResourceCommandPath::ResourceVisualUpdate;
    }
    if (target_key == 6) {
        return TargetedResourceCommandPath::ResourceReset;
    }
    return TargetedResourceCommandPath::Unmatched;
}

struct TargetedResourceCommand2034 final {
    // Retail handler arguments are event-frame words 3..6.
    std::uint16_t target_key{};   // payload word 0
    std::uint16_t raw_payload1{}; // unused by generic BB92 handler 0x26C78
    std::uint16_t action_word0{}; // payload word 2
    std::uint16_t action_word1{}; // payload word 3

    [[nodiscard]] constexpr bool
    targets(std::uint16_t receiver_key) const noexcept {
        return target_key == receiver_key;
    }

    [[nodiscard]] constexpr TargetedResourceCommandPath
    path() const noexcept {
        return targeted_resource_command_path(target_key);
    }

    [[nodiscard]] constexpr bool action_pair_nonzero() const noexcept {
        return action_word0 != 0 || action_word1 != 0;
    }

    // For target keys 0..3 the generic receiver first stops any currently
    // active cue through 0xF525. A nonzero action pair then starts/restarts
    // the receiver's configured cue through 0xF23F and sets instance +5 = 1.
    [[nodiscard]] constexpr bool starts_cue_after_stop() const noexcept {
        return path() == TargetedResourceCommandPath::CueStopOrStart
            && action_pair_nonzero();
    }

    [[nodiscard]] constexpr bool stops_without_restart() const noexcept {
        return path() == TargetedResourceCommandPath::CueStopOrStart
            && !action_pair_nonzero();
    }
};

[[nodiscard]] constexpr bool
is_observed_menu_2034_target_key(std::uint16_t value) noexcept {
    for (const auto observed : ObservedMenu2034TargetKeys) {
        if (value == observed) {
            return true;
        }
    }
    return false;
}

} // namespace care::runtime
