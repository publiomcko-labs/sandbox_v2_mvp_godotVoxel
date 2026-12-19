#include "clean_hydraulics/ledger.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    Ledger l;
    const LedgerAccount a{1,1,LedgerOwner::Stock}, b{1,1,LedgerOwner::Transit}, c{2,1,LedgerOwner::Stock};
    using R=LedgerResult;
    assert(l.input(a,100)==R::Accepted);
    assert(l.input(b,20)==R::Accepted);
    assert(l.input(c,50)==R::Accepted);
    assert(l.output(a,30)==R::Accepted);
    assert(l.balance(a)==70&&l.balance(b)==20&&l.balance(c)==50);
    auto s=l.audit(1);assert(s.incoming==120&&s.outgoing==30&&s.total==90);
    assert(l.input(a,0)==R::Invalid&&l.input(a,-1)==R::Invalid);
    assert(l.output(a,71)==R::Insufficient&&l.output(a,-1)==R::Invalid);
    assert(l.input({0,1,LedgerOwner::Stock},1)==R::Invalid);
    assert(l.balance(a)==70&&l.audit(1).total==90&&l.accounts()==3);
    assert(l.output(b,20)==R::Accepted&&l.accounts()==2);
    Ledger big;constexpr auto max=std::numeric_limits<Ledger::Volume>::max();
    assert(big.input(a,max)==R::Accepted);
    assert(big.input(b,1)==R::Overflow&&big.accounts()==1);
    assert(big.output(a,max)==R::Accepted);
    assert(big.input(a,1)==R::Overflow&&big.accounts()==0);
    assert(big.audit(1).total==0&&big.audit(1).outgoing==max);
    Ledger bounded;
    for(std::uint64_t i=1;i<=Ledger::material_limit;++i)
        assert(bounded.input({i,1,LedgerOwner::Stock},1)==R::Accepted);
    assert(bounded.input({Ledger::material_limit+1,1,LedgerOwner::Stock},1)==R::ResourceLimit);
    assert(bounded.accounts()==Ledger::material_limit);
    std::cout<<"LEDGER1 PASS\n";
}
