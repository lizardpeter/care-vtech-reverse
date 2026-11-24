#pragma once
#include <care/runtime/RetailMenuSprites.hpp>

namespace care::runtime::menu_native {
// 0x00F330 reads nine frame words before following the sprite pointer
// through 0x00DE9C. Keep pending audio/event fields explicit: this module
// does not yet dispatch them. Durations are original scheduler units.
struct AnimationStep {
    SpriteFrame sprites{};
    Word duration{},dx{},dy{},sound{},volume{},next{},event{};
};
inline std::optional<AnimationStep> read_animation_step(std::span<const Word> rom,
        Word group,Word animation,Word frame) noexcept {
    const auto sprites=resolve_sprite_frame(rom,group,animation,frame);
    if(!sprites)return std::nullopt;
    const auto entry=0xADF5u+2u*group;
    const auto base=far(rom[entry],rom[entry+1]);
    const auto seq=*base+rom[*base+4u+2u*animation];
    const auto h=seq+rom[seq+2u+frame];
    if(rom[h+5]!=0xFFFF&&rom[h+5]>=rom[seq+1])return std::nullopt;
    return AnimationStep{*sprites,rom[h],rom[h+1],rom[h+2],rom[h+3],rom[h+4],rom[h+5],rom[h+6]};
}
struct AnimationCursor {
    Word group{},animation{},frame{},x{},y{},remaining{};
    bool stopped{};
};
inline std::optional<AnimationCursor> start_animation(std::span<const Word> rom,
        Word group,Word animation,Word x,Word y) noexcept {
    const auto step=read_animation_step(rom,group,animation,0);
    if(!step)return std::nullopt;
    return AnimationCursor{group,animation,0,x,y,step->duration,step->duration==0||step->next==0xFFFF};
}
// Bounded deterministic stepping: duration and next index are taken from
// each frame. No wall-clock frequency is inferred. The original 0x00F330
// applies position deltas when the next frame is entered, except its
// initial update flag suppresses the first delta.
inline bool advance_animation(std::span<const Word> rom,AnimationCursor& c,
                              unsigned ticks) noexcept {
    if(ticks>65536)return false;
    auto next=c;
    while(ticks&&!next.stopped){
        if(!next.remaining)return false;
        if(ticks<next.remaining){next.remaining=static_cast<Word>(next.remaining-ticks);break;}
        ticks-=next.remaining;
        const auto old=read_animation_step(rom,next.group,next.animation,next.frame);
        if(!old)return false;
        if(old->next==0xFFFF){next.stopped=true;break;}
        const auto step=read_animation_step(rom,next.group,next.animation,old->next);
        if(!step)return false;
        next.frame=old->next;next.remaining=step->duration;
        next.x=static_cast<Word>(next.x+step->dx);next.y=static_cast<Word>(next.y+step->dy);
        next.stopped=step->duration==0||step->next==0xFFFF;
    }
    c=next;return true;
}
// A visual preview of original sprite frames, not the retail object/event
// scheduler. Objects are loaded from the original serialized section. In
// particular the BB92 0x201A handler excludes certain types from autoplay;
// enabling preview explicitly advances all valid loop sequences.
struct SpriteScene {
    std::array<AnimationCursor,102> objects{};
    unsigned count{},serialized{};
    Word mode{},segment{},camera_x{},camera_y{};
};
inline std::optional<SpriteScene> init_sprite_scene(std::span<const Word> rom,
        Word mode,const Config* config=nullptr,unsigned selection=0) noexcept {
    const auto bg=plan_background(rom,mode);if(!bg)return std::nullopt;
    const auto h=decode_resource_header(rom,bg->resource);if(!h)return std::nullopt;
    const auto pair=h->segment_inputs[2];const auto base=far(pair[1],pair[0]);
    if(!base||(*base&63)||(*base>>6)>0xFFFF)return std::nullopt;
    const auto p=bg->resource+0x12C;
    if(!room(rom,p,7))return std::nullopt;
    const unsigned count=rom[p+3];
    if(!count||count>100||!room(rom,p,7u*(count+1)))return std::nullopt;
    const auto end=p+7u*count;if(rom[end+5]||rom[end+6])return std::nullopt;
    SpriteScene scene{};scene.mode=mode;scene.segment=static_cast<Word>(*base>>6);scene.serialized=count;
    scene.camera_x=h->raw[2];scene.camera_y=h->raw[3];
    const Word group=mode==5?0x13:mode==0x1F?0x49:mode==0x13?0x34:0x46;
    const Word descriptor=mode==5?0xBBAA:mode==0x1F?0xBC1B:mode==0x13?0xB3A8:0xBB92;
    auto add=[&](Word x,Word y,Word animation) noexcept {
        const auto c=start_animation(rom,group,animation,x,y);
        if(!c||scene.count>=scene.objects.size())return false;
        scene.objects[scene.count++]=*c;return true;
    };
    for(unsigned i=0;i<count;++i){const auto a=p+7u*i;
        if(rom[a+5]!=descriptor||rom[a+6]!=0x4643||!add(rom[a+8],rom[a+9],rom[a+10]))return std::nullopt;
    }
    if(config){
        if(mode==5||mode==0x1F||mode==0x13||!config->count||selection>=config->count)return std::nullopt;
        const auto& d=config->choices[selection].display;
        if(!add(d[0],d[1],0x42)||!add(d[2],d[3],0x42))return std::nullopt;
    }
    return scene;
}
inline bool advance_sprite_scene(std::span<const Word> rom,SpriteScene& scene,unsigned ticks) noexcept {
    auto next=scene;
    if(next.count>next.objects.size())return false;
    for(unsigned i=0;i<next.count;++i)if(!advance_animation(rom,next.objects[i],ticks))return false;
    scene=next;return true;
}
inline bool compose_sprite_scene(std::span<Word> ram,std::span<const Word> rom,
        const SpriteScene& scene,const Config* config=nullptr,unsigned selection=0) noexcept {
    if(ram.size()<0x3000||scene.count>scene.objects.size()||
       (config&&(!config->count||selection>=config->count||((config->style&2)&&config->count>3))))return false;
    std::array<Word,1024> sprites{};unsigned count=0;
    for(unsigned j=0;j<scene.count;++j){const auto& c=scene.objects[j];
        const auto f=resolve_sprite_frame(rom,c.group,c.animation,c.frame);
        if(!f||f->count>256-count)return false;
        for(unsigned i=0;i<f->count;++i){const auto src=f->source+4u*i,dst=4u*count++;
            sprites[dst]=rom[src];sprites[dst+1]=static_cast<Word>(unsigned(c.x)+rom[src+1]-0xA0u-scene.camera_x);
            sprites[dst+2]=static_cast<Word>(0x81u+scene.camera_y-unsigned(c.y)-rom[src+2]);sprites[dst+3]=rom[src+3];
        }
    }
    std::copy(sprites.begin(),sprites.end(),ram.begin()+0x2C00);
    ram[0x2822]=scene.segment;ram[0x2842]=1;
    if(config&&(config->style&2)){
        constexpr std::array<unsigned,3> labels{0x2B91,0x2BB1,0x2BC1};
        for(unsigned i=0;i<config->count;++i){const auto a=labels[i];
            ram[a]=i==selection?palette_rgb_01FEFD(255,255,100):palette_rgb_01FEFD(196,218,255);
            ram[a+1]=i==selection?palette_rgb_01FEFD(250,130,0):palette_rgb_01FEFD(54,105,174);
        }
    }
    return true;
}
} // namespace care::runtime::menu_native
