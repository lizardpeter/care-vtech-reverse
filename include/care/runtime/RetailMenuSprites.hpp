#pragma once
#include <care/runtime/RetailBackgroundLoad.hpp>
#include <array>
#include <cstdint>
#include <span>

namespace care::runtime::menu_native {
// 0x00F062 resolves the group through 0xADF5. 0x00EF45 resolves its
// animation and frame offsets; 0x00DE9C reads an 11-word frame header
// and copies four-word sprite entries. This model renders frame zero,
// not the original scheduler, animation timing or sprite allocator.
struct SpriteFrame {
    std::uint32_t source{};
    unsigned count{};
};
inline std::optional<SpriteFrame> resolve_sprite_frame(std::span<const Word> rom,
    Word group,Word animation,Word frame) noexcept {
    const auto entry=0xADF5u+2u*group;
    if(!room(rom,entry,2))return std::nullopt;
    const auto base=far(rom[entry],rom[entry+1]);
    if(!base||*base<0x8000||!room(rom,*base,4))return std::nullopt;
    const unsigned animations=rom[*base+2];
    if(!animations||animation>=animations||animations>0x1000||
       !room(rom,*base+3,2u*animations))return std::nullopt;
    const auto record=*base+3+2u*animation;
    if(rom[record]!=animation)return std::nullopt;
    const auto sequence=*base+rom[record+1];
    if(!room(rom,sequence,2)||frame>=rom[sequence+1]||
       !room(rom,sequence+2,rom[sequence+1]))return std::nullopt;
    const auto header=sequence+rom[sequence+2+frame];
    if(!room(rom,header,11))return std::nullopt;
    const unsigned count=rom[header+7];
    const auto src=far(rom[header+10],rom[header+9]);
    if(!src||*src<0x8000||!count||count>rom[*base]||count>256||
       !room(rom,*src,4u*count))return std::nullopt;
    return SpriteFrame{*src,count};
}
inline constexpr Word palette_rgb_01FEFD(Word r,Word g,Word b) noexcept {
    return static_cast<Word>(((r&0xF8u)*0x80u+(g&0xF8u)*4u+((b>>3)&0x1Fu))&0x7FFFu);
}
struct MenuSpritePlan {
    std::array<Word,1024> words{};
    unsigned count{},objects{};
};
// Constructor 0x026AD5 uses group 0x46 and consumes its arguments AFTER
// the descriptor/4643 marker. The terminal record supplies the final
// object's arguments. Preserve the count at the section head.
inline std::optional<MenuSpritePlan> plan_menu_sprites(std::span<const Word> rom,
    Word mode,const Config& config,unsigned selection) noexcept {
    const auto scene=plan_background(rom,mode);
    if(!scene||!config.count||config.count>3||selection>=config.count)return std::nullopt;
    const auto p=scene->resource+0x12C;
    if(!room(rom,p,7))return std::nullopt;
    const unsigned objects=rom[p+3];
    if(!objects||objects>100||!room(rom,p,7u*(objects+1)))return std::nullopt;
    const auto end=p+7u*objects;
    if(rom[end+5]||rom[end+6])return std::nullopt;
    MenuSpritePlan out{};
    auto add=[&](Word x,Word y,Word animation) noexcept {
        const auto frame=resolve_sprite_frame(rom,0x46,animation,0);
        if(!frame||frame->count>256-out.count)return false;
        for(unsigned i=0;i<frame->count;++i){
            const auto src=frame->source+4u*i,dst=4u*out.count++;
            out.words[dst]=rom[src];
            // 0x00DE9C adds object coordinates then applies camera center;
            // 0x014568 sets DDA=0xA0 and DDB=0x81 at initial camera zero.
            out.words[dst+1]=static_cast<Word>(unsigned(x)+rom[src+1]-0xA0u);
            out.words[dst+2]=static_cast<Word>(0x81u-unsigned(y)-rom[src+2]);
            out.words[dst+3]=rom[src+3];
        }
        ++out.objects;return true;
    };
    for(unsigned i=0;i<objects;++i){
        const auto a=p+7u*i;
        if(rom[a+5]!=0xBB92||rom[a+6]!=0x4643||!add(rom[a+8],rom[a+9],rom[a+10]))return std::nullopt;
    }
    // 0x01877B creates two BB92 children with animation 0x42 at
    // the four selected configuration coordinates. Initial frame only.
    const auto& d=config.choices[selection].display;
    if(!add(d[0],d[1],0x42)||!add(d[2],d[3],0x42))return std::nullopt;
    return out;
}
inline bool load_menu_sprites(std::span<Word> ram,std::span<const Word> rom,
                              Word mode,const Config& config,unsigned selection) noexcept {
    if(ram.size()<0x3000)return false;
    const auto plan=plan_menu_sprites(rom,mode,config,selection);
    if(!plan)return false;
    const auto address=far(rom[0xADA7+2*mode],rom[0xADA8+2*mode]);
    const auto h=address?decode_resource_header(rom,*address):std::nullopt;
    if(!h)return false;
    const auto pair=h->segment_inputs[2];const auto base=far(pair[1],pair[0]);
    if(!base||(*base&63)||(*base>>6)>0xFFFF)return false;
    std::copy(plan->words.begin(),plan->words.end(),ram.begin()+0x2C00);
    ram[0x2822]=static_cast<Word>(*base>>6);ram[0x2842]=1;
    // 0x01877B and 0x018B5C select the original two palette entries;
    // recompute the final state of all three labels from the original colors.
    if(config.style&2){
        constexpr std::array<unsigned,3> labels{0x2B91,0x2BB1,0x2BC1};
        for(unsigned i=0;i<config.count;++i){
            const auto a=labels[i];
            ram[a]=i==selection?palette_rgb_01FEFD(255,255,100):palette_rgb_01FEFD(196,218,255);
            ram[a+1]=i==selection?palette_rgb_01FEFD(250,130,0):palette_rgb_01FEFD(54,105,174);
        }
    }
    return true;
}
// Restrict entry to mode records whose original top-level B4D4 menu
// constructor supplies a valid configuration; no guessed config address.
inline std::optional<Config> config_for_mode(std::span<const Word> rom,Word mode) noexcept {
    const auto record=read_mode(rom,mode);
    if(!record)return std::nullopt;
    const Spawn* menu=nullptr;
    for(unsigned i=0;i<record->count;++i){
        const auto& spawn=record->spawns[i];
        if(spawn.descriptor!=MenuClass)continue;
        if(menu||spawn.constructor!=0x0186EE)return std::nullopt;
        menu=&spawn;
    }
    if(!menu)return std::nullopt;
    return read_config(rom,menu->arg0,menu->arg1);
}
} // namespace care::runtime::menu_native
