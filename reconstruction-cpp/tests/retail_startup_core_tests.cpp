#include <care/runtime/RetailStartupCore.hpp>
#include <vector>
#include <stdexcept>
using namespace care::runtime::startup;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
int main(){
    std::vector<Word> r(0x20000,0xAAAA);
    // As on the hardware: cartridge writes (0x8000 and up) are ignored and
    // the address wraps at 16 bits.
    CHECK(fill_01750B(r,0xFFFF,0x1234,1).ok&&r[0xFFFF]==0xAAAA);
    CHECK(fill_01750B(r,0xFFFF,0x1234,2).ok&&r[0xFFFF]==0xAAAA&&r[0]==0x1234&&r[0x10000]==0xAAAA);
    r[0]=0xAAAA;
    CHECK(fill_01750B(r,0,0,0).ok&&r[0]==0xAAAA);
    CHECK(reset_registry_020F26(r).ok);
    for(unsigned i=0x1D05;i<=0x1F04;++i)CHECK(r[i]==0);
    CHECK(r[0x1F05]==0xAAAA&&r[0x1F10]==0);
    CHECK(r[0x1412]==0&&r[0x1A22]==0xAAAA&&r[0x1A43]==0xAAAA);
    for(unsigned i=0x1A23;i<0x1A43;++i)CHECK(r[i]==0);
    CHECK(reset_records_00DD30(r).ok&&r[0x0D98]==100);
    for(unsigned i=0;i<0x640;++i){const unsigned k=i%16;CHECK(r[0x655+i]==(k>=9&&k<=11?0xFFFF:0));}
    for(unsigned i=0x255;i<0x655;++i)CHECK(r[i]==0);
    for(unsigned i=0xC95;i<0xD95;++i)CHECK(r[i]==0);
    CHECK(r[0xD95]==0xAAAA&&r[0xD96]==0&&r[0xD97]==0);
    constexpr Word q=0x1BA4,out=0x22C2;
    r[0x3D21]=0xAA00;CHECK(clear_queue_01BD3D(r,q).ok);
    CHECK(r[q]==0&&r[q+1]==0&&r[q+2]==0&&r[0x3D21]==0xAA02);
    CHECK(dequeue_01C1FE(r,q,out).value==0&&r[out]==0xAAAA);
    for(unsigned h=0;h<50;++h)for(unsigned count=1;count<=50;++count){
        r[q]=count;r[q+1]=h;r[q+2]=(h+count)%50;
        for(unsigned j=0;j<7;++j)r[q+3+7*h+j]=static_cast<Word>(0x100*h+j);
        auto res=dequeue_01C1FE(r,q,out);CHECK(res.ok&&res.value==1);
        for(unsigned j=0;j<7;++j)CHECK(r[out+j]==0x100*h+j);
        CHECK(r[q]==count-1&&r[q+1]==(count==1?0:(h+1)%50));
        CHECK(r[q+2]==(count==1?0:(h+count)%50));
        CHECK(r[0x3D21]==0xAA02);
    }
    // The original does not check the header: a count above 50 still dequeues.
    r[q]=51;r[q+1]=1;r[q+2]=2;CHECK(dequeue_01C1FE(r,q,out).value==1&&r[q]==50&&r[q+1]==2);
    r[0x1408]=0x1357;r[0x1F11]=0x2468;r[0x3D0C]=0xABCD;
    CHECK(controller_defaults_00AB7D(r).ok);
    CHECK(r[0x22B3]==0x1357&&r[0x22B4]==0x1357&&r[0x22B5]==0x2468);
    CHECK(r[0x3D0B]==((0xABCD&0xFCFF)|0x9400));
    CHECK(r[0x3D21]==0xBB02&&r[0x3D22]==0x3300);
    auto tiny=std::span<Word>(r).first(20);
    CHECK(!reset_records_00DD30(tiny).ok&&!reset_registry_020F26(tiny).ok);
    CHECK(!controller_defaults_00AB7D(tiny).ok&&!clear_queue_01BD3D(tiny,q).ok);
}
