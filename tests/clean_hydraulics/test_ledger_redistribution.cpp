#include "clean_hydraulics/ledger_admission.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
 using R=LedgerResult;
 LedgerAdmission l;
 const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock},c{1,3,LedgerOwner::Stock},p{1,1,LedgerOwner::Pending};
 assert(l.geometry(a,{100,true})==R::Accepted);
 assert(l.geometry(b,{40,true})==R::Accepted);
 assert(l.geometry(c,{50,true})==R::Accepted);
 assert(l.input(a,100)==R::Accepted);
 assert(l.reserve(1,{a,b,10})==R::Accepted);
 assert(l.redistribute(1,{{a,b,40}})==R::Invalid);
 assert(l.cancel(1)==R::Accepted);
 assert(l.geometry(a,{0,false})==R::Accepted);
 assert(l.redistribute(1,{{a,b,41}})==R::Insufficient);
 assert(l.ledger().balance(a)==100);
 const std::vector<Ledger::Transfer> split{{a,b,40},{a,c,50},{a,p,10}};
 assert(l.redistribute(1,split)==R::Accepted);
 assert(l.redistribute(1,split)==R::Duplicate);
 assert(l.redistribute(1,{{p,b,1}})==R::CommandConflict);
 assert(l.ledger().balance(a)==0&&l.ledger().balance(p)==10);
 assert(l.geometry(a,{100,true})==R::Accepted);
 assert(l.redistribute(2,{{b,a,40},{c,a,50},{p,a,10}})==R::Accepted);
 assert(l.ledger().balance(a)==100&&l.ledger().accounts()==1);
 assert(l.ledger().audit(1).total==100);
 std::cout<<"LEDGER4A PASS\n";
}
