#include "clean_hydraulics/ledger_admission.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace sandbox::clean_hydraulics;
int main(){
 using R=LedgerResult;
 LedgerAdmission l;
 const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock},c{1,3,LedgerOwner::Stock},other{2,1,LedgerOwner::Stock};
 for(auto k:{a,b,c,other})assert(l.geometry(k,{1000,true})==R::Accepted);
 assert(l.input(a,1000)==R::Accepted&&l.input(other,77)==R::Accepted);
 std::mt19937 rng(417);
 for(std::uint64_t i=1;i<=LedgerAdmission::redistribution_limit/2;++i){
   const auto v=static_cast<Ledger::Volume>(rng()%400+1);
   const LedgerAccount p{1,i,LedgerOwner::Pending};
   assert(l.reserve(i,{a,b,v})==R::Accepted);
   assert(l.dispatch(i)==R::Accepted);
   assert(l.geometry(b,{0,false})==R::Accepted);
   assert(l.deliver(i)==R::Invalid);
   assert(l.park(i)==R::Accepted&&l.park(i)==R::Duplicate);
   assert(l.ledger().balance(p)==v&&l.committed(b)==0);
   assert(l.geometry(a,{0,false})==R::Accepted);
   assert(l.redistribute(2*i-1,{{a,c,1000-v},{p,c,v+1}})==R::Insufficient);
   assert(l.ledger().balance(a)==1000-v&&l.ledger().balance(p)==v&&l.ledger().balance(c)==0);
   const std::vector<Ledger::Transfer> plan{{a,c,1000-v},{p,c,v}};
   assert(l.redistribute(2*i-1,plan)==R::Accepted);
   assert(l.redistribute(2*i-1,plan)==R::Duplicate);
   assert(l.ledger().balance(c)==1000&&l.ledger().balance(p)==0);
   assert(l.geometry(a,{1000,true})==R::Accepted);
   assert(l.geometry(b,{1000,true})==R::Accepted);
   assert(l.redistribute(2*i,{{c,a,1000}})==R::Accepted);
   assert(l.ledger().balance(a)==1000&&l.ledger().balance(other)==77);
   assert(l.ledger().accounts()==2&&l.ledger().audit(1).total==1000&&l.ledger().audit(2).total==77);
 }
 assert(l.redistribute(LedgerAdmission::redistribution_limit+1,{{a,c,1}})==R::ResourceLimit);
 assert(l.ledger().balance(a)==1000);
 const auto id=static_cast<std::uint64_t>(LedgerAdmission::redistribution_limit+1);
 assert(l.reserve(id,{a,b,1})==R::Accepted);
 assert(l.dispatch(id)==R::Accepted&&l.deliver(id)==R::Accepted);
 assert(l.ledger().balance(a)==999&&l.ledger().balance(b)==1);
 assert(l.ledger().audit(1).total==1000);
 std::cout<<"LEDGER4C PASS cycles="<<LedgerAdmission::redistribution_limit/2<<"\n";
}
