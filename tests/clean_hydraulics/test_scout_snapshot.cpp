#include "clean_hydraulics/scout_snapshot.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);Ledger ledger;
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    const CellKey a{{0,20,0},{0,0,0},0},b{{1,20,0},{0,0,0},0};
    CHECK(dom.publish(1,{a},{{a.root,get(a.root)}},get,7)==ClaimState::Accepted);
    CHECK(dom.publish(2,{b},{{b.root,get(b.root)}},get,7)==ClaimState::Accepted);
    CHECK(ledger.input({9,1,LedgerOwner::Stock},1000000)==LedgerResult::Accepted);
    CHECK(ledger.input({9,2,LedgerOwner::Stock},1000000)==LedgerResult::Accepted);
    ScoutSnapshot snapshot(dom,ledger,7);
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=dom.token(1)->generation;r.material=9;
    r.start={8,328,8};r.outward={1,0,0};r.speed=4;r.params.max_steps=20;
    ScoutJob job(r);ScoutWork work=ScoutWork::Continue;
    for(int i=0;i<10000&&work==ScoutWork::Continue;++i)work=snapshot.advance(job,get,{},7);
    CHECK(work==ScoutWork::Complete&&job.sealed());
    CHECK(job.revalidate_destination(get,7,4096)==DependencyState::Ready);
    CHECK(snapshot.destination(job,7).id==2);
    const auto epoch=snapshot.sync(7);
    CHECK(ledger.output({9,2,LedgerOwner::Stock},1000001)==LedgerResult::Insufficient);
    CHECK(snapshot.sync(7)==epoch&&snapshot.destination(job,7).id==2);
    CHECK(ledger.output({9,2,LedgerOwner::Stock},1)==LedgerResult::Accepted);
    CHECK(snapshot.sync(7)>epoch&&snapshot.destination(job,7).id==0);
    CHECK(snapshot.advance(job,get,{},7)==ScoutWork::Complete&&job.state()==ScoutControllerState::Stale);
    CHECK(snapshot.observe_geometry(7,42));
    const auto bound=snapshot.sync(7);
    CHECK(bound>epoch&&snapshot.observe_geometry(7,42)&&snapshot.sync(7)==bound);
    CHECK(!snapshot.observe_geometry(7,0)&&snapshot.sync(7)==0);
    CHECK(!snapshot.observe_geometry(7,0)&&snapshot.destination(job,7).id==0);
    CHECK(snapshot.observe_geometry(7,42)&&snapshot.sync(7)>bound);
    const auto recovered=snapshot.sync(7);
    CHECK(snapshot.observe_geometry(7,43)&&snapshot.sync(7)>recovered);
    CHECK(!snapshot.observe_geometry(6,44));
    ScoutJob interrupted(r);
    int samples=0;
    auto gate=[&]()->std::uint64_t{return ++samples==1?43:0;};
    CHECK(snapshot.advance_observed(interrupted,get,{},7,gate)==ScoutWork::Complete);
    CHECK(interrupted.state()==ScoutControllerState::Stale&&snapshot.sync(7)==0);
    CHECK(snapshot.observe_geometry(7,43));
    auto ready=[]()->std::uint64_t{return 43;};
    CHECK(snapshot.advance_observed(interrupted,get,{},7,ready)==ScoutWork::Complete);
    CHECK(interrupted.state()==ScoutControllerState::Stale);
    const auto next=snapshot.sync(7);dom.suspend(2,7);
    CHECK(snapshot.sync(7)>next);
    CHECK(snapshot.sync(8)==0);
    std::cout<<"SCOUT_SNAPSHOT PASS"<<std::endl;
}
