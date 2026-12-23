#include <care/runtime/RetailEventIteration.hpp>
namespace care::runtime {
void RetailEventIteration::reset() noexcept {
    pending_event_ = 0; broadcast_ = false; selected_index_.reset();
}
const ClassDescriptor* RetailEventIteration::descriptor(std::uint16_t word) const noexcept {
    for (const auto& klass:classes_) if(klass.descriptor_word==word)return &klass;
    return nullptr;
}
std::optional<RetailEventMatch> RetailEventIteration::match_at(std::size_t i) noexcept {
    const auto* object=registry_.at(i);
    if(!object)return std::nullopt;
    const auto* klass=descriptor(object->descriptor_word);
    if(!klass)return std::nullopt;
    const EventHandlerBinding* binding=nullptr;
    for(const auto& h:klass->handlers) {
        if(!h.is_null && h.event_id==pending_event_){binding=&h;break;}
    }
    if(!binding || !binding->target_word || !registry_.select_index(i))
        return std::nullopt;
    selected_index_=i;
    return RetailEventMatch{
        .handler_slot_word=binding->slot_word,
        .handler_target_word=*binding->target_word,
        .object_handle=object->handle,
        .object_key=object->key(),
        .registry_index=i,
        .event_id=pending_event_,
        .payload=frame_.payload,
    };
}
std::optional<RetailEventMatch> RetailEventIteration::scan_from(std::size_t i) noexcept {
    for(;i<registry_.size();++i) if(auto m=match_at(i))return m;
    reset();return std::nullopt;
}
std::optional<RetailEventMatch> RetailEventIteration::first(
    const RetailEventFrame& frame) noexcept {
    reset();frame_=frame;
    if(frame.event_id==0)return std::nullopt;
    pending_event_=frame.event_id;
    const auto low=frame.routing_context[0], high=frame.routing_context[1];
    if(low || high){
        const auto key=(static_cast<std::uint32_t>(high)<<16U)|low;
        const auto index=registry_.find_index(key);
        const auto result=index==RetailObjectRegistry::InvalidIndex
            ?std::nullopt:match_at(index);
        pending_event_=0; // targeted dispatch does not continue broadcast
        return result;
    }
    broadcast_=true;
    return scan_from(0);
}
std::optional<RetailEventMatch> RetailEventIteration::next() noexcept {
    if(!broadcast_ || pending_event_==0 || !selected_index_)return std::nullopt;
    return scan_from(*selected_index_+1U);
}
std::optional<RetailEventMatch> retail_02111E_first(
    RetailEventIteration& it,const RetailEventFrame& frame) noexcept {
    return it.first(frame);
}
std::optional<RetailEventMatch> retail_0211FF_next(RetailEventIteration& it) noexcept {
    return it.next();
}
} // namespace care::runtime
