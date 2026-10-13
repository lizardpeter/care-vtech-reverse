#include <care/runtime/RetailNativeRouter.hpp>

#include <algorithm>
#include <array>

namespace care::runtime::native {
namespace {
[[nodiscard]] bool route_callback(void* user, delegate::Invocation request) noexcept {
    return static_cast<Router*>(user)->invoke(request);
}
}

bool Router::invoke(delegate::Invocation request) noexcept {
    auto native = direct::functions();
    const auto target = request.target_word;
    auto found = std::lower_bound(native.begin(),native.end(),target,
        [](const direct::Entry& entry, std::uint32_t word) noexcept {
            return entry.original_word_address < word;
        });
    if(found!=native.end() && found->original_word_address==target) {
        if(request.args.size()>direct::Args{}.size())return false;
        direct::Args copied{};
        std::copy(request.args.begin(),request.args.end(),copied.begin());
        const auto result=found->implementation(memory,copied);
        if(result.ok)++native_invocations;
        return result.ok;
    }
    if(!external_handler)return false;
    if(!external_handler(external_context,request))return false;
    ++external_invocations;
    return true;
}

delegate::State Router::callback_state() noexcept {
    return delegate::State{this,&route_callback};
}

delegate::Result Router::run_delegate(
    std::uint32_t original_word,delegate::Args args
) noexcept {
    const auto entries=delegate::functions();
    auto found=std::lower_bound(entries.begin(),entries.end(),original_word,
        [](const delegate::Entry& entry,std::uint32_t target) noexcept {
            return entry.original_word_address<target;
        });
    if(found==entries.end()||found->original_word_address!=original_word)
        return {false,0,original_word};
    auto state=callback_state();
    return found->implementation(state,args);
}

} // namespace care::runtime::native
