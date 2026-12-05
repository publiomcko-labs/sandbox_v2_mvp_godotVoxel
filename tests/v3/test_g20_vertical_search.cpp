#include "fluids/g20_vertical_search.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl::r14;
int main(){
    VerticalSearch s;
    assert(s.target_cm==10);
    for(auto v:{CutVerdict::Unknown,CutVerdict::Frontier,CutVerdict::CpuDebt}){
        s.observe(v);assert(s.target_cm==10 && s.closed_cm==0 && !s.bracketed());
    }
    s.observe(CutVerdict::PhysicalOpen);assert(s.target_cm==5);
    s.observe(CutVerdict::Closed);assert(s.target_cm==7);
    s.observe(CutVerdict::PhysicalOpen);assert(s.target_cm==6);
    s.observe(CutVerdict::Closed);assert(s.refined() && s.closed_cm==6 && s.open_cm==7);
    VerticalSearch hint;hint.closed_cm=291;hint.target_cm=331;hint.increment_cm=40;
    hint.observe(CutVerdict::FrontierExhausted);
    assert(hint.direct_frontier({272})&&hint.target_cm==311&&!hint.bracketed());
    hint.observe(CutVerdict::Closed);
    assert(hint.target_cm==331&&hint.closed_cm==311&&!hint.bracketed());
    assert(!hint.direct_frontier({272}));
    hint.observe(CutVerdict::FrontierPaging);
    assert(hint.target_cm==331&&!hint.bracketed());
    VerticalSearch high;
    for(int cm:{10,30,70,150,250,350,450}){
        assert(high.target_cm==cm);
        high.observe(CutVerdict::Closed);
    }
    assert(high.increment_cm==100 && high.target_cm==550);
    while(!high.refined()){
        const int cm=high.target_cm;
        high.observe(cm<521?CutVerdict::Closed:CutVerdict::PhysicalOpen);
    }
    assert(high.closed_cm==520 && high.open_cm==521);
    std::cout<<"G20_2_VERTICAL_POLICY_PASS shallow=6:7 high=520:521 max_step=100\n";
}
