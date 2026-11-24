#include <care/runtime/RetailStartupProgress.hpp>
#include <optional>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using Word=delegate::Word;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
struct Recorder {
    std::vector<std::uint32_t> seen;
    std::vector<std::vector<Word>> args;
    std::uint32_t fail{};
    std::optional<std::uint32_t> gate{0};
    bool invoke(delegate::Invocation c) noexcept {
        seen.push_back(c.target_word);args.emplace_back(c.args.begin(),c.args.end());
        return c.target_word!=fail;
    }
    std::optional<std::uint32_t> invoke_value(delegate::Invocation c) noexcept {
        if(!invoke(c))return std::nullopt;
        return gate;
    }
};
int main(){
    std::vector<Word> r(0x10000,0xFFFF);
    Recorder rec{};
    constexpr std::array<std::uint32_t,3> controller{0x00AC0E,0x02B2B4,0x00AB7D};
    for(unsigned i=0;i<controller.size();++i){
        rec={};rec.fail=controller[i];auto x=startup::controller_start_01D785(rec);
        CHECK(!x.ok&&x.parent==0x01D785&&x.target==controller[i]&&x.calls==i);
    }
    rec={};CHECK(startup::controller_start_01D785(rec).ok);
    constexpr std::array<std::uint32_t,14> runtime{0x023D42,0x01BD3D,0x01BD3D,0x020F26,
        0x026D30,0x00C007,0x00DD30,0x025C33,0x02B8A3,0x02B8AB,
        0x0156BC,0x015980,0x0157B5,0x01C478};
    rec={};auto x=startup::runtime_start_02405D(rec,r);
    CHECK(x.ok&&x.calls==runtime.size()&&rec.seen.size()==runtime.size());
    for(unsigned i=0;i<runtime.size();++i)CHECK(rec.seen[i]==runtime[i]);
    CHECK(rec.args[1]==std::vector<Word>{0x1BA4});
    CHECK(rec.args[2]==std::vector<Word>{0x1A43});
    CHECK((rec.args[10]==std::vector<Word>{0x0E08,0x1108}));
    CHECK(rec.args[13]==std::vector<Word>{1});
    CHECK(r[0x220B]==0x11&&r[0x2204]==1&&r[0x2205]==6&&r[0x2206]==1);
    CHECK(r[0x22D2]==0&&r[0x21CE]==0&&r[0x21CF]==0x28);
    rec={};rec.gate=0x20;r[0x2206]=0x1234;
    x=startup::runtime_start_02405D(rec,r);
    CHECK(x.ok&&x.calls==13&&r[0x2204]==0&&r[0x2205]==0&&r[0x2206]==0x1234);
    rec={};rec.fail=0x025C33;r[0x3D08]=0x1234;
    x=startup::runtime_start_02405D(rec,r);
    CHECK(!x.ok&&x.calls==7&&x.parent==0x025C91&&x.target==0x025C33);
    CHECK(r[0x220B]==0x11&&r[0x3D08]==0x1234);
    rec={};rec.fail=0x015980;
    x=startup::runtime_start_02405D(rec,r);
    CHECK(!x.ok&&x.target==0x015980&&r[0x22D2]==1);
    rec={};rec.gate=std::nullopt;
    x=startup::runtime_start_02405D(rec,r);
    CHECK(!x.ok&&x.target==0x02B8A3&&x.calls==8);
    rec={};x=startup::runtime_start_02405D(rec,std::span<Word>(r).first(12));
    CHECK(!x.ok&&x.target==0x02405D&&rec.seen.empty());
}
