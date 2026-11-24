#pragma once
#include <care/runtime/RetailRandomPermutation.hpp>

namespace care::runtime::menu_native {
// Explicitly host-stepped round harness. The actual B9D8 timers, music,
// NPC scheduling and ballistic animation are not yet connected. The host
// delivers reveal, direction and settle events rather than inventing a
// native retail clock. Game rules and artwork use the original data/code.
struct ColorRoundState {
    std::array<Word,0x2C00> words{};
    RandomPermutation rng{};
    std::array<ColorPosition,4> players{};
    Word settings{};
    unsigned rounds{},reveal{};
    enum class Phase {Idle,Reveal,Move,Settled,Finished} phase{Phase::Idle};
    bool start(Word flags,Word seed) noexcept {
        *this=ColorRoundState{};settings=flags;rng.seed=seed;words[8]=0xFFFF;
        words[0x33]=(flags&1)?10:6;words[0x45]=(flags&1)?1:4;
        return next_round();
    }
    bool next_round() noexcept {
        if((phase!=Phase::Idle&&phase!=Phase::Settled)||rounds>=words[0x33])return false;
        if(!generate_color_round(words,settings,rng))return false;
        for(unsigned i=0;i<players.size();++i)players[i]={-1,i};
        reveal=0;words[0x35]=1;phase=Phase::Reveal;return true;
    }
    bool reveal_step() noexcept {
        if(phase!=Phase::Reveal||reveal>=16)return false;
        if(++reveal==16){words[0x35]=0;phase=Phase::Move;}
        return true;
    }
    bool move(unsigned player,Word direction) noexcept {
        if(phase!=Phase::Move||words[0x35]||player>=4)return false;
        return color_move_014FE7(words,players[player],direction).valid;
    }
    bool settle() noexcept {
        if(phase!=Phase::Move)return false;
        words[0x35]=1;
        color_score_01541F(words,settings,0,players[0]);
        if(settings&2)color_score_01541F(words,settings,3,players[3]);
        ++rounds;words[0x34]=static_cast<Word>(rounds);
        phase=rounds==words[0x33]?Phase::Finished:Phase::Settled;
        return true;
    }
    Word feedback() const noexcept {
        return phase==Phase::Finished?color_feedback_mode(color_rating_018469(settings,words[0x43],words[0x44])):Word{0xFFFF};
    }
};
} // namespace care::runtime::menu_native
