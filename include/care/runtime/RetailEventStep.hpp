#pragma once
#include <care/runtime/RetailRawRegistry.hpp>
#include <care/runtime/RetailDelegateBatch.hpp>
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace care::runtime::startup {
// One bounded iteration of the original event loop, ending before an
// unresolved indirect handler ABI. A ready handler is locked in RAM; this
// is an execution frontier, not a successfully executed event.
enum class StepStatus {Idle,Blocked,HandlerReady,NoObject,HandlerExecuted};
struct EventStep {
    StepStatus status{StepStatus::Blocked};
    std::uint32_t blocked_target{},handler_target{};
    Word handler_slot{},handle{},payload{};
};
template<class RouterLike>
[[nodiscard]] EventStep select_event_0240CA(RouterLike& router,
                                            std::span<Word> r) noexcept {
    EventStep out{};
    if(!near_room(r,0x22C2,7)){out.blocked_target=0x0240CA;return out;}
    auto value=[&](std::uint32_t a,std::span<const Word> args={}) noexcept {
        const auto result=router.invoke_value(delegate::Invocation{a,args});
        if(!result||*result>0xFFFFu){out.blocked_target=a;return std::optional<Word>{};}
        return std::optional<Word>{static_cast<Word>(*result)};
    };
    const auto pending=value(0x0211FF);
    if(!pending)return out;
    r[0x21D0]=*pending;
    auto queue=[&](Word q) noexcept {
        const std::array<Word,2> pop{q,0x22C2};
        const auto popped=value(0x01C1FE,pop);
        if(!popped)return false;
        if(*popped!=1)return true;
        const std::array<Word,1> frame{0x22C2};
        const auto found=value(0x02111E,frame);
        if(!found)return false;
        r[0x21D0]=*found;return true;
    };
    if(r[0x21D0]==0){
        if(!queue(r[0x21D2]))return out;
        if(r[0x21D0]==0){
            for(auto a:{0x01494Eu,0x024153u,0x024202u}){
                if(!router.invoke(delegate::Invocation{a,{}})){
                    out.blocked_target=a;return out;
                }
            }
            if(!queue(r[0x21D1]))return out;
        }
    }
    if(!r[0x21D0]){out.status=StepStatus::Idle;return out;}
    out.handler_slot=r[0x21D0];
    if(out.handler_slot<0xB000||out.handler_slot>=0xD000||!near_room(r,out.handler_slot,2)){
        out.blocked_target=0x0240CA;return out;
    }
    out.handler_target=(std::uint32_t(r[out.handler_slot])<<16)|r[out.handler_slot+1];
    if(out.handler_target<0x8000||out.handler_target>=0x2BC00){out.blocked_target=0x0240CA;return out;}
    const auto handle=value(0x0212AC);
    if(!handle)return out;
    r[0x21D3]=*handle;out.handle=*handle;
    if(!*handle){out.status=StepStatus::NoObject;return out;}
    const std::array<Word,1> object{*handle};
    const auto payload=value(0x023E46,object);
    if(!payload)return out;
    r[0x21D4]=*payload;out.payload=*payload;
    if(!*payload){out.blocked_target=0x023E46;return out;}
    out.status=StepStatus::HandlerReady;
    // Original indirect handler execution is not established by Ghidra.
    // Do not fabricate success or unlock as though it had executed.
    out.blocked_target=out.handler_target;
    return out;
}
// Raw 024143..024148 constructs a far return and invokes the selected
// handler with the locked payload followed by four event words. Only a
// completed native handler may reach the original unlock at 024149.
template<class RouterLike>
[[nodiscard]] EventStep dispatch_event_0240CA(RouterLike& router,
                                              std::span<Word> r) noexcept {
    if(router.blocked_target)return {StepStatus::Blocked,router.blocked_target};
    auto step=select_event_0240CA(router,r);
    if(step.status!=StepStatus::HandlerReady)return step;
    const std::array<Word,5> args{step.payload,r[0x22C5],r[0x22C6],r[0x22C7],r[0x22C8]};
    if(!router.invoke_event_handler(step.handler_target,step.handle,args)){
        if(router.blocked_target)step.blocked_target=router.blocked_target;
        step.status=StepStatus::Blocked;return step;
    }
    const std::array<Word,1> handle{step.handle};
    if(!router.invoke({0x023E69,handle})){
        step.status=StepStatus::Blocked;step.blocked_target=0x023E69;return step;
    }
    step.status=StepStatus::HandlerExecuted;step.blocked_target=0;return step;
}
} // namespace care::runtime::startup
