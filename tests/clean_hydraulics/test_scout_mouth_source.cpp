#include "clean_hydraulics/scout_mouth_source.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);Ledger ledger;
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    const DependencyRoot root{0,0,0};const CellKey cell{root,{0,0,0},0};
    auto get=[&](const DependencyRoot&){return f;};
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Accepted);
    CHECK(ledger.input({5,1,LedgerOwner::Stock},500000)==LedgerResult::Accepted);
    const auto token=dom.token(1);CHECK(token);
    ScoutMouthIdentity ids;
    ScoutMouthSource source(dom,1,*token,{{-1,-1,-1},{1,1,1}},&ids);
    ScoutMouthSource repeat(dom,1,*token,{{-1,-1,-1},{1,1,1}},&ids);
    CHECK(source.advance(get,7,4096)==BoundaryState::Pending);
    CHECK(source.advance(get,7,4096)==BoundaryState::Complete);
    CHECK(source.size()==6);
    std::size_t count=0;
    for(std::size_t i=0;i<source.size();++i)if(source.request(ledger,i,5,7,1,ScoutParameters{},get))++count;
    CHECK(count>0);
    CHECK(repeat.advance(get,7,4096)==BoundaryState::Pending);
    CHECK(repeat.advance(get,7,4096)==BoundaryState::Complete);
    for(std::size_t i=source.size();i>0;--i){
        const auto a=source.request(ledger,i-1,5,7,1,ScoutParameters{},get);
        const auto b=repeat.request(ledger,i-1,5,7,1,ScoutParameters{},get);
        CHECK(bool(a)==bool(b));
        if(a)CHECK(a->mouth==b->mouth);
    }
    dom.suspend(1,7);CHECK(source.size()==0);
    CHECK(dom.resume(1,get,7,1)==DependencyState::Ready);
    CHECK(source.advance(get,7,4096)==BoundaryState::Stale);
    CHECK(!source.request(ledger,0,5,7,1,ScoutParameters{},get));
    std::cout<<"SCOUT_MOUTH_SOURCE PASS"<<std::endl;
}
