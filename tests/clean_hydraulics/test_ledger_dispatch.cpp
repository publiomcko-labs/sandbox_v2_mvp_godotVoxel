#include "clean_hydraulics/ledger_admission.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    using R=LedgerResult;
    LedgerAdmission l;
    const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock};
    assert(l.geometry(a,{100,true})==R::Accepted);
    assert(l.geometry(b,{80,true})==R::Accepted);
    assert(l.input(a,100)==R::Accepted&&l.input(b,20)==R::Accepted);
    assert(l.reserve(1,{a,b,50})==R::Accepted);
    assert(l.geometry(b,{80,false})==R::Accepted);
    assert(l.dispatch(1)==R::Invalid);
    assert(l.reserved(a)==50&&l.in_transit(1)==0&&l.ledger().balance(a)==100);
    assert(l.geometry(b,{60,true})==R::Accepted);
    assert(l.dispatch(1)==R::Invalid);
    assert(l.geometry(b,{80,true})==R::Accepted);
    assert(l.dispatch(1)==R::Accepted);
    assert(l.dispatch(1)==R::Duplicate);
    assert(l.in_transit(1)==50&&l.ledger().balance(a)==50&&l.reserved(a)==0);
    assert(l.committed(b)==70&&l.ledger().balance(b)==20);
    assert(l.ledger().audit(1).total==120);
    assert(l.reserve(1,{a,b,1})==R::CommandConflict);
    assert(l.cancel(1)==R::Invalid);
    assert(l.reserve(2,{a,b,11})==R::Insufficient);
    assert(l.reserve(2,{a,b,10})==R::Accepted);
    assert(l.cancel(2)==R::Accepted);
    assert(l.reserve(2,{a,b,10})==R::CommandConflict);
    assert(l.geometry(b,{0,false})==R::Accepted);
    assert(l.in_transit(1)==50&&l.committed(b)==70);
    assert(l.ledger().audit(1).total==120);
    std::cout<<"LEDGER3B PASS\n";
}
