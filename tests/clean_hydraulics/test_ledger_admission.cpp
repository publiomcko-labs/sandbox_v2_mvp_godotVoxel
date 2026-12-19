#include "clean_hydraulics/ledger_admission.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    using R=LedgerResult;
    LedgerAdmission l;
    const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock},c{1,3,LedgerOwner::Stock};
    assert(l.geometry(a,{100,true})==R::Accepted);
    assert(l.geometry(b,{80,true})==R::Accepted);
    assert(l.geometry(c,{100,true})==R::Accepted);
    assert(l.input(a,100)==R::Accepted&&l.input(b,20)==R::Accepted&&l.input(c,100)==R::Accepted);
    assert(l.reserve(1,{a,b,50})==R::Accepted);
    assert(l.reserve(1,{a,b,50})==R::Duplicate);
    assert(l.reserve(1,{a,b,51})==R::CommandConflict);
    assert(l.reserve(2,{c,b,11})==R::Insufficient);
    assert(l.reserve(2,{a,c,51})==R::Insufficient);
    assert(l.input(b,11)==R::Insufficient);
    assert(l.reserved(a)==50&&l.committed(b)==70);
    assert(l.geometry(b,{30,false})==R::Accepted);
    assert(l.reserve(2,{a,b,1})==R::Invalid);
    assert(l.committed(b)==70&&l.ledger().audit(1).total==220);
    assert(l.cancel(1)==R::Accepted);
    assert(l.reserved(a)==0&&l.committed(b)==20);
    assert(l.cancel(1)==R::Invalid);
    assert(l.geometry(b,{80,true})==R::Accepted);
    assert(l.reserve(2,{a,b,60})==R::Accepted);
    assert(l.ledger().audit(1).total==220);
    std::cout<<"LEDGER3A PASS\n";
}
