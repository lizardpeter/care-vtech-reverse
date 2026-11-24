#include <care/graphics/RetailBoundRenderer.hpp>
#include <care/graphics/Rgb555.hpp>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

namespace cg=care::graphics;
namespace rb=cg::retail;
namespace {
bool read_file(const char* path,std::vector<std::uint8_t>& bytes,
               std::size_t expected_a,std::size_t expected_b) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file)return false;
    const auto size=file.tellg();
    if(size!=static_cast<std::streamoff>(expected_a)&&
       size!=static_cast<std::streamoff>(expected_b))return false;
    file.seekg(0);
    bytes.resize(static_cast<std::size_t>(size));
    return bool(file.read(reinterpret_cast<char*>(bytes.data()),
                          static_cast<std::streamsize>(bytes.size())));
}
}
int main(int argc,char** argv){
    if(argc!=4){
        std::cerr<<"Usage: care_frame_probe <assembled ROM> <near-RAM snapshot> <output.ppm>\n"
                 <<"Snapshot must contain 0x8000 little-endian words from logical address zero.\n";
        return 2;
    }
    std::vector<std::uint8_t> rom,raw;
    if(!read_file(argv[1],rom,0x600000,0x800000)||!read_file(argv[2],raw,0x10000,0x10000)){
        std::cerr<<"Invalid ROM or 64 KiB near-RAM snapshot.\n";return 2;
    }
    std::vector<rb::Word> ram(raw.size()/2);
    for(std::size_t i=0;i<ram.size();++i)
        ram[i]=static_cast<rb::Word>(raw[2*i]|(std::uint16_t(raw[2*i+1])<<8));
    // Match the runtime's near-RAM overlay in logical word space. Do not
    // read RAM-resident graphics from the original ROM's reserved area.
    std::copy(raw.begin(),raw.end(),rom.begin());
    const auto binding=rb::bind_frame(ram);
    if(!binding.ok()){
        std::cerr<<"Snapshot binding failed: "<<static_cast<int>(binding.error)
                 <<" page "<<binding.failed_page<<"\n";return 3;
    }
    const auto frame=rb::render_bound_frame(binding,rom);
    if(!frame.ok()){
        std::cerr<<"Unsupported or invalid frame at scanline "<<frame.failed_scanline
                 <<" layer "<<static_cast<int>(frame.failed_layer)
                 <<" priority "<<unsigned(frame.failed_priority)<<"\n";return 3;
    }
    // Export logical 320x256, not a TV-visible crop. Transparent pixels
    // are black in PPM. No missing layer or UI artwork is synthesized.
    std::ofstream out(argv[3],std::ios::binary|std::ios::noreplace);
    if(!out){std::cerr<<"Cannot create fresh output (refusing to overwrite).\n";return 2;}
    out<<"P6\n"<<cg::SpgLogicalFrameWidth<<" "<<cg::SpgLogicalFrameHeight<<"\n255\n";
    for(auto word:frame.pixels){
        const auto c=cg::decode_spg_palette_word(word);
        const char pixel[3]={static_cast<char>(c.transparent?0:c.rgb.red),
                             static_cast<char>(c.transparent?0:c.rgb.green),
                             static_cast<char>(c.transparent?0:c.rgb.blue)};
        out.write(pixel,3);
    }
    out.close();
    if(!out){std::cerr<<"Output write failed.\n";return 2;}
    std::cout<<"Rendered supplied PPU snapshot to "<<argv[3]<<"\n"
             <<"This does not establish native menu boot or retail rendering parity.\n";
    return 0;
}
