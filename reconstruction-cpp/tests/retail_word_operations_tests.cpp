#include <care/platform/RetailWordOperations.hpp>
#include <array>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <vector>
using namespace care::platform;
int main() {
    std::vector<Word> ram(0x22000);
    for (std::uint32_t i=0;i<ram.size();++i) ram[i]=static_cast<Word>(i^0x55aa);
    assert(copy_forward_0174ab(ram,0x300,0x100,8));
    for (int i=0;i<8;++i) assert(ram[0x300+i]==ram[0x100+i]);
    assert(fill_words_01750b(ram,0x500,0xabcd,9));
    assert(fill_words_01a107(ram,0x600,0x1234,9));
    assert(fill_words_00b40c(ram,0x700,0x4321,9));
    for (int i=0;i<9;++i) {
        assert(ram[0x500+i]==0xabcd && ram[0x600+i]==0x1234);
        assert(ram[0x700+i]==0x4321);
    }
    assert(copy_startup_0174fe(ram));
    for (int i=0;i<0x400;++i) assert(ram[0x2c00+i]==ram[0x255+i]);
    ram[0x1fffe]=0x1234;ram[0x1ffff]=0x5678;
    ram[0x20000]=0x9abc;ram[0x20001]=0xdef0;
    assert(copy_far_source_0174c7(ram,0x300,{1,0xfffe},4));
    assert(ram[0x300]==0x1234 && ram[0x303]==0xdef0);
    assert(copy_far_to_near_025d29(ram,{1,0xfffe},0x380,4));
    assert(ram[0x383]==0xdef0);
    // Far writes reach only bank-0 RAM; the cartridge ignores the rest.
    const Word bank1_word=ram[0x1fff3];
    assert(copy_near_to_far_025d3b(ram,0x380,{1,0xfff0},4));
    assert(ram[0x1fff3]==bank1_word);
    assert(copy_near_to_far_025d3b(ram,0x380,{0,0x1000},4));
    assert(ram[0x1003]==0xdef0);
    // Beyond the memory provided the read is open bus (0), as on hardware.
    assert(copy_far_source_0174c7(ram,0x300,{2,0xfffe},4));
    assert(ram[0x300]==0 && ram[0x303]==0);
    assert(copy_forward_0174ab(ram,0x100,0x100,0));
    assert(!copy_forward_0174ab(ram,0xffff,0x100,2));
    const std::array<Word,3> before{ram[0x400],ram[0x401],ram[0x402]};
    assert(copy_backward_0174b9(ram,0x404,0x402,3));
    for (int i=0;i<3;++i) assert(ram[0x402+i]==before[i]);
    SegmentedWordAddress address{1,0xfffe};
    add_far_offset_017518(address,3);
    assert(address.segment==2 && address.offset==1);
    add_far_017526(address,5,0xffff);
    assert(address.segment==8 && address.offset==0);
}
