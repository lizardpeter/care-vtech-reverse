#include <care/runtime/RetailRawRegistry.hpp>
#include <vector>
#include <stdexcept>
using namespace care::runtime::startup;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
int main(){
    std::vector<Word> r(0x10000);
    CHECK(clear_aux_023CAD(r).ok);
    // As on the cartridge: the scan starts at identity 0 and returns i + 1.
    for(unsigned i=1;i<=512;++i)CHECK(reserve_identity_023CC1(r).value==i&&r[0x1412]==i-1);
    CHECK(reserve_identity_023CC1(r).value==0&&r[0x1412]==0&&r[0x1A23]==0xFFFF);
    r[0x1A23+3]&=0xEFFF;
    CHECK(reserve_identity_023CC1(r).value==52&&r[0x1412]==51);
    CHECK(reset_registry_020F26(r).ok);
    // Valid synthetic class descriptor records: actual format and root event IDs,
    // not a claim that the fixture is the original cartridge's BB62 descriptor.
    constexpr Word d=0xBB62,d2=0xBC00,s=0xB100,s2=0xB102,frame=0x22C2;
    r[d]=10;r[d+1]=2;r[d+4]=0x2003;r[d+5]=s;r[d+6]=1;r[d+7]=s2;
    r[d2]=4;r[d2+1]=1;r[d2+4]=0x2003;r[d2+5]=s;
    r[s]=2;r[s+1]=0x4D59;r[s2]=2;r[s2+1]=0x4DE6;
    r[RegistryCount]=100;
    for(unsigned i=0;i<100;++i){
        const auto p=record_at(i);r[p]=i%2?d:d2;r[p+1]=0;
        r[p+2]=static_cast<Word>(i*3+1);r[p+3]=static_cast<Word>(i/10);
        r[p+4]=static_cast<Word>(i+1);
    }
    CHECK(valid_registry(r));
    for(unsigned i=0;i<100;++i)CHECK(find_registry_key_02103D(r,r[record_at(i)+2],r[record_at(i)+3]).value==i);
    CHECK(find_registry_key_02103D(r,0,0).value==0xFFFF);
    CHECK(find_registry_key_02103D(r,0xFFFF,0xFFFF).value==0xFFFF);
    r[frame]=0x2003;r[frame+3]=0x1111;r[frame+4]=0x2222;r[frame+5]=0x3333;r[frame+6]=0x4444;
    CHECK(first_event_02111E(r,frame).value==s);
    for(unsigned i=0;i<100;++i){
        CHECK(r[0x1D06]==i&&r[0x1D07]==0x2003);
        CHECK(r[0x1D08]==r[record_at(i)+2]&&r[0x1D09]==r[record_at(i)+3]);
        CHECK(r[0x1D0A]==0x1111&&r[0x1D0D]==0x4444);
        CHECK(next_event_0211FF(r).value==(i==99?0:s));
    }
    CHECK(r[0x1D07]==0&&r[0x1D0D]==0);
    r[frame]=1;CHECK(first_event_02111E(r,frame).value==s2&&r[0x1D06]==1);
    CHECK(next_event_0211FF(r).value==s2&&r[0x1D06]==3);
    r[frame]=0x2003;r[frame+1]=r[record_at(87)+2];r[frame+2]=r[record_at(87)+3];
    CHECK(first_event_02111E(r,frame).value==s&&r[0x1D06]==87&&r[0x1D07]==0);
    CHECK(next_event_0211FF(r).value==0);
    r[frame+1]=0xFFFF;r[frame+2]=0xFFFF;CHECK(first_event_02111E(r,frame).value==0);
    r[frame+1]=0;r[frame+2]=0;CHECK(first_event_02111E(r,frame).value==s);
    r[0x1F10]=1;CHECK(next_event_0211FF(r).value==s&&r[0x1D06]==0);
    r[record_at(1)+2]=r[record_at(0)+2];CHECK(!valid_registry(r));
    r[record_at(1)+2]=4;CHECK(valid_registry(r));
    // The original does not check the registry: a handler slot of FFFF is
    // returned as it is. Only a view smaller than the near space is refused.
    r[d2+5]=0xFFFF;CHECK(first_event_02111E(r,frame).value==0xFFFF);
    CHECK(!first_event_02111E(std::span<Word>(r).first(0x100),frame).ok);
}
