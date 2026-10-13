#include <care/runtime/RetailDelegateBatch.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace care::runtime::delegate;
#define REQUIRE(expr) do { if(!(expr))throw std::runtime_error("Care delegate regression: " #expr); }while(false)
struct ExpectedCall { std::uint32_t target; std::vector<Word> args; };
struct Context { std::vector<ExpectedCall> expected; std::size_t index{}; std::size_t fail_at{static_cast<std::size_t>(-1)}; };
static bool invoke(void* raw, Invocation call) noexcept {
    auto& c=*static_cast<Context*>(raw);
    if(c.index>=c.expected.size())return false;
    const auto& e=c.expected[c.index];
    if(call.target_word!=e.target||call.args.size()!=e.args.size()||!std::equal(call.args.begin(),call.args.end(),e.args.begin()))return false;
    return c.index++!=c.fail_at;
}
int main() {
    const Args args{0x1011,0x2022,0x3033,0x4044,0x5055,0x6066};
    auto registry=functions();
    REQUIRE(registry.size()==FunctionCount);
    for(std::size_t i=1;i<registry.size();++i)REQUIRE(registry[i-1].original_word_address<registry[i].original_word_address);
    {Context ctx{.expected={
      ExpectedCall{0x008460,std::vector<Word>{}},
      ExpectedCall{0x0084CB,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00845B(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==2&&ctx.index==2);
    State missing{};result=fn_00845B(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x008460);
    ctx.index=0;ctx.fail_at=1;result=fn_00845B(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x0084CB&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x00A01C,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00A014(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_00A014(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x00A01C);
    }
    {Context ctx{.expected={
      ExpectedCall{0x00A046,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00A03E(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_00A03E(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x00A046);
    }
    {Context ctx{.expected={
      ExpectedCall{0x00A17B,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00A118(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_00A118(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x00A17B);
    }
    {Context ctx{.expected={
      ExpectedCall{0x02B224,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00A165(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_00A165(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x02B224);
    }
    {Context ctx{.expected={
      ExpectedCall{0x00AF75,std::vector<Word>{}},
      ExpectedCall{0x00AF75,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00AF6B(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==2&&ctx.index==2);
    State missing{};result=fn_00AF6B(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x00AF75);
    ctx.index=0;ctx.fail_at=1;result=fn_00AF6B(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x00AF75&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x00D9C8,std::vector<Word>{args[0]}},
      ExpectedCall{0x0174FE,std::vector<Word>{}},
      ExpectedCall{0x00D75F,std::vector<Word>{args[0]}},
      ExpectedCall{0x00D9DC,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00D7AB(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==4&&ctx.index==4);
    State missing{};result=fn_00D7AB(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x00D9C8);
    ctx.index=0;ctx.fail_at=1;result=fn_00D7AB(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x0174FE&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x00DE9C,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_00DFF9(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_00DFF9(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x00DE9C);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00F914(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_00F914(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_010118(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_010118(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x014C30,std::vector<Word>{Word{0x000032},Word{0x00006E},Word{0x00010E},Word{0x000096},args[0]}},
      ExpectedCall{0x010670,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_010126(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==2&&ctx.index==2);
    State missing{};result=fn_010126(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x014C30);
    ctx.index=0;ctx.fail_at=1;result=fn_010126(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x010670&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x00215D},Word{0x00007F},Word{0x00003F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_011288(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_011288(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_012062(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_012062(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x00215E},Word{0x00007F},Word{0x00003F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_012B58(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_012B58(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_012CD8(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_012CD8(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_0137EB(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0137EB(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_014DF4(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_014DF4(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x002164},Word{0x00007F},Word{0x00004F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_0155FE(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0155FE(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
    }
    {Context ctx{.expected={
      ExpectedCall{0x015797,std::vector<Word>{}},
      ExpectedCall{0x0157AC,std::vector<Word>{}},
      ExpectedCall{0x019FEE,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_015E7E(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==3&&ctx.index==3);
    State missing{};result=fn_015E7E(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x015797);
    ctx.index=0;ctx.fail_at=1;result=fn_015E7E(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x0157AC&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_016BD3(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_016BD3(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x00215C},Word{0x00007F},Word{0x00004F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_017497(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_017497(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_017F26(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_017F26(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x014A4E,std::vector<Word>{Word{0x000002},args[0]}},
      ExpectedCall{0x0181DE,std::vector<Word>{args[0]}},
      ExpectedCall{0x0183A4,std::vector<Word>{args[0],Word{0x000001}}},
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x002138},Word{0x00007F},Word{0x00004F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_017F34(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==4&&ctx.index==4);
    State missing{};result=fn_017F34(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x014A4E);
    ctx.index=0;ctx.fail_at=1;result=fn_017F34(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x0181DE&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x01A107,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01A6B0(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01A6B0(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01A107);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01A900(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01A900(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01AF4E(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01AF4E(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01B6B1(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01B6B1(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x01BD3D,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_01BD54(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01BD54(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01BD3D);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01D21B(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01D21B(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01E467(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01E467(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01F204(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01F204(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01F5C0(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01F5C0(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01FAFB(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01FAFB(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x002161},Word{0x00007F},Word{0x00004F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_01FE8D(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01FE8D(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
    }
    {Context ctx{.expected={
      ExpectedCall{0x01FEF0,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_01FEF2(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01FEF2(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01FEF0);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0208A1,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_0208E1(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0208E1(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0208A1);
    }
    {Context ctx{.expected={
      ExpectedCall{0x02BAF9,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_021816(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_021816(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x02BAF9);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_0218B4(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0218B4(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021A90,std::vector<Word>{args[0],Word{0x000001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_021B92(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_021B92(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021A90);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02215B(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02215B(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_023207(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_023207(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x01C954,std::vector<Word>{Word{0x00000F}}},
      ExpectedCall{0x025B3F,std::vector<Word>{Word{0x00000F}}},
      ExpectedCall{0x01C278,std::vector<Word>{Word{0x002003}}},
    }};
    State st{&ctx,&invoke};auto result=fn_0236BB(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==3&&ctx.index==3);
    State missing{};result=fn_0236BB(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01C954);
    ctx.index=0;ctx.fail_at=1;result=fn_0236BB(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x025B3F&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x029614,std::vector<Word>{Word{0x000004},Word{0x000004},Word{0x001388}}},
    }};
    State st{&ctx,&invoke};auto result=fn_023C9F(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_023C9F(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x029614);
    }
    {Context ctx{.expected={
      ExpectedCall{0x026E62,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_024364(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_024364(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x026E62);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_024431(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_024431(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_0247FC(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0247FC(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_025081(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_025081(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_025633(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_025633(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x01C278,std::vector<Word>{Word{0x002003}}},
    }};
    State st{&ctx,&invoke};auto result=fn_025800(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_025800(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01C278);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_025EE4(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_025EE4(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02620C(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02620C(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_026410(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_026410(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02672E(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02672E(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_026CEF(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_026CEF(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_027435(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_027435(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_027678(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_027678(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02790E(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02790E(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_027B72(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_027B72(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_0280E4(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0280E4(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x00C004},Word{0x000046},Word{0x00003F},Word{0x000001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_028349(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_028349(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02866B(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02866B(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0287E3,std::vector<Word>{}},
      ExpectedCall{0x0287F0,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_0287DE(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==2&&ctx.index==2);
    State missing{};result=fn_0287DE(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0287E3);
    ctx.index=0;ctx.fail_at=1;result=fn_0287DE(st,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==1&&result.unresolved_target_word==0x0287F0&&ctx.index==2);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_028F62(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_028F62(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_0293B6(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0293B6(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x01C278,std::vector<Word>{Word{0x002003}}},
    }};
    State st{&ctx,&invoke};auto result=fn_0295B9(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0295B9(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01C278);
    }
    {Context ctx{.expected={
      ExpectedCall{0x01C278,std::vector<Word>{Word{0x002003}}},
    }};
    State st{&ctx,&invoke};auto result=fn_0295EC(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0295EC(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01C278);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_029A7A(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_029A7A(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_029AF3(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_029AF3(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_029CAD(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_029CAD(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_029DC1(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_029DC1(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x029DFB,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_029DCF(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_029DCF(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x029DFB);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02A32A(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02A32A(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02A6C2(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02A6C2(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02A8A8(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02A8A8(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02A9BF(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02A9BF(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02AB54(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02AB54(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02AC57(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02AC57(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02AD56(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02AD56(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02AF3E(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02AF3E(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B105(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B105(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B1A6(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B1A6(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B3C0(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B3C0(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B5CF(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B5CF(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B673(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B673(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B6F1(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B6F1(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B782(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B782(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021338,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B810(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B810(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021338);
    }
    {Context ctx{.expected={
      ExpectedCall{0x025D3B,std::vector<Word>{Word{0x0021EE}}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B848(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B848(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x025D3B);
    }
    {Context ctx{.expected={
      ExpectedCall{0x02B9E1,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B9DA(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B9DA(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x02B9E1);
    }
    {Context ctx{.expected={
      ExpectedCall{0x02BA67,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02BA5D(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02BA5D(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x02BA67);
    }
    {Context ctx{.expected={
      ExpectedCall{0x02BA8D,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02BA83(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02BA83(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x02BA8D);
    }
    return 0;
}
