#include <care/runtime/RetailMenuNative.hpp>
#include <care/runtime/RetailModeResourcePrefix.hpp>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <string>
#include <string_view>
#include <vector>

namespace mn=care::runtime::menu_native;
namespace {
bool load_image(const char* path,std::vector<mn::Word>& words){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto size=f.tellg();
    if(size!=0x600000&&size!=0x800000)return false;
    f.seekg(0);
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    if(!f.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return false;
    words.resize(bytes.size()/2);
    for(std::size_t i=0;i<words.size();++i)
        words[i]=static_cast<mn::Word>(bytes[2*i]|(std::uint16_t(bytes[2*i+1])<<8));
    return true;
}
}
int main(int argc,char** argv){
    if(argc!=2){
        std::cerr<<"Usage: care_menu_probe <verified assembled cartridge image>\n";
        return 2;
    }
    std::vector<mn::Word> r;
    if(!load_image(argv[1],r)){
        std::cerr<<"Expected a readable 6 or 8 MiB assembled image.\n";return 2;
    }
    const auto menu=mn::read_mode(r,0x1D);
    const auto startup=mn::read_mode(r,0);
    if(!menu||!startup){
        std::cerr<<"Original mode tables failed validation.\n";return 3;
    }
    const auto scene=mn::decode_resource_header(r,menu->resource);
    if(!scene){std::cerr<<"Original scene header unavailable.\n";return 3;}
    const auto* spawn=static_cast<const mn::Spawn*>(nullptr);
    for(unsigned i=0;i<menu->count;++i)
        if(menu->spawns[i].descriptor==mn::MenuClass){
            if(spawn){std::cerr<<"Ambiguous menu class.\n";return 3;}
            spawn=&menu->spawns[i];
        }
    if(!spawn||spawn->constructor!=0x0186EE){
        std::cerr<<"Original B4D4 constructor not found.\n";return 3;
    }
    const auto config=mn::read_config(r,spawn->arg0,spawn->arg1);
    if(!config||config->count!=3||config->address!=0x2D0C1){
        std::cerr<<"Original main-menu configuration did not validate.\n";return 3;
    }
    std::array<mn::Word,15> object{};
    if(!mn::construct_0186EE(object,0,0,spawn->arg0,spawn->arg1,*config)||
       !mn::enter_selection_01877B(object,0x1D,0))return 3;
    // This is a diagnostic of original menu state, not a rendered menu,
    // completed boot, sound output or game executable. The input command
    // represents one direction press followed by the release event.
    std::cout<<"Native main-menu state probe (no graphics/audio execution)\n"
             <<"Startup mode registry index: "<<startup->index<<"\n"
             <<"Main-menu registry index: "<<menu->index<<"\n"
             <<"Main-menu config: 0x"<<std::hex<<config->address
             <<" resource: 0x"<<menu->resource<<std::dec<<"\n"
             <<"Scene header dimensions: "<<scene->width<<" x "<<scene->height<<"\n"
             <<"Page 1 tile: "<<scene->first.tile_width<<" x "<<scene->first.tile_height<<"\n"
             <<"Page 2 tile: "<<scene->second.tile_width<<" x "<<scene->second.tile_height<<"\n"
             <<"Choices: "<<config->count<<"\n"
             <<"Commands: up/down/left/right, confirm, saved, new, quit\n";
    mn::Word settings=0,flags=0;
    std::string cmd;
    while(std::cout<<"selection "<<object[4]<<"> "&&std::getline(std::cin,cmd)){
        if(cmd=="quit")return 0;
        if(cmd=="saved"){settings|=0x100;continue;}
        if(cmd=="new"){settings&=0xFEFF;continue;}
        if(cmd=="confirm"){
            const auto result=mn::confirm_main(object,*config,settings,flags,0);
            if(!result.ok||result.blocked){std::cout<<"Confirmation unresolved.\n";continue;}
            // No real random source: only accept deterministic targets.
            if(object[4]!=0&&config->choices[object[4]].count!=1){
                std::cout<<"Multiple targets: original selector ABI required.\n";continue;
            }
            flags=result.cursor_flags;
            const auto next=mn::read_mode(r,result.target);
            if(!next){std::cerr<<"Destination record invalid.\n";return 3;}
            std::cout<<"Original transition target: 0x"<<std::hex<<result.target
                     <<" resource: 0x"<<next->resource<<std::dec
                     <<"; "<<next->count<<" top-level spawns\n";
            for(unsigned i=0;i<next->count;++i)
                std::cout<<"  class 0x"<<std::hex<<next->spawns[i].descriptor
                         <<" ctor 0x"<<next->spawns[i].constructor<<std::dec<<"\n";
            std::cout<<"Stopped before native mode loading.\n";return 0;
        }
        mn::Word bits=0;
        if(cmd=="up")bits=0x10;else if(cmd=="down")bits=0x20;
        else if(cmd=="left")bits=1;else if(cmd=="right")bits=2;
        else{std::cout<<"Unknown command.\n";continue;}
        if(!mn::release_018B53(object))return 3;
        const auto result=mn::direction_018B5C(object,bits);
        if(!result.ok)return 3;
        std::cout<<"Selection "<<result.old_index<<" -> "<<result.new_index
                 <<"; pending sound ID 0x"<<std::hex<<result.sound<<std::dec<<"\n";
    }
    return 0;
}
