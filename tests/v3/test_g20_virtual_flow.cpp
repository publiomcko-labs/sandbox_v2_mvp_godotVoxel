#include "fluids/g20_virtual_flow.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
using namespace sandbox::rpl::r14;
int main(){
    DomainCertificate a,b;a.virtual_partition=true;b.virtual_partition=true;
    a.virtual_faces.push_back({{-0.1875,0.099,0.1875},{0.1875,0.099,0.1875},0,0.1});
    b.virtual_faces.push_back({{0.1875,0.099,0.1875},{-0.1875,0.099,0.1875},0,0.1});
    const auto sections=g20_match_virtual_faces(a,b,0.375);
    assert(sections.size()==1);
    Core c;c.add_material({"water",1000,1});c.add_material({"lava",3000,15});
    Reservoir first;first.id="a";first.material="water";first.terrain_revision=7;
    first.capacity=Capacity({{0,0},{0.2,2000}});first.litres=1500;
    auto second=first;second.id="b";second.litres=500;
    auto third=second;third.id="lava";third.material="lava";
    c.add_reservoir(first);c.add_reservoir(second);c.add_reservoir(third);
    auto free=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return p.y;
    };
    auto wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
        if(std::abs(p.x)<0.08)return -1.0;
        return p.y;
    };
    assert(g20_wet_section_area(sections,0.15,0.05,7,wall).state==GeometryState::Solid);
    assert(g20_wet_section_area(sections,0.15,0.05,8,free).state==GeometryState::Unknown);
    assert(g20_wet_section_area(sections,0.15,0.0,7,free).area_m2==0);
    assert(c.transfer_finite_owners("a","lava",100,7)==0);
    double fraction=0;
    Litres transferred=0;
    for(int i=0;i<5000;++i){
        const auto& ra=c.reservoir("a");const auto& rb=c.reservoir("b");
        const auto proof=g20_wet_section_area(sections,ra.head(),rb.head(),7,free);
        assert(proof.state==GeometryState::Free && proof.area_m2>0);
        const Litres want=g20_restricted_flow_amount(ra,rb,
            proof.proven_sections,c.material("water"),0.05,fraction);
        transferred+=c.transfer_finite_owners("a","b",want,7);
        assert(c.audit("water").exact()&&c.audit("lava").exact());
        assert(ra.head()>=rb.head());
        if(g20_equalization_limit(ra,rb)==0)break;
    }
    assert(transferred==500 && c.parcels().empty());
    assert(c.reservoir("a").litres==1000 && c.reservoir("b").litres==1000);
    std::cout<<"G20_3_DIRECT_VIRTUAL_TRANSFER_PASS litres="<<transferred<<" no_parcels=1\n";
}
