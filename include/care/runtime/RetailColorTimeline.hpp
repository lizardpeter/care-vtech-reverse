#pragma once
#include <array>
#include <cstdint>
#include <optional>

namespace care::runtime::menu_native {
// 0x026D55 converts nonzero delay arguments to scheduler units by >>2,
// clamped to one. Wall-clock calibration and audio delivery are external.
inline constexpr unsigned color_timer_units(unsigned delay) noexcept {
    return delay ? (delay < 4 ? 1 : delay / 4) : 0;
}
struct ColorTiming {
    static constexpr unsigned reveal=color_timer_units(0x8C); // 0x183CC
    static constexpr unsigned target_pause=color_timer_units(0xBB8); // 0x180B4
    static constexpr unsigned cutoff=target_pause+color_timer_units(0x1068); // 0x180EA
    static constexpr unsigned judgement=target_pause+color_timer_units(0x1518); // 0x180D8
    static constexpr unsigned settle(bool two) noexcept {
        return judgement+color_timer_units(two?0x16A8:0x0A8C); // 0x1815F / 0x18172
    }
    static constexpr unsigned music_wait(unsigned counter) noexcept {
        return color_timer_units(0x1388+counter%0xDAC); // 0x18389..0x18390
    }
    static constexpr unsigned npc_period(unsigned counter) noexcept {
        return color_timer_units(0x514+counter%0x258); // 0x152F3..0x152F9
    }
};
// 0x1530E destination policy: stop on the target, otherwise enumerate
// four randomized directions, skipping the reverse of the previous one.
// One invocation is bounded to the original four attempts. The caller
// supplies the retail permutation object and grid reservation operation.
struct ColorNpc {
    unsigned previous{}; // 0=left, 1=down, 2=right, 3=up
    bool stopped{};
    template<class Session> bool advance(Session& s,unsigned player) noexcept {
        if(player>=s.players.size()||previous>3)return false;
        const auto p=s.players[player];
        if(p.row< -1||p.row>2||p.col>3)return false;
        if(stopped)return true;
        if(p.row>=0&&s.words[0x1B+4*p.row+p.col]==s.words[8]){stopped=true;return true;}
        const unsigned reverse=(previous+2)%4;
        if(!s.rng.init(4))return false;
        constexpr std::array<std::uint16_t,4> masks{1,0x20,2,0x10};
        for(unsigned attempt=0;attempt<4;++attempt){
            const auto direction=s.rng.next();if(!direction||*direction>=4)return false;
            previous=*direction; // original updates object[7] even for a rejected attempt
            if(previous==reverse)continue;
            if(!s.move(player,masks[previous]))return false;
            const auto q=s.players[player];
            if(q.row!=p.row||q.col!=p.col)return true;
        }
        return true;
    }
};
// This is a host timeline for the existing round-step model, not a
// replacement for B9D8 event dispatch. It does not invent a music stream,
// sound completion event, or ballistic trajectory. In retail movement
// is enabled at 0x18098, cut off at 0x18196, and judgement precedes the
// round-completion timer. Preserve these as separate boundaries.
struct ColorTimeline {
    enum class Stage {Idle,Reveal,MusicWait,Active,Locked,Judged,Done};
    Stage stage{Stage::Idle};
    unsigned remaining{},age{},counter{};
    std::array<ColorNpc,4> npcs{};
    std::array<unsigned,4> due{};
    bool running() const noexcept {return stage!=Stage::Idle&&stage!=Stage::Done;}
    bool movement_allowed() const noexcept {return stage==Stage::Active;}
    template<class Session> bool start(Session& s,unsigned seed_counter=0) noexcept {
        if(s.phase!=Session::Phase::Reveal||s.reveal!=0)return false;
        *this={};counter=seed_counter;begin_round();return true;
    }
    void begin_round() noexcept {
        stage=Stage::Reveal;remaining=ColorTiming::reveal;age=0;npcs={};due={};
    }
    template<class Session> bool tick(Session& s,unsigned ticks) noexcept {
        if(ticks>65536)return false;
        for(unsigned i=0;i<ticks&&running();++i){
            ++counter;
            if constexpr(requires { s.advance_motion(1u); })s.advance_motion(1);
            switch(stage){
            case Stage::Reveal:
                if(remaining==0)return false;
                if(--remaining==0){
                    if(!s.reveal_step())return false;
                    if(s.phase==Session::Phase::Move){
                        if constexpr(requires { s.select_music(); })if(!s.select_music())return false;
                        stage=Stage::MusicWait;remaining=ColorTiming::music_wait(counter);s.words[0x35]=1;
                    }
                    else remaining=ColorTiming::reveal;
                }
                break;
            case Stage::MusicWait:
                if(remaining==0)return false;
                if(--remaining==0){
                    stage=Stage::Active;age=0;s.words[0x35]=0;
                    for(auto& d:due)d=ColorTiming::npc_period(counter);
                }
                break;
            case Stage::Active:
                ++age;
                if(age>=ColorTiming::cutoff){stage=Stage::Locked;s.words[0x35]=1;break;}
                for(unsigned p=1;p<4;++p){
                    if(p==3&&(s.settings&2))continue;
                    if(!npcs[p].stopped&&age>=due[p]){
                        if(!npcs[p].advance(s,p))return false;
                        due[p]=age+ColorTiming::npc_period(counter);
                    }
                }
                break;
            case Stage::Locked:
                if(++age>=ColorTiming::judgement){
                    // The host round-step session awards once here. Keep
                    // the original subsequent wait before the next round.
                    if(!s.settle())return false;
                    stage=Stage::Judged;
                }
                break;
            case Stage::Judged:
                if(++age>=ColorTiming::settle((s.settings&2)!=0)){
                    if(s.phase==Session::Phase::Finished)stage=Stage::Done;
                    else {if(!s.next_round())return false;begin_round();}
                }
                break;
            default:return false;
            }
        }
        return true;
    }
};
} // namespace care::runtime::menu_native
