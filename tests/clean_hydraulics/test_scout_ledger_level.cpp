#include "clean_hydraulics/scout_dom.hpp"
#include "clean_hydraulics/ledger_admission.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    DomainPublication dom(7);
    FieldCell f;f.available=true;f.revision=7;f.corners.fill(10);
    auto get=[&](const DependencyRoot&){return f;};
    const DependencyRoot a{1,2,3},b{2,2,3};
    CHECK(dom.publish(1,{{a,{0,0,0},0}},{{a,f}},get,7)==ClaimState::Accepted);
    CHECK(dom.publish(2,{{b,{0,0,0},0}},{{b,f}},get,7)==ClaimState::Accepted);
    LedgerAdmission ledger;
    const LedgerAccount source{5,1,LedgerOwner::Stock},target{5,2,LedgerOwner::Stock};
    CHECK(ledger.geometry(source,{1000000,true})==LedgerResult::Accepted);
    CHECK(ledger.geometry(target,{1000000,true})==LedgerResult::Accepted);
    CHECK(ledger.input(source,500000)==LedgerResult::Accepted);
    auto level=[&](std::uint64_t id){return scout_ledger_level(dom,ledger.ledger(),id,5,7);};
    CHECK(level(1)==40&&!level(2));
    CHECK(ledger.reserve(1,{source,target,250000})==LedgerResult::Accepted);
    CHECK(level(1)==40&&!level(2));
    CHECK(ledger.dispatch(1)==LedgerResult::Accepted);
    CHECK(level(1)==36&&!level(2));
    CHECK(ledger.deliver(1)==LedgerResult::Accepted);
    CHECK(level(1)==36&&level(2)==36);
    CHECK(!scout_ledger_level(dom,ledger.ledger(),2,6,7));
    CHECK(ledger.ledger().audit(5).total==500000);
    Ledger mixed;
    CHECK(mixed.input({5,1,LedgerOwner::Stock},500000)==LedgerResult::Accepted);
    CHECK(mixed.input({6,2,LedgerOwner::Stock},100000)==LedgerResult::Accepted);
    CHECK(scout_ledger_level(dom,mixed,1,5,7)==40);
    CHECK(mixed.input({6,1,LedgerOwner::Transit},100000)==LedgerResult::Accepted);
    CHECK(scout_ledger_level(dom,mixed,1,5,7)==40);
    CHECK(mixed.input({6,1,LedgerOwner::Stock},100000)==LedgerResult::Accepted);
    CHECK(!scout_ledger_level(dom,mixed,1,5,7)&&!scout_ledger_level(dom,mixed,1,6,7));
    CHECK(mixed.output({6,1,LedgerOwner::Stock},100000)==LedgerResult::Accepted);
    CHECK(scout_ledger_level(dom,mixed,1,5,7)==40);
    CHECK(mixed.audit(6).total==200000);
    dom.suspend(2,7);CHECK(!level(2));
    std::cout<<"SCOUT_LEDGER_LEVEL PASS"<<std::endl;
}
