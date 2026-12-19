#include "clean_hydraulics/ledger_admission.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    using R=LedgerResult;
    LedgerAdmission l;
    const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock},c{1,3,LedgerOwner::Stock};
    assert(l.geometry(a,{100,true})==R::Accepted);
    assert(l.geometry(b,{100,true})==R::Accepted);
    assert(l.geometry(c,{100,true})==R::Accepted);
    assert(l.input(a,100)==R::Accepted&&l.input(b,20)==R::Accepted&&l.input(c,100)==R::Accepted);
    assert(l.reserve(1,{a,b,50})==R::Accepted);
    assert(l.reserve(2,{c,b,30})==R::Accepted);
    assert(l.deliver(1)==R::Invalid);
    assert(l.dispatch(1)==R::Accepted&&l.dispatch(2)==R::Accepted);
    assert(l.committed(b)==100);
    assert(l.geometry(b,{100,false})==R::Accepted);
    assert(l.deliver(1)==R::Invalid);
    assert(l.geometry(b,{99,true})==R::Accepted);
    assert(l.deliver(1)==R::Invalid);
    assert(l.in_transit(1)==50&&l.in_transit(2)==30&&l.ledger().balance(b)==20);
    assert(l.cancel(1)==R::Invalid);
    assert(l.geometry(b,{100,true})==R::Accepted);
    assert(l.deliver(2)==R::Accepted);
    assert(l.committed(b)==100&&l.ledger().balance(b)==50&&l.in_transit(2)==0);
    assert(l.deliver(1)==R::Accepted);
    assert(l.deliver(1)==R::Duplicate&&l.dispatch(1)==R::Duplicate);
    assert(l.reserve(1,{a,b,1})==R::CommandConflict);
    assert(l.committed(b)==100&&l.ledger().balance(b)==100&&l.in_transit(1)==0);
    assert(l.ledger().audit(1).total==220&&l.ledger().accounts()==3);
    assert(l.reserve(std::numeric_limits<std::uint64_t>::max(),{a,b,1})==R::Invalid);
    std::cout<<"LEDGER3C PASS\n";
}
