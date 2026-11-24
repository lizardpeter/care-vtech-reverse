#include <care/runtime/RetailCameraPosition.hpp>
#include <stdexcept>
#include <vector>
using namespace care::runtime::startup;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(){
    std::vector<Word> r(0x3000);
    r[0x0DF2]=704;r[0x0DF3]=401;r[0x0DF4]=352;r[0x0DF5]=272;
    r[0x0DF6]=0xFF70;r[0x0DF7]=143;r[0x0DF8]=0xFF98;r[0x0DF9]=103;
    r[0x0DFC]=r[0x0DFD]=16;r[0x0DFE]=r[0x0DFF]=32;
    r[0x22DB]=r[0x22DC]=2;r[0x22DD]=r[0x22DE]=1;r[0x2200]=0xFFFF;
    CHECK(position_camera_014568(r,350,140).value==1);
    CHECK(r[0x0DE2]==175&&r[0x0DE3]==70&&r[0x0DEA]==350&&r[0x0DEB]==140);
    CHECK(r[0x0DDE]==160&&r[0x0DDF]==64&&r[0x0DE6]==192&&r[0x0DE7]==128);
    CHECK(r[0x0DE0]==671&&r[0x0DE1]==319&&r[0x0DE8]==703&&r[0x0DE9]==383);
    CHECK(r[0x0DDA]==510&&r[0x0DDB]==269&&r[0x0DDC]==510&&r[0x0DDD]==269);
    CHECK(r[0x0DEE]==334&&r[0x0DF0]==685&&r[0x0DEF]==129&&r[0x0DF1]==400);
    CHECK(r[0x140C]==256&&r[0x140D]==256&&r[0x22D4]==0&&(r[0x2200]&64)==0);
    // A frozen second page keeps its old coordinates, including the
    // original mixed-height edge correction in 147B6..147D9.
    r[0x140B]=1;r[0x0DEB]=200;r[0x0DED]=439;
    CHECK(position_camera_014568(r,384,161).value==1);
    CHECK(r[0x0DD8]==703&&r[0x0DD9]==400&&r[0x0DDC]==510&&r[0x0DDD]==269);
    CHECK(r[0x0DEA]==350&&r[0x0DEB]==200&&r[0x0DE7]==160&&r[0x0DE9]==415);
    auto before=r;
    CHECK(position_camera_014568(r,385,161).value==0&&r==before);
    CHECK(position_camera_014568(r,384,162).value==0&&r==before);
    r[0x22D6]=1;r[0x22D7]=10;r[0x22D8]=20;r[0x22D9]=329;r[0x22DA]=259;
    CHECK(position_camera_014568(r,10,20).value==1);
    before=r;CHECK(position_camera_014568(r,9,20).value==0&&r==before);
    CHECK(position_camera_014568(r,10,21).value==0&&r==before);
    r[0x22DB]=0;before=r;CHECK(!position_camera_014568(r,10,20).ok&&r==before);
    CHECK(!position_camera_014568(std::span<Word>(r).first(100),0,0).ok);
}
