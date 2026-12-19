#include "clean_hydraulics/ledger_admission.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 using R=LedgerResult;
 LedgerAdmission l;
 const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock},c{1,3,LedgerOwner::Stock},p{1,1,LedgerOwner::Pending};
 for(auto k:{a,b,c})assert(l.geometry(k,{100,true})==R::Accepted);
 assert(l.input(a,100)==R::Accepted);
 assert(l.reserve(1,{a,b,40})==R::Accepted);
 assert(l.reserve(2,{a,b,20})==R::Accepted);
 assert(l.dispatch(1)==R::Accepted);
 assert(l.park(1)==R::Invalid);
 assert(l.geometry(b,{0,false})==R::Accepted);
 assert(l.redistribute(1,{{a,c,60}})==R::Invalid);
 assert(l.cancel(2)==R::Accepted);
 assert(l.park(1)==R::Accepted);
 assert(l.park(1)==R::Duplicate);
 assert(l.deliver(1)==R::Invalid);
 assert(l.reserve(1,{a,c,1})==R::CommandConflict);
 assert(l.committed(b)==0&&l.in_transit(1)==0&&l.ledger().balance(p)==40);
 assert(l.redistribute(1,{{a,c,60},{p,c,40}})==R::Accepted);
 assert(l.ledger().balance(c)==100&&l.ledger().accounts()==1);
 assert(l.ledger().audit(1).total==100);
 std::cout<<"LEDGER4B PASS\n";
}
