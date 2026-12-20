#include "clean_hydraulics/scout_orchestrator.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);Ledger ledger;
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    const DependencyRoot root{0,0,0};const CellKey cell{root,{0,0,0},0};
    auto get=[&](const DependencyRoot&){return f;};
    auto fluid=[](std::uint64_t id)->std::optional<FluidProperties>{
        if(id==5)return FluidProperties{850,0.2};
        return {};
    };
    CHECK(dom.publish(1,{cell},{{root,f}},get,7)==ClaimState::Accepted);
    CHECK(ledger.input({5,1,LedgerOwner::Stock},500000)==LedgerResult::Accepted);
    ScoutOrchestrator session(dom,ledger,7);
    const Envelope envelope{{-1,-1,-1},{1,1,1}};
    CHECK(!session.begin_mouth_scan(1,envelope));
    CHECK(session.observe(7,3));
    CHECK(session.begin_mouth_scan(1,envelope));
    CHECK(!session.begin_mouth_scan(1,envelope));
    CHECK(session.advance_scan(get,4096)==BoundaryState::Pending);
    CHECK(session.advance_scan(get,4096)==BoundaryState::Complete);
    std::size_t count=0;
    for(std::size_t i=0;i<6;++i){
        CHECK(session.submit(i,6,1,{},get,fluid)==ScoutSubmit::Invalid);
        if(session.submit(i,5,1,{},get,fluid)==ScoutSubmit::Accepted){
            ++count;
            CHECK(session.submit(i,5,1,{},get,fluid)==ScoutSubmit::Duplicate);
        }
    }
    CHECK(count>0&&session.pending()==count);
    CHECK(session.observe(7,3)&&session.pending()==count);
    std::uint64_t generation=3;
    auto current=[&](){return generation;};
    const std::vector<ScoutSinkDeclaration> sinks;
    CHECK(session.advance(get,sinks,7,current));
    CHECK(session.active());
    generation=0;
    CHECK(!session.advance(get,sinks,7,current));
    CHECK(!session.active()&&!session.result_ready());
    CHECK(!session.observe(7,0)&&session.pending()==0);
    CHECK(!session.take_destination(7,current).id);
    CHECK(session.advance_scan(get,1)==BoundaryState::Stale);
    generation=3;
    CHECK(session.observe(7,3)&&session.pending()==0);
    CHECK(!session.advance(get,sinks,7,current));
    CHECK(session.begin_mouth_scan(1,envelope));
    CHECK(session.advance_scan(get,4096)==BoundaryState::Pending);
    CHECK(session.advance_scan(get,4096)==BoundaryState::Complete);
    std::size_t index=0;
    for(;index<6;++index)if(session.submit(index,5,1,{},get,fluid)==ScoutSubmit::Accepted)break;
    CHECK(index<6);
    std::size_t reads=0;
    auto unknown=[&](const DependencyRoot&){++reads;return FieldCell{};};
    for(int i=0;i<100&&session.pending();++i)session.advance(unknown,sinks,7,current);
    CHECK(session.pending()==0&&session.waiting()==1);
    const auto before=reads;
    CHECK(!session.advance(unknown,sinks,7,current)&&reads==before);
    CHECK(!session.wake(index,5,1,{},get,fluid));
    generation=4;
    CHECK(session.observe(7,generation));
    CHECK(session.begin_mouth_scan(1,envelope));
    CHECK(session.advance_scan(get,4096)==BoundaryState::Pending);
    CHECK(session.advance_scan(get,4096)==BoundaryState::Complete);
    CHECK(session.wake(index,5,1,{},get,fluid));
    CHECK(session.waiting()==0&&session.pending()==1);
    CHECK(!session.wake(index,5,1,{},get,fluid));
    CHECK(ledger.input({5,1,LedgerOwner::Stock},1)==LedgerResult::Accepted);
    CHECK(session.advance_scan(get,1)==BoundaryState::Stale);
    CHECK(session.observe(7,generation)&&session.pending()==0);
    CHECK(session.begin_mouth_scan(1,envelope));
    {
        ScoutBudget budget(16u*1024u*1024u,1,4,256);
        ScoutOrchestrator bounded(dom,ledger,7,budget,42);
        CHECK(bounded.observe(7,generation));
        CHECK(bounded.begin_mouth_scan(1,envelope));
        CHECK(bounded.advance_scan(get,4096)==BoundaryState::Pending);
        BoundaryState scan_state=BoundaryState::Pending;
        for(int frame=0;frame<4096&&scan_state==BoundaryState::Pending;++frame){
            budget.begin_frame(ScoutBudget::Clock::now());
            scan_state=bounded.advance_scan(get,256);
        }
        CHECK(scan_state==BoundaryState::Complete);
        budget.begin_frame(ScoutBudget::Clock::now());
        std::size_t i=0;
        for(;i<6;++i)if(bounded.submit(i,5,1,{},get,fluid)==ScoutSubmit::Accepted)break;
        CHECK(i<6);
        CHECK(budget.metrics().pending==2);
        CHECK(bounded.submit(i,5,1,{},get,fluid)==ScoutSubmit::Duplicate);
        CHECK(budget.metrics().pending==2);
        bounded.end_mouth_scan();
        CHECK(budget.metrics().pending==1&&budget.metrics().bytes==4u*1024u*1024u+512);
        budget.begin_frame(ScoutBudget::Clock::now());
        CHECK(budget.consume(256,ScoutBudget::Clock::now()));
        CHECK(!bounded.advance(get,sinks,7,current));
        CHECK(budget.reserve(99,1,true));
        budget.begin_frame(ScoutBudget::Clock::now());
        CHECK(!bounded.advance(get,sinks,7,current)&&!bounded.active());
        CHECK(budget.release(99));
        budget.begin_frame(ScoutBudget::Clock::now());
        CHECK(bounded.advance(get,sinks,7,current)&&bounded.active());
        CHECK(budget.metrics().active==1&&budget.metrics().operations==1&&budget.metrics().pending==0);
        CHECK(budget.consume(255,ScoutBudget::Clock::now()));
        CHECK(!bounded.advance(get,sinks,7,current));
        CHECK(!bounded.observe(7,0));
        CHECK(budget.metrics().active==0&&budget.metrics().bytes==4u*1024u*1024u);
    }
    {
        ScoutOrchestrator owned(dom,ledger,7);
        CHECK(owned.observe(7,generation));
        CHECK(owned.begin_mouth_scan(1,envelope));
        CHECK(owned.advance_scan(get,4096)==BoundaryState::Pending);
        CHECK(owned.advance_scan(get,4096)==BoundaryState::Complete);
        std::size_t i=0;
        for(;i<6;++i)if(owned.submit(i,5,1,{},get,fluid)==ScoutSubmit::Accepted)break;
        CHECK(i<6);
        std::size_t retained=0,released=0;
        auto capture=[&](const DependencyRoot& r){
            return ScoutGeoCapture{r,7,false,{},generation};
        };
        auto retain=[&](std::uint64_t owner,const DependencyRoot&,std::uint64_t gen){
            ++retained;return owner==77&&gen==generation;
        };
        for(int n=0;n<100&&owned.pending();++n)owned.advance_owned(capture,current,retain,sinks,7,77);
        CHECK(retained>0&&owned.cleanup_pending()&&!owned.close_ready());
        CHECK(!owned.advance_owned(capture,current,retain,sinks,7,77));
        CHECK(owned.drain_owned([](std::uint64_t,const DependencyRoot&){return false;},1)==0);
        CHECK(owned.cleanup_pending());
        auto release=[&](std::uint64_t owner,const DependencyRoot&){++released;return owner==77;};
        while(owned.cleanup_pending())CHECK(owned.drain_owned(release,1)==1);
        CHECK(released==retained);
    }
    {
        ScoutBudget budget(32u*1024u*1024u,1,4,256);
        ScoutOrchestrator owned(dom,ledger,7,budget,1000);
        CHECK(owned.observe(7,generation));
        CHECK(owned.begin_owned_scan(1,envelope,88));
        CHECK(owned.advance_scan(get,1)==BoundaryState::Stale);
        std::size_t retained=0,released=0;
        auto capture=[&](const DependencyRoot& r){return ScoutGeoCapture{r,7,false,{},generation};};
        auto retain=[&](std::uint64_t owner,const DependencyRoot&,std::uint64_t gen){
            ++retained;return owner==88&&gen==generation;
        };
        for(int n=0;n<16&&!retained;++n){
            budget.begin_frame(ScoutBudget::Clock::now());
            owned.advance_owned_scan(capture,current,retain,1);
        }
        CHECK(retained>0);
        CHECK(owned.submit(0,5,1,{},get,fluid)==ScoutSubmit::Invalid);
        owned.begin_close();
        CHECK(!owned.close_ready()&&!owned.observe(7,generation));
        CHECK(!owned.begin_mouth_scan(1,envelope));
        CHECK(budget.metrics().pending==1);
        budget.begin_frame(ScoutBudget::Clock::now());
        CHECK(owned.drain_scan([](std::uint64_t,const DependencyRoot&){return false;},1)==0);
        auto release=[&](std::uint64_t owner,const DependencyRoot&){++released;return owner==88;};
        for(int n=0;n<256&&!owned.close_ready();++n){
            budget.begin_frame(ScoutBudget::Clock::now());
            owned.drain_scan(release,1);
        }
        CHECK(owned.close_ready()&&released==retained);
        CHECK(budget.metrics().pending==0&&budget.metrics().bytes==4u*1024u*1024u);
    }
    CHECK(!session.observe(8,generation));
    CHECK(!session.begin_mouth_scan(1,envelope));
    std::cout<<"SCOUT_ORCHESTRATOR PASS"<<std::endl;
}
