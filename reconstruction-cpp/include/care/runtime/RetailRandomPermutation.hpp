#pragma once
#include <care/runtime/RetailColorRules.hpp>
#include <optional>

namespace care::runtime::menu_native {
// Native transcription of the 0x27370 / 0x2720A / 0x272F6 iterator
// for positive counts 2..12. The original 0x27204 returns zero on this
// cartridge. External caller supplies DAT2308 (hardware seed not modeled).
// Original signed remainder helper 0x2BA0E is used for the sentinel -1.
struct RandomPermutation {
    Word seed{};
    int count{},stride{},pivot{},left{-1},right{-1},left_dir{-1},right_dir{1};
    unsigned yielded{};
    Word random(Word bound) noexcept {
        seed=color_rng_step_0271C0(seed);
        return bound?static_cast<Word>(seed%bound):Word{0xFFFF};
    }
    int advance(int cell,int& dir,int side,int peer) const noexcept {
        bool turn=false;
        if(side==-1){
            if(dir==-1&&cell==0){cell=stride-1;turn=true;}
            else if(dir==1&&cell==count-stride){cell=count-1;turn=true;}
        }else{
            if(dir==-1&&cell==stride-1){cell=0;turn=true;}
            else if(dir==1&&cell==count-1){cell=count-stride;turn=true;}
        }
        if(!turn){const int n=cell+dir*stride;if(n>=0&&n<count)return n;cell+=side;}
        if(cell%stride==peer%stride)return -1;
        dir=-dir;return cell;
    }
    void rewind() noexcept {
        left=pivot;left_dir=-1;right_dir=1;
        right=advance(pivot,right_dir,1,left);yielded=0;
    }
    bool init(unsigned n) noexcept {
        if(n<2||n>12)return false;
        count=static_cast<int>(n);
        stride=n<3?1:static_cast<int>(random(0x7FFF)%(n/3))+2;
        pivot=random(0xEFFF)%n;rewind();return true;
    }
    std::optional<Word> next() noexcept {
        if(count<2||count>12||stride<1||stride>count||pivot<0||pivot>=count||yielded>=static_cast<unsigned>(count))return std::nullopt;
        unsigned branch=random(10);int result=-1;
        for(unsigned i=0;i<2;++i,++branch){
            if(branch&1){if(right!=-1){result=right;right=advance(right,right_dir,1,left);break;}}
            else if(left!=-1){result=left;left=advance(left,left_dir,-1,right);break;}
        }
        if(result<0||result>=count)return std::nullopt;
        ++yielded;
        // The gameplay callers consume at most count results per init.
        // Do not expose the unverified retail iterator restart behavior.
        return static_cast<Word>(result);
    }
};
inline bool generate_color_round(std::span<Word> ram,Word settings,RandomPermutation& rng) noexcept {
    if(ram.size()<0x2C00)return false;
    auto next=rng;
    const unsigned n=(settings&1)?6:4;
    if(!next.init(n))return false;
    std::optional<Word> target;
    for(unsigned i=0;i<n;++i){target=next.next();if(!target)return false;if(*target!=ram[8])break;}
    if(!target||*target==ram[8]||!next.init(12))return false;
    std::array<Word,12> order{};
    for(auto& p:order){const auto x=next.next();if(!x)return false;p=*x;}
    if(!color_round_01821B(ram,settings,*target,order))return false;
    rng=next;return true;
}
} // namespace care::runtime::menu_native
