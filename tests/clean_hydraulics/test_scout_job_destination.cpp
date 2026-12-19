#include "clean_hydraulics/scout_job.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    ScoutRequest r;r.source=1;r.mouth=1;r.revision=7;r.generation=1;
    r.start={8,328,8};r.outward={1,0,0};r.speed=4;r.params.max_steps=20;
    DomainPublication dom(7);
    auto get=[](const DependencyRoot&){FieldCell f;f.available=true;f.revision=7;f.corners.fill(1);return f;};
    CellKey k{{1,20,0},{0,0,0},0};
    std::map<DependencyRoot,FieldCell> reads{{k.root,get(k.root)}};
    CHECK(dom.publish(2,{k},reads,get,7)==ClaimState::Accepted);
    auto level=[](std::uint64_t,DomainLifecycle::Token){return std::optional<std::int64_t>{336};};
    std::vector<ScoutSinkDeclaration> sinks;
    ScoutJob job(r);ScoutWork work=ScoutWork::Continue;
    for(int i=0;i<10000&&work==ScoutWork::Continue;++i)
        work=job.advance_destination(get,dom,level,9,sinks,7,1,11);
    CHECK(work==ScoutWork::Complete&&job.sealed()&&job.steps()<20);
    CHECK(job.destination(11).id==0);
    CHECK(job.revalidate_destination(get,7,4096)==DependencyState::Ready);
    CHECK(job.destination(11).kind==ScoutEncounter::Receiver&&job.destination(11).id==2);
    CHECK(job.destination(12).id==0&&job.destination().id==0);
    job.advance_destination(get,dom,level,9,sinks,7,1,12);
    CHECK(job.state()==ScoutControllerState::Stale&&job.destination(11).id==0);
    job.advance_destination(get,dom,level,9,sinks,8,1,11);
    CHECK(job.destination(11).id==0);
    dom.suspend(2,7);
    ScoutJob waiting(r);work=ScoutWork::Continue;
    for(int i=0;i<10000&&work==ScoutWork::Continue;++i)
        work=waiting.advance_destination(get,dom,level,9,sinks,7,1,11);
    CHECK(work==ScoutWork::Complete&&waiting.state()==ScoutControllerState::PendingUnknown&&!waiting.sealed());
    std::cout<<"SCOUT_JOB_DESTINATION PASS"<<std::endl;
}
