#include "clean_hydraulics/ledger.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    using R=LedgerResult;
    const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Transit},c{1,3,LedgerOwner::Pending},d{2,1,LedgerOwner::Stock};
    Ledger l;
    assert(l.input(a,100)==R::Accepted);
    const std::vector<Ledger::Transfer> batch{{a,b,60},{b,c,20}};
    assert(l.transfer(1,batch)==R::Accepted);
    assert(l.balance(a)==40&&l.balance(b)==40&&l.balance(c)==20);
    assert(l.transfer(1,batch)==R::Duplicate);
    assert(l.transfer(1,{{a,b,1}})==R::CommandConflict);
    assert(l.transfer(2,{{a,b,10},{b,c,51}})==R::Insufficient);
    assert(l.transfer(2,{{a,b,10},{b,d,1}})==R::Invalid);
    assert(l.balance(a)==40&&l.balance(b)==40&&l.balance(c)==20&&l.balance(d)==0);
    assert(l.transfer(2,{{a,b,40}})==R::Accepted);
    assert(l.accounts()==2&&l.balance(a)==0&&l.balance(b)==80);
    assert(l.transfer(3,{{b,b,1}})==R::Invalid);
    assert(l.transfer(3,{{b,c,0}})==R::Invalid);
    assert(l.transfer(3,{{b,c,-1}})==R::Invalid);
    assert(l.transfer(0,{{b,c,1}})==R::Invalid);
    assert(l.transfer(3,{})==R::Invalid);
    assert(l.transfer(3,std::vector<Ledger::Transfer>(Ledger::batch_limit+1,{b,c,1}))==R::ResourceLimit);
    for(std::uint64_t i=3;i<1003;++i){
        assert(l.transfer(i,{{b,c,1},{c,b,1}})==R::Accepted);
        assert(l.balance(b)==80&&l.balance(c)==20);
    }
    const auto audit=l.audit(1);
    assert(audit.incoming==100&&audit.outgoing==0&&audit.total==100);
    assert(l.audit(2).total==0);
    std::cout<<"LEDGER2 PASS\n";
}
