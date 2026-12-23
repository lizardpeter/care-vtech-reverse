#include <care/runtime/RetailBootProbe.hpp>
#include <array>
#include <stdexcept>
#include <vector>
using namespace care::runtime;
using Word=delegate::Word;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
struct Recorder {
    std::array<std::uint32_t,16> seen{};
    std::size_t count{};
    std::uint32_t fail{};
    std::uint32_t delegated_failure{};
    bool root_arguments{};
    bool invoke(delegate::Invocation call) noexcept {
        seen[count++]=call.target_word;
        if(call.target_word==0x0212CC)
            root_arguments=call.args.size()==3&&call.args[0]==0xBB62&&
                           call.args[1]==0&&call.args[2]==0;
        return call.target_word!=fail;
    }
    delegate::Result run_delegate(std::uint32_t address,delegate::Args) noexcept {
        seen[count++]=address;
        return {!delegated_failure,delegated_failure?0u:2u,delegated_failure};
    }
};
int main(){
    std::vector<Word> ram(0x10000,0xFFFF);
    constexpr std::array<std::uint32_t,11> expected{
        0x02B878,0x0258C6,0x025C9F,0x0287DE,0x025B92,0x025CB9,
        0x017566,0x01C442,0x01D785,0x02405D,0x0212CC};
    Recorder r{};
    auto result=boot::probe_02B9A5(r,ram);
    CHECK(result.reached_event_loop&&result.blocked_target==0x0240CA);
    CHECK(result.completed_calls==expected.size()&&r.count==expected.size());
    CHECK(r.root_arguments);
    for(std::size_t i=0;i<expected.size();++i)CHECK(r.seen[i]==expected[i]);
    CHECK(ram[0x2862]==1&&ram[0x3D22]==0&&ram[0x2204]==0);
    ram[0x3D0C]=0;
    for(std::size_t i=0;i<expected.size();++i){
        r={};
        if(i==3)r.delegated_failure=0x0287E3;
        else r.fail=expected[i];
        result=boot::probe_02B9A5(r,ram);
        CHECK(!result.reached_event_loop&&result.completed_calls==i);
        CHECK(r.count==i+1);
        CHECK(result.blocked_target==(i==3?0x0287E3:expected[i]));
        CHECK(result.blocked_parent==(i==3?0x0287DE:0x02B9A5));
    }
    r={};result=boot::probe_02B9A5(r,std::span<Word>(ram).first(32));
    CHECK(result.completed_calls==0&&r.count==0&&result.blocked_target==0x02B9A5);
}
