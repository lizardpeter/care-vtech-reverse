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
// ROM word 0x00A03E; source pseudocode SHA256 prefix 2badbef6fcd8
Result fn_00A03E(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x00A046,call_0))return {false,0,0x00A046};
    return {true,1,0};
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
// ROM word 0x012B58; source pseudocode SHA256 prefix a59b1b7daaed
Result fn_012B58(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x00215E},Word{0x00007F},Word{0x00003F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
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
// ROM word 0x017497; source pseudocode SHA256 prefix 32bc1cd79a5c
Result fn_017497(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x00215C},Word{0x00007F},Word{0x00004F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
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
// ROM word 0x01BD54; source pseudocode SHA256 prefix 2aeabc47ca6f
Result fn_01BD54(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x01BD3D,call_0))return {false,0,0x01BD3D};
    return {true,1,0};
}
// ROM word 0x01FE8D; source pseudocode SHA256 prefix 1bd7e982c79b
Result fn_01FE8D(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x002161},Word{0x00007F},Word{0x00004F},Word{0x008001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
    return {true,1,0};
}
// ROM word 0x0208E1; source pseudocode SHA256 prefix 462aa4cd3d42
Result fn_0208E1(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x0208A1,call_0))return {false,0,0x0208A1};
    return {true,1,0};
}
// ROM word 0x021B92; source pseudocode SHA256 prefix 9e58291f4db5
Result fn_021B92(State& state,Args args) noexcept {
    const std::array<Word,2> call_0{args[0],Word{0x000001}};
    if(!run(state,0x021A90,call_0))return {false,0,0x021A90};
    return {true,1,0};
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
// ROM word 0x028349; source pseudocode SHA256 prefix 398644feecf3
Result fn_028349(State& state,Args args) noexcept {
    const std::array<Word,4> call_0{Word{0x00C004},Word{0x000046},Word{0x00003F},Word{0x000001}};
    if(!run(state,0x0258EA,call_0))return {false,0,0x0258EA};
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
// ROM word 0x029DCF; source pseudocode SHA256 prefix e994007a4409
Result fn_029DCF(State& state,Args args) noexcept {
    const std::array<Word,1> call_0{args[0]};
    if(!run(state,0x029DFB,call_0))return {false,0,0x029DFB};
    return {true,1,0};
}
// ROM word 0x02B9DA; source pseudocode SHA256 prefix 68f71dd0ed38
Result fn_02B9DA(State& state,Args args) noexcept {
    const std::array<Word,0> call_0{};
    if(!run(state,0x02B9E1,call_0))return {false,0,0x02B9E1};
    return {true,1,0};
}
namespace {
const Entry entries[]={
    {0x00845B,&fn_00845B},
    {0x00A03E,&fn_00A03E},
    {0x00D7AB,&fn_00D7AB},
    {0x00DFF9,&fn_00DFF9},
    {0x010126,&fn_010126},
    {0x011288,&fn_011288},
    {0x012B58,&fn_012B58},
    {0x0155FE,&fn_0155FE},
    {0x015E7E,&fn_015E7E},
    {0x017497,&fn_017497},
    {0x017F34,&fn_017F34},
    {0x01BD54,&fn_01BD54},
    {0x01FE8D,&fn_01FE8D},
    {0x0208E1,&fn_0208E1},
    {0x021B92,&fn_021B92},
    {0x023C9F,&fn_023C9F},
    {0x024364,&fn_024364},
    {0x028349,&fn_028349},
    {0x0287DE,&fn_0287DE},
    {0x029DCF,&fn_029DCF},
    {0x02B9DA,&fn_02B9DA},
};
}
std::span<const Entry> functions() noexcept {return entries;}
} // namespace care::runtime::delegate
