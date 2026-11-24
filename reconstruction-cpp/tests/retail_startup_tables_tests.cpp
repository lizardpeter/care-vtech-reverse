#include <care/runtime/RetailStartupTables.hpp>
#include <algorithm>
#include <stdexcept>
#include <vector>
using namespace care::runtime::startup;
#define CHECK(e) do {if(!(e))throw std::runtime_error(#e);}while(false)
int main(){
    std::vector<Word> r(BankEnd,0);
    const auto pair=PairTable,block=BlockTable;
    r[pair]=0x2810;r[pair+1]=0xAABB;
    r[pair+2]=0x2811;r[pair+3]=0xCCDD;
    r[pair+4]=0;
    r[block]=0x2C00;r[block+1]=3;r[block+2]=2;
    r[block+3]=0x1234;r[block+4]=0x5678;
    r[block+5]=0x2C05;r[block+6]=2;r[block+7]=1;
    r[block+8]=0xFFFF;r[block+9]=0;
    auto a=apply_startup_pairs_0287E3(r);
    CHECK(a.ok&&a.records==2&&a.writes==2&&a.end_word==pair+5);
    CHECK(r[0x2810]==0xAABB&&r[0x2811]==0xCCDD&&r[0x3D2F]==2);
    auto b=apply_startup_blocks_0287F0(r);
    CHECK(b.ok&&b.records==2&&b.writes==8&&b.end_word==block+10);
    for(unsigned i=0;i<5;++i)CHECK(r[0x2C00+i]==(i%2?0x5678:0x1234));
    CHECK(r[0x2C05]==0xFFFF&&r[0x2C06]==0xFFFF);
    // Malformed second record: preflight rejects even the first write.
    r[0x2810]=0x1111;r[0x3D2F]=7;r[pair+2]=0x8000;
    CHECK(!apply_startup_pairs_0287E3(r).ok);
    CHECK(r[0x2810]==0x1111&&r[0x3D2F]==7);
    r[pair+2]=0x3D2F;r[pair+3]=3;
    CHECK(!apply_startup_pairs_0287E3(r).ok);
    CHECK(r[0x2810]==0x1111&&r[0x3D2F]==7);
    r[0x2C00]=0xAAAA;r[block+6]=0;
    CHECK(!apply_startup_blocks_0287F0(r).ok);
    CHECK(r[0x2C00]==0xAAAA&&r[0x3D2F]==7);
    r[block+6]=2;r[block+5]=0x7FFF;
    CHECK(!apply_startup_blocks_0287F0(r).ok);
    r[block+5]=0x3D2E;r[block+8]=3;
    CHECK(!apply_startup_blocks_0287F0(r).ok);
    r[block+5]=0x2C05;r[block+8]=0xFFFF;
    CHECK(!apply_startup_blocks_0287F0(std::span<Word>(r).first(block+9)).ok);
    CHECK(r[0x2C00]==0xAAAA&&r[0x3D2F]==7);
    // Missing pair sentinel must not read into the block table.
    for(auto p=pair;p+1<block;p+=2){r[p]=0x123;r[p+1]=9;}
    r[block-1]=0x123;
    CHECK(!apply_startup_pairs_0287E3(r).ok&&r[0x123]==0);
    // Zero terminators are legal and do not perform fabricated writes.
    r[pair]=0;r[block]=0;
    CHECK(apply_startup_pairs_0287E3(r).writes==0);
    CHECK(apply_startup_blocks_0287F0(r).writes==0);
    CHECK(!apply_startup_pairs_0287E3(std::span<Word>(r).first(32)).ok);
}
