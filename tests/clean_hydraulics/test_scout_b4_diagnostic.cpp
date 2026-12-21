#include "clean_hydraulics/scout_orchestrator.hpp"
#include <iostream>
using namespace sandbox::clean_hydraulics;
int main(){
    // Deterministic planar ground, no receiver or sink. Compare operation
    // counts with the real stall; this is not a replay of its terrain.
    auto get=[](const DependencyRoot& root){
        FieldCell f; f.available=true; f.revision=7;
        f.corners.fill(root[1]>=0?1.0f:-1.0f);
        return f;
    };
    DomainPublication dom(7); Ledger ledger;
    const DependencyRoot root{0,22,18};
    const CellKey cell{root,{0,0,0},0};
    if(dom.publish(1,{cell},{{root,get(root)}},get,7)!=ClaimState::Accepted)return 1;
    if(ledger.input({5,1,LedgerOwner::Stock},1000000)!=LedgerResult::Accepted)return 2;
    ScoutOrchestrator scout(dom,ledger,7);
    auto current=[](){return std::uint64_t(3);};
    auto fluid=[](std::uint64_t id)->std::optional<FluidProperties>{
        if(id==5)return FluidProperties{850,0.2};return {};
    };
    if(!scout.observe(7,current())||!scout.begin_mouth_scan(1,Envelope{{-1,21,17},{1,23,19}}))return 3;
    BoundaryState scan=BoundaryState::Pending;
    for(int i=0;i<10000&&scan==BoundaryState::Pending;++i)scan=scout.advance_scan(get,1);
    if(scan!=BoundaryState::Complete)return 4;
    bool submitted=false;
    for(std::size_t i=0;i<scout.mouth_count();++i)
        if(scout.submit(i,5,1,{},get,fluid)==ScoutSubmit::Accepted){submitted=true;break;}
    if(!submitted)return 5;
    std::size_t last=0,stall=0,peak=0,ops=0;
    const std::vector<ScoutSinkDeclaration> sinks;
    for(;ops<500000&&scout.pending();++ops){
        scout.advance(get,sinks,7,current);
        const auto steps=scout.job_steps();
        if(steps==last)++stall;else{stall=0;last=steps;}
        peak=std::max(peak,stall);
        if(scout.result_ready())break;
        if((ops+1)%10000==0)std::cout<<"ops="<<ops+1<<" steps="<<steps<<" roots="<<scout.job_roots()<<" stall="<<stall<<std::endl;
    }
    std::cout<<"B4_DIAG ops="<<ops<<" peak_same_step="<<peak<<" active="<<scout.active()<<" pending="<<scout.pending()<<" waiting="<<scout.waiting()<<" receipt="<<scout.result_ready()<<std::endl;
    if(!scout.result_ready())return 6;
    const auto d=scout.take_destination(7,current);
    if(d.id!=0||d.kind!=ScoutEncounter::Clear)return 7;
    if(scout.result_ready()||scout.active()||scout.pending())return 8;
    std::cout<<"destination="<<d.id<<" B4_NO_DESTINATION PASS"<<std::endl;
    std::cout<<"B4_DIAG_COMPLETE"<<std::endl;
}
