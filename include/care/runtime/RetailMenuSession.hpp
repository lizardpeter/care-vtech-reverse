#pragma once
#include <care/runtime/RetailMenuFlow.hpp>
#include <care/runtime/RetailAnimation.hpp>
#include <care/runtime/RetailCameraScene.hpp>
#include <care/runtime/RetailColorSession.hpp>
#include <care/runtime/RetailColorTimeline.hpp>
#include <care/graphics/RetailBoundRenderer.hpp>
#include <filesystem>
#include <fstream>
#include <vector>

namespace care::runtime::menu_native {
enum class SceneKind {Menu, AdventureSelector, NewGame, ColorChampionPrefix, ActivityBackground, FeedbackPreview};
// Most recent cue per original dispatch family. A host poll can coalesce
// rapid input in the same family, without dropping the other family.
struct MenuAudioCue {
    std::uint64_t serial{};Word id{0xFFFF};
    void issue(Word next)noexcept {id=next;++serial;}
};
inline constexpr bool menu_announces(Word mode)noexcept{return mode>=0x0F&&mode<=0x20;}
// Prompt IDs are shared with the independently reconstructed B448 selector.
inline std::optional<Word> adventure_prompt(Word index) noexcept {
    if(index>0xFF)return {};
    const auto prompt=care::runtime::learning_adventure_prompt_for_index(
        static_cast<std::uint8_t>(index));
    if(!prompt)return {};
    return prompt->event_id;
}
// Direct-entry native session. The original dispatcher, audio, save backend
// and full gameplay controllers are not invoked. Unsupported activity
// objects are explicitly labeled as background-only, never as playable.
struct MenuSession {
    std::vector<std::uint8_t> bytes;
    std::vector<Word> rom,ram=std::vector<Word>(0x8000);
    std::array<Word,15> object{};
    std::array<Word,19> color_object{};
    MenuFlowState state{.settings=4};
    ColorSession color{};
    ColorTimeline timeline{};
    bool automatic_color{}; // preserve manual round-step diagnostic API by default
    std::optional<Config> config{};
    std::optional<SpriteScene> sprites{};
    Word mode{0x1D},selection{};
    SceneKind kind{SceneKind::Menu};
    graphics::SpgLogicalFrameResult frame{};
    bool preview{};
    // Host audio transport must distinguish re-entry/restart even when mode and stage repeat.
    std::uint64_t audio_epoch{};
    MenuAudioCue menu_sfx{},menu_prompt{};
    bool open(const std::filesystem::path& path){
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        if(!in)return false;
        const auto size=in.tellg();if(size!=0x600000&&size!=0x800000)return false;
        in.seekg(0);bytes.resize(static_cast<std::size_t>(size));
        if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return false;
        rom.resize(bytes.size()/2);
        for(std::size_t i=0;i<rom.size();++i)rom[i]=static_cast<Word>(bytes[2*i]|(std::uint16_t(bytes[2*i+1])<<8));
        return enter(0x1D);
    }
    bool enter(Word next,unsigned intro_parity=0){
        const auto c=config_for_mode(rom,next);
        std::array<Word,15> o{};
        Word index=0;
        auto new_kind=SceneKind::ActivityBackground;
        if(c){
            const auto initial=initial_menu_selection(next,*c,state);
            if(!initial||!construct_0186EE(o,0,0,static_cast<Word>(c->address>>16),static_cast<Word>(c->address),*c))return false;
            index=*initial;o[4]=index;new_kind=SceneKind::Menu;
        }else if(next==5){index=static_cast<Word>((state.cursor_flags>>4)&7);if(index>4)return false;new_kind=SceneKind::AdventureSelector;}
        else if(next==0x1F)new_kind=SceneKind::NewGame;
        else if(next==0x13)new_kind=SceneKind::ColorChampionPrefix;
        else if(color_feedback_screen(next))new_kind=SceneKind::FeedbackPreview;
        else if(!((next>=6&&next<=0xE)||(next>=0x12&&next<=0x19)))return false;
        std::optional<SpriteScene> visual;
        if(new_kind!=SceneKind::ActivityBackground){
            visual=new_kind==SceneKind::FeedbackPreview?init_feedback_scene(rom,next):init_sprite_scene(rom,next,c?&*c:nullptr,index);
            if(!visual||!update_selector_visuals(rom,*visual,index,state.settings))return false;
        }
        config=c;object=o;mode=next;selection=index;kind=new_kind;sprites=visual;color=ColorSession{};timeline=ColorTimeline{};
        if(next==0x13)state.last_activity=next;
        ++audio_epoch;
        // 01877B calls grouped effect 2002 at volume 7F for these modes.
        menu_sfx.issue(0xFFFF);menu_prompt.issue(c&&menu_announces(next)?0x2002:0xFFFF);
        if(new_kind==SceneKind::AdventureSelector){
            // 025641 first entry uses parity of hardware counters 3D2C/2D.
            // The host accepts explicit parity; default zero is deterministic.
            if(!(state.cursor_flags&1)){menu_prompt.issue(intro_parity&1?0x202B:0x202C);state.cursor_flags|=1;}
            else {const auto prompt=adventure_prompt(index);if(!prompt)return false;menu_prompt.issue(*prompt);}
        }
        return render();
    }
    bool render(){
        std::fill(ram.begin(),ram.end(),Word{0});
        if(!load_camera_background(ram,rom,mode))return false;
        if(kind==SceneKind::ColorChampionPrefix&&color.phase!=ColorSession::Phase::Idle){
            if(!sprites||!color.compose(ram,rom,*sprites,!automatic_color||(timeline.stage!=ColorTimeline::Stage::Reveal&&timeline.stage!=ColorTimeline::Stage::MusicWait)))return false;
            std::copy_n(color.words.begin(),0x47,ram.begin());
        }else{
            if(sprites&&!compose_sprite_scene(ram,rom,*sprites,config?&*config:nullptr,selection))return false;
            if(kind==SceneKind::ColorChampionPrefix&&!color_champion_init_prefix(ram,color_object,0,0,state.settings,0))return false;
        }
        for(std::size_t i=0;i<ram.size();++i){bytes[2*i]=static_cast<std::uint8_t>(ram[i]);bytes[2*i+1]=static_cast<std::uint8_t>(ram[i]>>8);}
        const auto binding=graphics::retail::bind_frame(ram);
        if(!binding.ok())return false;
        frame=graphics::retail::render_bound_frame(binding,bytes);
        return frame.ok();
    }
    bool start_color(Word seed=0x1234){
        if(kind!=SceneKind::ColorChampionPrefix)return true;
        color.animated=automatic_color;
        if(!color.start(state.settings,seed))return false;
        timeline=ColorTimeline{};
        if(automatic_color&&!timeline.start(color,seed))return false;
        ++audio_epoch;
        menu_sfx.issue(0xFFFF);menu_prompt.issue(0xFFFF);
        return render();
    }
    bool color_direction(unsigned player,Word bits){
        if(kind!=SceneKind::ColorChampionPrefix||color.phase!=ColorSession::Phase::Move)return true;
        if(automatic_color&&!timeline.movement_allowed())return true;
        if(player==3&&!(color.settings&2))return true;
        if(player>=color.players.size())return false;
        const auto before=color.players[player];const bool airborne=color.jumps[player].active;
        if(!color.move(player,bits))return false;
        const auto after=color.players[player];
        if(!airborne&&before.row>=0&&before.row==after.row&&before.col==after.col)++color.blocked_sound_serial;
        return render();
    }
    bool direction(Word bits){
        if(kind==SceneKind::ColorChampionPrefix)return color_direction(0,bits);
        if(kind==SceneKind::AdventureSelector){
            const Word next=adventure_direction(selection,bits);
            if(next==selection)return true;
            const auto prompt=adventure_prompt(next);if(!prompt)return false;
            if(!sprites||!update_selector_visuals(rom,*sprites,next,state.settings))return false;
            selection=next;menu_sfx.issue(0xC01B);menu_prompt.issue(*prompt);return render();
        }
        if(!config)return true;
        if(!release_018B53(object))return false;
        const auto r=direction_018B5C(object,bits);
        if(!r.ok)return false;
        if(r.accepted)menu_sfx.issue(r.sound);
        if(!r.changed)return true;
        selection=object[4];
        // 018B5C selects 2003/2004/2005 after a successful change.
        if(menu_announces(mode))menu_prompt.issue(static_cast<Word>(0x2003+std::min<unsigned>(selection,2)));
        // 0x2034 child reposition effects represented directly as the two
        // existing sprite origins. Keep unrelated animation cursors alive.
        if(!sprites||sprites->count<2)return false;
        auto& a=sprites->objects[sprites->count-2];auto& b=sprites->objects[sprites->count-1];
        const auto& d=config->choices[selection].display;
        a.x=d[0];a.y=d[1];b.x=d[2];b.y=d[3];
        if(!update_selector_visuals(rom,*sprites,selection,state.settings))return false;
        return render();
    }
    bool confirm(unsigned selector=0){
        if(kind==SceneKind::FeedbackPreview)return enter(0x1E);
        if(kind==SceneKind::ColorChampionPrefix){
            if(automatic_color&&color.phase!=ColorSession::Phase::Idle)return true;
            switch(color.phase){
            case ColorSession::Phase::Idle:return start_color();
            case ColorSession::Phase::Reveal:return true;
            case ColorSession::Phase::Move:return color.settle()&&render();
            case ColorSession::Phase::Settled:return color.next_round()&&render();
            case ColorSession::Phase::Finished:return enter(color.feedback());
            }
        }
        MenuTransition t{};
        if(kind==SceneKind::NewGame)t=confirm_new_game_transition(state);
        else if(kind==SceneKind::AdventureSelector)t=adventure_confirm(selection,state,(selector&1)!=0);
        else if(config)t=confirm_menu(mode,*config,selection,state,selector);
        else return true; // explicitly stop before activity gameplay
        if(!t.ok)return false;
        const bool generic_menu=config.has_value()||kind==SceneKind::AdventureSelector;
        if(!enter(t.mode,selector))return false;
        // 018973 and 0257A3 issue C01C on selection. Carry it
        // across the host's immediate scene entry to the next audio poll.
        if(generic_menu)menu_sfx.issue(0xC01C);
        return true;
    }
    bool back(){
        if(kind==SceneKind::FeedbackPreview)return enter(0x1E);
        if(mode==0x1E&&state.last_activity==0x13)return enter(0x1B); // host diagnostic back
        if(config){if(config->back==0xFFFF)return true;return enter(config->back);}
        if(kind==SceneKind::NewGame)return confirm(); // original B99C exit confirms new-game setup
        if(kind==SceneKind::AdventureSelector)return enter(0x1D);
        // Host diagnostic return only, not a recovered activity-exit event.
        return enter(mode>=0x12&&mode<=0x19?0x1B:5);
    }
    bool needs_tick() const noexcept {
        return timeline.running()||color.phase==ColorSession::Phase::Reveal||preview;
    }
    bool tick(unsigned ticks){
        if(automatic_color&&timeline.running()){
            if(!timeline.tick(color,ticks))return false;
            if(timeline.stage==ColorTimeline::Stage::Done)return enter(color.feedback());
            return render();
        }
        if(color.phase==ColorSession::Phase::Reveal){
            while(ticks--&&color.phase==ColorSession::Phase::Reveal)if(!color.reveal_step())return false;
            return render();
        }
        if(kind==SceneKind::ColorChampionPrefix)return true;
        if(!preview||!sprites)return true;
        return advance_sprite_scene(rom,*sprites,ticks)&&render();
    }
};
} // namespace care::runtime::menu_native
