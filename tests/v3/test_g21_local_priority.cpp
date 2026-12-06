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
    static bool offset_pair(double offset,double delta){
        auto a=retained("a",0,0,.20,20);
        auto b=retained("b",.75+offset,0,.20,20);
        a.geometry.slices[0].centers_xz={{0,0},{.375,0}};
        b.geometry.slices[0].centers_xz={{.75+offset,0},{1.125+offset,0}};
        b.geometry.physical_sill=true;b.geometry.spill_head_m=.20;b.g20.refined=true;
        b.geometry.spill_edges.push_back({.75+offset,.20,0,.375,.20,0});
        b.geometry.spill_exits.push_back({.75+offset,.20,0,.375,.20,0});
        b.geometry.spill_paths.push_back({{{.75+offset,.20,0}},{{.375,.20,0}}});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;proof.sill_m=.20;
        proof.flow_area_m2=.04;proof.flow_width_m=.5;b.r14_outlets.push_back(proof);
        index_certified_basin(a);index_certified_basin(b);
        // Thin near-ceiling route, not a generous open box. A lower bed
        // makes the independently deepest endpoints fail.
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y-.185,.28-p.y,.20-std::abs(p.z),p.x+.25,1.6-p.x});
        };
        r14::RevisionCache cache(7);r14::G21OwnerWetWork work;
        auto state=r14::G21WetState::Pending;
        const double ceiling=.20-delta;
        for(int n=0;n<200&&state==r14::G21WetState::Pending;++n){
            cache.next_frame(1800);
            state=g21_local_owner_wet(a,b,{1.5,.20,0},ceiling,7,sdf,cache,work);
        }
        assert(state==r14::G21WetState::Connected&&work.route.passage_upper<ceiling&&work.route.section_radius>0);
        assert(work.fast_probes<800&&work.fallback_probes==0);
        std::cout<<"G21_OFFSET_LOCAL_PROOF offset="<<offset<<" delta="<<delta<<" probes="<<work.fast_probes
            <<" endpoint="<<work.endpoint_probes<<" fallback="<<work.fallback_probes<<"\n";
        return true;
    }
    static bool relay_certified_exterior(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto basin=retained("B",0,0,.20,20);
        basin.geometry.physical_sill=true;basin.geometry.spill_head_m=.20;basin.g20.refined=true;
        basin.geometry.spill_edges.push_back({.375,.30,0,.75,.30,0});
        basin.geometry.spill_exits.push_back({.75,.30,0,3.375,.30,0});
        basin.geometry.spill_paths.push_back({{{0,.20,0}},{{.375,.20,0}},{{.75,.20,0}},{{1.125,.20,0}},{{3.375,.20,0}}});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;proof.sill_m=.20;
        proof.flow_y=.30;proof.flow_area_m2=.04;proof.flow_width_m=.5;basin.r14_outlets.push_back(proof);
        index_certified_basin(basin);insert(w,std::move(basin),20);
        assert(w.install_g20_lips(w.basins_.at("B"),7)==1);
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{return rev==7?std::optional<double>(100.):std::nullopt;};
        Opening feed;feed.id="feed";feed.source=w.primary_id();feed.terrain_revision=7;
        const double rad=equivalent_radius(20);
        feed.throat={-rad-.04,rad+.04,0};feed.exit=feed.throat;feed.outward={1,0,0};
        feed.sill_m=.01;feed.area_m2=2;feed.max_lps=(20.+.1)/.05;feed.target_parcel_litres=20;feed.wet_connection_certified=true;
        w.core_.add_opening(feed);assert(w.core_.step(.05,7,air).parcels_spawned==1);w.core_.close_opening(feed.id);
        const auto original=w.core_.parcels().front();
        assert(original.litres==20);
        SpatialIndex occupied;occupied.insert(original);Rpl2Report report;
        const auto relayed=w.g21_relay_contact(w.basins_.at("B"),0,7,air,occupied,report);
        assert(relayed==original.litres&&w.core_.audit("hydro:water").exact());
        const auto& receipt=w.relay_births().back();
        const double distance=(receipt.birth-receipt.exit).norm();
        assert(receipt.parcel==original.id&&receipt.litres==original.litres&&receipt.departed&&
            std::abs(receipt.exterior.x-3.375)<1e-9);
        assert(w.core_.reservoir("B").litres==20&&w.core_.parcels().size()==1);
        std::cout<<"G21_CERTIFIED_EXTERIOR_RELAY_PASS distance_from_lip="<<distance
            <<" departed=1 ledger=1\n";
        return true;
    }
};
}
int main(){
    if(!G21RuntimeFixture::offset_pair(0,.001085)||!G21RuntimeFixture::offset_pair(.224,.004955)||
       !G21RuntimeFixture::relay_certified_exterior())return 1;
    std::cout<<"G21_LOCAL_PRIORITY_PASS\n";return 0;
}
