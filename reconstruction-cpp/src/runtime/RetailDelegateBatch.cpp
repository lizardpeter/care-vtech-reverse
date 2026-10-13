#include <care/runtime/RetailDelegateBatch.hpp>

namespace care::runtime::delegate {
namespace {
[[nodiscard]] bool run(State& s, std::uint32_t target, std::span<const Word> args) noexcept {
    return s.invoke && s.invoke(s.user, Invocation{target,args});
}
}
// ROM word 0x00845B; source pseudocode SHA256 prefix eb78932f5c91
Result fn_00845B(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x008460,call_0))return {false,0,0x008460};
    const std::array<Word,0> call_1{};
    if(!run(state,0x0084CB,call_1))return {false,1,0x0084CB};
    return {true,2,0};
}
// ROM word 0x00A014; source pseudocode SHA256 prefix 0fa8e25eb630
Result fn_00A014(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x00A01C,call_0))return {false,0,0x00A01C};
    return {true,1,0};
}
// ROM word 0x00A03E; source pseudocode SHA256 prefix 2badbef6fcd8
Result fn_00A03E(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x00A046,call_0))return {false,0,0x00A046};
    return {true,1,0};
}
// ROM word 0x00A118; source pseudocode SHA256 prefix a86fb93a00bc
Result fn_00A118(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x00A17B,call_0))return {false,0,0x00A17B};
    return {true,1,0};
}
// ROM word 0x00A165; source pseudocode SHA256 prefix 3cbda70d276c
Result fn_00A165(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x02B224,call_0))return {false,0,0x02B224};
    return {true,1,0};
}
// ROM word 0x00AF6B; source pseudocode SHA256 prefix f6609475517a
Result fn_00AF6B(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x00AF75,call_0))return {false,0,0x00AF75};
    const std::array<Word,0> call_1{};
    if(!run(state,0x00AF75,call_1))return {false,1,0x00AF75};
    return {true,2,0};
}
// ROM word 0x00D7AB; source pseudocode SHA256 prefix f44ad27c8de5
Result fn_00D7AB(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x00D9C8,call_0))return {false,0,0x00D9C8};
    const std::array<Word,0> call_1{};
    if(!run(state,0x0174FE,call_1))return {false,1,0x0174FE};
    const std::array<Word,1> call_2{args[0]};
    if(!run(state,0x00D75F,call_2))return {false,2,0x00D75F};
    const std::array<Word,0> call_3{};
    if(!run(state,0x00D9DC,call_3))return {false,3,0x00D9DC};
    return {true,4,0};
}
// ROM word 0x00DFF9; source pseudocode SHA256 prefix bfcb2b612dc2
Result fn_00DFF9(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x00DE9C,call_0))return {false,0,0x00DE9C};
    return {true,1,0};
}
// ROM word 0x00F914; source pseudocode SHA256 prefix 92230489b564
Result fn_00F914(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x010118; source pseudocode SHA256 prefix e9573b17bf29
Result fn_010118(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x010126; source pseudocode SHA256 prefix 970f66caf121
Result fn_010126(State& state,Args args) noexcept {
    const std::array<Word,5> call_0{Word{0x000032},Word{0x00006E},Word{0x00010E},Word{0x000096},args[0]};
    if(!run(state,0x014C30,call_0))return {false,0,0x014C30};
    const std::array<Word,1> call_1{args[0]};
    if(!run(state,0x010670,call_1))return {false,1,0x010670};
    return {true,2,0};
}
// ROM word 0x011288; source pseudocode SHA256 prefix 1ae5483f821d
Result fn_011288(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x00215D},Word{0x00007F},Word{0x00003F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
    return {true,1,0};
}
// ROM word 0x012062; source pseudocode SHA256 prefix a35a1378e4a4
Result fn_012062(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x012B58; source pseudocode SHA256 prefix a59b1b7daaed
Result fn_012B58(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x00215E},Word{0x00007F},Word{0x00003F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
    return {true,1,0};
}
// ROM word 0x012CD8; source pseudocode SHA256 prefix 522974d3085e
Result fn_012CD8(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0137EB; source pseudocode SHA256 prefix f97ae64ab0e2
Result fn_0137EB(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x014DF4; source pseudocode SHA256 prefix bd5e4af91412
Result fn_014DF4(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0155FE; source pseudocode SHA256 prefix fb03ed501683
Result fn_0155FE(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x002164},Word{0x00007F},Word{0x00004F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
    return {true,1,0};
}
// ROM word 0x015E7E; source pseudocode SHA256 prefix d709ae2b1d4e
Result fn_015E7E(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x015797,call_0))return {false,0,0x015797};
    const std::array<Word,0> call_1{};
    if(!run(state,0x0157AC,call_1))return {false,1,0x0157AC};
    const std::array<Word,0> call_2{};
    if(!run(state,0x019FEE,call_2))return {false,2,0x019FEE};
    return {true,3,0};
}
// ROM word 0x016BD3; source pseudocode SHA256 prefix 60894ce10459
Result fn_016BD3(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x017497; source pseudocode SHA256 prefix 32bc1cd79a5c
Result fn_017497(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x00215C},Word{0x00007F},Word{0x00004F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
    return {true,1,0};
}
// ROM word 0x017F26; source pseudocode SHA256 prefix 24727fe72c7f
Result fn_017F26(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x017F34; source pseudocode SHA256 prefix 529d1e0c2222
Result fn_017F34(State& state,Args args) noexcept {
    const std::array<Word,2> call_0{Word{0x000002},args[0]};
    if(!run(state,0x014A4E,call_0))return {false,0,0x014A4E};
    const std::array<Word,1> call_1{args[0]};
    if(!run(state,0x0181DE,call_1))return {false,1,0x0181DE};
    const std::array<Word,2> call_2{args[0],Word{0x000001}};
    if(!run(state,0x0183A4,call_2))return {false,2,0x0183A4};
    const std::array<Word,4> call_3{Word{0x002138},Word{0x00007F},Word{0x00004F},Word{0x008001}};
    if(!run(state,0x0258EA,call_3))return {false,3,0x0258EA};
    return {true,4,0};
}
// ROM word 0x01A6B0; source pseudocode SHA256 prefix 333ccef1fa4c
Result fn_01A6B0(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x01A107,call_0))return {false,0,0x01A107};
    return {true,1,0};
}
// ROM word 0x01A900; source pseudocode SHA256 prefix 0bc82f6c9b27
Result fn_01A900(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01AF4E; source pseudocode SHA256 prefix 6538c84dd8b9
Result fn_01AF4E(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01B6B1; source pseudocode SHA256 prefix 666cb0ba4d47
Result fn_01B6B1(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01BD54; source pseudocode SHA256 prefix 2aeabc47ca6f
Result fn_01BD54(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x01BD3D,call_0))return {false,0,0x01BD3D};
    return {true,1,0};
}
// ROM word 0x01D21B; source pseudocode SHA256 prefix f0b2f0e2cf69
Result fn_01D21B(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01E467; source pseudocode SHA256 prefix 5c21704a14d6
Result fn_01E467(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01F204; source pseudocode SHA256 prefix 1e959647f983
Result fn_01F204(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01F5C0; source pseudocode SHA256 prefix a5c51234528e
Result fn_01F5C0(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01FAFB; source pseudocode SHA256 prefix 286a98cbdc73
Result fn_01FAFB(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x01FE8D; source pseudocode SHA256 prefix 1bd7e982c79b
Result fn_01FE8D(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x002161},Word{0x00007F},Word{0x00004F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
    return {true,1,0};
}
// ROM word 0x01FEF2; source pseudocode SHA256 prefix ffdddf74c50d
Result fn_01FEF2(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x01FEF0,call_0))return {false,0,0x01FEF0};
    return {true,1,0};
}
// ROM word 0x0208E1; source pseudocode SHA256 prefix 462aa4cd3d42
Result fn_0208E1(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x0208A1,call_0))return {false,0,0x0208A1};
    return {true,1,0};
}
// ROM word 0x021816; source pseudocode SHA256 prefix 70f8b7d3751a
Result fn_021816(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x02BAF9,call_0))return {false,0,0x02BAF9};
    return {true,1,0};
}
// ROM word 0x0218B4; source pseudocode SHA256 prefix 6a81bc353235
Result fn_0218B4(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x021B92; source pseudocode SHA256 prefix 9e58291f4db5
Result fn_021B92(State& state,Args args) noexcept {
    const std::array<Word,2> call_0{args[0],Word{0x000001}};
    if(!run(state,0x021A90,call_0))return {false,0,0x021A90};
    return {true,1,0};
}
// ROM word 0x02215B; source pseudocode SHA256 prefix d76c935c664a
Result fn_02215B(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x023207; source pseudocode SHA256 prefix fbddf5fe4cfe
Result fn_023207(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0236BB; source pseudocode SHA256 prefix c5ab9fd61edc
Result fn_0236BB(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{Word{0x00000F}};
    if(!run(state,0x01C954,call_0))return {false,0,0x01C954};
    const std::array<Word,1> call_1{Word{0x00000F}};
    if(!run(state,0x025B3F,call_1))return {false,1,0x025B3F};
    const std::array<Word,1> call_2{Word{0x002003}};
    if(!run(state,0x01C278,call_2))return {false,2,0x01C278};
    return {true,3,0};
}
// ROM word 0x023C9F; source pseudocode SHA256 prefix 276cde7465a1
Result fn_023C9F(State& state,Args args) noexcept {
    const std::array<Word,3> call_0{Word{0x000004},Word{0x000004},Word{0x001388}};
    if(!run(state,0x029614,call_0))return {false,0,0x029614};
    return {true,1,0};
}
// ROM word 0x024364; source pseudocode SHA256 prefix 6a4adbd1aa73
Result fn_024364(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x026E62,call_0))return {false,0,0x026E62};
    return {true,1,0};
}
// ROM word 0x024431; source pseudocode SHA256 prefix df35140ed330
Result fn_024431(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0247FC; source pseudocode SHA256 prefix c92e9b0ce652
Result fn_0247FC(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x025081; source pseudocode SHA256 prefix 1523679b514b
Result fn_025081(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x025633; source pseudocode SHA256 prefix 9d8c8beaa911
Result fn_025633(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x025800; source pseudocode SHA256 prefix 03ed5c501491
Result fn_025800(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{Word{0x002003}};
    if(!run(state,0x01C278,call_0))return {false,0,0x01C278};
    return {true,1,0};
}
// ROM word 0x025EE4; source pseudocode SHA256 prefix 4e7af20cd48d
Result fn_025EE4(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02620C; source pseudocode SHA256 prefix 2a0e5792febb
Result fn_02620C(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x026410; source pseudocode SHA256 prefix e2c3f50a4c8a
Result fn_026410(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02672E; source pseudocode SHA256 prefix 04d4b7b19c23
Result fn_02672E(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x026CEF; source pseudocode SHA256 prefix b1c990f7b6b1
Result fn_026CEF(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x027435; source pseudocode SHA256 prefix 8f686e530854
Result fn_027435(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x027678; source pseudocode SHA256 prefix e8d5588eaa51
Result fn_027678(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02790E; source pseudocode SHA256 prefix 7d9924b5202a
Result fn_02790E(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x027B72; source pseudocode SHA256 prefix bd6c354048ea
Result fn_027B72(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0280E4; source pseudocode SHA256 prefix 2ecb8d1bb3bb
Result fn_0280E4(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x028349; source pseudocode SHA256 prefix 398644feecf3
Result fn_028349(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x00C004},Word{0x000046},Word{0x00003F},Word{0x000001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
    return {true,1,0};
}
// ROM word 0x02866B; source pseudocode SHA256 prefix e1437dfece32
Result fn_02866B(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0287DE; source pseudocode SHA256 prefix 254ab848ef6f
Result fn_0287DE(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x0287E3,call_0))return {false,0,0x0287E3};
    const std::array<Word,0> call_1{};
    if(!run(state,0x0287F0,call_1))return {false,1,0x0287F0};
    return {true,2,0};
}
// ROM word 0x028F62; source pseudocode SHA256 prefix 5d0f8d1771e5
Result fn_028F62(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0293B6; source pseudocode SHA256 prefix 7b26a3d9864e
Result fn_0293B6(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x0295B9; source pseudocode SHA256 prefix ca3dbc74891f
Result fn_0295B9(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{Word{0x002003}};
    if(!run(state,0x01C278,call_0))return {false,0,0x01C278};
    return {true,1,0};
}
// ROM word 0x0295EC; source pseudocode SHA256 prefix 7bff8b84bd4f
Result fn_0295EC(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{Word{0x002003}};
    if(!run(state,0x01C278,call_0))return {false,0,0x01C278};
    return {true,1,0};
}
// ROM word 0x029A7A; source pseudocode SHA256 prefix 297cf806b7b0
Result fn_029A7A(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x029AF3; source pseudocode SHA256 prefix 29c55a626e13
Result fn_029AF3(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x029CAD; source pseudocode SHA256 prefix b754878c67f9
Result fn_029CAD(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x029DC1; source pseudocode SHA256 prefix f1fc99dc4951
Result fn_029DC1(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x029DCF; source pseudocode SHA256 prefix e994007a4409
Result fn_029DCF(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x029DFB,call_0))return {false,0,0x029DFB};
    return {true,1,0};
}
// ROM word 0x02A32A; source pseudocode SHA256 prefix e5561f3c8bc1
Result fn_02A32A(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02A6C2; source pseudocode SHA256 prefix 6e90b83115be
Result fn_02A6C2(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02A8A8; source pseudocode SHA256 prefix 917b292807dc
Result fn_02A8A8(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02A9BF; source pseudocode SHA256 prefix a3201a9f8567
Result fn_02A9BF(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02AB54; source pseudocode SHA256 prefix 8c468ff6273d
Result fn_02AB54(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02AC57; source pseudocode SHA256 prefix c8a7f56f71a0
Result fn_02AC57(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02AD56; source pseudocode SHA256 prefix 5a1496a6c65e
Result fn_02AD56(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02AF3E; source pseudocode SHA256 prefix 3be633047fa7
Result fn_02AF3E(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B105; source pseudocode SHA256 prefix d17a40925a7f
Result fn_02B105(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B1A6; source pseudocode SHA256 prefix 46f357eb8848
Result fn_02B1A6(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B3C0; source pseudocode SHA256 prefix a1f4d160c729
Result fn_02B3C0(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B5CF; source pseudocode SHA256 prefix af60d6aa4f7a
Result fn_02B5CF(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B673; source pseudocode SHA256 prefix 3acdc2504e71
Result fn_02B673(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B6F1; source pseudocode SHA256 prefix fedbc2f9156b
Result fn_02B6F1(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B782; source pseudocode SHA256 prefix 2105af854416
Result fn_02B782(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B810; source pseudocode SHA256 prefix fd6d0b62fedd
Result fn_02B810(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x021338,call_0))return {false,0,0x021338};
    return {true,1,0};
}
// ROM word 0x02B848; source pseudocode SHA256 prefix dcd066228e7a
Result fn_02B848(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{Word{0x0021EE}};
    if(!run(state,0x025D3B,call_0))return {false,0,0x025D3B};
    return {true,1,0};
}
// ROM word 0x02B9DA; source pseudocode SHA256 prefix 68f71dd0ed38
Result fn_02B9DA(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x02B9E1,call_0))return {false,0,0x02B9E1};
    return {true,1,0};
}
// ROM word 0x02BA5D; source pseudocode SHA256 prefix 4f2a606e17df
Result fn_02BA5D(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x02BA67,call_0))return {false,0,0x02BA67};
    return {true,1,0};
}
// ROM word 0x02BA83; source pseudocode SHA256 prefix 686802d3a9e8
Result fn_02BA83(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x02BA8D,call_0))return {false,0,0x02BA8D};
    return {true,1,0};
}
namespace {
const Entry entries[]={
    {0x00845B,&fn_00845B},
    {0x00A014,&fn_00A014},
    {0x00A03E,&fn_00A03E},
    {0x00A118,&fn_00A118},
    {0x00A165,&fn_00A165},
    {0x00AF6B,&fn_00AF6B},
    {0x00D7AB,&fn_00D7AB},
    {0x00DFF9,&fn_00DFF9},
    {0x00F914,&fn_00F914},
    {0x010118,&fn_010118},
    {0x010126,&fn_010126},
    {0x011288,&fn_011288},
    {0x012062,&fn_012062},
    {0x012B58,&fn_012B58},
    {0x012CD8,&fn_012CD8},
    {0x0137EB,&fn_0137EB},
    {0x014DF4,&fn_014DF4},
    {0x0155FE,&fn_0155FE},
    {0x015E7E,&fn_015E7E},
    {0x016BD3,&fn_016BD3},
    {0x017497,&fn_017497},
    {0x017F26,&fn_017F26},
    {0x017F34,&fn_017F34},
    {0x01A6B0,&fn_01A6B0},
    {0x01A900,&fn_01A900},
    {0x01AF4E,&fn_01AF4E},
    {0x01B6B1,&fn_01B6B1},
    {0x01BD54,&fn_01BD54},
    {0x01D21B,&fn_01D21B},
    {0x01E467,&fn_01E467},
    {0x01F204,&fn_01F204},
    {0x01F5C0,&fn_01F5C0},
    {0x01FAFB,&fn_01FAFB},
    {0x01FE8D,&fn_01FE8D},
    {0x01FEF2,&fn_01FEF2},
    {0x0208E1,&fn_0208E1},
    {0x021816,&fn_021816},
    {0x0218B4,&fn_0218B4},
    {0x021B92,&fn_021B92},
    {0x02215B,&fn_02215B},
    {0x023207,&fn_023207},
    {0x0236BB,&fn_0236BB},
    {0x023C9F,&fn_023C9F},
    {0x024364,&fn_024364},
    {0x024431,&fn_024431},
    {0x0247FC,&fn_0247FC},
    {0x025081,&fn_025081},
    {0x025633,&fn_025633},
    {0x025800,&fn_025800},
    {0x025EE4,&fn_025EE4},
    {0x02620C,&fn_02620C},
    {0x026410,&fn_026410},
    {0x02672E,&fn_02672E},
    {0x026CEF,&fn_026CEF},
    {0x027435,&fn_027435},
    {0x027678,&fn_027678},
    {0x02790E,&fn_02790E},
    {0x027B72,&fn_027B72},
    {0x0280E4,&fn_0280E4},
    {0x028349,&fn_028349},
    {0x02866B,&fn_02866B},
    {0x0287DE,&fn_0287DE},
    {0x028F62,&fn_028F62},
    {0x0293B6,&fn_0293B6},
    {0x0295B9,&fn_0295B9},
    {0x0295EC,&fn_0295EC},
    {0x029A7A,&fn_029A7A},
    {0x029AF3,&fn_029AF3},
    {0x029CAD,&fn_029CAD},
    {0x029DC1,&fn_029DC1},
    {0x029DCF,&fn_029DCF},
    {0x02A32A,&fn_02A32A},
    {0x02A6C2,&fn_02A6C2},
    {0x02A8A8,&fn_02A8A8},
    {0x02A9BF,&fn_02A9BF},
    {0x02AB54,&fn_02AB54},
    {0x02AC57,&fn_02AC57},
    {0x02AD56,&fn_02AD56},
    {0x02AF3E,&fn_02AF3E},
    {0x02B105,&fn_02B105},
    {0x02B1A6,&fn_02B1A6},
    {0x02B3C0,&fn_02B3C0},
    {0x02B5CF,&fn_02B5CF},
    {0x02B673,&fn_02B673},
    {0x02B6F1,&fn_02B6F1},
    {0x02B782,&fn_02B782},
    {0x02B810,&fn_02B810},
    {0x02B848,&fn_02B848},
    {0x02B9DA,&fn_02B9DA},
    {0x02BA5D,&fn_02BA5D},
    {0x02BA83,&fn_02BA83},
};
}
std::span<const Entry> functions() noexcept {return entries;}
} // namespace care::runtime::delegate
