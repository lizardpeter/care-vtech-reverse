#include <care/runtime/RetailObjectServices.hpp>
#include <care/runtime/RetailEventIteration.hpp>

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
    // 0x2103D: sorted 32-bit key search, then host-side object lookup.
    if (const auto* record = registry_.lookup(key)) return find(record->handle);
    return nullptr;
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
    if (registry_.size() == RetailObjectRegistry::MaxRecords)
        return fail(Code::RegistryFull);
    const auto block = heap_.allocate(descriptor.instance_words);
    if (!block) return fail(Code::HeapExhausted);
    const Word handle = block->handle;
    const auto constructed = invoke_locked(handle, descriptor.constructor_target_word,
                                           constructor_args);
    if (!constructed.ok()) {
        (void)heap_.erase(handle); // roll back rejected construction
        return fail(constructed.code);
    }
    // 0x2BA83 key-generation ABI still unresolved; host-generated unique
    // key retains the retail record width and original registry sorting.
    auto key = next_creation_key_++;
    while (key == 0 || registry_.lookup(key)) key = next_creation_key_++;
    RetailObjectRegistry::Record record{
        static_cast<Word>(descriptor.descriptor_word), 0,
        static_cast<Word>(key & 0xFFFF), static_cast<Word>(key >> 16), handle};
    if (!registry_.insert(record)) {
        (void)heap_.erase(handle);
        return fail(Code::RegistryFull);
    }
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
RetailObjectServices::DispatchBatchResult RetailObjectServices::dispatch_frame(
    const RetailEventFrame& frame) {
    std::vector<ClassDescriptor> descriptors;
    descriptors.reserve(objects_.size());
    for (const auto& object : objects_) {
        const auto existing=std::find_if(descriptors.begin(),descriptors.end(),
            [&](const ClassDescriptor& d) noexcept {
                return d.descriptor_word==object.descriptor_word;
            });
        if(existing==descriptors.end()) {
            ClassDescriptor d{};
            d.descriptor_word=object.descriptor_word;
            d.handlers=object.handlers;
            d.handler_count=static_cast<Word>(object.handlers.size());
            descriptors.push_back(std::move(d));
        }
    }
    RetailEventIteration scanner(registry_,descriptors);
    DispatchBatchResult result{};
    for(auto match=scanner.first(frame);match;match=scanner.next()){
        const auto outcome=invoke_locked(match->object_handle,
            match->handler_target_word,frame.payload);
        if(!outcome.ok()){
            result.code=outcome.code;
            result.failed_handle=match->object_handle;
            return result;
        }
        ++result.handlers_called;
    }
    return result;
}

RetailObjectServices::Result RetailObjectServices::release(Word handle) {
    const auto it = std::find_if(objects_.begin(), objects_.end(),
        [handle](const Object& object) noexcept { return object.handle == handle; });
    if (it == objects_.end()) return fail(Code::UnknownObject, handle);
    const auto destructed = invoke_locked(handle, it->destructor_word, {});
    if (!destructed.ok()) return destructed;
    if (heap_.erase(handle) != RetailObjectHeap::ReleaseResult::Released)
        return fail(Code::HeapCorrupt, handle);
    if (!registry_.remove_handle(handle))
        return fail(Code::HeapCorrupt, handle);
    objects_.erase(it);
    return {Code::Ok, handle};
}
RetailObjectServices::Result RetailObjectServices::release_by_creation_key(
    std::uint32_t key) {
    const auto* record = registry_.lookup(key);
    return record ? release(record->handle) : fail(Code::UnknownObject);
}
bool RetailObjectServices::registry_valid() const noexcept {
    if (!registry_.valid() || registry_.size() != objects_.size()) return false;
    for (const auto& object : objects_) {
        const auto* found = registry_.lookup(object.creation_key);
        if (!found || found->handle != object.handle ||
            found->descriptor_word != object.descriptor_word) return false;
    }
    return true;
}
RetailObjectServices::Result RetailObjectServices::release_all() {
    while (!objects_.empty()) {
        auto result = release(objects_.back().handle);
        if (!result.ok()) return result;
    }
    return {Code::Ok, 0};
}
} // namespace care::runtime
