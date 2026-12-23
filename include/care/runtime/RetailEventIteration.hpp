#pragma once
#include <care/runtime/ClassDescriptor.hpp>
#include <care/runtime/EventDispatcher.hpp>
#include <care/runtime/RetailObjectRegistry.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
namespace care::runtime {
// Original 0x2111E initializes event dispatch lookup and 0x211FF resumes it.
// The descriptor slot is preserved; it is not the far target address.
// The edge behavior of the retail DAT_1F10 flag still needs emulator evidence.
struct RetailEventMatch final {
    std::uint16_t handler_slot_word{};
    std::uint32_t handler_target_word{};
    std::uint16_t object_handle{};
    std::uint32_t object_key{};
    std::size_t registry_index{};
    std::uint16_t event_id{};
    std::array<std::uint16_t,4> payload{};
};
class RetailEventIteration final {
public:
    RetailEventIteration(RetailObjectRegistry& registry,
                         std::span<const ClassDescriptor> classes) noexcept
        : registry_(registry), classes_(classes) {}
    [[nodiscard]] std::optional<RetailEventMatch> first(const RetailEventFrame&) noexcept;
    [[nodiscard]] std::optional<RetailEventMatch> next() noexcept;
    [[nodiscard]] std::uint16_t pending_event() const noexcept {return pending_event_;}
    [[nodiscard]] std::optional<std::size_t> selected_index() const noexcept {return selected_index_;}
    [[nodiscard]] const RetailEventFrame& source_frame() const noexcept {return frame_;}
    void reset() noexcept;
private:
    RetailObjectRegistry& registry_;
    std::span<const ClassDescriptor> classes_;
    RetailEventFrame frame_{};
    std::uint16_t pending_event_{};
    std::optional<std::size_t> selected_index_{};
    bool broadcast_{};
    [[nodiscard]] const ClassDescriptor* descriptor(std::uint16_t word) const noexcept;
    [[nodiscard]] std::optional<RetailEventMatch> match_at(std::size_t i) noexcept;
    [[nodiscard]] std::optional<RetailEventMatch> scan_from(std::size_t i) noexcept;
};
[[nodiscard]] std::optional<RetailEventMatch> retail_02111E_first(
    RetailEventIteration&, const RetailEventFrame&) noexcept;
[[nodiscard]] std::optional<RetailEventMatch> retail_0211FF_next(
    RetailEventIteration&) noexcept;
} // namespace care::runtime
