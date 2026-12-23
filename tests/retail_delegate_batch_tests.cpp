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
      ExpectedCall{0x00A046,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_00A03E(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_00A03E(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x00A046);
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
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x00215E},Word{0x00007F},Word{0x00003F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_012B58(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_012B58(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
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
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x00215C},Word{0x00007F},Word{0x00004F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_017497(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_017497(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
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
      ExpectedCall{0x01BD3D,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_01BD54(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01BD54(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x01BD3D);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x002161},Word{0x00007F},Word{0x00004F},Word{0x008001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_01FE8D(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_01FE8D(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
    }
    {Context ctx{.expected={
      ExpectedCall{0x0208A1,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_0208E1(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_0208E1(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0208A1);
    }
    {Context ctx{.expected={
      ExpectedCall{0x021A90,std::vector<Word>{args[0],Word{0x000001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_021B92(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_021B92(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x021A90);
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
      ExpectedCall{0x0258EA,std::vector<Word>{Word{0x00C004},Word{0x000046},Word{0x00003F},Word{0x000001}}},
    }};
    State st{&ctx,&invoke};auto result=fn_028349(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_028349(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x0258EA);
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
      ExpectedCall{0x029DFB,std::vector<Word>{args[0]}},
    }};
    State st{&ctx,&invoke};auto result=fn_029DCF(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_029DCF(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x029DFB);
    }
    {Context ctx{.expected={
      ExpectedCall{0x02B9E1,std::vector<Word>{}},
    }};
    State st{&ctx,&invoke};auto result=fn_02B9DA(st,args);
    REQUIRE(result.all_targets_executed&&result.calls_executed==1&&ctx.index==1);
    State missing{};result=fn_02B9DA(missing,args);REQUIRE(!result.all_targets_executed&&result.calls_executed==0&&result.unresolved_target_word==0x02B9E1);
    }
    return 0;
}
