#include <care/runtime/RetailEventQueue.hpp>

namespace care::runtime {
namespace {
constexpr std::size_t next(std::size_t index) noexcept {
    return (index + 1U) % RetailEventQueue::Capacity;
}
}

RetailEventFrame RetailEventQueue::from_words(
    const std::array<Word, StorageWords>& mem, std::size_t index) noexcept {
    const auto offset = HeaderWords + index * FrameWords;
    return retail_event_frame(mem[offset], {mem[offset + 1], mem[offset + 2]},
        {mem[offset + 3], mem[offset + 4], mem[offset + 5], mem[offset + 6]});
}
void RetailEventQueue::to_words(std::array<Word, StorageWords>& mem,
                                 std::size_t index,
                                 const RetailEventFrame& frame) noexcept {
    const std::array<Word, 7> words{frame.event_id, frame.routing_context[0],
        frame.routing_context[1], frame.payload[0], frame.payload[1],
        frame.payload[2], frame.payload[3]};
    const auto offset = HeaderWords + index * FrameWords;
    for (std::size_t i = 0; i < words.size(); ++i) mem[offset + i] = words[i];
}
RetailEventQueue::PushResult RetailEventQueue::push(
    const RetailEventFrame& frame) noexcept {
    if (full()) return PushResult::Full;
    to_words(memory_, memory_[2], frame);
    memory_[2] = static_cast<Word>(next(memory_[2]));
    ++memory_[0];
    return PushResult::Enqueued;
}
std::optional<RetailEventFrame> RetailEventQueue::front() const noexcept {
    return empty() ? std::nullopt : std::optional(from_words(memory_, memory_[1]));
}
std::optional<RetailEventFrame> RetailEventQueue::pop() noexcept {
    if (empty()) return std::nullopt;
    auto value = from_words(memory_, memory_[1]);
    memory_[1] = static_cast<Word>(next(memory_[1]));
    --memory_[0];
    if (empty()) memory_[1] = memory_[2] = 0;
    return value;
}
std::size_t RetailEventQueue::drop_context(Word low, Word high) noexcept {
    // Matches both routing-context words. Stable compaction preserves the
    // logical FIFO; physical slot shifts may differ from ROM 0x1BD5E.
    std::array<Word, StorageWords> rebuilt{};
    std::size_t kept = 0;
    const std::size_t original = size();
    for (std::size_t i = 0; i < original; ++i) {
        const auto frame = from_words(memory_, (memory_[1] + i) % Capacity);
        if (frame.routing_context[0] == low && frame.routing_context[1] == high)
            continue;
        to_words(rebuilt, kept++, frame);
    }
    if (kept == original) return 0; // Preserve unchanged physical ring state.
    rebuilt[0] = static_cast<Word>(kept);
    rebuilt[1] = 0;
    rebuilt[2] = static_cast<Word>(kept % Capacity);
    memory_ = rebuilt;
    return original - kept;
}
void RetailEventQueue::clear() noexcept {
    // Retail 0x1BD3D clears only the three queue header words.
    memory_[0] = memory_[1] = memory_[2] = 0;
}
bool RetailEventQueue::valid() const noexcept {
    return memory_[0] <= Capacity && memory_[1] < Capacity &&
        memory_[2] < Capacity &&
        memory_[2] == (memory_[1] + memory_[0]) % Capacity;
}
RetailEventQueue::PushResult retail_01C137_enqueue(
    RetailEventQueue& queue, const RetailEventFrame& frame) noexcept {
    return queue.push(frame);
}
RetailEventQueue::PushResult retail_01C278_post(
    RetailEventQueue& main_queue, const RetailEventFrame& frame) noexcept {
    return retail_01C137_enqueue(main_queue, frame);
}
void retail_01BD3D_clear(RetailEventQueue& queue) noexcept { queue.clear(); }
void retail_01BD54_clear(RetailEventQueue& queue) noexcept {
    retail_01BD3D_clear(queue);
}
std::size_t retail_01BD5E_remove_context(
    RetailEventQueue& queue, std::uint16_t low, std::uint16_t high) noexcept {
    return queue.drop_context(low, high);
}
RetailEventQueue::PushResult RetailQueuedObjectRuntime::post(
    const RetailEventFrame& event) noexcept {
    return retail_01C278_post(main_, event);
}
RetailEventQueue::PushResult RetailQueuedObjectRuntime::post_input(
    const RetailEventFrame& event) noexcept {
    return retail_01C137_enqueue(input_, event);
}
RetailQueuedObjectRuntime::DrainResult RetailQueuedObjectRuntime::drain(
    std::size_t max_frames) {
    DrainResult result{};
    while (result.frames_processed < max_frames) {
        auto frame = main_.front();
        if (!frame) break;
        const auto invoked = objects_.dispatch_frame(*frame);
        if (!invoked.ok()) {
            result.status = invoked.code;
            result.failed_handle = invoked.failed_handle;
            return result;
        }
        (void)main_.pop();
        ++result.frames_processed;
        result.handlers_called += invoked.handlers_called;
    }
    return result;
}
RetailObjectServices::Result RetailQueuedObjectRuntime::release_by_key(
    std::uint32_t key) {
    // 0x21338 removes matching 32-bit context pairs from BOTH queues.
    // Preserve events if destructor or release fails.
    auto outcome = objects_.release_by_creation_key(key);
    if (outcome.ok()) {
        const auto low = static_cast<std::uint16_t>(key);
        const auto high = static_cast<std::uint16_t>(key >> 16U);
        (void)retail_01BD5E_remove_context(main_, low, high);
        (void)retail_01BD5E_remove_context(input_, low, high);
    }
    return outcome;
}
RetailObjectServices::Result retail_021338_release(
    RetailQueuedObjectRuntime& runtime, std::uint32_t key) {
    return runtime.release_by_key(key);
}

} // namespace care::runtime
