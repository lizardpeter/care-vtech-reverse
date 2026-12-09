#include <care/runtime/NearMemory.hpp>
#include <care/platform/RetailWordOperations.hpp>
namespace care::platform {
namespace {
constexpr std::uint32_t AddressMask=0x3fffff;
std::uint32_t linear(SegmentedWordAddress p) noexcept {
    return (static_cast<std::uint32_t>(p.segment&0x3f)<<16)|p.offset;
}
bool range(std::span<Word> ram,std::uint32_t start,std::uint32_t count,int direction) noexcept {
    // Retail routines do not validate memory, but safe C++ wrappers reject
    // out-of-bounds transfers before writing any data.
    if (!count) return true;
    if (direction>0) return start<ram.size() && count<=ram.size()-start &&
        start+count-1<=AddressMask;
    return start<ram.size() && count<=start+1;
}
bool near_range(std::span<Word> ram,std::uint32_t start,
                std::uint32_t count,int direction=1) noexcept {
    if (!count) return true;
    return start<=0xffff && range(ram,start,count,direction) &&
        (direction<0 || start+count<=0x10000);
}
}
bool copy_forward_0174ab(std::span<Word> ram,Word dst,Word src,Word count) noexcept {
    if (!near_range(ram,dst,count) || !near_range(ram,src,count)) return false;
    for (std::uint32_t n=0;n<count;++n) ram[dst+n]=ram[src+n];
    return true;
}
bool copy_backward_0174b9(std::span<Word> ram,Word dst,Word src,Word count) noexcept {
    if (!near_range(ram,dst,count,-1) || !near_range(ram,src,count,-1)) return false;
    for (std::uint32_t n=0;n<count;++n) ram[dst-n]=ram[src-n];
    return true;
}
// 0174C7: DS = segment & 0x3F (the original shifts it left by ten), the
// source is ds:[r3++] (a wrapping offset carries into DS), the destination is
// a near pointer (16-bit, writes above RAM ignored).
bool copy_far_source_0174c7(std::span<Word> ram,Word dst,SegmentedWordAddress src,Word count) noexcept {
    care::runtime::NearMemory m(ram);
    if (!m.valid()) return false;
    std::uint32_t far=(static_cast<std::uint32_t>(src.segment&0x3Fu)<<16)|src.offset;
    for (Word n=count;n!=0;--n) {
        m.write(dst++,m.read_far(far));
        far=(far+1)&0x3FFFFFu;
    }
    return true;
}
bool copy_startup_0174fe(std::span<Word> ram) noexcept {
    // 1024 original RAM words from 0x0255 to 0x2C00.
    return copy_forward_0174ab(ram,0x2c00,0x0255,0x0400);
}
bool fill_words_01750b(std::span<Word> ram,Word dst,Word value,Word count) noexcept {
    if (!near_range(ram,dst,count)) return false;
    for (std::uint32_t n=0;n<count;++n) ram[dst+n]=value;
    return true;
}
void add_far_offset_017518(SegmentedWordAddress& dst,Word low) noexcept {
    const auto sum=static_cast<std::uint32_t>(dst.offset)+low;
    dst.offset=static_cast<Word>(sum);
    dst.segment=static_cast<Word>(dst.segment+(sum>>16));
}
void add_far_017526(SegmentedWordAddress& dst,Word high,Word low) noexcept {
    dst.segment=static_cast<Word>(dst.segment+high);
    add_far_offset_017518(dst,low);
}
bool fill_words_01a107(std::span<Word> ram,Word dst,Word value,Word count) noexcept {
    return fill_words_01750b(ram,dst,value,count);
}
bool fill_words_00b40c(std::span<Word> ram,Word dst,Word value,Word count) noexcept {
    return fill_words_01750b(ram,dst,value,count);
}
bool copy_far_to_near_025d29(std::span<Word> ram,SegmentedWordAddress src,Word dst,Word count) noexcept {
    return copy_far_source_0174c7(ram,dst,src,count);
}
bool copy_near_to_far_025d3b(std::span<Word> ram,Word src,SegmentedWordAddress dst,Word count) noexcept {
    const auto far=linear(dst);
    if (!range(ram,far,count,1) || !near_range(ram,src,count)) return false;
    for (std::uint32_t n=0;n<count;++n) ram[far+n]=ram[src+n];
    return true;
}
} // namespace care::platform
