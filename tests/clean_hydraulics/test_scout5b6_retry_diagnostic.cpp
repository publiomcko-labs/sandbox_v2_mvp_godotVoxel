#include "clean_hydraulics/scout_session.hpp"
#include "clean_hydraulics/scout_receiver.hpp"
#include "clean_hydraulics/scout_dom.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;} } while(false)
int main(){
    ScoutSession session(7);
    CHECK(session.observe(7,3));
    const auto source=session.allocate_domain(), receiver=session.allocate_domain();
    CHECK(source!=0&&receiver!=0&&source!=receiver);
    FieldCell f; f.available=true; f.revision=7; f.corners.fill(10);
    auto get=[&](const DependencyRoot&){return f;};
    const DependencyRoot a{0,2,0}, b{0,0,0};
    CHECK(session.domains().publish(source,{CellKey{a,{0,0,0},0}},{{a,f}},get,7)==ClaimState::Accepted);
    CHECK(session.domains().publish(receiver,{CellKey{b,{0,0,0},0}},{{b,f}},get,7)==ClaimState::Accepted);
    auto fluid=[](std::uint64_t id)->std::optional<FluidProperties>{
        if(id==5)return FluidProperties{850,0.2};
        return {};
    };
    CHECK(session.admit_stock(1,source,5,1000000,fluid)==LedgerResult::Accepted);
    auto& scout=session.scout();
    CHECK(scout.observe(7,3));
    CHECK(scout.begin_mouth_scan(source,Envelope{{-1,1,-1},{1,3,1}}));
    BoundaryState scan=BoundaryState::Pending;
    for(int i=0;i<10000&&scan==BoundaryState::Pending;++i){session.budget().begin_frame(ScoutBudget::Clock::now());scan=scout.advance_scan(get,1);}
    std::cout<<"scan_status="<<int(scan)<<" mouths="<<scout.mouth_count()<<std::endl;
    CHECK(scan==BoundaryState::Complete);
    session.budget().begin_frame(ScoutBudget::Clock::now());
    std::size_t index=0;
    for(;index<scout.mouth_count();++index)
        if(scout.submit(index,5,1,{},get,fluid)==ScoutSubmit::Accepted)break;
    CHECK(index<scout.mouth_count());
    std::size_t reads=0;
    auto unknown=[&](const DependencyRoot&){++reads;return FieldCell{};};
    auto current=[](){return std::uint64_t(3);};
    const std::vector<ScoutSinkDeclaration> sinks;
    for(int i=0;i<1000&&(scout.pending()||scout.active());++i){session.budget().begin_frame(ScoutBudget::Clock::now());scout.advance(unknown,sinks,7,current);}
    std::cout<<"waiting="<<scout.waiting()<<" active="<<scout.active()<<" pending="<<scout.pending()<<std::endl;
    CHECK(scout.waiting()==1&&!scout.result_ready()&&!scout.active());
    const auto before=reads;
    for(int i=0;i<120;++i)CHECK(!scout.advance(unknown,sinks,7,current));
    CHECK(reads==before);
    session.budget().begin_frame(ScoutBudget::Clock::now());
    CHECK(!scout.wake(index,5,1,{},get,fluid));
    std::cout<<"R1_R2_R3_SAME_EPOCH PASS reads="<<reads<<std::endl;
    CHECK(session.observe(7,4));
    CHECK(session.ledger().balance({5,source,LedgerOwner::Stock})==1000000);
    CHECK(!session.domains().token(source));
    std::cout<<"SESSION_GENERATION_TRANSITION waiting="<<session.scout().waiting()<<std::endl;
    CHECK(session.scout().waiting()==0);
    CHECK(session.observe(8,5));
    CHECK(session.ledger().balance({5,source,LedgerOwner::Stock})==1000000);
    std::cout<<"SCOUT5B6_RETRY_DIAGNOSTIC PASS (loss reproduced, not recovery certified)"<<std::endl;
}
