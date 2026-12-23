#pragma once
#include <care/audio/RetailPcm.hpp>
#include <care/runtime/RetailMenuSession.hpp>

namespace care::runtime::menu_native {
// Translate the host timeline's observable stages to the recovered audio
// call sites. Timings remain provisional until hardware event calibration.
struct ColorAudioBridge {
    Word previous_mode{0xFFFF},music_id{0xFFFF};
    unsigned generation{},round{},blocked{};
    std::uint64_t previous_epoch{};
    ColorTimeline::Stage previous_stage{ColorTimeline::Stage::Idle};
    bool paused{},cutoff_cue{},enabled{};
    unsigned music_starts{},effects_started{},menu_sfx_started{},menu_prompts_started{};
    std::uint64_t menu_sfx_serial{},menu_prompt_serial{};
    bool sync(const MenuSession& s,audio::RetailPcmMixer& m){
        using Stage=ColorTimeline::Stage;
        const bool music_enabled=(s.state.settings&4)!=0;
        auto music=[&](Word id){if(id==music_id)return true;music_id=id;if(id==0xFFFF){m.stop_music();return true;}if((id&0xFFE0)!=0x8000||!m.music(id&31))return false;++music_starts;return true;};
        auto effect=[&](Word id){if(!m.effect(id))return false;++effects_started;return true;};
        const bool reentered=previous_mode!=s.mode||previous_epoch!=s.audio_epoch;
        if(reentered||enabled!=music_enabled){
            if(reentered){m.stop_music();music_id=0xFFFF;}
            previous_mode=s.mode;previous_epoch=s.audio_epoch;enabled=music_enabled;previous_stage=Stage::Idle;generation=round=blocked=0;paused=cutoff_cue=false;m.stop_effect();m.pause(false);
            const auto rec=read_mode(s.rom,s.mode);
            if(!rec||!music((music_enabled&&s.mode!=0x13)?rec->raw[5]:Word{0xFFFF}))return false;
        }
        if(menu_sfx_serial!=s.menu_sfx.serial){
            if(s.menu_sfx.id!=0xFFFF){if(!m.effect(s.menu_sfx.id,0x46))return false;++menu_sfx_started;}
            menu_sfx_serial=s.menu_sfx.serial;
        }
        if(menu_prompt_serial!=s.menu_prompt.serial){
            if(s.menu_prompt.id!=0xFFFF){if(!m.effect(s.menu_prompt.id,0x7F))return false;++menu_prompts_started;}
            menu_prompt_serial=s.menu_prompt.serial;
        }
        if(s.mode!=0x13||!s.automatic_color)return true;
        const auto stage=s.timeline.stage;
        if(stage==Stage::Reveal&&previous_stage!=Stage::Reveal){
            // 0x0183A4 chooses parity-dependent C017/C018.
            if(!effect((s.timeline.counter&1)?0xC017:0xC018))return false;
            cutoff_cue=false;paused=false;m.pause(false);
            if(!music(0xFFFF))return false;
        }
        if(stage==Stage::MusicWait&&(generation!=s.color.music_generation||previous_stage!=Stage::MusicWait)){
            generation=s.color.music_generation;
            // 0x018406 starts the gameplay cue independent of the menu
            // music setting; selection is from the original seven IDs.
            if(!music(s.color.music_id))return false;
        }
        if(stage==Stage::Active&&previous_stage!=Stage::Active){
            constexpr std::array<Word,6> prompts{0x2042,0x2041,0x203E,0x203F,0x2040,0x203D};
            if(s.color.words[8]>=prompts.size()||!effect(prompts[s.color.words[8]]))return false;
            m.pause(true);paused=true;
        }
        // 0x017F5A pauses music at the target announcement, then resumes
        // through 0x01C97B after the original 900 ms delay.
        if(paused&&stage==Stage::Active&&s.timeline.age>=color_timer_units(900)){m.pause(false);paused=false;}
        if(stage==Stage::Active&&!cutoff_cue&&s.timeline.age>=ColorTiming::target_pause){if(!effect(0xC01F))return false;cutoff_cue=true;}
        if(blocked!=s.color.blocked_sound_serial){blocked=s.color.blocked_sound_serial;if(!effect(0xC011))return false;}
        round=s.color.rounds;previous_stage=stage;return true;
    }
};
} // namespace care::runtime::menu_native
