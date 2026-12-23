// Reproduce the obsolete Win32 SDK macro even in Linux CI.
#define far
#include <care/runtime/RetailMenuNative.hpp>
#ifdef far
#error Legacy far macro leaked into cartridge address decoding
#endif
#include <care/runtime/RetailModeResourcePrefix.hpp>
#include <array>
#include <stdexcept>
#include <vector>
namespace mn=care::runtime::menu_native;
#define CHECK(x) do { if(!(x))throw std::runtime_error(#x); } while(false)
int main(){
    using mn::Word;
    CHECK(mn::far(0,0)==0);
    CHECK(mn::far(63,0xFFFF)==0x3FFFFF);
    CHECK(!mn::far(64,0));
    std::vector<Word> r(0x400000,0);
    constexpr std::uint32_t header=0x31000;
    for(unsigned i=0;i<39;++i){
        const Word m=static_cast<Word>((i+1)%39);
        r[mn::ModeTable+10*i]=m;
        r[0xADA7+2*m]=3;r[0xADA8+2*m]=0x1000;
    }
    CHECK(mn::read_mode(r,0)->index==38);
    CHECK(mn::read_mode_index(r,0)->raw[0]==1);
    CHECK(!mn::read_mode_index(r,39));
    std::array<Word,10> root{};root.fill(0xAAAA);
    const auto first=mn::root_after_settings_024D27(r,root,0x1234,0x5678);
    CHECK(first&&first->raw[0]==1&&first->index==0);
    CHECK((root==std::array<Word,10>{0,0xAAAA,0xAAAA,0xAAAA,0,8,8,0xAAAA,0xFFFF,0xAAAA}));
    CHECK(r[0x2209]==0x1234&&r[0x220A]==0x5678);
    r[header]=320;r[header+1]=240;
    r[header+0x15]=0x1600;r[header+0x16]=0x1700;
    r[header+0x20]=0x1800;r[header+0x21]=0x1900;
    r[header+0xD]=2;r[header+0x13]=8;
    r[header+0x18]=4;r[header+0x1E]=8;
    for(unsigned j=0;j<6;++j)r[header+6+j]=static_cast<Word>(0x100+j);
    for(unsigned attrs=0;attrs<=0xFFFF;++attrs){
        r[header+0xC]=static_cast<Word>(attrs);
        r[header+0x17]=static_cast<Word>(attrs^0xFFFF);
        const auto h=mn::decode_resource_header(r,header);
        CHECK(h&&h->width==320&&h->height==240);
        CHECK(h->first.attributes==attrs&&h->second.attributes==(attrs^0xFFFF));
        CHECK(h->first.tile_width==(8u<<((attrs>>4)&3)));
        CHECK(h->first.tile_height==(8u<<((attrs>>6)&3)));
        CHECK(h->second.tile_width==(8u<<(((attrs^0xFFFF)>>4)&3)));
        CHECK(h->second.tile_height==(8u<<(((attrs^0xFFFF)>>6)&3)));
        CHECK(h->first.control==10&&h->second.control==12);
        CHECK(h->first.tilemap==0x1600&&h->second.attribute_map==0x1900);
        CHECK(h->segment_inputs[2][1]==0x105);
        CHECK(mn::apply_resource_prefix_00C021(r,0x1D,*h));
        CHECK(r[0x201F]==attrs&&r[0x2023]==h->first.tile_width&&r[0x2024]==h->first.tile_height);
    }
    CHECK(r[0x2052]==0x1D&&r[0x203D]==320&&r[0x203E]==240);
    CHECK(r[0x22D4]==0xF0&&r[0x2813]==0);
    CHECK(!mn::decode_resource_header(r,0x3FFFFF));
    mn::Config c{};c.address=0x2D0C1;c.count=3;c.style=1;
    c.choices[1].count=1;c.choices[1].targets[0]=0x1A;
    c.choices[2].count=1;c.choices[2].targets[0]=0x20;
    std::array<Word,15> o{};
    CHECK(mn::construct_0186EE(o,1,2,2,0xD0C1,c));
    CHECK(o[0]==1&&o[1]==2&&o[5]==1&&o[6]==3&&o[7]==2&&o[8]==0xD0C1);
    for(unsigned settings=0;settings<=0xFFFF;++settings){
        o[4]=0;
        const auto result=mn::confirm_main(o,c,static_cast<Word>(settings),0xFFFF,0);
        CHECK(result.ok&&!result.blocked&&result.target==((settings&0x100)?0x10:0x0F));
        CHECK(result.cursor_flags==0xFFF3);
    }
    for(unsigned style=0;style<2;++style)for(unsigned start=0;start<3;++start)
        for(unsigned mask=0;mask<=0xFFFF;++mask){
            o[5]=static_cast<Word>(style);o[4]=static_cast<Word>(start);
            CHECK(mn::release_018B53(o));
            const auto result=mn::direction_018B5C(o,static_cast<Word>(mask));
            const auto dec=style?0x10:1,inc=style?0x20:2;
            unsigned expected=start;
            if(mask&dec){if(start)expected=start-1;}
            else if(mask&inc){if(start<2)expected=start+1;}
            CHECK(result.ok&&result.accepted&&o[2]==0&&o[4]==expected);
            CHECK(result.sound==(start==expected?0xC004:0xC01B));
            CHECK(!mn::direction_018B5C(o,static_cast<Word>(mask)).accepted);
        }
    o[4]=1;o[13]=1;
    CHECK(mn::confirm_main(o,c,0,0,0).blocked);
    o[13]=0;c.choices[1].count=33;
    CHECK(mn::confirm_main(o,c,0,0,0).blocked);
}
