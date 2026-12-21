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
    const auto old=session.domains().token(source);
    CHECK(old);
    CHECK(!session.begin_availability_recovery(8,4));
    CHECK(!session.begin_availability_recovery(7,3));
    CHECK(session.begin_availability_recovery(7,4));
    CHECK(!session.domain_visible()&&!session.domains().token(source)&&!session.domains().token(receiver));
    CHECK(!session.observe(7,4));
    CHECK(!session.finish_availability_recovery(7,5));
    CHECK(session.finish_availability_recovery(7,4));
    CHECK(!session.domains().token(source));
    auto current=[](){return std::uint64_t(4);};
    auto unknown=[](const DependencyRoot&){return FieldCell{};};
    session.budget().begin_frame(ScoutBudget::Clock::now());
    CHECK(session.recertify_domain(source,unknown,current,1)==DependencyState::Unknown);
    CHECK(!session.domains().token(source));
    session.budget().begin_frame(ScoutBudget::Clock::now());
    CHECK(session.recertify_domain(source,get,current,1)==DependencyState::Ready);
    const auto fresh=session.domains().token(source);
    CHECK(fresh&&fresh->generation!=old->generation);
    CHECK(!session.domains().capacity(source,*old,48));
    auto changed=[&](const DependencyRoot&){auto copy=f;copy.corners.fill(9);return copy;};
    session.budget().begin_frame(ScoutBudget::Clock::now());
    CHECK(session.recertify_domain(receiver,changed,current,1)==DependencyState::Changed);
    CHECK(!session.domains().token(receiver));
    CHECK(session.ledger().balance({5,source,LedgerOwner::Stock})==1000000);
    CHECK(session.observe(8,5));
    CHECK(!session.domains().token(source));
    CHECK(session.ledger().balance({5,source,LedgerOwner::Stock})==1000000);
    std::cout<<"SCOUT5B6_RECERTIFY PASS"<<std::endl;
}
