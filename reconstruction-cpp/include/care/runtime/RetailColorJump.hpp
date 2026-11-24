#pragma once
#include <cstdint>
#include <optional>

namespace care::runtime::menu_native {
// 0x28362, 0x28411, 0x28373: discrete integer ballistic motion.
// The caller supplies RAM[2307] (gravity); initialization of that RAM word
// and event cadence are not yet recovered. Positive y is down.
struct ColorJump {
    int x{},y{},end_x{},end_y{},start_x{},velocity{},gravity{};
    unsigned elapsed{},duration{};
    bool active{};
    static constexpr std::optional<ColorJump> begin(int x,int y,int end_x,int end_y,int g,int height=0) noexcept {
        if(g<1||g>64||height<0||height>512||x< -1024||x>1024||y< -1024||y>1024||end_x< -1024||end_x>1024||end_y< -1024||end_y>1024)return {};
        if(end_y<y)height+=y-end_y;
        // Original do/while always chooses at least magnitude one.
        int v=1;while(v*v<2*g*height)++v;
        if(v>512)return {};
        ColorJump out{x,y,end_x,end_y,x,-v,g,0,0,true};
        int probe=y,dy=-v;
        do {probe+=dy;dy+=g;++out.duration;}while((probe<end_y||dy<0)&&out.duration<255);
        if(probe<end_y||dy<0)return {};
        return out;
    }
    constexpr bool step() noexcept {
        if(!active)return false;
        if(++elapsed>=duration){x=end_x;y=end_y;active=false;return true;}
        x=start_x+(end_x-start_x)*static_cast<int>(elapsed)/static_cast<int>(duration);
        y+=velocity;velocity+=gravity;return true;
    }
};
} // namespace care::runtime::menu_native
