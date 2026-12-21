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
    auto level=[&](std::uint64_t id,DomainLifecycle::Token){
        return scout_ledger_level(session.domains(),session.ledger(),id,5,7);
    };
    ScoutMotion point{}; point.position={0.5,0.25,0.5};
    CHECK(scout_receiver(session.domains(),{point},source,7,level).state==ScoutReceiverState::PendingUnknown);
    CHECK(session.admit_stock(2,receiver,5,1000000,fluid)==LedgerResult::Accepted);
    const auto hit=scout_receiver(session.domains(),{point},source,7,level);
    CHECK(hit.state==ScoutReceiverState::Candidate&&hit.owner==receiver);
    CHECK(session.ledger().balance({5,source,LedgerOwner::Stock})==1000000);
    CHECK(session.ledger().balance({5,receiver,LedgerOwner::Stock})==1000000);
    CHECK(session.observe(8,4));
    CHECK(!session.domains().token(source)&&!session.domains().token(receiver));
    CHECK(session.ledger().balance({5,receiver,LedgerOwner::Stock})==1000000);
    std::cout<<"SCOUT5B6_RECEIVER PASS"<<std::endl;
}
