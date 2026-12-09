#include <care/runtime/RetailSceneTransfer.hpp>
#include <stdexcept>
#include <vector>
#include <array>
namespace mn=care::runtime::menu_native;
using mn::Word;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(){
    std::vector<Word> r(0x400000,0);
    for(unsigned a=0;a<=0xFFFF;++a)for(Word b:{Word{0},Word{1},Word{2},Word{3},Word{8},Word{16},Word{32},Word{64},Word{255},Word{32768},Word{65535}}){
        r[0x2200]=0xFFFF;
        const auto d=mn::divide_02B93D(r,static_cast<Word>(a),b);
        // 0x02B93D (proven through 0x02BB0B by the differential test): exact
        // division for these divisors; a zero divisor gives 0xFFFF r a (0 r 0
        // for a == 0), and the long-division path clears 0x2200 bit 6.
        const unsigned q=b?a/b:(a?0xFFFFu:0u),rem=b?a%b:a;
        CHECK(d&&d->quotient==q&&d->remainder==rem);
        CHECK(r[0x2200]==((a>b)?0xFFBFu:0xFFFFu));
    }
    constexpr unsigned h=0x31000;
    r[h]=320;r[h+1]=240;r[h+0xC]=0x30;r[h+0x17]=0xC0;
    r[h+0xD]=2;r[h+0x13]=8;r[h+0x18]=4;r[h+0x1E]=8;
    r[h+0x15]=0x1000;r[h+0x16]=0x1800;r[h+0x20]=0x2000;r[h+0x21]=0x2400;
    auto scene=mn::decode_resource_header(r,h);CHECK(scene);
    CHECK(mn::apply_resource_geometry_00C021(r,0x1D,*scene));
    CHECK(r[0x2023]==64&&r[0x2024]==8&&r[0x2025]==30&&r[0x2026]==5);
    CHECK(r[0x2033]==8&&r[0x2034]==64&&r[0x2035]==3&&r[0x2036]==40);
    CHECK(r[0x2814]==0x1000&&r[0x2815]==0x1800&&r[0x281A]==0x2000&&r[0x281B]==0x2400);
    CHECK(r[0x2813]==0&&r[0x2819]==0&&r[0x2820]==0);
    scene->second.tile_width=0;CHECK(!mn::apply_resource_geometry_00C021(r,1,*scene)&&r[0x2052]==0x1D);
    r[0xDDE]=100;r[0xDDF]=200;r[0xDE2]=99;r[0xDE3]=300;
    r[0xDE6]=400;r[0xDE7]=0xFFFF;r[0xDEA]=50;r[0xDEB]=0;
    CHECK(mn::apply_scroll_prefix_00C809(r));
    CHECK(r[0x2810]==0xFFFF&&r[0x2811]==100&&r[0x2816]==static_cast<Word>(-350)&&r[0x2817]==1);
    for(unsigned i=0;i<256;++i)r[0x1FFF0+i]=static_cast<Word>(i+100);
    CHECK(mn::copy_far_00BF93(r,r,0x2B00,1,0xFFF0,256));
    for(unsigned i=0;i<256;++i)CHECK(r[0x2B00+i]==i+100);
    CHECK(!mn::copy_far_00BF93(r,r,0x7FFF,1,0xFFF0,2));
    CHECK(!mn::copy_far_00BF93(r,r,0x2B00,63,0xFFFF,2)&&r[0x2B00]==100);
    CHECK(!mn::copy_far_00BF93(r,r,0x2B00,0,0x7FFF,2));
    constexpr unsigned source=0x32000,dest=0x1000;
    for(unsigned i=0;i<20;++i)r[source+i]=static_cast<Word>(i+1);
    for(unsigned sy=0;sy<4;++sy)for(unsigned sx=0;sx<5;++sx)
        for(unsigned dy=0;dy<3;++dy)for(unsigned dx=0;dx<7;++dx)
            for(unsigned w=0;w<=7;++w)for(unsigned hgt=0;hgt<=3;++hgt){
                std::array<Word,21> expected{};expected.fill(0xAAAA);
                std::fill_n(r.begin()+dest,21,Word{0xAAAA});
                for(unsigned y=0;y<hgt;++y)for(unsigned x=0;x<w;++x)
                    expected[((dy+y)%3)*7+(dx+x)%7]=static_cast<Word>(1+((sy+y)%4)*5+(sx+x)%5);
                CHECK(mn::copy_ring_00C982(r,r,{source,dest,5,4,7,3,sx,sy,dx,dy,w,hgt}));
                CHECK(std::equal(expected.begin(),expected.end(),r.begin()+dest));
            }
    CHECK(!mn::copy_ring_00C982(r,r,{source,0x27FF,5,4,7,3,0,0,0,0,1,1}));
    CHECK(!mn::copy_ring_00C982(r,r,{source,dest,0,4,7,3,0,0,0,0,1,1}));
}
