#include "clean_hydraulics/scout_session.hpp"
#include "clean_hydraulics/scout_receiver.hpp"
#include "clean_hydraulics/scout_dom.hpp"
#include <iostream>
#include <set>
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
    CHECK(session.begin_availability_recovery(7,4));
    CHECK(session.recovery_intent_count()==1);
    CHECK(session.finish_availability_recovery(7,4));
    auto generation=[](){return std::uint64_t(4);};
    session.budget().begin_frame(ScoutBudget::Clock::now());
    CHECK(session.recertify_domain(source,get,generation,1)==DependencyState::Ready);
    auto& fresh=session.scout();
    CHECK(fresh.observe(7,4));
    std::array<std::uint8_t,16> bytes{};
    for(std::size_t i=0;i<16;i+=2){bytes[i]=255;bytes[i+1]=127;}
    auto capture=[&](const DependencyRoot& root){return ScoutGeoCapture{root,7,true,bytes,4};};
    std::set<DependencyRoot> roots;
    auto retain=[&](std::uint64_t owner,const DependencyRoot& root,std::uint64_t gen){return owner==42&&gen==4&&roots.insert(root).second;};
    auto release=[&](std::uint64_t owner,const DependencyRoot& root){return owner==42&&roots.erase(root)==1;};
    CHECK(fresh.begin_owned_scan(source,Envelope{{-1,1,-1},{1,3,1}},42));
    scan=BoundaryState::Pending;
    for(int i=0;i<10000&&scan==BoundaryState::Pending;++i){
        session.budget().begin_frame(ScoutBudget::Clock::now());
        scan=fresh.advance_owned_scan(capture,generation,retain,1);
    }
    CHECK(scan==BoundaryState::Complete);
    session.budget().begin_frame(ScoutBudget::Clock::now());
    CHECK(session.restore_owned_intent(0,(index+1)%fresh.mouth_count(),capture,generation,retain,fluid)==ScoutSubmit::Invalid);
    CHECK(session.recovery_intent_count()==1);
    session.budget().begin_frame(ScoutBudget::Clock::now());
    CHECK(session.restore_owned_intent(0,index,capture,generation,retain,fluid)==ScoutSubmit::Accepted);
    CHECK(session.recovery_intent_count()==0&&fresh.pending()==1);
    CHECK(session.restore_owned_intent(0,index,capture,generation,retain,fluid)==ScoutSubmit::Invalid);
    CHECK(session.ledger().balance({5,source,LedgerOwner::Stock})==1000000);
    CHECK(!roots.empty());
    CHECK(!session.observe(8,5));
    for(int i=0;i<10000&&!fresh.close_ready();++i){
        session.budget().begin_frame(ScoutBudget::Clock::now());
        fresh.drain_scan(release,1);
    }
    CHECK(roots.empty()&&fresh.close_ready());
    CHECK(session.observe(8,5));
    CHECK(session.recovery_intent_count()==0&&!session.domains().token(source));
    CHECK(session.ledger().balance({5,source,LedgerOwner::Stock})==1000000);
    std::cout<<"SCOUT5B6_OWNED_RESTORE PASS"<<std::endl;
}
