#include <care/runtime/RetailGameplayPrimitives.hpp>

#include <cstddef>
#include <cstdint>

namespace care::runtime::primitives {
Word zero_0113a0() noexcept { return 0; }
Word zero_027204() noexcept { return 0; }
Word one_02b858() noexcept { return 1; }

std::optional<Word> read_first_02b24a(std::span<const Word> object) noexcept {
    if(object.empty())return std::nullopt;
    return object[0];
}
bool conditional_write_016aa3(Word condition,std::span<Word> dest,Word value) noexcept {
    if(condition!=0)return true;
    if(dest.empty())return false;
    dest[0]=value;
    return true;
}
bool clear_feedback_00fa12(std::span<Word> object,Word expected,Word flag) noexcept {
    if(object.size()<9)return false;
    if(flag!=0||expected!=object[8])object[3]=0;
    return true;
}
bool advance_state_012e6b(std::span<Word> object) noexcept {
    if(object.size()<13)return false;
    object[4]=0;
    if(object[0]==5){object[0]=object[1];return true;}
    if(object[0]!=6)return true;
    if(object[11]!=0||object[12]!=0){object[0]=1;return true;}
    object[0]=3;
    return true;
}
bool push_pair_025699(std::span<Word> object,Word a,Word b,Word index) noexcept {
    const std::uint32_t pos_a=1U+2U*index;
    const std::uint32_t pos_b=2U+2U*index;
    if(object.size()<=13||pos_b>=object.size())return false;
    Word count=static_cast<Word>(object[13]+1U);
    object[13]=(count==5?Word{0x14}:count);
    object[pos_a]=a;
    object[pos_b]=b;
    return true;
}
Word blend_rgb555_01a30b(Word from,Word to,Word step) noexcept {
    const auto channel=[step](Word first,Word last,unsigned shift)->Word {
        const std::uint32_t old=(first>>shift)&31U;
        const std::uint32_t replacement=(last>>shift)&31U;
        const std::uint32_t intermediate=old*32U+(replacement-old)*step;
        return static_cast<Word>((intermediate>>5U)&31U);
    };
    return static_cast<Word>(
        channel(from,to,0)|
        (static_cast<Word>(channel(from,to,5))<<5)|
        (static_cast<Word>(channel(from,to,10))<<10)
    );
}
} // namespace care::runtime::primitives
