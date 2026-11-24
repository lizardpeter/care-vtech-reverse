#pragma once
#include <care/runtime/RetailStartupCore.hpp>
#include <care/runtime/RetailDelegateBatch.hpp>
#include <array>
#include <cstdint>
#include <span>

namespace care::runtime::startup {
struct Progress {
    bool ok{};
    std::uint32_t parent{},target{},calls{};
};
// A diagnostic expansion of the original 0x01D785 and 0x02405D bodies.
// The two 0xF000-iteration delay loops have no exported memory effects;
// they are deliberately omitted in the logical register model. This is
// NOT hardware timing equivalence. Unknown calls stop at their real address.
template<class RouterLike>
[[nodiscard]] Progress controller_start_01D785(RouterLike& router) noexcept {
    Progress out{false,0x01D785,0,0};
    for(auto address:{0x00AC0Eu,0x02B2B4u,0x00AB7Du}){
        if(!router.invoke(delegate::Invocation{address,{}})){
            out.target=address;return out;
        }
        ++out.calls;
    }
    out.ok=true;return out;
}

template<class RouterLike>
[[nodiscard]] Progress runtime_start_02405D(RouterLike& router,
                                            std::span<Word> r) noexcept {
    Progress out{false,0x02405D,0,0};
    if(!near_room(r,0x3D23)){out.target=out.parent;return out;}
    auto call=[&](std::uint32_t address,std::span<const Word> args={}) noexcept {
        if(!router.invoke(delegate::Invocation{address,args})){
            out.target=address;return false;
        }
        ++out.calls;return true;
    };
    if(!call(0x023D42))return out;
    r[0x21D2]=0x1BA4;r[0x21D1]=0x1A43;
    const std::array<Word,1> main{0x1BA4},input{r[0x21D1]};
    if(!call(0x01BD3D,main)||!call(0x01BD3D,input)||
       !call(0x020F26)||!call(0x026D30)||!call(0x00C007)||!call(0x00DD30))return out;
    r[0x2862]=1;
    // 0x025C91(0x11) stores the word then invokes 0x025C33. Its
    // Ghidra return registers are unresolved; the caller discards them.
    // Do not turn the decompiler's empty switch-like body into success.
    r[0x220B]=0x11;
    if(!call(0x025C33)){out.parent=0x025C91;return out;}
    r[0x3D08]=0x17;r[0x3D0A]=7;r[0x2204]=0;r[0x2205]=0;
    const auto gate=router.invoke_value(delegate::Invocation{0x02B8A3,{}});
    if(!gate){out.target=0x02B8A3;return out;}
    ++out.calls;
    if(*gate==0){
        r[0x2204]=1;r[0x2205]=6;
        if(!call(0x02B8AB))return out;
    }
    const std::array<Word,2> video_buffers{0x0E08,0x1108};
    if(!call(0x0156BC,video_buffers))return out;
    r[0x22D2]=1;
    if(!call(0x015980))return out;
    r[0x22D2]=0;
    if(!call(0x0157B5))return out;
    r[0x3D23]=static_cast<Word>((r[0x3D23]&0xFFF9)|2);
    r[0x21CE]=0;r[0x21CF]=0x28;
    const std::array<Word,1> bank{1};
    if(!call(0x01C478,bank))return out;
    if(r[0x2204]!=0)r[0x2206]=1;
    out.ok=true;return out;
}
} // namespace care::runtime::startup
