#include <care/activities/ShapeSorterRuntime.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>

namespace {
void require(bool passed) {
    if (!passed) {
        throw std::runtime_error("Shape Sorter event handshake regression");
    }
}
} // namespace

int main() {
    using namespace care::activities;
    using care::runtime::retail_event_frame;

    // 0x27F77 copies the child handle from +1 to +4.
    std::array<std::uint16_t, 8> bab8{};
    bab8[ShapeSorterBab8ChildHandleOffset] = 3;
    require(retail_bab8_configure_feedback_handle(bab8));
    require(bab8[ShapeSorterBab8FeedbackHandleOffset] == 3);

    // 0x27E98 emits the confirmed 0x2010 event and child handle payload.
    const auto emitted = retail_bab8_audio_released_emission(bab8);
    require(emitted.has_value());
    require(emitted->event_id == ShapeSorterEvent2010);
    require(emitted->payload0 == 3);
    require(!retail_bab8_configure_feedback_handle(std::span(bab8).first(4)));
    require(!retail_bab8_audio_released_emission(
        std::span<const std::uint16_t>(bab8).first(4)
    ).has_value());

    // 0x232BD modifies exactly the target ready word at 0x1A + payload[0].
    std::array<std::uint16_t, 0x24> b8e1{};
    const auto event = retail_event_frame(
        emitted->event_id, {0x1111, 0x2222}, {emitted->payload0, 9, 8, 7}
    );
    require(retail_b8e1_dispatch_2010(b8e1, event)
        == ShapeSorter2010DispatchResult::Applied);
    require(b8e1[0x1D] == 1);
    require(b8e1[0x1C] == 0);
    require(b8e1[0x1E] == 0);

    const auto wrong_event = retail_event_frame(0x2011, {}, {3, 9, 8, 7});
    require(retail_b8e1_dispatch_2010(b8e1, wrong_event)
        == ShapeSorter2010DispatchResult::IgnoredEvent);
    require(retail_b8e1_dispatch_2010(
        b8e1, retail_event_frame(ShapeSorterEvent2010, {}, {0x20, 0, 0, 0})
    ) == ShapeSorter2010DispatchResult::InstanceOutOfBounds);
    require(b8e1[0x1D] == 1);

    // The CPU adds the index in 16-bit words: 0x1A + 0xFFFF wraps to 0x19.
    require(retail_b8e1_dispatch_2010(
        b8e1, retail_event_frame(ShapeSorterEvent2010, {}, {0xFFFF, 0, 0, 0})
    ) == ShapeSorter2010DispatchResult::Applied);
    require(b8e1[0x19] == 1);
}
