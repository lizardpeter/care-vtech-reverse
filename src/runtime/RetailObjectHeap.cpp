#include <care/runtime/RetailObjectHeap.hpp>
#include <algorithm>

namespace care::runtime {
bool RetailObjectHeap::bind_existing(std::span<Word> logical_ram) noexcept {
    if(logical_ram.size()<HeapEnd)return false;
    const auto old=external_;
    external_=logical_ram.subspan(BitmapBegin,HeapEnd-BitmapBegin);
    if(!valid_chain()||!(at(BitmapBegin)&0x8000)){
        external_=old;return false;
    }
    return true;
}
std::optional<std::span<RetailObjectHeap::Word>>
RetailObjectHeap::locked_words(Word handle,Word words) noexcept {
    const Word header=find_header(handle);
    if(!header||!(at(header)&LockedFlag)||words>available(header))return std::nullopt;
    return storage().subspan(header+2-BitmapBegin,words);
}
void RetailObjectHeap::reset() noexcept {
    std::ranges::fill(storage(),Word{0});
    at(BitmapBegin)=0x8000; // 0x23D42 reserves ID zero
    at(HeapBegin)=0;
    at(static_cast<Word>(HeapBegin+1))=0;
}
RetailObjectHeap::Word RetailObjectHeap::reserve_handle() noexcept {
    // 0x23D5C/0x2BAE4: search the 256-bit handle bitmap, MSB first.
    if(!(at(BitmapBegin)&0x8000))return 0;
    for (Word row=0; row<BitmapWords; ++row) for (Word bit=0; bit<16; ++bit) {
        const Word mask=shift_right_02bae4(0x8000,bit);
        Word& bitmap=at(static_cast<Word>(BitmapBegin+row));
        if (!(bitmap&mask)) {
            bitmap=static_cast<Word>(bitmap|mask);
            return static_cast<Word>(row*16+bit);
        }
    }
    return 0;
}
bool RetailObjectHeap::release_handle(Word handle) noexcept {
    if (handle==0 || handle>=256) return false;
    const Word row=static_cast<Word>(handle>>4);
    const Word mask=shift_right_02bae4(0x8000,static_cast<Word>(handle&15));
    at(static_cast<Word>(BitmapBegin+row))=static_cast<Word>(
        at(static_cast<Word>(BitmapBegin+row)) & ~mask);
    return true;
}
RetailObjectHeap::Word RetailObjectHeap::available(Word header) const noexcept {
    if (header<HeapBegin || header>=HeapEnd-1) return 0;
    const Word next=at(static_cast<Word>(header+1));
    const Word limit=next==0 ? HeapEnd : next;
    return limit>header+2 ? static_cast<Word>(limit-header-2) : 0;
}
std::optional<RetailObjectHeap::Allocation>
RetailObjectHeap::allocate(Word words) noexcept {
    // Retail 0x23DC4; guard an impossible one-word residual header.
    if (words==0 || !valid_chain()) return std::nullopt;
    Word header=HeapBegin;
    while (header!=0) {
        const Word next=at(static_cast<Word>(header+1));
        if (at(header)==0 && available(header)>=words) {
            const Word id=reserve_handle();
            if (id==0) return std::nullopt;
            const Word spare=static_cast<Word>(available(header)-words);
            if (spare>=2) {
                const Word new_free=static_cast<Word>(header+words+2);
                at(new_free)=0;
                at(static_cast<Word>(new_free+1))=next;
                at(static_cast<Word>(header+1))=new_free;
            }
            at(header)=id;
            return Allocation{id,header,static_cast<Word>(header+2),words};
        }
        header=next;
    }
    return std::nullopt;
}
RetailObjectHeap::Word RetailObjectHeap::find_header(Word handle) const noexcept {
    if (handle==0 || handle>=256 || !valid_chain()) return 0;
    Word header=HeapBegin;
    std::size_t hops=0;
    while (header!=0 && hops++<ram_.size()) {
        if ((at(header)&HandleMask)==handle) return header;
        header=at(static_cast<Word>(header+1));
    }
    return 0;
}
std::optional<RetailObjectHeap::Word>
RetailObjectHeap::lock(Word handle) noexcept {
    const Word header=find_header(handle);
    if (!header) return std::nullopt;
    at(header)=static_cast<Word>(at(header)|LockedFlag);
    return static_cast<Word>(header+2);
}
std::optional<RetailObjectHeap::Word>
RetailObjectHeap::locked_payload(Word handle) const noexcept {
    const Word header=find_header(handle);
    if (!header || !(at(header)&LockedFlag)) return std::nullopt;
    return static_cast<Word>(header+2);
}
void RetailObjectHeap::reclaim(Word header,Word handle) noexcept {
    at(header)=0;
    [[maybe_unused]] const bool released=release_handle(handle);
    [[maybe_unused]] const bool merged=compact_free();
}
RetailObjectHeap::ReleaseResult RetailObjectHeap::unlock(Word handle) noexcept {
    const Word header=find_header(handle);
    if (!header) return ReleaseResult::Missing;
    const Word flags=at(header);
    at(header)=static_cast<Word>(flags&~LockedFlag);
    if (!(flags&PendingReleaseFlag)) return ReleaseResult::Released;
    reclaim(header,handle);
    return ReleaseResult::Released;
}
RetailObjectHeap::ReleaseResult RetailObjectHeap::erase(Word handle) noexcept {
    if (handle==0) return ReleaseResult::Missing;
    const Word header=find_header(handle);
    if (!header) return ReleaseResult::Missing;
    if (at(header)&LockedFlag) {
        at(header)=static_cast<Word>(at(header)|PendingReleaseFlag);
        return ReleaseResult::Deferred;
    }
    reclaim(header,handle);
    return ReleaseResult::Released;
}
bool RetailObjectHeap::locked_between(Word first,Word last) const noexcept {
    if (first==last) return false;
    Word current=first;
    for (std::size_t hops=0;current!=last && hops<ram_.size();++hops) {
        if (current<HeapBegin || current>=HeapEnd-1) return false;
        if (at(current)&LockedFlag) return true;
        current=at(static_cast<Word>(current+1));
        if (current==0) return false;
    }
    return false;
}
std::pair<RetailObjectHeap::Word,RetailObjectHeap::Word>
RetailObjectHeap::next_two_free(Word from) const noexcept {
    Word first=0;
    for (std::size_t hops=0;from!=0 && hops<ram_.size();++hops) {
        if (from<HeapBegin || from>=HeapEnd-1) break;
        if (at(from)==0) {
            if (first!=0) return {first,from};
            first=from;
        }
        from=at(static_cast<Word>(from+1));
    }
    return {first,0};
}
bool RetailObjectHeap::compact_free() noexcept {
    // 0x23EF3: merge adjacent free nodes. For nonadjacent nodes,
    // shift intervening unlocked records downward, repairing next pointers.
    // Never move a record whose address is pinned by the locked flag.
    if (!valid_chain()) return false;
    Word scan=HeapBegin;
    bool changed=false;
    for (std::size_t passes=0;scan!=0 && passes<ram_.size();++passes) {
        const auto [first,second]=next_two_free(scan);
        if (!first || !second) break;
        if (locked_between(first,second)) {scan=second;continue;}
        const Word next=at(static_cast<Word>(first+1));
        const Word after_second=at(static_cast<Word>(second+1));
        if (next==second) {
            at(static_cast<Word>(first+1))=after_second;
            changed=true;scan=first;continue;
        }
        if (next<=first+1 || next>second) break;
        const Word delta=static_cast<Word>(next-first);
        Word cursor=next;
        bool good=true;
        for (std::size_t hops=0;cursor!=second && hops<ram_.size();++hops) {
            if (cursor<next || cursor>second-2) {good=false;break;}
            const Word successor=at(static_cast<Word>(cursor+1));
            if (successor<=cursor || successor>second) {good=false;break;}
            cursor=successor;
        }
        if (!good || cursor!=second || delta>second-first-2) break;
        for (cursor=next;cursor!=second;) {
            const Word old_next=at(static_cast<Word>(cursor+1));
            at(static_cast<Word>(cursor+1))=static_cast<Word>(old_next-delta);
            cursor=old_next;
        }
        for (Word src=next;src<second;++src) {
            at(static_cast<Word>(src-delta))=at(src);
        }
        const Word new_free=static_cast<Word>(second-delta);
        at(new_free)=0;
        at(static_cast<Word>(new_free+1))=after_second;
        changed=true;scan=new_free;
    }
    return changed;
}
RetailObjectHeap::Word RetailObjectHeap::free_word_count() const noexcept {
    if(!valid_chain())return 0;
    std::uint32_t total=0; Word current=HeapBegin;
    for (std::size_t hops=0;current!=0 && hops<ram_.size();++hops) {
        if (at(current)==0) total+=available(current);
        current=at(static_cast<Word>(current+1));
    }
    return static_cast<Word>(total);
}
RetailObjectHeap::Word RetailObjectHeap::free_block_count() const noexcept {
    if(!valid_chain())return 0;
    Word count=0,current=HeapBegin;
    for (std::size_t hops=0;current!=0 && hops<ram_.size();++hops) {
        if (at(current)==0) ++count;
        current=at(static_cast<Word>(current+1));
    }
    return count;
}
RetailObjectHeap::Word RetailObjectHeap::largest_free_block() const noexcept {
    if(!valid_chain())return 0;
    Word largest=0,current=HeapBegin;
    for (std::size_t hops=0;current!=0 && hops<ram_.size();++hops) {
        if (at(current)==0) largest=std::max(largest,available(current));
        current=at(static_cast<Word>(current+1));
    }
    return largest;
}
std::optional<RetailObjectHeap::Word>
RetailObjectHeap::read_word(Word address) const noexcept {
    if (address<BitmapBegin || address>=HeapEnd) return std::nullopt;
    return at(address);
}
bool RetailObjectHeap::write_payload(Word handle,Word offset,Word value) noexcept {
    const Word header=find_header(handle);
    if (!header || offset>=available(header)) return false;
    at(static_cast<Word>(header+2+offset))=value;
    return true;
}
bool RetailObjectHeap::valid_chain() const noexcept {
    Word current=HeapBegin;std::size_t hops=0;
    std::array<bool,256> seen{};
    while (current!=0 && ++hops<=ram_.size()) {
        if (current<HeapBegin || current>=HeapEnd-1) return false;
        const Word flags=at(current),id=static_cast<Word>(flags&HandleMask);
        if(flags!=0){
            if(id==0||id>=256||seen[id])return false;
            if(!(at(static_cast<Word>(BitmapBegin+(id>>4)))&shift_right_02bae4(0x8000,id&15)))return false;
            seen[id]=true;
        }
        const Word next=at(static_cast<Word>(current+1));
        if (next!=0 && (next<=current+1 || next>=HeapEnd-1)) return false;
        current=next;
    }
    return current==0;
}
} // namespace care::runtime
