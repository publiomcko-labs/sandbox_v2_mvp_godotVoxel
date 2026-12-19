#include "clean_hydraulics/ledger.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<std::endl;return 1;}}while(false)
int main(){
    Ledger l;const LedgerAccount a{5,1,LedgerOwner::Stock},b{5,2,LedgerOwner::Stock};
    CHECK(l.version()==1);
    CHECK(l.input(a,100)==LedgerResult::Accepted&&l.version()==2);
    CHECK(l.input(a,0)==LedgerResult::Invalid&&l.version()==2);
    CHECK(l.transfer(1,{{a,b,40}})==LedgerResult::Accepted&&l.version()==3);
    CHECK(l.transfer(1,{{a,b,40}})==LedgerResult::Duplicate&&l.version()==3);
    CHECK(l.transfer(2,{{a,b,100}})==LedgerResult::Insufficient&&l.version()==3);
    CHECK(l.output(b,10)==LedgerResult::Accepted&&l.version()==4);
    CHECK(l.output(b,100)==LedgerResult::Insufficient&&l.version()==4);
    CHECK(l.audit(5).total==90);
    std::cout<<"SCOUT_LEDGER_VERSION PASS"<<std::endl;
}
