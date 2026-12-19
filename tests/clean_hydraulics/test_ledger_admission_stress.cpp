#include "clean_hydraulics/ledger_admission.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace sandbox::clean_hydraulics;
int main(){
    using R=LedgerResult;
    LedgerAdmission l;
    const LedgerAccount a{1,1,LedgerOwner::Stock},b{1,2,LedgerOwner::Stock},c{2,1,LedgerOwner::Stock};
    for(auto k:{a,b,c})assert(l.geometry(k,{10000,true})==R::Accepted);
    assert(l.input(a,5000)==R::Accepted&&l.input(b,5000)==R::Accepted&&l.input(c,123)==R::Accepted);
    std::mt19937 rng(7319);
    for(std::uint64_t id=1;id<=LedgerAdmission::reservation_limit;++id){
        const auto src=l.ledger().balance(a)>=l.ledger().balance(b)?a:b;
        const auto dst=src==a?b:a;
        const auto v=static_cast<Ledger::Volume>(rng()%100+1);
        const auto before=l.ledger().balance(src),target=l.ledger().balance(dst);
        assert(l.reserve(id,{src,dst,v})==R::Accepted);
        assert(l.reserved(src)==v&&l.committed(dst)==target+v);
        if(id%7==0){
            assert(l.cancel(id)==R::Accepted);
            assert(l.ledger().balance(src)==before&&l.committed(dst)==target);
        }else{
            assert(l.dispatch(id)==R::Accepted);
            assert(l.dispatch(id)==R::Duplicate);
            assert(l.in_transit(id)==v&&l.reserved(src)==0);
            assert(l.ledger().balance(src)+l.ledger().balance(dst)+l.in_transit(id)==10000);
            if(id%5==0){
                assert(l.geometry(dst,{0,false})==R::Accepted);
                assert(l.deliver(id)==R::Invalid);
                assert(l.in_transit(id)==v&&l.committed(dst)==target+v);
                assert(l.geometry(dst,{10000,true})==R::Accepted);
            }
            assert(l.deliver(id)==R::Accepted);
            assert(l.deliver(id)==R::Duplicate);
            assert(l.ledger().balance(src)==before-v&&l.ledger().balance(dst)==target+v);
        }
        assert(l.reserved(src)==0&&l.in_transit(id)==0);
        assert(l.ledger().balance(a)+l.ledger().balance(b)==10000);
        assert(l.ledger().audit(1).total==10000&&l.ledger().audit(2).total==123);
        assert(l.ledger().balance(c)==123&&l.ledger().accounts()==3);
    }
    assert(l.reserve(LedgerAdmission::reservation_limit+1,{a,b,1})==R::ResourceLimit);
    assert(l.ledger().audit(1).total==10000);
    // Worst-case history: every reservation requires both command slots.
    LedgerAdmission full;
    assert(full.geometry(a,{1,true})==R::Accepted&&full.geometry(b,{1,true})==R::Accepted);
    assert(full.input(a,1)==R::Accepted);
    for(std::uint64_t id=1;id<=LedgerAdmission::reservation_limit;++id){
        const auto src=id%2?a:b, dst=id%2?b:a;
        assert(full.reserve(id,{src,dst,1})==R::Accepted);
        assert(full.dispatch(id)==R::Accepted&&full.deliver(id)==R::Accepted);
    }
    assert(full.ledger().audit(1).total==1);
    assert(full.reserve(LedgerAdmission::reservation_limit+1,{a,b,1})==R::ResourceLimit);
    std::cout<<"LEDGER3D PASS cycles="<<2*LedgerAdmission::reservation_limit<<"\n";
}
