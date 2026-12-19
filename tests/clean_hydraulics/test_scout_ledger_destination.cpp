#include "clean_hydraulics/scout_ledger_destination.hpp"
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
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=dom.token(1)->generation;r.material=9;
    r.start={8,328,8};r.outward={1,0,0};r.speed=4;r.params.max_steps=20;
    ScoutJob job(r);ScoutWork work=ScoutWork::Continue;
    for(int i=0;i<10000&&work==ScoutWork::Continue;++i)
        work=scout_ledger_destination(job,get,dom,ledger,{},7,11);
    CHECK(work==ScoutWork::Complete&&job.sealed());
    CHECK(job.revalidate_destination(get,7,4096)==DependencyState::Ready);
    CHECK(job.destination(11).id==2);
    CHECK(ledger.audit(9).total==2000000);
    dom.suspend(1,7);
    CHECK(scout_ledger_destination(job,get,dom,ledger,{},7,11)==ScoutWork::Complete);
    CHECK(job.destination(11).id==0);
    std::cout<<"SCOUT_LEDGER_DESTINATION PASS"<<std::endl;
}
