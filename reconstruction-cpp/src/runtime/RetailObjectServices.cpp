#include <care/runtime/RetailObjectServices.hpp>

#include <algorithm>

namespace care::runtime {
namespace {
using Code = RetailObjectServices::ResultCode;
using Result = RetailObjectServices::Result;
[[nodiscard]] Result fail(Code code, std::uint16_t handle = 0) noexcept {
    return {code, handle};
}
}

const RetailObjectServices::Object* RetailObjectServices::find(Word handle) const noexcept {
    const auto it = std::find_if(objects_.begin(), objects_.end(),
        [handle](const Object& object) noexcept { return object.handle == handle; });
    return it == objects_.end() ? nullptr : &*it;
}
const RetailObjectServices::Object* RetailObjectServices::find_by_creation_key(
    std::uint32_t key) const noexcept {
    const auto it = std::find_if(objects_.begin(), objects_.end(),
        [key](const Object& object) noexcept { return object.creation_key == key; });
    return it == objects_.end() ? nullptr : &*it;
}
RetailObjectServices::Result RetailObjectServices::invoke_locked(
    Word handle, std::uint32_t target_word, std::span<const Word> args) {
    if (target_word == 0 || callback_.invoke == nullptr)
        return fail(Code::MissingCallback, handle);
    if (!heap_.lock(handle)) return fail(Code::HeapCorrupt, handle);
    const bool success = callback_.invoke(callback_.context, target_word, handle, heap_, args);
    const auto unlocked = heap_.unlock(handle);
    if (unlocked == RetailObjectHeap::ReleaseResult::Missing)
        return fail(Code::HeapCorrupt, handle);
    return success ? Result{Code::Ok, handle} : fail(Code::CallbackFailed, handle);
}
RetailObjectServices::Result RetailObjectServices::create(
    const ClassDescriptor& descriptor, std::span<const Word> constructor_args) {
    if (descriptor.instance_words == 0 || descriptor.descriptor_word > 0xFFFF ||
        descriptor.constructor_target_word == 0 ||
        descriptor.destructor_target_word == 0 ||
        descriptor.handlers.size() != descriptor.handler_count)
        return fail(Code::InvalidDescriptor);
    if (callback_.invoke == nullptr) return fail(Code::MissingCallback);
    const auto block = heap_.allocate(descriptor.instance_words);
    if (!block) return fail(Code::HeapExhausted);
    const Word handle = block->handle;
    const auto constructed = invoke_locked(handle, descriptor.constructor_target_word,
                                           constructor_args);
    if (!constructed.ok()) {
        (void)heap_.erase(handle); // roll back rejected construction
        return fail(constructed.code);
    }
    auto key = next_creation_key_++;
    if (key == 0) key = next_creation_key_++;
    objects_.push_back(Object{handle, key, descriptor.descriptor_word,
                               descriptor.destructor_target_word, descriptor.handlers});
    return {Code::Ok, handle};
}
RetailObjectServices::Result RetailObjectServices::dispatch(
    Word handle, Word event_id, std::span<const Word> event_payload) {
    const Object* object = find(handle);
    if (!object) return fail(Code::UnknownObject, handle);
    const auto handler = std::find_if(object->handlers.begin(), object->handlers.end(),
        [event_id](const EventHandlerBinding& h) noexcept {
            return !h.is_null && h.event_id == event_id && h.target_word.has_value();
        });
    if (handler == object->handlers.end()) return fail(Code::MissingHandler, handle);
    return invoke_locked(handle, *handler->target_word, event_payload);
}
RetailObjectServices::Result RetailObjectServices::release(Word handle) {
    const auto it = std::find_if(objects_.begin(), objects_.end(),
        [handle](const Object& object) noexcept { return object.handle == handle; });
    if (it == objects_.end()) return fail(Code::UnknownObject, handle);
    const auto destructed = invoke_locked(handle, it->destructor_word, {});
    if (!destructed.ok()) return destructed;
    if (heap_.erase(handle) != RetailObjectHeap::ReleaseResult::Released)
        return fail(Code::HeapCorrupt, handle);
    objects_.erase(it);
    return {Code::Ok, handle};
}
RetailObjectServices::Result RetailObjectServices::release_all() {
    while (!objects_.empty()) {
        auto result = release(objects_.back().handle);
        if (!result.ok()) return result;
    }
    return {Code::Ok, 0};
}
} // namespace care::runtime
