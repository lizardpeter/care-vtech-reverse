#pragma once

#include <care/runtime/EventDispatcher.hpp>
#include <care/runtime/RetailObjectServices.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace care::runtime {

// ROM 0x01C137 uses 3 header words (count/read/write), then 50 seven-word
// frames. The two queues are at RAM words 0x1BA4 and 0x1A43.
class RetailEventQueue final {
public:
    using Word = std::uint16_t;
    static constexpr std::size_t Capacity = 0x32;
    static constexpr std::size_t FrameWords = 7;
    static constexpr std::size_t HeaderWords = 3;
    static constexpr std::size_t StorageWords = HeaderWords + Capacity * FrameWords;
    enum class PushResult : std::uint8_t { Enqueued, Full };

    [[nodiscard]] PushResult push(const RetailEventFrame& frame) noexcept;
    [[nodiscard]] std::optional<RetailEventFrame> front() const noexcept;
    [[nodiscard]] std::optional<RetailEventFrame> pop() noexcept;
    [[nodiscard]] std::size_t drop_context(std::uint16_t low, std::uint16_t high) noexcept;
    void clear() noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return memory_[0]; }
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }
    [[nodiscard]] bool full() const noexcept { return size() == Capacity; }
    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] const std::array<Word, StorageWords>& raw_words() const noexcept {
        return memory_;
    }

private:
    std::array<Word, StorageWords> memory_{};
    [[nodiscard]] static RetailEventFrame from_words(
        const std::array<Word, StorageWords>& memory, std::size_t slot) noexcept;
    static void to_words(std::array<Word, StorageWords>& memory,
                         std::size_t slot, const RetailEventFrame& frame) noexcept;
};

[[nodiscard]] RetailEventQueue::PushResult retail_01C137_enqueue(
    RetailEventQueue& queue, const RetailEventFrame& frame) noexcept;
[[nodiscard]] RetailEventQueue::PushResult retail_01C278_post(
    RetailEventQueue& main_queue, const RetailEventFrame& frame) noexcept;
void retail_01BD3D_clear(RetailEventQueue& queue) noexcept;
void retail_01BD54_clear(RetailEventQueue& queue) noexcept;
[[nodiscard]] std::size_t retail_01BD5E_remove_context(
    RetailEventQueue& queue, std::uint16_t key_low, std::uint16_t key_high) noexcept;

// Combines queue posting (0x1C278), event handler iteration (0x2111E),
// and release (0x21338) with pending-event invalidation in both queues.
// Original IRQ scheduling and parent ownership remain unverified.
class RetailQueuedObjectRuntime final {
public:
    explicit RetailQueuedObjectRuntime(RetailObjectServices& objects) noexcept
        : objects_(objects) {}
    [[nodiscard]] RetailEventQueue::PushResult post(const RetailEventFrame& event) noexcept;
    [[nodiscard]] RetailEventQueue::PushResult post_input(const RetailEventFrame& event) noexcept;
    struct DrainResult final {
        std::size_t frames_processed{};
        std::size_t handlers_called{};
        RetailObjectServices::ResultCode status{RetailObjectServices::ResultCode::Ok};
        std::uint16_t failed_handle{};
        [[nodiscard]] bool ok() const noexcept {
            return status == RetailObjectServices::ResultCode::Ok;
        }
    };
    [[nodiscard]] DrainResult drain(std::size_t max_frames = RetailEventQueue::Capacity);
    [[nodiscard]] RetailObjectServices::Result release_by_key(std::uint32_t key);
    [[nodiscard]] RetailEventQueue& main_queue() noexcept { return main_; }
    [[nodiscard]] RetailEventQueue& input_queue() noexcept { return input_; }

private:
    RetailObjectServices& objects_;
    RetailEventQueue main_{};
    RetailEventQueue input_{};
};

[[nodiscard]] RetailObjectServices::Result retail_021338_release(
    RetailQueuedObjectRuntime& runtime, std::uint32_t key);

} // namespace care::runtime
