#pragma once
#include <care/runtime/RetailDelegateBatch.hpp>
#include <care/runtime/RetailStartupProgress.hpp>
#include <cstdint>
#include <span>

namespace care::runtime::boot {
// The startup body at 0x02B9A5 calls into an unbounded event loop at
// 0x0240CA. This probe stops before that loop, even after all prior calls
// succeed. No fabricated boot success or substitute menu is returned.
struct Result {
    std::uint32_t completed_calls{};
    std::uint32_t blocked_parent{};
    std::uint32_t blocked_target{};
    bool reached_event_loop{};
    std::uint32_t completed_nested_calls{};
};

// RouterLike is the native router (or a deterministic unit-test recorder).
// Caller must provide logical word memory shared by its router. No CPU
// interpretation takes place. The caller must disable external fallback.
template<bool ExpandRuntime=false,class RouterLike>
[[nodiscard]] Result probe_02B9A5(
    RouterLike& router,std::span<delegate::Word> ram) noexcept {
    Result out{};
    if(ram.size()<0x10000){
        out.blocked_parent=0x02B9A5;out.blocked_target=0x02B9A5;return out;
    }
    auto call=[&](std::uint32_t address,
                  std::span<const delegate::Word> args={}) noexcept {
        if(!router.invoke(delegate::Invocation{address,args})){
            out.blocked_parent=0x02B9A5;out.blocked_target=address;return false;
        }
        ++out.completed_calls;return true;
    };
    if(!call(0x02B878))return out;
    ram[0x2862]=1;ram[0x3D22]=0;ram[0x2204]=0;
    if(!call(0x0258C6)||!call(0x025C9F))return out;
    // Original 0x0287DE is a two-call forwarding body. Preserve its
    // nested failure address, rather than treating the wrapper as linked.
    const auto delegated=router.run_delegate(0x0287DE,{});
    if(!delegated.all_targets_executed){
        out.blocked_parent=0x0287DE;
        out.blocked_target=delegated.unresolved_target_word;
        return out;
    }
    ++out.completed_calls;
    if(!call(0x025B92)||!call(0x025CB9)||!call(0x017566)||
       !call(0x01C442))return out;
    ram[0x3D0C]|=0x80;
    if constexpr(ExpandRuntime){
        const auto controller=startup::controller_start_01D785(router);
        out.completed_nested_calls+=controller.calls;
        if(!controller.ok){
            out.blocked_parent=controller.parent;out.blocked_target=controller.target;
            return out;
        }
        ++out.completed_calls;
        const auto runtime=startup::runtime_start_02405D(router,ram);
        out.completed_nested_calls+=runtime.calls;
        if(!runtime.ok){
            out.blocked_parent=runtime.parent;out.blocked_target=runtime.target;
            return out;
        }
        ++out.completed_calls;
    }else if(!call(0x01D785)||!call(0x02405D))return out;
    const delegate::Word root[]={0xBB62,0,0};
    if(!call(0x0212CC,root)){
        if constexpr(requires{router.blocked_parent;router.blocked_target;}){
            if(router.blocked_target){out.blocked_parent=router.blocked_parent;out.blocked_target=router.blocked_target;}
        }
        return out;
    }
    out.reached_event_loop=true;
    out.blocked_parent=0x02B9A5;out.blocked_target=0x0240CA;
    return out;
}
} // namespace care::runtime::boot
