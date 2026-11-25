#pragma once
#include <care/activities/ShapeSorterGameplay.hpp>

namespace care::activities::shape_native {
// Original unsigned divide 02B93D and remainder wrapper 02BB0B.
// Equality and dividend < divisor bypass the 16-step divide loop;
// only the loop clears the observable arithmetic scratch bit 2200.6.
struct Divide {Word quotient{},remainder{};};
inline Divide divide_02B93D(Word dividend,Word divisor,Word& scratch) noexcept {
    if(!divisor)return {0,dividend};
    if(dividend>divisor)scratch=word(scratch&0xffbf);
    return {word(dividend/divisor),word(dividend%divisor)};
}
inline Word remainder_02BB0B(Word dividend,Word divisor,Word& scratch) noexcept {
    return divisor?divide_02B93D(dividend,divisor,scratch).remainder:Empty;
}
inline Word signed_remainder_02BA0E(Word a,Word b,Word& scratch) noexcept {
    const bool negative=(a&0x8000)!=0;
    scratch=word((scratch&0xfffe)|(negative?1:0));
    if(!b)return negative?Empty:0x7fff;
    const bool b_negative=(b&0x8000)!=0;
    scratch=word((scratch&0x7fff)|((negative!=b_negative)?0x8000:0));
    const Word aa=negative?word(0u-a):a,bb=b_negative?word(0u-b):b;
    const Word rem=divide_02B93D(aa,bb,scratch).remainder;
    return negative?word(0u-rem):rem;
}

// 0271C0: 16-bit cartridge generator; bit 15,1,2,4 and inverted parity.
inline Word random_0271C0(std::span<Word> ram,Word divisor) noexcept {
    auto& scratch=ram[0x2200];auto& seed=ram[0x2308];
    const Word q=divide_02B93D(seed,0x8000,scratch).quotient;
    const Word bit=word((q+(seed>>1)+(seed>>2)+(seed>>4)+1)&1);
    seed=word(unsigned(seed)*2+bit);
    return remainder_02BB0B(seed,divisor,scratch);
}

// The bounded channel-zero iterator used by Shape Sorter. Original state
// occupies 21f3..21f9. The second channel is intentionally not inferred.
inline Word walk_02720A(std::span<Word> ram,Word cursor,Word& direction,
                       int step) noexcept {
    const int n=ram[0x21f3],stride=ram[0x21f4],d=signed_word(direction);
    int x=signed_word(cursor);bool turn=false;
    if(step==-1) {
        if(d==-1&&x==0){x=stride-1;turn=true;}
        else if(d==1&&x==n-stride){x=n-1;turn=true;}
    } else {
        if(d==-1&&x==stride-1){x=0;turn=true;}
        else if(d==1&&x==n-1){x=n-stride;turn=true;}
    }
    if(!turn) {
        const int next=x+d*stride;
        if(next>=0&&next<n)return word(next);
        x+=step;
    }
    auto& scratch=ram[0x2200];
    const Word a=signed_remainder_02BA0E(word(x),word(stride),scratch);
    const Word b=signed_remainder_02BA0E(ram[step==1?0x21f5:0x21f6],
                                        word(stride),scratch);
    if(a==b)return Empty;
    direction=word(0u-direction);
    return word(x);
}

inline constexpr bool admitted_permutation_size(Word n) noexcept {return n==4||n==5||n==6||n==9||n==10||n==15||n==26;}

inline bool init_permutation_027370(std::span<Word> ram,Word n) noexcept {
    if(ram.size()<=0x2308||!admitted_permutation_size(n))return false;
    ram[0x21f3]=n;
    const Word random=random_0271C0(ram,0x7fff);
    // 02B96E is signed division; both operands in this channel are positive.
    ram[0x2200]&=0x7fff;
    const Word q=divide_02B93D(n,3,ram[0x2200]).quotient;
    ram[0x21f4]=word(remainder_02BB0B(random,q,ram[0x2200])+2);
    ram[0x21f8]=Empty;ram[0x21f9]=1;
    // 027204 is a literal-zero return in the verified cartridge.
    const Word seed=random_0271C0(ram,0xefff);
    const Word start=remainder_02BB0B(seed,n,ram[0x2200]);
    ram[0x21f5]=ram[0x21f6]=ram[0x21f7]=start;
    ram[0x21f6]=walk_02720A(ram,start,ram[0x21f9],1);
    return true;
}

inline std::optional<Word> next_permutation_0272F6(std::span<Word> ram) noexcept {
    if(ram.size()<=0x2308)return {};
    const Word n=ram[0x21f3],stride=ram[0x21f4];
    if(!admitted_permutation_size(n)||stride<2||stride>n||
       (ram[0x21f8]!=Empty&&ram[0x21f8]!=1)||
       (ram[0x21f9]!=Empty&&ram[0x21f9]!=1)||
       ram[0x21f7]>=n)return {};
    if((ram[0x21f5]>=n&&ram[0x21f5]!=Empty)||
       (ram[0x21f6]>=n&&ram[0x21f6]!=Empty)||
       (ram[0x21f5]==Empty&&ram[0x21f6]==Empty))return {};
    Word choose=random_0271C0(ram,10);
    const unsigned preferred=(choose&1)?0x21f6:0x21f5;
    if(ram[preferred]==Empty)++choose;
    const bool forward=(choose&1)!=0;
    auto& cursor=ram[forward?0x21f6:0x21f5];
    const Word value=cursor;
    cursor=walk_02720A(ram,value,ram[forward?0x21f9:0x21f8],forward?1:-1);
    if(ram[0x21f5]==Empty&&ram[0x21f6]==Empty) {
        const Word start=ram[0x21f7];
        ram[0x21f5]=ram[0x21f6]=start;
        ram[0x21f8]=Empty;ram[0x21f9]=1;
        ram[0x21f6]=walk_02720A(ram,start,ram[0x21f9],1);
    }
    return value;
}

// Original hardware-counter remainder used for pair targets and spawning.
// No host random engine; the clock owner supplies the live 3d2c/3d2d words.
inline std::optional<Word> counter_modulo(std::span<Word> ram,Word divisor) noexcept {
    if(ram.size()<=0x3d2d||!divisor)return {};
    return remainder_02BB0B(word(unsigned(ram[0x3d2c])+ram[0x3d2d]),
                             divisor,ram[0x2200]);
}
inline Word counter_parity(std::span<const Word> ram) noexcept {
    return word((unsigned(ram[0x3d2c])+ram[0x3d2d])&1);
}

// 02B4B5 + 02B4C7, with the previously unresolved original RNG closed.
inline bool initialize_from_ram_02B4B5(std::span<Word> ram) noexcept {
    if(ram.size()<=0x3d2d)return false;
    const Word n=(ram[0x21fd]&1)?3:2;ram[0x50]=n;
    if(!init_permutation_027370(ram,word(2*n)))return false;
    std::array<Word,6> draws{};
    for(unsigned i=0;i<2u*n;++i){
        auto d=next_permutation_0272F6(ram);if(!d)return false;draws[i]=*d;
    }
    const auto t1=counter_modulo(ram,n),t2=counter_modulo(ram,n);
    return t1&&t2&&initialize_02B4C7(ram,std::span(draws).first(2*n),{*t1,*t2});
}
} // namespace care::activities::shape_native
