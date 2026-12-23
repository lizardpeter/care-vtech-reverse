#pragma once

#include <care/runtime/ClassDescriptor.hpp>
#include <care/runtime/RetailObjectHeap.hpp>
#include <care/runtime/RetailObjectRegistry.hpp>
#include <care/runtime/EventDispatcher.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace care::runtime {

// Native connected implementation for original allocator/constructor/destructor
// dependency graph 0x20F58, 0x212CC, 0x21338, and 0x23EC3.
// The original sorted 5-word registry / parent-ownership ABI is NOT yet proven:
// this is a safe composed runtime, not claimed binary-equivalent source.
class RetailObjectServices final {
public:
    using Word = std::uint16_t;
    using Invoke = bool (*)(void* context, std::uint32_t target_word,
                           Word object_handle, RetailObjectHeap& heap,
                           std::span<const Word> args) noexcept;
    struct Callback final {
        void* context{};
        Invoke invoke{};
    };
    struct Object final {
        Word handle{};
        std::uint32_t creation_key{};
        std::uint32_t descriptor_word{};
        std::uint32_t destructor_word{};
        std::vector<EventHandlerBinding> handlers{};
    };
    enum class ResultCode : std::uint8_t {
        Ok, UnknownObject, MissingHandler, InvalidDescriptor,
        HeapExhausted, MissingCallback, CallbackFailed, HeapCorrupt, RegistryFull,
    };
    struct Result final {
        ResultCode code{ResultCode::Ok};
        Word handle{};
        [[nodiscard]] bool ok() const noexcept { return code == ResultCode::Ok; }
    };

    RetailObjectServices() noexcept = default;
    explicit RetailObjectServices(Callback callback) noexcept : callback_(callback) {}

    [[nodiscard]] Result create(const ClassDescriptor& descriptor,
                                std::span<const Word> constructor_args = {});
    [[nodiscard]] Result release(Word handle);
    [[nodiscard]] Result release_by_creation_key(std::uint32_t key);
    [[nodiscard]] Result dispatch(Word handle, Word event_id,
                                  std::span<const Word> event_payload = {});
    // Descriptor-driven broadcast/targeted event iteration, 0x2111E/0x211FF.
    struct DispatchBatchResult final {
        ResultCode code{ResultCode::Ok};
        std::size_t handlers_called{};
        Word failed_handle{};
        [[nodiscard]] bool ok() const noexcept { return code == ResultCode::Ok; }
    };
    [[nodiscard]] DispatchBatchResult dispatch_frame(const RetailEventFrame& frame);

    [[nodiscard]] Result release_all();

    [[nodiscard]] const Object* find(Word handle) const noexcept;
    [[nodiscard]] const Object* find_by_creation_key(std::uint32_t key) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return objects_.size(); }
    [[nodiscard]] const RetailObjectRegistry& registry() const noexcept { return registry_; }
    [[nodiscard]] bool registry_valid() const noexcept;
    [[nodiscard]] RetailObjectHeap& heap() noexcept { return heap_; }
    [[nodiscard]] const RetailObjectHeap& heap() const noexcept { return heap_; }

private:
    // Callbacks cannot recursively modify this service. The original
    // cartridge payload is locked for each callback, then released.
    RetailObjectHeap heap_{};
    RetailObjectRegistry registry_{};
    Callback callback_{};
    std::vector<Object> objects_{};
    std::uint32_t next_creation_key_{1};
    [[nodiscard]] Result invoke_locked(Word handle, std::uint32_t target_word,
                                       std::span<const Word> args);
};

} // namespace care::runtime
