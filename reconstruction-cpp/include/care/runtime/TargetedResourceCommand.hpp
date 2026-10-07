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

struct TargetedResourceCommand2034 final {
    std::uint16_t target_key{};

    [[nodiscard]] constexpr bool
    targets(std::uint16_t receiver_key) const noexcept {
        return target_key == receiver_key;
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
