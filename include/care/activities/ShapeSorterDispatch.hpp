#pragma once
#include <care/activities/ShapeSorterRandom.hpp>

namespace care::activities::shape_native {
// Only the reviewed class/event/handler triples are admitted. The caller owns
// class lookup, receiver resolution, heap locking, and external service wiring.
// Unknown handlers must fall through to the native router's unresolved path.
enum class Dispatch { Unhandled, Completed, Failed };
struct Binding { Word descriptor,event; std::uint32_t handler; };
inline constexpr std::array bindings{
    Binding{0xb8e1,1,0x0232ca}, Binding{0xb8e1,0x2010,0x0232bd},
    Binding{0xb8e1,0x2014,0x023238}, Binding{0xb8e1,0x2015,0x023241},
    Binding{0xb8e1,0x201a,0x0231cf},
    Binding{0xbab8,0x0103,0x027e98}, Binding{0xbab8,0x2014,0x027e63},
    Binding{0xbab8,0x2015,0x027e6c}, Binding{0xbab8,0x201e,0x027f77},
    Binding{0xb97e,0x0103,0x022608}, Binding{0xb97e,0x2004,0x022673},
    Binding{0xb97e,0x2014,0x0225dc}, Binding{0xb97e,0x2015,0x0225e5}
};

// 0231CF: register the recurring 100-unit timer, read both sprite positions
// via the 00EEE8 record layout (including its two scratch stores), retarget.
template<class Services>
bool enter_0231CF(std::span<Word> ram,std::span<Word> obj,Services& svc) {
    if(ram.size()<=0x3d2d||obj.size()<0x23)return false;
    auto timer=svc.timer(ram[0x10],ram[0x11],100,1);
    if(!timer)return false;
    obj[1]=*timer;
    for(Word side=0;side<2;++side) {
        const Word sprite=ram[0x1e + side];
        Word x=Empty;
        if(sprite<100) {
            const unsigned p=0x65a+16u*sprite;
            ram[0xd9d]=x=ram[p]; ram[0xd9e]=ram[p+1];
        }
        obj[0x1e + side]=x;
        if(!retarget_02324A(obj,side,[&](Word d){return counter_modulo(ram,d);}))return false;
    }
    return true;
}

// Call only after the receiver key and the actual ROM handler address have
// been validated. RAM is the live word bus, not a detached state snapshot.
template<class Services>
Dispatch dispatch(Word descriptor,std::uint32_t handler,std::span<Word> ram,
                  std::span<Word> obj,std::span<const Word> rom,
                  const Event& e,Services& svc) {
    bool known=false;
    for(const auto& b:bindings)if(b.descriptor==descriptor&&b.event==e[0]&&b.handler==handler)known=true;
    if(!known)return Dispatch::Unhandled;
    if(ram.size()<=0x3d2d||obj.size()<(descriptor==0xb8e1?0x23u:8u))return Dispatch::Failed;
    const auto mod=[&](Word d){return counter_modulo(ram,d);};
    const auto parity=[&](){return counter_parity(ram);};
    const auto result=[](bool ok){return ok?Dispatch::Completed:Dispatch::Failed;};
    switch(handler) {
    case 0x0231cf:return result(enter_0231CF(ram,obj,svc));
    case 0x0232ca:return result(tick_0232CA(ram,obj,e,svc,mod,parity));
    case 0x0232bd:{const Word offset=word(0x1a+unsigned(e[3]));if(offset>=obj.size())return Dispatch::Failed;obj[offset]=1;break;}
    case 0x023238:obj[0x22]=1;break;
    case 0x023241:obj[0x22]=0;break;
    case 0x027e98:return result(tick_027E98(ram,obj,svc));
    case 0x027e63:case 0x0225dc:obj[7]=1;break;
    case 0x027e6c:return result(resume_027E6C(ram,obj,svc));
    case 0x027f77:return result(spawn_027F77(ram,obj,rom,e,svc));
    case 0x022608:return result(target_tick_022608(ram,obj,rom,svc));
    case 0x022673:return result(score_022673(ram,obj,rom,e,svc,mod,parity));
    case 0x0225e5:return result(target_resume_0225E5(obj,svc));
    default:return Dispatch::Unhandled;
    }
    return Dispatch::Completed;
}
} // namespace care::activities::shape_native
