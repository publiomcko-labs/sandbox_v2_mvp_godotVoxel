#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static Basin retained(Id id,double x,double floor,double top,Litres litres){
        Basin b;b.id=std::move(id);b.anchor={x,floor,0};b.bottom_m=floor;
        b.spill_m=top;b.revision=7;b.spacing_m=r14::g20_horizontal_spacing;
        b.r14_status="PENDING_G20_DEMAND";b.g20.initialized=true;
        b.g20.state=b.r14_status;b.g20.certified_top_m=top;b.g20.capacity_litres=litres;
        auto& g=b.geometry;g.state="r14_retained_pending";g.bottom_m=floor;
        g.top_m=top;g.spill_head_m=top;g.capacity={{floor,0},{top,litres}};
        sandbox::fluids::DomainFootprint s;s.head=top;s.connected_volume=litres;
        s.centers_xz={{x,0}};g.slices.push_back(s);
        index_certified_basin(b);return b;
    }
    static void insert(ReservoirSystem& w,Basin b,Litres litres){
        Reservoir r;r.id=b.id;r.material="hydro:water";r.terrain_revision=7;
        r.litres=litres;std::vector<CapacityPoint> knots;
        for(const auto& p:b.geometry.capacity)knots.push_back({p.head_m,p.litres});
        r.capacity=Capacity(std::move(knots));w.core_.add_reservoir(r);
        const Id id=b.id;assert(w.basins_.emplace(id,std::move(b)).second);
    }
    static bool exercise(bool overlap){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto b=retained("micro",0,0,.09,4);
        auto candidate=b.geometry;
        candidate.state="r14_spill_bounded";candidate.physical_sill=true;
        candidate.open_boundary=true;candidate.spill_head_m=.10;candidate.top_m=.34;
        candidate.capacity.push_back({.34,101});
        sandbox::fluids::DomainFootprint upper;
        upper.head=.34;upper.connected_volume=101;upper.centers_xz={{0,0}};
        if(overlap){
            auto neighbor=retained("neighbor",.375,.09,.34,30);
            assert(!g20_domains_overlap(b.geometry,b.spacing_m,neighbor.geometry,neighbor.spacing_m));
            upper.centers_xz.emplace_back(.375,0);
            candidate.slices.push_back(upper);
            assert(g20_domains_overlap(candidate,b.spacing_m,neighbor.geometry,neighbor.spacing_m));
            insert(w,std::move(neighbor),10);
        }else{
            // Isolate the other rejection: a newly investigated lower knot
            // is not identical to the committed prefix.
            candidate.capacity[1].litres=5;
            candidate.slices.push_back(upper);
            assert(!r14_same_retained_prefix(b.geometry,candidate));
        }
        candidate.spill_edges.push_back({2,.24,0,2.375,.24,0});
        candidate.spill_exits.push_back({2,.24,0,2.75,.24,0});
        candidate.spill_paths.push_back({{{2,.24,0}},{{2.375,.24,0}},{{2.75,.24,0}}});
        insert(w,std::move(b),4);
        // Inject a completed geometric receipt, not a terrain reproduction.
        // Drive the real owner-demand scheduler and publication transaction.
        auto& progress=w.g20_owner_progress_["micro"];
        progress.selected=true;progress.revision=7;
        progress.geometry.initialize({0,0,0},0,7);
        progress.geometry.retained=candidate;
        progress.geometry.search.closed_cm=9;progress.geometry.search.open_cm=10;
        progress.spill.done=true;
        r14::G20PhysicalPath path;path.proof.accepted=true;path.proof.candidate=0;
        path.proof.sill_m=.10;path.proof.flow_y=.24;path.proof.flow_area_m2=.04;
        path.proof.flow_width_m=.5;path.saddle=candidate.spill_edges[0];
        path.exit=candidate.spill_exits[0];path.path=candidate.spill_paths[0];
        progress.geometry.certified_mouths.push_back(path);
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
            return rev==7?std::optional<double>(100.):std::nullopt;
        };
        for(int i=0;i<8;++i)assert(w.step(.05,7,air).ledger_exact);
        const auto& out=w.basins().at("micro");
        assert(w.core().reservoir("micro").litres==4);
        assert(w.core().reservoir("micro").capacity.maximum()==4);
        assert(!out.geometry.physical_sill&&out.outlets.empty());
        const bool coherent=out.r14_status!="SPILL_CERTIFIED"&&!out.g20.physical_sill&&
            out.g20.capacity_litres==4;
        std::cout<<"G21_MICRO_PUBLICATION case="<<(overlap?"overlap":"prefix")
                 <<" status="<<out.r14_status<<" diagnostic_sill="<<out.g20.physical_sill
                 <<" diagnostic_cap="<<out.g20.capacity_litres<<" operative_cap=4 outlets=0"
                 <<" coherent="<<coherent<<" ledger=1"<<std::endl;
        return coherent;
    }
};
}
int main(){
    const bool prefix=G21RuntimeFixture::exercise(false);
    const bool overlap=G21RuntimeFixture::exercise(true);
    if(!prefix||!overlap){std::cout<<"G21_MICRO_FALSE_PUBLICATION_REPRODUCED\n";return 1;}
    std::cout<<"G21_MICRO_PUBLICATION_PASS\n";return 0;
}
