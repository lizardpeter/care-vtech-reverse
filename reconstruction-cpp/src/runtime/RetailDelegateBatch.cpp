#include <care/runtime/RetailDelegateBatch.hpp>
#include <care/runtime/NearMemory.hpp>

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
// Object releases. Each one reads a two-word child handle from its object
// (a near RAM pointer, the first stack argument) and passes it to 0x021338,
// which releases the owned child. Ghidra lost the stack argument, so the
// generated delegates called 0x021338 with nothing; these follow the
// disassembly: r1 = [bp+3] + k; push [r1], [r1+1]; call 0x021338. The
// address arithmetic is 16-bit, like the original's.
namespace {
[[nodiscard]] Result release_pair(State& state,Word pair) noexcept {
    const NearMemory m(state.memory);
    if(!m.valid())return {false,0,0x021338};
    const std::array<Word,2> handle{m.read(pair),m.read(static_cast<Word>(pair+1))};
    if(!run(state,0x021338,handle))return {false,0,0x021338};
    return {true,1,0};
}
// r1 = [bp+3] + k
[[nodiscard]] Result release_at(State& state,Word object,Word k) noexcept {
    return release_pair(state,static_cast<Word>(object+k));
}
// r1 = 2 * [[bp+3] + k] + base: the handle comes from a fixed table indexed
// by the object's slot word.
[[nodiscard]] Result release_indexed(State& state,Word object,Word k,Word base) noexcept {
    const NearMemory m(state.memory);
    if(!m.valid())return {false,0,0x021338};
    const Word slot=m.read(static_cast<Word>(object+k));
    return release_pair(state,static_cast<Word>(static_cast<Word>(slot<<1)+base));
}
}
Result fn_00F914(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_010118(State& state,Args args) noexcept {return release_at(state,args[0],18);}
Result fn_012062(State& state,Args args) noexcept {return release_at(state,args[0],14);}
Result fn_014DF4(State& state,Args args) noexcept {return release_at(state,args[0],12);}
Result fn_016BD3(State& state,Args args) noexcept {return release_at(state,args[0],12);}
Result fn_017F26(State& state,Args args) noexcept {return release_at(state,args[0],16);}
Result fn_01AF4E(State& state,Args args) noexcept {return release_at(state,args[0],8);}
Result fn_01F204(State& state,Args args) noexcept {return release_at(state,args[0],2);}
Result fn_01F5C0(State& state,Args args) noexcept {return release_at(state,args[0],9);}
Result fn_01FAFB(State& state,Args args) noexcept {return release_at(state,args[0],10);}
Result fn_0218B4(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_02215B(State& state,Args args) noexcept {return release_at(state,args[0],11);}
Result fn_024431(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_0247FC(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_025081(State& state,Args args) noexcept {return release_at(state,args[0],7);}
Result fn_025633(State& state,Args args) noexcept {return release_at(state,args[0],16);}
Result fn_025EE4(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_02620C(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_026410(State& state,Args args) noexcept {return release_at(state,args[0],6);}
Result fn_02672E(State& state,Args args) noexcept {return release_at(state,args[0],0);}
Result fn_026CEF(State& state,Args args) noexcept {return release_at(state,args[0],0);}
Result fn_027435(State& state,Args args) noexcept {return release_at(state,args[0],2);}
Result fn_027678(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_02790E(State& state,Args args) noexcept {return release_at(state,args[0],23);}
Result fn_027B72(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_0280E4(State& state,Args args) noexcept {return release_at(state,args[0],2);}
Result fn_02866B(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_028F62(State& state,Args args) noexcept {return release_at(state,args[0],5);}
Result fn_0293B6(State& state,Args args) noexcept {return release_at(state,args[0],4);}
Result fn_029A7A(State& state,Args args) noexcept {return release_at(state,args[0],0);}
Result fn_029AF3(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_029CAD(State& state,Args args) noexcept {return release_at(state,args[0],2);}
Result fn_029DC1(State& state,Args args) noexcept {return release_at(state,args[0],4);}
Result fn_02A32A(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_02A6C2(State& state,Args args) noexcept {return release_at(state,args[0],2);}
Result fn_02A8A8(State& state,Args args) noexcept {return release_at(state,args[0],4);}
Result fn_02A9BF(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_02AB54(State& state,Args args) noexcept {return release_at(state,args[0],0);}
Result fn_02AC57(State& state,Args args) noexcept {return release_at(state,args[0],0);}
Result fn_02AD56(State& state,Args args) noexcept {return release_at(state,args[0],0);}
Result fn_02B105(State& state,Args args) noexcept {return release_at(state,args[0],0);}
Result fn_02B1A6(State& state,Args args) noexcept {return release_at(state,args[0],2);}
Result fn_02B3C0(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_02B5CF(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_02B673(State& state,Args args) noexcept {return release_at(state,args[0],1);}
Result fn_02B6F1(State& state,Args args) noexcept {return release_at(state,args[0],3);}
Result fn_02B782(State& state,Args args) noexcept {return release_at(state,args[0],2);}
Result fn_02B810(State& state,Args args) noexcept {return release_at(state,args[0],1);}
Result fn_0137EB(State& state,Args args) noexcept {return release_indexed(state,args[0],4,0x000A);}
Result fn_01A900(State& state,Args args) noexcept {return release_indexed(state,args[0],3,0x0008);}
Result fn_02AF3E(State& state,Args args) noexcept {return release_indexed(state,args[0],1,0x000C);}
// Delegates rebuilt from the disassembly after Ghidra lost their arguments
// (stack words it did not see, and register inputs and outputs).
namespace {
[[nodiscard]] bool near_view(const State& s) noexcept {return NearMemory(s.memory).valid();}
[[nodiscard]] Word near(const State& s,std::uint32_t a) noexcept {
    return NearMemory(s.memory).read(static_cast<Word>(a));
}
// 0x021338 on the handle pair stored at a fixed RAM address.
[[nodiscard]] Result release_global(State& s,Word address) noexcept {
    if(!near_view(s))return {false,0,0x021338};
    const std::array<Word,2> handle{near(s,address),near(s,address+1u)};
    if(!run(s,0x021338,handle))return {false,0,0x021338};
    return {true,1,0};
}
// Mode transition 0x2003 posted through 0x01C278 with the current scene
// handle ([0x2209]:[0x220A]) and the four payload words.
[[nodiscard]] bool post_transition(State& s,Word a,Word b,Word c,Word d) noexcept {
    const std::array<Word,7> frame{0x2003,near(s,0x2209),near(s,0x220A),a,b,c,d};
    return run(s,0x01C278,frame);
}
}
// R1 = 1; call 0x00A01C.
Result fn_00A014(State& state,Args) noexcept {
    const std::array<Word,1> r{1};
    if(!run(state,0x00A01C,r))return {false,0,0x00A01C};
    return {true,1,0};
}
// R1 = [R1 + 0xA1BC]; call 0x00A17B (R1 and the rest are saved around it).
Result fn_00A118(State& state,Args args) noexcept {
    if(!near_view(state))return {false,0,0x00A17B};
    const std::array<Word,1> r{near(state,args[0]+0xA1BCu)};
    if(!run(state,0x00A17B,r))return {false,0,0x00A17B};
    return {true,1,0};
}
// R1 = [bp+3]; call 0x02B224.
Result fn_00A165(State& state,Args args) noexcept {
    const std::array<Word,1> r{args[0]};
    if(!run(state,0x02B224,r))return {false,0,0x02B224};
    return {true,1,0};
}
// 0x00AF75 fills from R2: once at 0, once at 0x27B8.
Result fn_00AF6B(State& state,Args) noexcept {
    const std::array<Word,2> first{0,0x0000};
    if(!run(state,0x00AF75,first))return {false,0,0x00AF75};
    const std::array<Word,2> second{0,0x27B8};
    if(!run(state,0x00AF75,second))return {false,1,0x00AF75};
    return {true,2,0};
}
Result fn_012CD8(State& state,Args) noexcept {return release_global(state,0x004C);}
// R1 = first stack argument, R2 = 0x2B00, R3 = 0x0100; call 0x01A107.
Result fn_01A6B0(State& state,Args args) noexcept {
    const std::array<Word,3> r{args[0],0x2B00,0x0100};
    if(!run(state,0x01A107,r))return {false,0,0x01A107};
    return {true,1,0};
}
Result fn_01B6B1(State& state,Args) noexcept {return release_global(state,0x0088);}
Result fn_01D21B(State& state,Args) noexcept {return release_global(state,0x0086);}
Result fn_01E467(State& state,Args) noexcept {return release_global(state,0x0064);}
// Pushes R1..R2 then R3..R4: 0x02BAF9 gets R3, R4, R1, R2 on the stack.
Result fn_021816(State& state,Args args) noexcept {
    const std::array<Word,4> frame{args[2],args[3],args[0],args[1]};
    if(!run(state,0x02BAF9,frame))return {false,0,0x02BAF9};
    return {true,1,0};
}
Result fn_023207(State& state,Args) noexcept {return release_global(state,0x0010);}
// Stops sound 15 at both levels, then posts mode 0x1D.
Result fn_0236BB(State& state,Args) noexcept {
    if(!near_view(state))return {false,0,0x01C954};
    const std::array<Word,1> sound{15};
    if(!run(state,0x01C954,sound))return {false,0,0x01C954};
    if(!run(state,0x025B3F,sound))return {false,1,0x025B3F};
    if(!post_transition(state,0x1D,0,0,0))return {false,2,0x01C278};
    return {true,3,0};
}
Result fn_025800(State& state,Args) noexcept {
    if(!near_view(state))return {false,0,0x01C278};
    if(!post_transition(state,0x1D,0,0,0))return {false,0,0x01C278};
    return {true,1,0};
}
// Code 0x26/0x21/0x23 for a0 = 3/2/1, 0x22 otherwise; a1 is the payload.
Result fn_0295B9(State& state,Args args) noexcept {
    if(!near_view(state))return {false,0,0x01C278};
    const Word code=args[0]==3?0x26:args[0]==2?0x21:args[0]==1?0x23:0x22;
    if(!post_transition(state,code,0x0804,args[1],0))return {false,0,0x01C278};
    return {true,1,0};
}
// Code 0x24 when bits 7..3 of [0x21FD] are all set, else 0x1E.
Result fn_0295EC(State& state,Args) noexcept {
    if(!near_view(state))return {false,0,0x01C278};
    const Word code=(near(state,0x21FD)&0x00F8)==0x00F8?0x24:0x1E;
    if(!post_transition(state,code,0x0804,0,0))return {false,0,0x01C278};
    return {true,1,0};
}
// 0x025D3B(0x21EE, a0, a1, 5).
Result fn_02B848(State& state,Args args) noexcept {
    const std::array<Word,4> frame{0x21EE,args[0],args[1],5};
    if(!run(state,0x025D3B,frame))return {false,0,0x025D3B};
    return {true,1,0};
}
// R1..R3 = the three stack arguments.
Result fn_02BA5D(State& state,Args args) noexcept {
    const std::array<Word,3> r{args[0],args[1],args[2]};
    if(!run(state,0x02BA67,r))return {false,0,0x02BA67};
    return {true,1,0};
}
Result fn_02BA83(State& state,Args args) noexcept {
    const std::array<Word,3> r{args[0],args[1],args[2]};
    if(!run(state,0x02BA8D,r))return {false,0,0x02BA8D};
    return {true,1,0};
}
// 0x01233A: clears p[2], then switches on p[0] = 15..25 through the 11-word
// table at ROM 0xB0C0 (the even entries; the odd ones only return).
// Ghidra lost the table and kept one arm.
Result fn_01233A(State& state,Args args) noexcept {
    NearMemory m(state.memory);
    if(!m.valid())return {false,0,0};
    const Word p=args[0];
    m.write(static_cast<Word>(p+2),0);
    switch(static_cast<Word>(m.read(p)-15)){
    case 0:
        m.write(p,0x0A);
        return {true,0,0};
    case 2:{
        m.write(p,0x10);
        const std::array<Word,6> frame{static_cast<Word>(p+0x12),m.read(0x000F),m.read(0x0010),
                                       m.read(0x0014),m.read(0x0015),3};
        if(!run(state,0x028411,frame))return {false,0,0x028411};
        return {true,1,0};
    }
    case 4:{
        m.write(p,0x11);
        const std::array<Word,7> frame{0x2034,m.read(0x0011),m.read(0x0012),0,0,0,0};
        if(!run(state,0x01C278,frame))return {false,0,0x01C278};
        return {true,1,0};
    }
    case 6:
        m.write(p,0x16);
        if(m.read(0x000C)!=0)m.write(0x000C,0);
        return {true,0,0};
    case 8:
        m.write(p,0x0A);
        m.write(0x000C,0);
        return {true,0,0};
    case 10:
        m.write(p,0x0A);
        if((m.read(0x21FD)&1)==0){
            m.write(0x000C,0);
            return {true,0,0};
        }
        if(!post_transition(state,m.read(0x0008)==6?7:9,0x1004,0x07D0,0))return {false,0,0x01C278};
        return {true,1,0};
    default:
        return {true,0,0};
    }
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
    {0x01233A,&fn_01233A},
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
