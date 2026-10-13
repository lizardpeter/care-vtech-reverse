#include <care/activities/ShapeSorterRuntime.hpp>

#include <cstddef>

namespace care::activities {

bool retail_bab8_configure_feedback_handle(
    std::span<std::uint16_t> instance_words
) noexcept {
    if (instance_words.size() <= ShapeSorterBab8FeedbackHandleOffset) {
        return false;
    }
    instance_words[ShapeSorterBab8FeedbackHandleOffset] =
        instance_words[ShapeSorterBab8ChildHandleOffset];
    return true;
}

std::optional<ShapeSorter2010Emission>
retail_bab8_audio_released_emission(
    std::span<const std::uint16_t> instance_words
) noexcept {
    if (instance_words.size() <= ShapeSorterBab8FeedbackHandleOffset) {
        return std::nullopt;
    }
    return ShapeSorter2010Emission{
        .event_id = ShapeSorterEvent2010,
        .payload0 = instance_words[ShapeSorterBab8FeedbackHandleOffset],
    };
}

ShapeSorter2010DispatchResult retail_b8e1_dispatch_2010(
    std::span<std::uint16_t> coordinator_instance,
    const care::runtime::RetailEventFrame& frame
) noexcept {
    if (frame.event_id != ShapeSorterEvent2010) {
        return ShapeSorter2010DispatchResult::IgnoredEvent;
    }

    // Match the ROM's 16-bit indexed address calculation, including wrap.
    const auto offset = shape_sorter_event2010_write_offset(frame.payload[0]);
    if (static_cast<std::size_t>(offset) >= coordinator_instance.size()) {
        return ShapeSorter2010DispatchResult::InstanceOutOfBounds;
    }
    coordinator_instance[offset] = 1;
    return ShapeSorter2010DispatchResult::Applied;
}

} // namespace care::activities
