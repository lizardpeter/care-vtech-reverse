#include <care/runtime/RetailColorAudio.hpp>
#include <care/audio/InstrumentBank.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
namespace mn=care::runtime::menu_native;
namespace au=care::audio;
int main(int argc,char** argv){
    CHECK(argc==2);mn::MenuSession s;CHECK(s.open(argv[1]));
    const auto image=std::span<const std::uint8_t>(s.bytes);
    const auto instruments=au::parse_instrument_pointer_table(image.first(0x400000));
    CHECK(instruments&&au::validate_retail_instrument_bank(*instruments,image.subspan(0x400000,0x200000)));
    au::RetailPcmBank bank;CHECK(bank.load(s.bytes));
    unsigned samples=0,effects=0,notes=0;for(auto& v:bank.voices){CHECK(v.rate==11025&&!v.attack.empty());samples+=v.attack.size();}
    for(unsigned i=0;i<397;++i){auto e=bank.effect(0x2000+i);CHECK(e&&!e->empty());effects+=e->size();}CHECK(effects==1601);
    au::RetailPcmMixer mixer(bank);std::vector<std::int16_t> pcm(96000);
    for(unsigned i=0;i<27;++i){notes+=bank.tracks[i].notes.size();CHECK(mixer.music(i));mixer.render(pcm);CHECK(std::any_of(pcm.begin(),pcm.end(),[](auto x){return x!=0;}));
        const auto position=mixer.music_position();mixer.pause(true);mixer.render(pcm);CHECK(mixer.music_position()==position&&std::all_of(pcm.begin(),pcm.end(),[](auto x){return x==0;}));mixer.pause(false);mixer.render(pcm);CHECK(mixer.music_position()!=position);}
    CHECK(notes==7979);mixer.stop_music();
    for(unsigned i=0;i<298;++i){CHECK(mixer.effect(0xC000+i));mixer.render(pcm);CHECK(std::any_of(pcm.begin(),pcm.end(),[](auto x){return x!=0;}));}
    mixer.stop_effect();
    // The original direct effect and grouped announcement can coexist.
    CHECK(mixer.effect(0xC01B,0x46)&&mixer.effect(0x2002));
    CHECK(mixer.effect_active(false)&&mixer.effect_active(true));
    CHECK(mixer.effect(0x2003)&&mixer.effect_active(false));
    CHECK(!mixer.effect(0x2003,128)&&mixer.effect_active(true));
    mixer.render(std::span(pcm).first(2));
    CHECK(mixer.effect_active(false)&&mixer.effect_active(true));
    mixer.stop_effect();CHECK(!mixer.effect_active(false)&&!mixer.effect_active(true));
    mn::ColorAudioBridge menus;
    CHECK(s.enter(0x1D)&&menus.sync(s,mixer));
    CHECK(s.menu_prompt.id==0x2002&&menus.menu_prompts_started==1);
    CHECK(s.direction(0x10)&&menus.sync(s,mixer));
    CHECK(s.menu_sfx.id==0xC004&&menus.menu_sfx_started==1&&menus.menu_prompts_started==1);
    CHECK(s.direction(0x20)&&menus.sync(s,mixer));
    CHECK(s.menu_sfx.id==0xC01B&&s.menu_prompt.id==0x2004&&menus.menu_sfx_started==2&&menus.menu_prompts_started==2);
    CHECK(mixer.effect_active(false)&&mixer.effect_active(true));
    CHECK(menus.sync(s,mixer)&&menus.menu_sfx_started==2&&menus.menu_prompts_started==2);
    CHECK(s.confirm()&&s.mode==0x1A&&menus.sync(s,mixer));
    CHECK(s.menu_sfx.id==0xC01C&&s.menu_prompt.id==0x2002&&menus.menu_sfx_started==3&&menus.menu_prompts_started==3);
    // Recover the raw six-entry switch and literal sound IDs which the
    // Ghidra pseudocode lost after the first arm of 025816.
    constexpr std::array<mn::Word,6> arms{0x5827,0x5834,0x5840,0x584C,0x5858,0x5864};
    CHECK(std::equal(arms.begin(),arms.end(),s.rom.begin()+0xBE9A));
    constexpr std::array<unsigned,6> literals{0x25830,0x2583D,0x25849,0x25855,0x25861,0x2586D};
    for(unsigned i=0;i<literals.size();++i)CHECK(s.rom[literals[i]]==care::runtime::LearningAdventurePromptDispatch025816[i]);
    s.state.cursor_flags=0;
    CHECK(s.enter(5,1)&&menus.sync(s,mixer)&&s.menu_prompt.id==0x202B&&(s.state.cursor_flags&1));
    CHECK(s.enter(5)&&menus.sync(s,mixer)&&s.menu_prompt.id==*mn::adventure_prompt(0));
    for(unsigned i=1;i<=5;++i){
        CHECK(s.direction(2)&&menus.sync(s,mixer));
        CHECK(s.selection==i%5&&s.menu_prompt.id==*mn::adventure_prompt(i%5)&&s.menu_sfx.id==0xC01B);
    }
    CHECK(s.confirm()&&s.mode==0x0A&&menus.sync(s,mixer)&&s.menu_sfx.id==0xC01C);
    s.state.cursor_flags=0;CHECK(s.enter(5,0)&&s.menu_prompt.id==0x202C);
    mixer.stop_music();mixer.stop_effect();
    constexpr std::array<mn::Word,7> tracks{0x8013,0x8014,0x8015,0x8016,0x8018,0x8019,0x801A};
    CHECK(std::equal(tracks.begin(),tracks.end(),s.rom.begin()+0xBD4C));
    // 0x15115 state jump-table target at B964+6 is 0x5207.
    CHECK(s.rom[0xB96A]==0x5207);
    unsigned trajectories=0;
    for(int g=1;g<=8;++g)for(int dx:{-64,0,64})for(int dy:{-40,-6,0,40}){
        auto j=mn::ColorJump::begin(100,100,100+dx,100+dy,g);CHECK(j&&j->active);unsigned n=0;
        while(j->active){CHECK(j->step());CHECK(++n<=255);}CHECK(j->x==100+dx&&j->y==100+dy&&n==j->duration);++trajectories;
    }
    s.automatic_color=true;s.state.settings=4;CHECK(s.enter(0x13)&&s.confirm());mn::ColorAudioBridge bridge;
    CHECK(bridge.sync(s,mixer));CHECK(bridge.effects_started==1);CHECK(s.tick(16*mn::ColorTiming::reveal));CHECK(bridge.sync(s,mixer));CHECK(bridge.music_starts==1&&std::find(tracks.begin(),tracks.end(),s.color.music_id)!=tracks.end());
    mixer.render(pcm);CHECK(s.tick(s.timeline.remaining)&&bridge.sync(s,mixer));CHECK(bridge.effects_started==2&&bridge.paused);
    auto position=mixer.music_position();mixer.render(pcm);CHECK(mixer.music_position()==position);
    CHECK(s.direction(0x20)&&s.color.jumps[0].active);const auto before=s.frame.pixels;CHECK(s.tick(4)&&s.color.jumps[0].active&&s.frame.pixels!=before);CHECK(s.direction(2)&&s.color.players[0].col==0);
    CHECK(s.tick(mn::color_timer_units(900)-4)&&bridge.sync(s,mixer)&&!bridge.paused);CHECK(!s.color.jumps[0].active);mixer.render(pcm);CHECK(mixer.music_position()!=position);
    CHECK(s.tick(mn::ColorTiming::target_pause-mn::color_timer_units(900))&&bridge.sync(s,mixer)&&bridge.effects_started==3);
    // Restart while Active and again while Reveal: both runs must get their
    // own reveal cue, and stale music/paused state must not survive re-entry.
    auto epoch=s.audio_epoch;
    CHECK(s.start_color()&&s.audio_epoch!=epoch&&bridge.sync(s,mixer));
    CHECK(bridge.effects_started==4&&bridge.music_id==0xFFFF&&!bridge.paused);
    CHECK(bridge.sync(s,mixer)&&bridge.effects_started==4);
    epoch=s.audio_epoch;
    CHECK(s.start_color()&&s.audio_epoch!=epoch&&bridge.sync(s,mixer));
    CHECK(bridge.effects_started==5&&bridge.music_id==0xFFFF);
    CHECK(s.tick(16*mn::ColorTiming::reveal)&&bridge.sync(s,mixer));
    CHECK(bridge.music_starts==2);
    CHECK(s.enter(0x13)&&bridge.sync(s,mixer));
    CHECK(bridge.music_id==0xFFFF&&!bridge.paused&&bridge.previous_stage==mn::ColorTimeline::Stage::Idle);
    std::cout<<"27 tracks, "<<notes<<" notes, 298 voices ("<<samples<<" samples), 397 effect lists ("<<effects<<" entries), "<<trajectories<<" jump trajectories and actual ROM cue transitions passed\n";
}
