#pragma once
#include <care/runtime/RetailMenuNative.hpp>
#include <care/runtime/LearningAdventureSelector.hpp>

namespace care::runtime::menu_native {
// State word semantics recovered from the original mode-specific branches
// 0x18A19..0x18AF9, B99C 0x28AF7, and B448 selector. No persistent file I/O.
struct MenuFlowState {
    Word settings{},cursor_flags{},last_activity{0xFFFF};
    bool player_count_available{}; // explicit host capability (retail IOC5)
};
struct MenuTransition {bool ok{}; Word mode{0xFFFF};};
inline void set_flag(Word& w,Word bit,bool enabled) noexcept {
    w=static_cast<Word>(enabled?w|bit:w&~bit);
}
inline std::optional<Word> initial_menu_selection(Word mode,const Config& c,
                                                 const MenuFlowState& s) noexcept {
    Word index=0;
    switch(mode){
    case 0x1D:index=static_cast<Word>(((s.cursor_flags&0xC)>>2)%3);break;
    case 0x0F:case 0x1A:index=s.settings&1;break;
    case 0x11:case 0x1C:index=(s.settings>>1)&1;break;
    case 0x20:index=(s.settings&4)?0:1;break;
    default:break;
    }
    if(index>=c.count)return std::nullopt;
    return index;
}
// A normalized mode-specific confirm result. The action list remains the
// source of deterministic/multiple targets. The caller supplies the random
// selector (the original RNG/register provenance is not yet integrated).
inline MenuTransition confirm_menu(Word mode,const Config& c,unsigned index,
                                   MenuFlowState& s,unsigned selector=0) noexcept {
    if(!c.count||c.count>c.choices.size()||index>=c.count)return {};
    const auto& choice=c.choices[index];
    if(choice.count>choice.targets.size())return {};
    Word target=choice.count?choice.targets[selector%choice.count]:Word{0xFFFF};
    auto next=s;
    switch(mode){
    case 0x1D:
        if(c.count!=3)return {};
        next.cursor_flags=static_cast<Word>((s.cursor_flags&0xFFF3)|((index&3)*4));
        if(index==0)target=(s.settings&0x100)?0x10:0x0F;
        break;
    case 0x10:if(c.count!=2)return {};break;
    case 0x0F:case 0x1A:
        if(c.count!=2)return {};
        set_flag(next.settings,1,index!=0);
        if(mode==0x1A&&!s.player_count_available)target=0x1B;
        break;
    case 0x11:case 0x1C:
        if(c.count!=2)return {};
        set_flag(next.settings,2,index!=0);break;
    case 0x20:
        if(c.count!=2)return {};
        set_flag(next.settings,4,index==0);break;
    case 0x1B:
        if(c.count!=4)return {};
        if(index==1)target=(s.settings&2)?0x19:0x18;
        if(target>=0x12&&target<=0x19)next.last_activity=target;
        break;
    case 0x1E:
        // 0x18B21..0x18B39: choice zero returns to the selector
        // (cursor flag bit 2 distinguishes Zone); choice one replays
        // the saved activity. Require a known activity in the host session.
        if(c.count!=2)return {};
        if(s.last_activity>=0x12&&s.last_activity<=0x19)
            target=index?s.last_activity:Word{0x1B};
        else if(s.last_activity>=6&&s.last_activity<=0xE)
            target=index?s.last_activity:Word{5};
        else return {};
        break;
    default:return {};
    }
    if(target>=ModeCount)return {};
    s=next;return {true,target};
}
inline MenuTransition confirm_new_game_transition(MenuFlowState& s) noexcept {
    s.settings|=0x100;return {true,5};
}
// 0x256DA: horizontal wrap, vertical jumps and clamp at index four.
inline Word adventure_direction(Word index,Word bits) noexcept {
    if(index>0xFF)return index;
    return static_cast<Word>(care::runtime::learning_adventure_next_index(
        static_cast<std::uint8_t>(index),bits));
}
inline MenuTransition adventure_confirm(Word index,MenuFlowState& s,bool odd_hardware_parity) noexcept {
    if(index>=care::runtime::LearningAdventureSelectorEntryCount)return {};
    const care::runtime::PersistentState persistent{s.settings};
    const auto resolved=care::runtime::learning_adventure_mode_for_index(
        static_cast<std::uint8_t>(index),persistent,0,
        static_cast<std::uint16_t>(odd_hardware_parity?1:0));
    if(!resolved)return {};
    const Word mode=care::runtime::to_underlying(*resolved);
    s.cursor_flags=static_cast<Word>((s.cursor_flags&0xFF8F)|(index*16));
    s.last_activity=mode;return {true,mode};
}
} // namespace care::runtime::menu_native
