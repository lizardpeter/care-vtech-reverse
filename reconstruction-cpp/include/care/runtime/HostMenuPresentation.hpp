#pragma once
#include <care/runtime/RetailMenuSession.hpp>
#include <algorithm>
#include <span>
#include <string>

namespace care::runtime::menu_native {
// Window-system independent input and 320x240 framebuffer presentation.
// The game renderer produces RGB555; the desktop frontend only converts
// it to packed 0x00RRGGBB (B,G,R,0 bytes on little-endian Windows).
enum class HostMenuKey { Up, Down, Left, Right, Confirm, Back, Manual,
    Restart, Player2Up, Player2Down, Player2Left, Player2Right,
    SavedBit, Preview, PlayerCount };
inline bool dispatch_host_key(MenuSession& s, HostMenuKey key) {
    switch(key){
    case HostMenuKey::Up:return s.direction(0x10);
    case HostMenuKey::Down:return s.direction(0x20);
    case HostMenuKey::Left:return s.direction(1);
    case HostMenuKey::Right:return s.direction(2);
    case HostMenuKey::Confirm:return s.confirm();
    case HostMenuKey::Back:return s.back();
    case HostMenuKey::Manual:
        if(s.kind==SceneKind::ColorChampionPrefix&&s.color.phase==ColorSession::Phase::Idle)
            s.automatic_color=!s.automatic_color;
        return true;
    case HostMenuKey::Restart:return s.start_color();
    case HostMenuKey::Player2Up:return s.color_direction(3,0x10);
    case HostMenuKey::Player2Down:return s.color_direction(3,0x20);
    case HostMenuKey::Player2Left:return s.color_direction(3,1);
    case HostMenuKey::Player2Right:return s.color_direction(3,2);
    case HostMenuKey::SavedBit:s.state.settings^=0x100;return true;
    case HostMenuKey::Preview:s.preview=!s.preview;return true;
    case HostMenuKey::PlayerCount:s.state.player_count_available=!s.state.player_count_available;return true;
    }
    return false;
}
inline constexpr unsigned HostWidth=320,HostHeight=240;
inline bool host_frame_bgrx(std::span<const Word> frame,std::span<std::uint32_t> pixels) noexcept {
    constexpr auto count=HostWidth*HostHeight;
    if(frame.size()<count||pixels.size()!=count)return false;
    for(unsigned i=0;i<count;++i){
        const auto c=graphics::decode_spg_palette_word(frame[i]);
        pixels[i]=c.transparent?0:graphics::rgb888_packed(c.rgb);
    }
    return true;
}
inline std::string host_menu_title(const MenuSession& s){
    std::string name="Care Bears - Native menu reconstruction";
    if(s.kind==SceneKind::FeedbackPreview)name+=" [original feedback artwork preview - Enter to continue]";
    else if(s.kind==SceneKind::ActivityBackground)name+=" [activity background only]";
    else if(s.kind==SceneKind::ColorChampionPrefix){
        if(s.color.phase==ColorSession::Phase::Idle)name+=" [Color Champion: Enter to begin]";
        else{
            name+=(s.automatic_color?" [Color Champion timed: ":" [Color Champion round-step: ")+std::to_string(s.color.rounds)+"/"+std::to_string(s.color.words[0x33]);
            if(s.automatic_color){
                using Stage=ColorTimeline::Stage;
                switch(s.timeline.stage){
                case Stage::Reveal:name+=" reveal";break;
                case Stage::MusicWait:name+=" music-wait";break;
                case Stage::Active:name+=" MOVE";break;
                case Stage::Locked:name+=" locked";break;
                case Stage::Judged:name+=" scored";break;
                default:break;
                }
            }
            name+=" score "+std::to_string(s.color.words[0x43]);
            if(s.color.settings&2)name+=" / "+std::to_string(s.color.words[0x44]);
            name+="]";
        }
    }else if(s.kind==SceneKind::AdventureSelector||s.mode==0x1B)name+=" [selection: "+std::to_string(s.selection)+"]";
    if(s.preview)name+=" [animation preview]";
    return name;
}
} // namespace care::runtime::menu_native
