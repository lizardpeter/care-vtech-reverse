#include <care/runtime/RetailObjectServices.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
#define CHECK(x) do{if(!(x))throw std::runtime_error("retail object services: " #x);}while(false)
struct Spy {
    std::vector<std::uint32_t> targets;
    bool accept{true};
    static bool execute(void* p,std::uint32_t target,std::uint16_t handle,
            RetailObjectHeap& heap,std::span<const std::uint16_t> args)noexcept {
        auto& self=*static_cast<Spy*>(p);
        self.targets.push_back(target);
        if (!heap.locked_payload(handle))return false;
        if(target==0x28A00 && args.size()==2)
            return heap.write_payload(handle,0,args[0]) &&
                   heap.write_payload(handle,1,args[1]) && self.accept;
        if(target==0x28A20 && args.size()==1)
            return heap.write_payload(handle,2,args[0]) && self.accept;
        return self.accept;
    }
};
int main(){
    using C=RetailObjectServices::ResultCode;
    ClassDescriptor klass{};
    klass.descriptor_word=0xBAAA;
    klass.instance_words=12;
    klass.handler_count=2;
    klass.constructor_target_word=0x28A00;
    klass.destructor_target_word=0x28A10;
    klass.handlers={{0x2010,0,0x28A20,false},{0,0,{},true}};
    Spy spy;
    RetailObjectServices s({&spy,&Spy::execute});
    const std::array<std::uint16_t,2> args{0x42,0x99};
    const auto made=s.create(klass,args);
    CHECK(made.ok() && made.handle>0 && s.size()==1);
    CHECK(spy.targets.back()==0x28A00);
    const auto* info=s.find(made.handle);
    CHECK(info && info->descriptor_word==0xBAAA);
    CHECK(s.find_by_creation_key(info->creation_key)==info);
    CHECK(s.registry_valid() && s.registry().size()==1);
    CHECK(s.registry().lookup(info->creation_key)->handle==made.handle);
    CHECK(!s.heap().locked_payload(made.handle));
    CHECK(s.heap().lock(made.handle));
    auto ptr=s.heap().locked_payload(made.handle);
    CHECK(ptr && s.heap().read_word(*ptr)==0x42);
    CHECK(s.heap().read_word(static_cast<std::uint16_t>(*ptr+1))==0x99);
    CHECK(s.heap().unlock(made.handle)==RetailObjectHeap::ReleaseResult::Released);
    const std::array<std::uint16_t,1> payload{0x7f};
    CHECK(s.dispatch(made.handle,0x2010,payload).ok());
    CHECK(spy.targets.back()==0x28A20);
    CHECK(s.dispatch(made.handle,0x9999).code==C::MissingHandler);
    spy.accept=false;
    CHECK(s.dispatch(made.handle,0x2010).code==C::CallbackFailed);
    CHECK(s.release(made.handle).code==C::CallbackFailed && s.size()==1);
    spy.accept=true;
    CHECK(s.release(made.handle).ok() && s.size()==0);
    CHECK(spy.targets.back()==0x28A10);
    CHECK(s.release(made.handle).code==C::UnknownObject);
    spy.accept=false;
    CHECK(s.create(klass,args).code==C::CallbackFailed);
    spy.accept=true;
    const auto reused=s.create(klass,args);
    CHECK(reused.ok() && reused.handle==made.handle);
    CHECK(s.release(reused.handle).ok());
    auto invalid=klass;
    invalid.instance_words=0;
    CHECK(s.create(invalid,args).code==C::InvalidDescriptor);
    invalid=klass;
    invalid.handlers.pop_back();
    CHECK(s.create(invalid,args).code==C::InvalidDescriptor);
    RetailObjectServices absent;
    CHECK(absent.create(klass,args).code==C::MissingCallback);
    std::vector<std::uint16_t> handles;
    for(unsigned i=0;i<60;++i){
        auto r=s.create(klass,args);CHECK(r.ok());handles.push_back(r.handle);
    }
    for(std::size_t i=0;i<handles.size();i+=2)CHECK(s.release(handles[i]).ok());
    for(unsigned i=0;i<20;++i)CHECK(s.create(klass,args).ok());
    CHECK(s.release_all().ok() && s.size()==0);
    CHECK(s.heap().valid_chain());
    CHECK(s.release_all().ok());
    // End-to-end seven-word event frames through registry/descriptor/heap.
    const auto one=s.create(klass,args);
    const auto two=s.create(klass,args);
    CHECK(one.ok() && two.ok());
    const auto key1=s.find(one.handle)->creation_key;
    const auto key2=s.find(two.handle)->creation_key;
    const auto broadcast=retail_event_frame(0x2010,{}, {0x31});
    auto batch=s.dispatch_frame(broadcast);
    CHECK(batch.ok() && batch.handlers_called==2);
    batch=s.dispatch_frame(retail_event_frame(0x2010,{
        static_cast<std::uint16_t>(key2 & 0xffff),
        static_cast<std::uint16_t>(key2 >> 16)},{0x41}));
    CHECK(batch.ok() && batch.handlers_called==1);
    batch=s.dispatch_frame(retail_event_frame(0x2011));
    CHECK(batch.ok() && batch.handlers_called==0);
    spy.accept=false;
    batch=s.dispatch_frame(broadcast);
    CHECK(!batch.ok() && batch.handlers_called==0 && batch.failed_handle==one.handle);
    spy.accept=true;
    CHECK(s.release_by_creation_key(key1).ok());
    CHECK(s.release_by_creation_key(key2).ok());
    CHECK(s.registry_valid());

    // The original registry is 100 records of five 16-bit words.
    klass.instance_words=5;
    std::vector<std::uint32_t> keys;
    for (unsigned i=0;i<RetailObjectRegistry::MaxRecords;++i) {
        auto item=s.create(klass,args);
        CHECK(item.ok());
        const auto* obj=s.find(item.handle);
        CHECK(obj);
        keys.push_back(obj->creation_key);
        CHECK(s.registry_valid());
    }
    CHECK(s.create(klass,args).code==C::RegistryFull);
    for(std::size_t i=0;i<keys.size();i+=3) {
        CHECK(s.release_by_creation_key(keys[i]).ok());
        CHECK(!s.find_by_creation_key(keys[i]));
        CHECK(s.registry_valid());
    }
    CHECK(s.create(klass,args).ok());
    CHECK(s.registry_valid());
    CHECK(s.release_by_creation_key(0xffffffff).code==C::UnknownObject);
    CHECK(s.release_all().ok() && s.registry_valid() && s.size()==0);
}
