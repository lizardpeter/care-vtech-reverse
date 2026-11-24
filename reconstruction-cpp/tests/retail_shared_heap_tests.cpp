#include <care/runtime/RetailObjectHeap.hpp>
#include <stdexcept>
#include <vector>
using care::runtime::RetailObjectHeap;
using Word=RetailObjectHeap::Word;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
int main(){
    std::vector<Word> r(0x10000,0);
    r[0x1413]=0x8000;
    RetailObjectHeap h;
    CHECK(h.bind_existing(r)&&h.shared_memory());
    CHECK(r[0x1423]==0&&r[0x1424]==0);
    auto a=h.allocate(10),b=h.allocate(20);
    CHECK(a&&b&&a->payload==0x1425&&b->payload==0x1431);
    CHECK(r[0x1413]==0xE000&&r[0x1423]==1&&r[0x142F]==2);
    CHECK(!h.locked_words(a->handle,10));
    CHECK(h.lock(a->handle)==a->payload);
    auto words=h.locked_words(a->handle,10);
    CHECK(words&&words->data()==r.data()+a->payload);
    CHECK(!h.locked_words(a->handle,11));
    (*words)[0]=0x1234;CHECK(r[0x1425]==0x1234);
    CHECK(h.unlock(a->handle)==RetailObjectHeap::ReleaseResult::Released);
    CHECK(h.write_payload(b->handle,0,0xCAFE));
    CHECK(h.erase(a->handle)==RetailObjectHeap::ReleaseResult::Released);
    CHECK(r[0x1423]==b->handle&&r[0x1425]==0xCAFE);
    // A second native call attaches to exactly the same memory.
    RetailObjectHeap next;
    CHECK(next.bind_existing(r)&&next.lock(b->handle)==0x1425);
    CHECK(h.locked_payload(b->handle)==0x1425);
    CHECK(next.erase(b->handle)==RetailObjectHeap::ReleaseResult::Deferred);
    CHECK(h.unlock(b->handle)==RetailObjectHeap::ReleaseResult::Released);
    CHECK(r[0x1423]==0&&r[0x1424]==0&&r[0x1413]==0x8000);
    // A corrupt next pointer must not produce an out-of-bounds access.
    r[0x1424]=0xFFFF;
    CHECK(!h.valid_chain()&&!h.lock(1)&&h.free_word_count()==0);
    CHECK(!next.bind_existing(r));
    r[0x1424]=0;CHECK(next.bind_existing(r));
    CHECK(!next.bind_existing(std::span<Word>(r).first(0x100)));
    CHECK(next.shared_memory());
    // Reserved handle 0 is mandatory; malformed bitmap/link mismatch rejected.
    r[0x1413]=0;CHECK(!next.bind_existing(r));r[0x1413]=0x8000;
    auto c=next.allocate(10);CHECK(c);
    r[0x1413]=0x8000;CHECK(!next.valid_chain()&&!next.lock(c->handle));
    r[0x1413]=0xC000;CHECK(next.valid_chain());
    auto d=next.allocate(10);CHECK(d);
    r[d->header]=c->handle;CHECK(!next.valid_chain());
    r[d->header]=d->handle;CHECK(next.valid_chain());
    // Owned heap remains independent of shared memory.
    RetailObjectHeap owned;
    CHECK(!owned.shared_memory()&&owned.allocate(10)->handle==1);
    CHECK(r[0x1423]==c->handle&&r[d->header]==d->handle);
}
