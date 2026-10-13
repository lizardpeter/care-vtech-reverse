#include <care/runtime/RetailActivityHandlers.hpp>
#include <array>
namespace care::runtime::activity {
namespace {
struct Calls{
 State& s;Result r{true,0,0};
 [[nodiscard]] bool call(std::uint32_t target,std::span<const Word> args={},Word* out=nullptr) noexcept{
   if(!s.external.invoke || !s.external.invoke(s.external.user,target,args,out)){
     r.completed=false;r.unresolved_target=target;return false;
   }
   ++r.completed_calls;return true;
 }
 template<std::size_t N> [[nodiscard]] bool call(std::uint32_t target,const std::array<Word,N>& a,Word* out=nullptr)noexcept{
   return call(target,std::span<const Word>(a),out);
 }
};
[[nodiscard]] Result invalid()noexcept{return {false,0,0};}
[[nodiscard]] bool size(const State& s,std::size_t n)noexcept{return s.object.size()>=n;}
}
Result fn_0217D5(State& s,Arguments a)noexcept{
 Calls c{s};const auto input=a[1];
 if(input!=0x10 && input!=8 && input!=0x20 && input!=0x40)(void)c.call(0x02B930);
 return c.r;
}
Result fn_0217F2(State& s,Arguments a)noexcept{
 Calls c{s};const auto input=a[1];
 if(input!=0x10 && input!=4 && input!=8 && input!=0x20 && input!=0x40)(void)c.call(0x02BB0B);
 return c.r;
}
Result fn_021886(State& s,Arguments)noexcept{
 if(!size(s,3))return invalid();Calls c{s};
 if(s.object[1]!=0xFFFF && !c.call(0x026E30,std::array<Word,1>{s.object[1]}))return c.r;
 if(s.object[2]!=0xFFFF)(void)c.call(0x026E30,std::array<Word,1>{s.object[2]});
 return c.r;
}
Result fn_021BF0(State& s,Arguments)noexcept{
 if(!size(s,3))return invalid();Calls c{s};
 if(s.object[2]==0xFFFF){
   Word result=0;if(!c.call(0x026D55,{},&result))return c.r;s.object[2]=result;
 }
 return c.r;
}
Result fn_021C11(State& s,Arguments)noexcept{
 if(!size(s,5))return invalid();s.object[4]=1;Calls c{s};
 if(s.object[2]==0xFFFF){s.object[3]=0;return c.r;}
 Word duration=0;if(!c.call(0x026DF6,{},&duration))return c.r;
 s.object[3]=duration==99?static_cast<Word>(200):duration;
 if(!c.call(0x026E30,std::array<Word,1>{s.object[2]}))return c.r;
 s.object[2]=0xFFFF;return c.r;
}
Result fn_021C56(State& s,Arguments)noexcept{
 if(!size(s,5))return invalid();s.object[4]=0;Calls c{s};
 if(s.object[3]){
   Word result=0;if(!c.call(0x026D55,{},&result))return c.r;s.object[2]=result;
 }
 return c.r;
}
Result fn_021DDF(State& s,Arguments)noexcept{
 if(!size(s,3))return invalid();Calls c{s};
 (void)c.call(0x00F23F,std::array<Word,3>{s.object[2],1,0});return c.r;
}
Result fn_021DEF(State& s,Arguments)noexcept{
 if(!size(s,3))return invalid();Calls c{s};
 if(s.object[2]!=0xFFFF){
   if(!c.call(0x00F1EE,std::array<Word,1>{s.object[2]}))return c.r;
   s.object[2]=0xFFFF;
 }
 return c.r;
}
Result fn_021E06(State& s,Arguments a)noexcept{
 if(!size(s,2))return invalid();Calls c{s};
 if(a[2]==s.object[1] && a[1]==s.object[0] && !c.call(0x00CEA0))return c.r;
 (void)c.call(0x021338);return c.r;
}
Result fn_021EBC(State& s,Arguments a)noexcept{
 if(!size(s,12))return invalid();Calls c{s};
 if(s.object[3]!=0 && s.object[11]>1){
   Word check=0;
   if(!c.call(0x00F330,std::array<Word,1>{s.object[2]},&check))return c.r;
   if(check==0 && !c.call(0x021E27,std::array<Word,1>{a[0]}))return c.r;
 }
 s.object[11]=0;return c.r;
}
Result fn_021EE8(State& s,Arguments a)noexcept{
 if(!size(s,12))return invalid();Calls c{s};
 if(s.object[3]){
   if(s.object[11]==0){
     Word check=0;
     if(!c.call(0x00F330,std::array<Word,1>{s.object[2]},&check))return c.r;
     if(check==0)(void)c.call(0x021E27,std::array<Word,1>{a[0]});
   }else{s.object[11]=static_cast<Word>(s.object[11]+1);}
 }
 return c.r;
}
std::span<const Entry> functions()noexcept{
 static constexpr std::array<Entry,FunctionCount> entries{{
   {0x0217D5,&fn_0217D5},{0x0217F2,&fn_0217F2},
   {0x021886,&fn_021886},{0x021BF0,&fn_021BF0},
   {0x021C11,&fn_021C11},{0x021C56,&fn_021C56},
   {0x021DDF,&fn_021DDF},{0x021DEF,&fn_021DEF},
   {0x021E06,&fn_021E06},{0x021EBC,&fn_021EBC},
   {0x021EE8,&fn_021EE8},
 }};
 return entries;
}
} // namespace care::runtime::activity
