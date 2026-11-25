#include <care/activities/ShapeSorterRuntime.hpp>

#include <cstddef>

namespace care::activities {

bool retail_b8e1_construct_prefix(
    std::span<std::uint16_t> shared_ram,
    std::span<std::uint16_t> instance,
    std::uint16_t key_low,
    std::uint16_t key_high,
    std::uint16_t sprite_handle
) noexcept {
    if (shared_ram.size() <= ShapeSorterSharedStateWord1
        || instance.size() <= ShapeSorterCoordinatorState22Offset) return false;
    shared_ram[ShapeSorterSharedStateWord0] = key_low;
    shared_ram[ShapeSorterSharedStateWord1] = key_high;
    instance[0] = sprite_handle;
    instance[1] = 0xFFFF;
    instance[ShapeSorterCoordinatorReady0Offset] = 1;
    instance[ShapeSorterCoordinatorReady1Offset] = 1;
    instance[ShapeSorterCoordinatorState22Offset] = 0;
    return true;
}

bool retail_bab8_construct_prefix(
    std::span<std::uint16_t> shared_ram,
    std::span<std::uint16_t> instance,
    std::uint16_t index,
    std::uint16_t key_low,
    std::uint16_t key_high,
    std::uint16_t sprite_handle
) noexcept {
    if (index >= ShapeSorterFallingObjectCount || instance.size() <= 7
        || shared_ram.size() <= 0x42u + 4u * index) return false;
    instance[0] = index;
    instance[1] = sprite_handle;
    instance[3] = 0;
    instance[7] = 0;
    shared_ram[0x40u + 4u * index] = key_low;
    shared_ram[0x41u + 4u * index] = key_high;
    shared_ram[0x42u + 4u * index] = 0xFFFF;
    return true;
}

std::int16_t retail_b8e1_direction_02324A(
    std::uint16_t generated,
    std::uint16_t reference
) noexcept {
    if (static_cast<std::int16_t>(generated) > static_cast<std::int16_t>(reference)) return 1;
    if (static_cast<std::int16_t>(generated) < static_cast<std::int16_t>(reference)) return -1;
    return 0;
}

ShapeSorterPairTick retail_b8e1_advance_pair_0232CA(
    std::span<std::uint16_t> instance,
    std::array<std::uint16_t, 2> retarget_random
) noexcept {
    if (instance.size() <= ShapeSorterCoordinatorState22Offset) return {};
    if (instance[ShapeSorterCoordinatorState22Offset] != 0) return {true, {}, 0};
    ShapeSorterPairTick result{true, {}, 0};
    for (unsigned side = 0; side < 2; ++side) {
        if (instance[ShapeSorterCoordinatorReady0Offset + side] == 0) continue;
        const unsigned reference_offset = ShapeSorterCoordinatorReference0Offset + side;
        const unsigned generated_offset = ShapeSorterCoordinatorGenerated0Offset + side;
        const unsigned direction_offset = ShapeSorterCoordinatorDirection0Offset + side;
        instance[reference_offset] = static_cast<std::uint16_t>(
            instance[reference_offset] + instance[direction_offset]);
        if (instance[reference_offset] == instance[generated_offset]) {
            const auto target = static_cast<std::uint16_t>(
                retarget_random[side] + (side == 0 ? 0x48u : 0xB8u));
            instance[generated_offset] = target;
            instance[direction_offset] = static_cast<std::uint16_t>(
                retail_b8e1_direction_02324A(target, instance[reference_offset]));
        }
        if ((instance[reference_offset] & 3u) == 0) {
            result.aligned_sides[result.aligned_count++] = static_cast<std::uint16_t>(side);
        }
    }
    return result;
}

bool retail_bab8_begin_201E(
    std::span<std::uint16_t> instance_words,
    std::uint16_t side,
    std::uint16_t x
) noexcept {
    if (instance_words.size() <= 7) return false;
    // 027F77: state=2, payload[0]->+4, payload[2]->+5, initial y +6=0x28;
    // the caller has already prepared the child sprite in +1.
    instance_words[2] = 2;
    instance_words[4] = side;
    instance_words[5] = x;
    instance_words[6] = 0x28;
    instance_words[3] = 1;
    return true;
}

std::optional<ShapeSorter2010Emission>
retail_bab8_audio_released_emission(
    std::span<const std::uint16_t> instance_words
) noexcept {
    if (instance_words.size() <= 4) return std::nullopt;
    return ShapeSorter2010Emission{
        .event_id = ShapeSorterEvent2010,
        .side = instance_words[4],
    };
}

ShapeSorter2010DispatchResult retail_b8e1_dispatch_2010(
    std::span<std::uint16_t> coordinator_instance,
    const care::runtime::RetailEventFrame& frame
) noexcept {
    if (frame.event_id != ShapeSorterEvent2010) {
        return ShapeSorter2010DispatchResult::IgnoredEvent;
    }
    // 0232BD consumes param_2, i.e. payload[0], not the receiver key.
    const auto offset = shape_sorter_event2010_write_offset(frame.payload[0]);
    if (static_cast<std::size_t>(offset) >= coordinator_instance.size()) {
        return ShapeSorter2010DispatchResult::InstanceOutOfBounds;
    }
    coordinator_instance[offset] = 1;
    return ShapeSorter2010DispatchResult::Applied;
}

bool retail_b8e1_pause_2014(std::span<std::uint16_t> instance) noexcept {
    if (instance.size() <= ShapeSorterCoordinatorState22Offset) return false;
    instance[ShapeSorterCoordinatorState22Offset] = 1;
    return true;
}

bool retail_b8e1_resume_2015(std::span<std::uint16_t> instance) noexcept {
    if (instance.size() <= ShapeSorterCoordinatorState22Offset) return false;
    instance[ShapeSorterCoordinatorState22Offset] = 0;
    return true;
}

ShapeSorterTickGate retail_b8e1_tick_gate_0001(
    std::span<const std::uint16_t> instance,
    const care::runtime::RetailEventFrame& frame
) noexcept {
    if (frame.event_id != 0x0001) return ShapeSorterTickGate::IgnoredEvent;
    if (instance.size() <= ShapeSorterCoordinatorState22Offset
        || instance.size() <= 1) return ShapeSorterTickGate::InstanceTooSmall;
    if (frame.routing_context[1] != 0) return ShapeSorterTickGate::NonzeroSecondaryContext;
    if (frame.routing_context[0] != instance[1]) return ShapeSorterTickGate::WrongTimer;
    if (instance[ShapeSorterCoordinatorState22Offset] != 0) return ShapeSorterTickGate::Paused;
    return ShapeSorterTickGate::Ready;
}

bool retail_bab8_pause_2014(std::span<std::uint16_t> instance) noexcept {
    if (instance.size() <= 7) return false;
    instance[7] = 1;
    return true;
}

bool retail_bab8_resume_2015(std::span<std::uint16_t> instance) noexcept {
    if (instance.size() <= 7) return false;
    // The active multi-tick resume path requires the animation services.
    if (instance[3] != 0 && instance[7] > 1) return false;
    instance[7] = 0;
    return true;
}

} // namespace care::activities
