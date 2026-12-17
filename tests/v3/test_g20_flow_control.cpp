#include "fluids/g20_virtual_flow.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;

static Reservoir tank(const char* id,Litres litres){
    Reservoir r;r.id=id;r.material="water";
    r.capacity=Capacity({{0,0},{.2,20000}});r.litres=litres;
    return r;
}
static G20WetSection passage(double length,double width){
    return {{0,0,0},{length,0,0},0,.1,width};
}
int main(){
    auto source=tank("source",15000),receiver=tank("receiver",5000);
    const auto free=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        return rev==7?std::optional<double>(p.y+1.0):std::nullopt;
    };
    const auto blocked=[](Vec3,std::uint64_t)->std::optional<double>{return -1.0;};
    const auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
    const auto section=passage(.375,.375);
    const auto proof=g20_wet_section_area({section},source.head(),receiver.head(),7,free);
    assert(proof.state==GeometryState::Free&&proof.proven_sections.size()==1);
    assert(g20_wet_section_area({section},source.head(),receiver.head(),7,blocked).state==GeometryState::Solid);
    assert(g20_wet_section_area({section},source.head(),receiver.head(),7,unknown).state==GeometryState::Unknown);
    assert(g20_restricted_discharge_lps(source,receiver,{},Material{"water",1000,1})==0);

    const Material water{"water",1000,1},viscous{"water",1000,15};
    const double short_rate=g20_restricted_discharge_lps(source,receiver,
        {passage(.375,.1)},water);
    const double long_rate=g20_restricted_discharge_lps(source,receiver,
        {passage(2.0,.1)},water);
    const double viscous_rate=g20_restricted_discharge_lps(source,receiver,
        {passage(2.0,.1)},viscous);
    assert(short_rate>long_rate&&long_rate>viscous_rate&&viscous_rate>0);
    auto backpressured=receiver;backpressured.litres=12000;
    const G20WetSection fixed_wet_section{{0,0,0},{.375,0,0},0,.05,.1};
    assert(g20_restricted_discharge_lps(source,backpressured,{fixed_wet_section},water)<
           g20_restricted_discharge_lps(source,receiver,{fixed_wet_section},water));
    auto no_head=source;no_head.litres=receiver.litres;
    assert(g20_restricted_discharge_lps(no_head,receiver,{section},water)==0);
    assert(g20_restricted_discharge_lps(receiver,source,{section},water)==0);

    // No integer-litre transfer occurs before earned q*dt credit reaches 1 L.
    // The credit is fractional, and a blocked/full interval clears it.
    auto fractional_first_litre=[&](const G20WetSection& candidate,double low,double high){
        const double rate=g20_restricted_discharge_lps(source,receiver,{candidate},water);
        assert(rate>=low&&rate<=high);
        double credit=0;Litres cumulative=0;int ticks=0;
        while(cumulative==0&&ticks<20000){
            cumulative+=g20_restricted_flow_amount(source,receiver,{candidate},water,.05,credit);
            ++ticks;assert(credit>=0&&credit<1.0);
        }
        assert(cumulative==1&&ticks>1);
        const int predicted=static_cast<int>(std::ceil(1.0/(rate*.05)));
        assert(std::abs(ticks-predicted)<=1);
        return std::pair<double,int>{rate,ticks};
    };
    const auto credit_01=fractional_first_litre(passage(8.0,.01),.08,.12);
    const auto credit_001=fractional_first_litre(passage(8.0,.003),.008,.012);
    assert(credit_001.second>credit_01.second);
    double residual=.75;
    auto full=tank("full",20000);
    assert(g20_restricted_flow_amount(source,full,{section},water,.05,residual)==0);
    assert(residual==0);
    residual=.75;
    assert(g20_restricted_flow_amount(no_head,receiver,{section},water,.05,residual)==0);
    assert(residual==0);

    Core core;core.add_material(water);core.add_reservoir(source);core.add_reservoir(receiver);
    double credit=0;Litres moved=0;
    for(int i=0;i<1000&&moved==0;++i){
        const auto current=g20_wet_section_area({section},core.reservoir("source").head(),
            core.reservoir("receiver").head(),7,free);
        moved=core.transfer_finite_owners("source","receiver",
            g20_restricted_flow_amount(core.reservoir("source"),core.reservoir("receiver"),
                current.proven_sections,core.material("water"),.05,credit),7);
    }
    assert(moved>0&&core.audit("water").exact());
    std::cout<<"G20_RESTRICTED_FLOW_PASS short_lps="<<short_rate
             <<" long_lps="<<long_rate<<" viscous_lps="<<viscous_rate
             <<" credit_0_1_lps="<<credit_01.first<<" first_litre_ticks_0_1="<<credit_01.second
             <<" credit_0_01_lps="<<credit_001.first<<" first_litre_ticks_0_01="<<credit_001.second
             <<" moved="<<moved<<" ledger=exact\n";
}
