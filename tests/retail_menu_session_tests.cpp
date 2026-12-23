#include <care/runtime/RetailMenuSession.hpp>
#include <iostream>
#include <stdexcept>
namespace mn=care::runtime::menu_native;
#define CHECK(x) do{if(!(x))throw std::runtime_error(#x);}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);
    mn::MenuSession s;CHECK(s.open(argv[1]));CHECK(s.mode==0x1D);
    // B448 selector prompt sequence and the original Funshine parity split.
    const auto saved_selector_state=s.state;
    s.state.cursor_flags=0;
    CHECK(s.enter(5)&&s.menu_prompt.id==0x202C);
    CHECK(s.direction(2)&&s.menu_prompt.id==0x202E);
    CHECK(s.direction(2)&&s.menu_prompt.id==0x202D);
    CHECK(s.direction(0x20)&&s.menu_prompt.id==0x202F);
    CHECK(s.direction(1)&&s.menu_prompt.id==0x2030);
    s.state.cursor_flags=0x41;
    CHECK(s.enter(5)&&s.selection==4);
    CHECK(s.confirm(0)&&s.mode==0x08);
    s.state.cursor_flags=0x41;
    CHECK(s.enter(5)&&s.selection==4);
    CHECK(s.confirm(1)&&s.mode==0x06);
    s.state=saved_selector_state;
    CHECK(s.enter(0x1D));
    // Every original ordinary menu/selector/activity entry in this interval.
    for(unsigned mode=5;mode<=0x20;++mode)CHECK(s.enter(static_cast<mn::Word>(mode)));
    CHECK(s.enter(0x1D));
    CHECK(s.confirm()&&s.mode==0x0F);CHECK(s.direction(0x20)&&s.selection==1);
    CHECK(s.confirm()&&s.mode==0x1F&&(s.state.settings&1));
    CHECK(s.confirm()&&s.mode==5&&(s.state.settings&0x100));
    auto before=s.frame.pixels;CHECK(s.direction(2)&&s.selection==1);CHECK(s.frame.pixels!=before);
    CHECK(s.confirm()&&s.mode==0x0C&&s.kind==mn::SceneKind::ActivityBackground);
    CHECK(s.back()&&s.mode==5&&s.selection==1);CHECK(s.back()&&s.mode==0x1D);
    CHECK(s.confirm()&&s.mode==0x10);CHECK(s.direction(0x20)&&s.confirm()&&s.mode==5);
    CHECK(s.back()&&s.mode==0x1D);CHECK(s.direction(0x20)&&s.confirm()&&s.mode==0x1A);
    CHECK(s.confirm()&&s.mode==0x1B);before=s.frame.pixels;
    CHECK(s.direction(2)&&s.frame.pixels!=before);before=s.frame.pixels;
    CHECK(s.direction(2)&&s.frame.pixels!=before);before=s.frame.pixels;
    CHECK(s.direction(2)&&s.selection==3&&s.frame.pixels!=before);
    CHECK(s.confirm()&&s.mode==0x13&&s.ram[0x33]==10&&s.ram[0x45]==1);
    CHECK(s.back()&&s.mode==0x1B);CHECK(s.back()&&s.mode==0x1D);
    CHECK(s.direction(0x20)&&s.confirm()&&s.mode==0x20);
    CHECK(s.direction(0x20)&&s.confirm()&&s.mode==0x1D&&!(s.state.settings&4));
    CHECK(s.enter(0x1A));s.state.player_count_available=true;CHECK(s.confirm()&&s.mode==0x1C);
    CHECK(s.direction(0x20)&&s.confirm()&&s.mode==0x1B);
    CHECK(s.direction(2)&&s.confirm()&&s.mode==0x19);
    CHECK(s.enter(0x1D));s.preview=true;before=s.frame.pixels;
    for(int i=0;i<20;++i){CHECK(s.tick(1));}CHECK(s.frame.pixels!=before);
    // Validate original constructor's switch tables before checking every
    // combination of completed bears and selected slot in native RAM.
    constexpr std::array<mn::Word,5> base{0x0E,0x19,0x1E,3,0x14};
    constexpr std::array<mn::Word,5> slots{0x616F,0x6182,0x6194,0x619F,0x61AA};
    for(unsigned i=0;i<5;++i)CHECK(s.rom[0xB697+base[i]-3]==slots[i]);
    auto bears=mn::init_sprite_scene(s.rom,5);CHECK(bears);
    for(unsigned completion=0;completion<32;++completion)for(unsigned selection=0;selection<5;++selection){
        auto scene=*bears;CHECK(mn::update_selector_visuals(s.rom,scene,selection,static_cast<mn::Word>(completion<<3)));
        CHECK(mn::compose_sprite_scene(s.ram,s.rom,scene));
        for(unsigned i=0;i<scene.serialized;++i){
            const auto slot=mn::bear_slot(scene.initial_animation[i]);if(!slot)continue;
            CHECK(scene.objects[i].animation==mn::bear_animation(*slot,*slot==selection,(completion&(1u<<*slot))!=0));
        }
        CHECK(mn::advance_sprite_scene(s.rom,scene,120));CHECK(mn::compose_sprite_scene(s.ram,s.rom,scene));
    }
    // All supported sprite scenes: resolve every initial record and step
    // 120 original duration units. Static baseline must match previous
    // renderer exactly for the existing simple zero-origin menu scenes.
    std::vector<mn::Word> ram(0x8000),baseline(0x8000);
    for(mn::Word mode:{0x1D,0x10,0xF,0x11,0x20,0x1A,0x1C,0x1B,0x1E,5,0x1F,0x13}){
        std::fill(ram.begin(),ram.end(),0);std::fill(baseline.begin(),baseline.end(),0);
        const auto c=mn::config_for_mode(s.rom,mode);auto scene=mn::init_sprite_scene(s.rom,mode,c?&*c:nullptr);CHECK(scene);
        CHECK(mn::load_camera_background(ram,s.rom,mode));CHECK(mn::compose_sprite_scene(ram,s.rom,*scene,c?&*c:nullptr));
        if(c&&c->count<=3){CHECK(mn::load_background(baseline,s.rom,mode));CHECK(mn::load_menu_sprites(baseline,s.rom,mode,*c,0));CHECK(ram==baseline);}
        for(unsigned i=0;i<120;++i){CHECK(mn::advance_sprite_scene(s.rom,*scene,1));CHECK(mn::compose_sprite_scene(ram,s.rom,*scene,c?&*c:nullptr));}
    }
    std::array<mn::Word,19> o{};
    for(unsigned flags=0;flags<=0xFFFF;++flags){
        CHECK(mn::color_champion_init_prefix(ram,o,123,456,static_cast<mn::Word>(flags),7));
        CHECK(ram[0x33]==(flags&1?10:6)&&ram[0x45]==(flags&1?1:4));
        CHECK(ram[8]==7&&ram[0x35]==1&&o[0x10]==123&&o[0x11]==456);
    }
    std::cout<<"28 original mode entries, menu flow, 160 selector states, 12 animation scenes and 65536 Color Champion setting words passed\n";
}
