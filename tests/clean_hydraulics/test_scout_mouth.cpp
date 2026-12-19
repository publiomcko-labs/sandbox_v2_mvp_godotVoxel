#include "clean_hydraulics/scout_mouth.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);Ledger ledger;
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    const DependencyRoot root{0,0,0};
    const CellKey cell{root,{0,0,0},0};
    auto get=[&](const DependencyRoot&){return f;};
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Accepted);
    BoundaryScan boundary({cell},{{-1,-1,-1},{1,1,1}},7);
    CHECK(boundary.advance(get,7,4096)==BoundaryState::Complete);
    MouthScan scan(boundary);
    CHECK(scan.advance(7,4096)==BoundaryState::Complete);
    const auto* mouths=scan.result();CHECK(mouths&&mouths->size()==6);
    std::size_t index=0;
    while(index<mouths->size()&&((*mouths)[index].axis!=0||(*mouths)[index].direction!=1))++index;
    CHECK(index<mouths->size());
    auto launch=[&](){return scout_mouth_request(dom,ledger,scan,index,1,5,7,1.0,ScoutParameters{},get);};
    CHECK(!launch());
    CHECK(ledger.input({5,1,LedgerOwner::Stock},500000)==LedgerResult::Accepted);
    const auto r=launch();CHECK(r&&r->valid()&&r->start[0]==16&&r->outward[0]==1);
    f.available=false;CHECK(!launch());f.available=true;
    dom.suspend(1,7);CHECK(!launch());
    std::cout<<"SCOUT_MOUTH PASS"<<std::endl;
}
