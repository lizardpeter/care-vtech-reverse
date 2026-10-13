#include <care/runtime/RetailNativeRouter.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

#define REQUIRE(expr) do{if(!(expr))throw std::runtime_error("Native router regression failed: " #expr);}while(false)
using Word=std::uint16_t;
using care::runtime::delegate::Invocation;
struct External{std::vector<std::uint32_t> targets;bool accept{true};};
static bool external(void* raw,Invocation call)noexcept{
    auto& e=*static_cast<External*>(raw);
    e.targets.push_back(call.target_word);
    return e.accept;
}
int main(){
    std::array<Word,64> object{};
    std::vector<Word> ram(0x10000);
    care::runtime::direct::State memory{object,ram};
    External seen{};
    care::runtime::native::Router router{memory,&seen,&external};

    // 0x017F34 delegates first to already-compiled 0x014A4E.
    care::runtime::delegate::Args args{1};
    auto result=router.run_delegate(0x017F34,args);
    REQUIRE(result.all_targets_executed && result.calls_executed==4);
    REQUIRE(ram[0x140B]==1 && router.native_invocations==1);
    REQUIRE(router.external_invocations==3);
    REQUIRE((seen.targets==std::vector<std::uint32_t>{0x0181DE,0x0183A4,0x0258EA}));

    care::runtime::native::Router missing{memory};
    result=missing.run_delegate(0x017F34,args);
    REQUIRE(!result.all_targets_executed && result.calls_executed==1);
    REQUIRE(result.unresolved_target_word==0x0181DE);
    REQUIRE(missing.native_invocations==1);

    // Newly linked original-address call must be satisfied natively,
    // without an invented or external callback.
    const std::array<Word,1> leaf_arg{0xCAFE};
    REQUIRE(router.invoke(Invocation{0x025E20,leaf_arg}));
    REQUIRE(ram[0x3d24]==0x55aa);
    REQUIRE(router.native_invocations>=2);
    REQUIRE(seen.targets.empty() == false); // older delegate external calls

    seen.accept=false;seen.targets.clear();
    result=router.run_delegate(0x017F34,args);
    REQUIRE(!result.all_targets_executed && result.calls_executed==1);
    REQUIRE(result.unresolved_target_word==0x0181DE);
    REQUIRE((seen.targets==std::vector<std::uint32_t>{0x0181DE}));
    REQUIRE(!router.run_delegate(0x3FFFFF,args).all_targets_executed);
}
