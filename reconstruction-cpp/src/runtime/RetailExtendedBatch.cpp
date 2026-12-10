#include <care/runtime/RetailExtendedBatch.hpp>
#include <care/runtime/NearMemory.hpp>
#include <care/runtime/RetailSceneTransfer.hpp>
#include <care/runtime/RetailMassBatch.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace care::runtime::extended {
using care::runtime::NearMemory;
namespace {
[[nodiscard]] bool room(const std::span<const Word> ram,
                        std::uint32_t start, std::uint32_t count = 1) noexcept {
    return start <= ram.size() && count <= ram.size() - start;
}
[[nodiscard]] Result done(Word value=0) noexcept { return {true,value}; }

// LOW-ROM 0x00A710: SPG2xx sound-channel initialization. The channel loop
// is `cmp 16; JB`, i.e. 16 channels (Ghidra's carry shows 17).
Result fn_00A710(State& s, Args a) noexcept {
    auto& r = s.ram;
    if (!room(r,0x3000,0x310) || !room(r,0x3418) ||
        !room(r,0x2241) || !room(r,0x2232) || !room(r,0x220f)) return {};
    for (std::uint32_t i=0;i<16;++i) {
        const auto b = 0x3000+0x10*i;
        for (std::uint32_t j=0;j<12;++j) r[b+j]=0;
        for (auto j : {0x200u,0x201u,0x202u,0x203u,0x205u,0x206u,0x207u})
            r[b+j]=0;
    }
    Word flags=a[0];
    if ((flags&0x0800)!=0) {
        r[0x220f]=0x000c;
        r[0x2232]=static_cast<Word>(r[0x2232]|0x0800);
        flags=4;
    }
    r[0x2241]=flags;
    r[0x3400]=0; r[0x3401]=0x007f; r[0x3402]=0;
    r[0x3403]=0; r[0x3404]=0; r[0x3405]=0;
    r[0x3406]=0x3333; r[0x3407]=0x3333;
    r[0x3408]=0x3333; r[0x3409]=0x3333;
    r[0x340a]=0; r[0x340b]=0; r[0x340c]=0;
    r[0x340d]=static_cast<Word>(flags|0x01c8);
    r[0x340f]=0; r[0x3410]=0x8000;
    r[0x3411]=0x8000; r[0x3412]=0x8000;
    r[0x3413]=0; r[0x3414]=0; r[0x3415]=0;
    r[0x3416]=0; r[0x3417]=0; r[0x3418]=0;
    return done();
}

// LOW-ROM 0x026E69: insert and advance the original 50-slot scheduler.
Result fn_026E69(State& s,Args a) noexcept {
    auto& r=s.ram;
    if(a[2]==0)return done(0xffff);
    if(!room(r,0x1f12)||!room(r,0x1f13,50*5)||
       !room(r,0x200e,2)||!room(r,0x3d21))return {};
    const Word head=r[0x1f12];
    if(head>=50)return {};
    const auto p=0x1f13u+5u*head;
    r[p+3]=a[2];
    r[p+2]=0;
    r[p+4]=a[3];
    r[0x200f]=head;
    for(std::uint32_t j=0;j<50;++j){
        Word next=static_cast<Word>(r[0x1f12]+1);
        if(next==50)next=0;
        r[0x1f12]=next;
        r[0x200e]=static_cast<Word>(j);
        const auto q=0x1f13u+5u*next;
        if(r[q]==0 && r[q+1]==0)break;
        if(j==49)r[0x200e]=50;
    }
    r[0x3d21]=static_cast<Word>(r[0x3d21]&~Word{2});
    r[p]=a[0];r[p+1]=a[1];
    r[0x3d21]=static_cast<Word>(r[0x3d21]|2);
    return done(head);
}

// LOW-ROM 0x028411(p, x0, y0, x1, y1, h): set up a ballistic arc record at
// p. The rise rate is 0x028362([0x2307], y1 - y0 < 0 ? h - (y1 - y0) : h),
// with gravity [0x2307]; p[1] is 256 times the number of steps until the arc
// is at or below y1 and falling again. The original loops forever on arcs
// that never get there (for one, gravity 0 with a negative rate); this
// refuses after 2^20 steps instead of hanging.
Result fn_028411(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word p=a[0];
    const Word rise=static_cast<Word>(a[4]-a[2]);
    const Word height=static_cast<std::int16_t>(rise)<0?static_cast<Word>(-static_cast<Word>(rise-a[5])):a[5];
    mass::State masses{s.ram};
    const auto rate=mass::dispatch(0x028362,masses,{m.read(0x2307),height,0,0});
    if(!rate.ok)return {};
    auto field=[&](unsigned k) noexcept {return static_cast<Word>(p+k);};
    m.write(field(4),static_cast<Word>(rate.value));
    m.write(field(5),m.read(0x2307));
    m.write(field(2),0);
    m.write(field(3),0);
    m.write(field(6),a[3]);
    m.write(field(7),a[4]);
    m.write(field(8),a[1]);
    m.write(field(9),a[2]);
    m.write(field(10),static_cast<Word>(a[3]-a[1]));
    m.write(field(0),0x0100);
    Word speed=m.read(field(4)),y=a[2],steps=0;
    for(std::uint32_t guard=0;;++guard){
        if(guard==(1u<<20))return {};
        y=static_cast<Word>(y+speed);
        speed=static_cast<Word>(speed+m.read(0x2307));
        ++steps;
        if(static_cast<std::int16_t>(y)<static_cast<std::int16_t>(m.read(field(7))))continue;
        if(static_cast<std::int16_t>(speed)<0)continue;
        break;
    }
    m.write(field(1),static_cast<Word>(steps<<8));
    return done();
}

// LOW-ROM 0x00CFD5: signed rectangle intersection with 8 inputs.
Result fn_00CFD5(State&,Args a) noexcept {
    auto signed_word=[&](std::size_t i) noexcept {
        return static_cast<std::int16_t>(a[i]);
    };
    const auto left=std::max(signed_word(0),signed_word(4));
    const auto top=std::max(signed_word(1),signed_word(5));
    const auto right=std::min(signed_word(2),signed_word(6));
    const auto bottom=std::min(signed_word(3),signed_word(7));
    return done((right<left || bottom<top)?0:1);
}

// LOW-ROM 0x01A642: append the five arguments and a 0xFFFF sentinel at the
// pointer in word [0x18]+1, then advance that pointer by five. 16-bit
// addresses throughout.
Result fn_01A642(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word control=static_cast<Word>(m.read(0x18)+1);
    Word dest=m.read(control);
    for(std::size_t i=0;i<5;++i)m.write(dest++,a[i]);
    m.write(dest,0xFFFF);
    m.write(control,dest);
    return done();
}

// LOW-ROM 0x01C137: enqueue original 7-word frame into 50-slot ring.
// The indirect FUN_02BB0B/FUN_02B93D remainder path is modeled as modulo 50.
// Shared plan lets 0x01C278 pass its seven stack-frame values directly,
// without inventing a scratch address or overwriting cartridge RAM.
struct EnqueuePlan {bool ok{};bool full{};std::uint32_t dest{};Word count{},tail{};};
EnqueuePlan enqueue_plan(std::span<const Word> r,std::uint32_t q) noexcept {
    if(!room(r,q,3)||!room(r,0x3D21))return {};
    const Word count=r[q];
    if(count>=50)return {true,true};
    const Word tail=r[q+2];
    if(tail>=50)return {};
    const auto dest=q+3u+std::uint32_t(tail)*7u;
    if(dest+6>0xFFFFu||!room(r,dest,7))return {};
    return {true,false,dest,count,tail};
}
Result enqueue_words(State& s,std::uint32_t q,const EnqueuePlan& plan,
                     std::span<const Word,7> words) noexcept {
    if(!plan.ok)return {};
    if(plan.full)return done(0);
    auto& r=s.ram;
    r[0x3D21]=static_cast<Word>(r[0x3D21]&~Word{2});
    for(std::size_t j=0;j<7;++j)r[plan.dest+j]=words[j];
    r[q+2]=static_cast<Word>((plan.tail+1)%50);
    r[q]=static_cast<Word>(plan.count+1);
    r[0x3D21]=static_cast<Word>(r[0x3D21]|2);
    return done(1);
}
// Exact 0x01C137: if [q] (count) <= 49, clear IRQ bit 1, copy the frame at
// a1 into slot q + 3 + [q+2]*7 in the original order (words 1-2, 0, 3-4,
// 5-6, re-reading the tail [q+2] each time), set the tail to ([q+2]+1) mod 50
// (02BB0B, with its 0x2200 side effect), count+1, set IRQ bit 1 again and
// return 1; else return 0. All
// addresses are 16-bit.
Result fn_01C137(State& s,Args a) noexcept {
    NearMemory m(s.ram);if(!m.valid())return {};
    const Word q=a[0],frame=a[1];
    if(m.read(q)>49)return done(0);
    m.write(0x3D21,static_cast<Word>(m.read(0x3D21)&0xFFFD));
    const Word tail_at=static_cast<Word>(q+2);
    const auto slot=[&](unsigned word){
        return static_cast<Word>(q+3u+word+std::uint32_t(m.read(tail_at))*7u);
    };
    const auto pair=[&](unsigned word){
        const Word lo=m.read(static_cast<Word>(frame+word)),hi=m.read(static_cast<Word>(frame+word+1));
        const Word at=slot(word);
        m.write(at,lo);m.write(static_cast<Word>(at+1),hi);
    };
    pair(1);
    { const Word at=slot(0); m.write(at,m.read(frame)); }
    pair(3);
    pair(5);
    const auto tail=care::runtime::menu_native::remainder_02BB0B(s.ram,static_cast<Word>(m.read(tail_at)+1),50);
    if(!tail)return {};
    m.write(tail_at,*tail);
    m.write(q,static_cast<Word>(m.read(q)+1));
    m.write(0x3D21,static_cast<Word>(m.read(0x3D21)|2));
    return done(1);
}
// LOW-ROM 0x01C278: seven explicit original arguments form the main
// queue's seven-word frame. Original disables then enables IRQ bit 1
// around 0x01C137, including when the ring is full.
Result fn_01C278(State& s,Args a) noexcept {
    constexpr std::uint32_t main_queue=0x1BA4;
    const auto plan=enqueue_plan(s.ram,main_queue);
    if(!plan.ok)return {};
    s.ram[0x3D21]=static_cast<Word>(s.ram[0x3D21]&~Word{2});
    const auto result=enqueue_words(s,main_queue,plan,
        std::span<const Word,7>(a.data(),7));
    s.ram[0x3D21]=static_cast<Word>(s.ram[0x3D21]|2);
    return {result.ok,0}; // Original signature is void.
}
} // namespace
std::span<const Entry> functions() noexcept {
    static constexpr std::array<Entry,7> table{{
        {0x00A710,1,&fn_00A710},
        {0x00CFD5,8,&fn_00CFD5},
        {0x01A642,5,&fn_01A642},
        {0x01C137,2,&fn_01C137},
        {0x01C278,7,&fn_01C278},
        {0x026E69,4,&fn_026E69},
        {0x028411,6,&fn_028411},
    }};
    return table;
}
Result dispatch(std::uint32_t addr,State& s,Args a) noexcept {
    const auto es=functions();
    const auto e=std::lower_bound(es.begin(),es.end(),addr,
        [](const Entry& entry,std::uint32_t sought){return entry.original_word<sought;});
    if(e==es.end()||e->original_word!=addr)return {};
    return e->implementation(s,a);
}
} // namespace care::runtime::extended
