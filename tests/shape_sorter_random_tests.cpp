#include <care/activities/ShapeSorterRandom.hpp>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <vector>
using namespace care::activities::shape_native;
int main(){
    std::vector<Word> ram(0x4000);
    unsigned cycles=0;
    for(Word n:{4,6})for(unsigned seed=0;seed<65536;++seed){
        ram[0x2308]=word(seed);ram[0x2200]=0xffff;
        assert(init_permutation_027370(ram,n));
        for(unsigned cycle=0;cycle<2;++cycle) {
            unsigned mask=0;
            for(unsigned i=0;i<n;++i){
                auto v=next_permutation_0272F6(ram);
                assert(v&&*v<n&&!(mask&(1u<<*v)));
                mask|=1u<<*v;
            }
            assert(mask==(1u<<n)-1);
            ++cycles;
        }
    }
    for(Word divisor:{1,2,3,4,6,10,65,0x8000,0xffff}){
        for(unsigned value=0;value<65536;++value){
            Word flags=0xffff;
            auto result=divide_02B93D(word(value),divisor,flags);
            assert(result.quotient==value/divisor&&result.remainder==value%divisor);
            assert(flags==(value>divisor?0xffbf:0xffff));
        }
    }
    for(Word mode=0;mode<4;++mode)for(unsigned s=0;s<1024;++s){
        ram[0x21fd]=mode;ram[0x2308]=word(s*61);
        ram[0x3d2c]=word(s*5);ram[0x3d2d]=word(s*17);
        assert(initialize_from_ram_02B4B5(ram));
        const unsigned n=mode&1?3:2;
        unsigned mask=0;
        for(unsigned i=0;i<n;++i){
            const Word a=ram[0x25+i],b=ram[0x33+i];
            assert(a<2*n&&b<2*n&&a!=b&&!(mask&(1u<<a))&&!(mask&(1u<<b)));
            mask|=(1u<<a)|(1u<<b);
        }
        assert(mask==(1u<<(2*n))-1);
        assert(ram[0x24]==(s*22)%n&&ram[0x32]==ram[0x24]);
    }
    std::cout<<cycles<<" complete permutations, 589824 divide inputs, 4096 activity initializations passed\n";
}
