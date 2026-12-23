#include <care/runtime/RetailObjectRegistry.hpp>
#include <algorithm>
namespace care::runtime {
namespace {
[[nodiscard]] bool less_key(const RetailObjectRegistry::Record& r,
                            std::uint32_t key) noexcept {return r.key()<key;}
}
void RetailObjectRegistry::clear() noexcept {
    records_.fill({});size_=0;cursor_.reset();
}
RetailObjectRegistry::Word RetailObjectRegistry::find_index(std::uint32_t key) const noexcept {
    // Original 0x2103D compares high 16 bits and then low 16 bits.
    auto first=records_.begin();
    auto last=first+static_cast<std::ptrdiff_t>(size_);
    auto found=std::lower_bound(first,last,key,less_key);
    return found!=last&&found->key()==key?static_cast<Word>(found-first):InvalidIndex;
}
const RetailObjectRegistry::Record* RetailObjectRegistry::lookup(
    std::uint32_t key) const noexcept {
    auto index=find_index(key);
    return index==InvalidIndex?nullptr:at(index);
}
const RetailObjectRegistry::Record* RetailObjectRegistry::lookup_handle(
    Word handle) const noexcept {
    if(handle==0)return nullptr;
    auto last=records_.begin()+static_cast<std::ptrdiff_t>(size_);
    auto where=std::find_if(records_.begin(),last,[handle](const Record& r) noexcept {
        return r.handle==handle;
    });
    return where==last?nullptr:&*where;
}
bool RetailObjectRegistry::insert(Record record) noexcept {
    if(size_==MaxRecords||record.handle==0||
       find_index(record.key())!=InvalidIndex||lookup_handle(record.handle))return false;
    auto start=records_.begin();
    auto where=std::lower_bound(start,start+static_cast<std::ptrdiff_t>(size_),
                                record.key(),less_key);
    auto position=static_cast<std::size_t>(where-start);
    std::move_backward(where,start+static_cast<std::ptrdiff_t>(size_),
                       start+static_cast<std::ptrdiff_t>(size_+1));
    records_[position]=record;++size_;
    if(cursor_&&*cursor_>=position)++*cursor_;
    return true;
}
bool RetailObjectRegistry::erase_index(std::size_t index) noexcept {
    if(index>=size_)return false;
    std::move(records_.begin()+static_cast<std::ptrdiff_t>(index+1),
              records_.begin()+static_cast<std::ptrdiff_t>(size_),
              records_.begin()+static_cast<std::ptrdiff_t>(index));
    records_[--size_]={};
    if(cursor_) {
        if(size_==0)cursor_.reset();
        else if(*cursor_>index)--*cursor_;
        else if(*cursor_==index)cursor_=std::min(index,size_-1);
    }
    return true;
}
bool RetailObjectRegistry::remove_key(std::uint32_t key) noexcept {
    auto index=find_index(key);
    return index!=InvalidIndex&&erase_index(index);
}
bool RetailObjectRegistry::remove_handle(Word handle) noexcept {
    auto rec=lookup_handle(handle);
    return rec&&remove_key(rec->key());
}
bool RetailObjectRegistry::select_index(std::size_t index) noexcept {
    if(index>=size_)return false;cursor_=index;return true;
}
const RetailObjectRegistry::Record* RetailObjectRegistry::selected() const noexcept {
    return cursor_?at(*cursor_):nullptr;
}
std::optional<RetailObjectRegistry::Word>
RetailObjectRegistry::selected_handle() const noexcept {
    if(auto r=selected())return r->handle;return std::nullopt;
}
std::optional<std::uint32_t>
RetailObjectRegistry::selected_key() const noexcept {
    if(auto r=selected())return r->key();return std::nullopt;
}
bool RetailObjectRegistry::valid() const noexcept {
    if(size_>MaxRecords||(cursor_&&*cursor_>=size_))return false;
    for(std::size_t i=0;i<size_;++i) {
        if(records_[i].handle==0||(i&&records_[i-1].key()>=records_[i].key()))
            return false;
        for(std::size_t j=0;j<i;++j)
            if(records_[i].handle==records_[j].handle)return false;
    }
    return true;
}
bool retail_020F58_insert(RetailObjectRegistry& r,RetailObjectRegistry::Record record) noexcept {
    return r.insert(record);
}
RetailObjectRegistry::Word retail_02103D_find(const RetailObjectRegistry& r,std::uint32_t key) noexcept {
    return r.find_index(key);
}
bool retail_02109D_remove(RetailObjectRegistry& r,std::uint32_t key) noexcept {
    return r.remove_key(key);
}
std::optional<std::uint16_t> retail_0212AC_selected_handle(const RetailObjectRegistry& r) noexcept {
    return r.selected_handle();
}
std::optional<std::uint32_t> retail_0212BB_selected_key(const RetailObjectRegistry& r) noexcept {
    return r.selected_key();
}
} // namespace care::runtime
