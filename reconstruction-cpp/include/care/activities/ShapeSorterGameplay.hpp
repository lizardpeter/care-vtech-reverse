#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <span>
#include <optional>

namespace care::activities::shape_native {
using Word = std::uint16_t;
using Event = std::array<Word, 7>;
inline constexpr Word Empty = 0xffff;
inline constexpr Word word(unsigned v) noexcept { return static_cast<Word>(v); }
inline constexpr int signed_word(Word v) noexcept {
    return v < 0x8000 ? int(v) : int(v) - 0x10000;
}
inline constexpr unsigned slot_base(unsigned i) noexcept { return 0x40 + 4*i; }
inline constexpr Word sign_word(Word v) noexcept { return v & 0x8000 ? Empty : 0; }

// 02B4B5/02B4C7, after the original permutation generator has supplied
// its interleaved draws. Random generation is a separate unresolved service.
inline bool initialize_02B4C7(std::span<Word> ram, std::span<const Word> draws,
                              std::array<Word,2> target_indices) noexcept {
    if (ram.size() <= 0x21fd) return false;
    const unsigned n = (ram[0x21fd] & 1) ? 3 : 2;
    const bool two = (ram[0x21fd] & 2) != 0;
    if (draws.size() != 2*n || target_indices[0] >= n || target_indices[1] >= n)
        return false;
    for (Word d : draws) if (d >= 6) return false;
    ram[0x50] = word(n);
    for (unsigned i=0;i<3;++i) {
        ram[0x25+i] = i<n ? draws[2*i] : Empty;
        ram[0x33+i] = i<n ? draws[2*i+1] : Empty;
        ram[0x2e + i] = i<n ? 5 : 0;
        ram[0x3c+i] = i<n && two ? 5 : 0;
    }
    ram[0x24]=target_indices[0]; ram[0x32]=target_indices[1];
    ram[0x31]=ram[0x3f]=0;
    return true;
}

enum class SpawnResult { Invalid, Idle, Ready };
struct Spawn {
    SpawnResult result{SpawnResult::Invalid};
    unsigned slot{};
    Word side{},shape{},speed{};
    Event event{};
};
inline constexpr Word remaining(std::span<const Word> ram, unsigned player) noexcept {
    const unsigned b=player?0x3c:0x2e;
    return word(unsigned(ram[b])+ram[b+1]+ram[b+2]);
}

// 0232CA..023500: candidate selection after pair motion. The callback
// supplies a retail 02BB0B remainder for the requested divisor; parity
// is sampled from the original 3d2c+3d2d word sum by the caller.
template<class Modulo>
Spawn select_0232CA(std::span<const Word> ram, std::span<const Word> obj,
                    std::span<const Word> sides, Word parity, Modulo&& modulo) {
    if (ram.size() <= 0x21fd || obj.size() <= 0x22 || sides.size()>2) return {};
    for (Word s:sides) if(s>1 || !obj[0x1a+s]) return {};
    if (sides.empty()) return {SpawnResult::Idle};
    auto side_index=modulo(word(sides.size()));
    if (!side_index || *side_index>=sides.size()) return {};
    const Word side=sides[*side_index];
    const bool hard=ram[0x21fd]&1, two=ram[0x21fd]&2;
    const Word r1=remaining(ram,0),r2=remaining(ram,1);
    if(!r1 && !r2) return {SpawnResult::Idle};
    const auto target=[&](unsigned b)->std::optional<Word>{
        const Word i=ram[b];
        if(i==Empty) return Empty;
        if(i>=3 || ram[b+1+i]>=6) return std::nullopt;
        return ram[b+1+i];
    };
    const auto t1=target(0x24),t2=target(0x32);
    if(!t1 || !t2 || (r1&&*t1==Empty) || (two&&r2&&*t2==Empty)) return {};
    unsigned total=0,c1=0,c2=0,speed3=0;
    std::optional<unsigned> free;
    for(unsigned i=0;i<4;++i) {
        const unsigned b=slot_base(i);
        const Word sh=ram[b+2];
        if(sh==Empty){free=i;continue;}
        if(sh>=6 || ram[b+3]<2 || ram[b+3]>4) return {};
        ++total;
        if(sh==*t1) ++c1; else if(sh==*t2) ++c2;
        if(ram[b+3]==3) ++speed3;
    }
    if(!free || total >= (hard||two?4u:3u)) return {SpawnResult::Idle};
    Word shape=Empty;
    if(!two) {
        if(c1==0 && *t1!=Empty) shape=*t1;
        else {
            if(!(parity&1)) return {SpawnResult::Idle};
            auto m=modulo(6); if(!m||*m>=6)return {};
            shape=*m;
        }
    } else if(c1==0 && r1 && (c2!=0 || !r2 || (parity&1))) {
        shape=*t1;
    } else if(c2==0 && r2) {
        shape=*t2;
    } else {
        if(!(parity&1))return {SpawnResult::Idle};
        // Retail scratch holds four alternatives. Do not invent behavior
        // for malformed/duplicate or absent target IDs in this branch.
        if(*t1>=6 || *t2>=6 || *t1==*t2) return {};
        std::array<Word,4> options{}; unsigned n=0;
        for(Word s=0;s<6;++s)if(s!=*t1&&s!=*t2)options[n++]=s;
        auto m=modulo(word(n));if(!m||*m>=n)return {};
        shape=options[*m];
    }
    const Word speed=speed3>1?(hard?4:word(2+(parity&1))):3;
    const unsigned b=slot_base(*free);
    const Word x=obj[0x1e + side];
    return {SpawnResult::Ready,*free,side,shape,speed,
            {0x201e,ram[b],ram[b+1],side,0,x,sign_word(x)}};
}

// Actual stores precede the 0234E8 queue call; ready flag follows it.
// Failed services stop the reconstruction at that boundary, rather than
// pretending that earlier retail writes never happened.
template<class Services>
bool commit_0232CA(std::span<Word> ram,std::span<Word> obj,
                   const Spawn& s,Services& svc) {
    if(s.result==SpawnResult::Idle)return true;
    if(s.result!=SpawnResult::Ready || s.slot>=4 || s.side>1 ||
       s.shape>=6 || s.speed<2 || s.speed>4 || ram.size()<=0x4f ||
       obj.size()<=0x22 || !obj[0x1a+s.side])return false;
    const auto b=slot_base(s.slot);
    const Word x=obj[0x1e + s.side];
    if(ram[b+2]!=Empty || s.event!=Event{0x201e,ram[b],ram[b+1],s.side,0,x,sign_word(x)})
        return false;
    ram[b+2]=s.shape;ram[b+3]=s.speed;
    if(!svc.post(s.event))return false;
    obj[0x1a+s.side]=0;
    return true;
}

struct Collision {
    bool ok{};
    std::optional<std::array<Word,2>> receiver;
};

// 027F77: the original animation table is a word-addressed ROM table,
// not a fabricated shape-to-animation mapping.
template<class Services>
bool spawn_027F77(std::span<Word> ram,std::span<Word> obj,
                  std::span<const Word> rom,const Event& e,Services& svc) {
    if(obj.size()<8||obj[0]>=4||ram.size()<=0x4f||e[0]!=0x201e)return false;
    const unsigned b=slot_base(obj[0]);
    const Word shape=ram[b+2];
    if(shape>=6||rom.size()<=0xb9c0+unsigned(shape))return false;
    obj[2]=2;obj[4]=e[3];obj[5]=e[5];obj[6]=0x28;
    if(!svc.start(obj[1],rom[0xb9c0+shape],0))return false;
    if(!svc.position(obj[1],obj[5],obj[6]))return false;
    obj[3]=1;
    return true;
}

template<class Services>
bool cleanup_027E3A(std::span<Word> ram,std::span<Word> obj,Services& svc) {
    if(obj.size()<8||obj[0]>=4||ram.size()<=0x4f)return false;
    obj[3]=0;
    if(!svc.stop(obj[1]))return false;
    ram[slot_base(obj[0])+2]=Empty;
    return svc.position(obj[1],0xff80,0xff80)&&svc.transfer(obj[1]);
}

template<class Services>
bool advance_027E98(std::span<Word> ram,std::span<Word> obj,Services& svc) {
    auto a=svc.advance(obj[1]);
    if(!a)return false;
    return *a || cleanup_027E3A(ram,obj,svc);
}

// 027E98: native state machine; original sprite/queue/collision routines
// are explicit service boundaries. A service failure is not a game result.
template<class Services>
bool tick_027E98(std::span<Word> ram,std::span<Word> obj,Services& svc) {
    if(obj.size()<8||obj[0]>=4||ram.size()<=0x4f)return false;
    if(!obj[3])return true;
    if(obj[7]){obj[7]=word(unsigned(obj[7])+1);return true;}
    if(obj[2]==2) {
        const unsigned b=slot_base(obj[0]);
        const Word old=obj[6];
        obj[6]=word(unsigned(old)+ram[b+3]);
        if(!svc.position(obj[1],obj[5],obj[6]))return false;
        if(signed_word(old)<=0x47 && signed_word(obj[6])>0x47) {
            if(!svc.post(Event{0x2010,ram[0x10],ram[0x11],obj[4],0,0,0}))return false;
        } else if(signed_word(obj[6])>0xd7) {
            obj[2]=1;
            return svc.start(obj[1],3,0);
        } else {
            const auto hit=svc.collision(obj[1]);
            if(!hit.ok)return false;
            if(hit.receiver) {
                if(!svc.post(Event{0x2004,(*hit.receiver)[0],(*hit.receiver)[1],
                                   ram[b],ram[b+1],ram[b+2],0}))return false;
                obj[2]=0;
                return svc.start(obj[1],2,0);
            }
        }
    }
    return advance_027E98(ram,obj,svc);
}

template<class Services>
bool resume_027E6C(std::span<Word> ram,std::span<Word> obj,Services& svc) {
    if(obj.size()<8||obj[0]>=4||ram.size()<=0x4f)return false;
    if(obj[3] && obj[7]>1 && !advance_027E98(ram,obj,svc))return false;
    obj[7]=0;return true;
}
} // namespace care::activities::shape_native
