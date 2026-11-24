#include <care/runtime/RetailBackgroundLoad.hpp>
#include <care/runtime/RetailMenuSprites.hpp>
#include <care/graphics/RetailBoundRenderer.hpp>
#include <charconv>
#include <fstream>
#include <iostream>
#include <vector>
#include <string_view>

namespace mn=care::runtime::menu_native;
namespace cg=care::graphics;
int main(int argc,char** argv){
    if(argc!=4&&argc!=5){std::cerr<<"Usage: care_scene_probe <assembled ROM> <hex mode ID> <fresh output.ppm> [selection 0..2 for supported menu]\n";return 2;}
    unsigned mode{};std::string_view arg=argv[2];if(arg.starts_with("0x"))arg.remove_prefix(2);
    const auto parsed=std::from_chars(arg.data(),arg.data()+arg.size(),mode,16);
    if(parsed.ec!=std::errc{}||parsed.ptr!=arg.data()+arg.size()||mode>=mn::ModeCount)return 2;
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);
    if(!in)return 2;
    const auto size=in.tellg();if(size!=0x600000&&size!=0x800000)return 2;
    in.seekg(0);std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return 2;
    std::vector<mn::Word> rom(bytes.size()/2),ram(0x8000);
    for(std::size_t i=0;i<rom.size();++i)rom[i]=static_cast<mn::Word>(bytes[2*i]|(std::uint16_t(bytes[2*i+1])<<8));
    const auto plan=mn::plan_background(rom,static_cast<mn::Word>(mode));
    if(!plan||!mn::load_background(ram,rom,static_cast<mn::Word>(mode))){std::cerr<<"Unsupported resource layout\n";return 3;}
    if(argc==5){
        if(std::string_view(argv[4]).size()!=1||argv[4][0]<'0'||argv[4][0]>'2')return 2;
        const auto config=mn::config_for_mode(rom,static_cast<mn::Word>(mode));
        if(!config||!mn::load_menu_sprites(ram,rom,static_cast<mn::Word>(mode),*config,static_cast<unsigned>(argv[4][0]-'0'))){std::cerr<<"Unsupported menu sprite data\n";return 3;}
    }
    for(std::size_t i=0;i<ram.size();++i){bytes[2*i]=static_cast<std::uint8_t>(ram[i]);bytes[2*i+1]=static_cast<std::uint8_t>(ram[i]>>8);}
    const auto binding=cg::retail::bind_frame(ram);
    if(!binding.ok())return 3;
    const auto frame=cg::retail::render_bound_frame(binding,bytes);
    if(!frame.ok()){std::cerr<<"Frame failed at scanline "<<frame.failed_scanline<<"\n";return 3;}
    std::ofstream out(argv[3],std::ios::binary|std::ios::noreplace);if(!out)return 2;
    out<<"P6\n320 256\n255\n";
    for(auto w:frame.pixels){const auto c=cg::decode_spg_palette_word(w);const char p[3]={static_cast<char>(c.transparent?0:c.rgb.red),static_cast<char>(c.transparent?0:c.rgb.green),static_cast<char>(c.transparent?0:c.rgb.blue)};out.write(p,3);}
    out.close();if(!out)return 2;
    std::cout<<"Mode 0x"<<std::hex<<mode<<" resource 0x"<<plan->resource<<(argc==5?": original-ROM menu sprites and selected palette rendered (initial frame, no animation)\n":": original-ROM background rendered (no objects/menu overlay)\n");
}
