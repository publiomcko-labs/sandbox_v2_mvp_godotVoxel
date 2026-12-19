#include "clean_hydraulics/scout_mouth_queue.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);Ledger ledger;ScoutScheduler queue(7);
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    const DependencyRoot root{0,0,0};const CellKey cell{root,{0,0,0},0};
    auto get=[&](const DependencyRoot&){return f;};
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Accepted);
    CHECK(ledger.input({5,1,LedgerOwner::Stock},500000)==LedgerResult::Accepted);
    ScoutMouthSource source(dom,1,*dom.token(1),{{-1,-1,-1},{1,1,1}});
    CHECK(source.advance(get,7,4096)==BoundaryState::Pending);
    CHECK(source.advance(get,7,4096)==BoundaryState::Complete);
    std::size_t i=0;
    while(i<source.size()&&!source.request(ledger,i,5,7,1,ScoutParameters{},get))++i;
    CHECK(i<source.size());
    auto submit=[&](ScoutMouthSource& s){return scout_submit_mouth(queue,s,ledger,i,5,7,1,ScoutParameters{},get);};
    CHECK(submit(source)==ScoutSubmit::Accepted);
    CHECK(submit(source)==ScoutSubmit::Duplicate);
    dom.suspend(1,7);CHECK(submit(source)==ScoutSubmit::Invalid);
    CHECK(dom.resume(1,get,7,1)==DependencyState::Ready);
    ScoutMouthSource next(dom,1,*dom.token(1),{{-1,-1,-1},{1,1,1}});
    CHECK(next.advance(get,7,4096)==BoundaryState::Pending);
    CHECK(next.advance(get,7,4096)==BoundaryState::Complete);
    CHECK(submit(next)==ScoutSubmit::Accepted&&queue.size()==1);
    auto active=queue.activate();CHECK(active&&active->generation==dom.token(1)->generation);
    CHECK(queue.retire_queued(1,active->generation+1)==0&&queue.active()==1);
    CHECK(queue.finish(*active));
    CHECK(ledger.audit(5).total==500000);
    std::cout<<"SCOUT_MOUTH_QUEUE PASS"<<std::endl;
}
