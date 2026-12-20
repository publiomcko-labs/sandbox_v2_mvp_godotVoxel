#include "clean_hydraulics/scout_session.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    Ledger ledger;
    const LedgerAccount account{1,2,LedgerOwner::Stock};
    CHECK(ledger.input_once(1,account,500)==LedgerResult::Accepted);
    const auto version=ledger.version();
    CHECK(ledger.input_once(1,account,500)==LedgerResult::Duplicate);
    CHECK(ledger.input_once(1,account,501)==LedgerResult::CommandConflict);
    CHECK(ledger.balance(account)==500&&ledger.version()==version);
    ScoutSession s(7);
    CHECK(s.ledger().accounts()==0&&s.domains().size()==0);
    CHECK(!s.observe(7,0));
    CHECK(s.observe(7,3));
    CHECK(!s.observe(6,3)&&s.revision()==7);
    CHECK(s.observe(8,4)&&s.revision()==8);
    CHECK(s.ledger().accounts()==0&&s.domains().size()==0);
    CHECK(s.budget().metrics().bytes==0);
    s.begin_close();
    CHECK(s.close_ready()&&!s.observe(8,4));
    std::cout<<"SCOUT_SESSION PASS"<<std::endl;
}
