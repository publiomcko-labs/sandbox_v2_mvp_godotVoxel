#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
namespace sandbox::rpl {
struct G21RuntimeFixture {
    static Basin make_basin(Id id,double x,double floor,double top,Litres cap){
        Basin b;b.id=std::move(id);b.anchor={x,floor,0};b.bottom_m=floor;
        b.spill_m=top;b.revision=7;b.spacing_m=r14::g20_horizontal_spacing;
        b.g20.initialized=true;b.g20.certified_top_m=top;b.g20.capacity_litres=cap;
        auto& g=b.geometry;g.state="r14_retained_pending";g.bottom_m=floor;
        g.top_m=top;g.spill_head_m=top;g.capacity={{floor,0},{top,cap}};
        sandbox::fluids::DomainFootprint slice;slice.head=top;
        slice.connected_volume=cap;slice.centers_xz={{x,0}};
        g.slices.push_back(slice);index_certified_basin(b);return b;
    }
    static void insert(ReservoirSystem& w,Basin b,Litres mass){
        Reservoir r;r.id=b.id;r.material="hydro:water";r.terrain_revision=7;r.litres=mass;
        std::vector<CapacityPoint> knots;
        for(const auto& p:b.geometry.capacity)knots.push_back({p.head_m,p.litres});
        r.capacity=Capacity(std::move(knots));w.core_.add_reservoir(std::move(r));
        const Id id=b.id;assert(w.basins_.emplace(id,std::move(b)).second);
        w.g21_update_owner_index(id);
    }
    static ReservoirSystem world(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        return ReservoirSystem(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
    }
    // Unit boundary of the spill-volume integrator: the prior prefix and
    // mouth are pre-certified inputs; all new capacity uses actual SDF
    // sampling through G20SpillWork, not an injected capacity curve.
    static bool clearance(bool all_reserved){
        auto w=world();
        auto base=make_basin("B",0,0,.20,84);
        base.geometry.slices.front().centers_xz={{-.375,0},{0,0},{.375,0}};
        index_certified_basin(base);insert(w,base,84);
        insert(w,make_basin("C",.375,.20,.60,56),20);
        insert(w,make_basin("D",-.375,.20,.60,56),20);
        if(all_reserved)insert(w,make_basin("E",0,.20,.60,56),20);
        const auto& old=w.basins_.at("B").geometry;
        r14::G20RuntimeCertificate progress;
        auto& g=progress.geometry;
        g.initialize({0,0,0},0,7);
        g.closed.levels={20};g.search.closed_cm=20;g.search.open_cm=21;
        g.retained=old;
        assert(g.enable_independent_owner_growth());
        r14::G20PhysicalPath mouth;
        mouth.proof.accepted=true;mouth.proof.sill_m=.20;
        mouth.proof.flow_y=.34;mouth.proof.flow_width_m=.3;mouth.proof.flow_area_m2=.024;
        mouth.path={{{0,.34,0}},{{0,.34,.375}}};
        mouth.saddle={0,.34,0,0,.34,.375};mouth.exit={0,.34,.375,0,.34,.75};
        g.opening=mouth;g.open_paths_complete=true;
        auto& spill=progress.spill;spill.mouths.push_back(mouth);spill.highest_flow_y=.34;
        const r14::G20OwnerQuery owners=[&](Vec3 at,double low,double high,double spacing){
            return w.g21_owner_hits("B",at,low,high,spacing,7,Id{},true);
        };
        const auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,1.-p.y,2.-std::abs(p.x),2.-std::abs(p.z)});
        };
        r14::RevisionCache cache(7);bool done=false;
        for(int turn=0;turn<100&&!done;++turn){
            cache.next_frame(1800);done=spill.advance(g,7,sdf,cache,&owners);
            if(spill.reason=="PENDING_G21_PARTITION_CLEARANCE")break;
        }
        assert(spill.ownership_faces.contains("C")&&spill.ownership_faces.contains("D"));
        if(all_reserved){
            assert(!done&&spill.ownership_faces.contains("E")&&
                g.retained.capacity.back().litres==84&&!g.retained.physical_sill);
            std::cout<<"G21_NEGOTIATED_ALL_RESERVED_PASS\n";return true;
        }
        assert(done&&g.retained.physical_sill&&g.retained.capacity.back().litres>84);
        assert(r14_same_retained_prefix(old,g.retained));
        for(const auto& id:{Id("C"),Id("D")})
            assert(!g20_domains_overlap(g.retained,base.spacing_m,w.basins_.at(id).geometry,
                w.basins_.at(id).spacing_m));
        for(std::size_t i=1;i<g.retained.slices.size();++i){
            assert(g.retained.slices[i].centers_xz.size()==1);
            assert(g.retained.slices[i].centers_xz.front().first==0);
        }
        // Publishing a contact is not a flow authorization. Both neighbor
        // receipts survive the same transaction; no duplicate pair.
        w.g21_publish_partition_contacts("B",progress,7);
        w.g21_publish_partition_contacts("B",progress,7);
        assert(w.g21_physical_links_.size()==2);
        for(const auto& [key,link]:w.g21_physical_links_){
            (void)key;assert(link.negotiated_boundary&&link.a_to_b==0&&link.b_to_a==0);
        }
        assert(w.core_.audit("hydro:water").exact());
        std::cout<<"G21_NEGOTIATED_CLEARANCE_PASS old=84 new="<<g.retained.capacity.back().litres
            <<" peers="<<spill.ownership_faces.size()<<" ledger=1\n";return true;
    }
    static bool flow(bool blocked,bool unknown,bool reverse){
        auto w=world();
        insert(w,make_basin("A",0,0,.5,70),reverse?20:60);
        insert(w,make_basin("B",.375,0,.5,70),reverse?60:20);
        const auto before_a=w.core_.reservoir("A").litres;
        const auto before_b=w.core_.reservoir("B").litres;
        w.g21_register_physical_link("A","B",{.1875,.15,0},7,Id{},true);
        w.g21_register_physical_link("B","A",{.1875,.15,0},7,Id{},true);
        assert(w.g21_physical_links_.size()==1);
        const auto sdf=[=](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||(unknown&&std::abs(p.x-.1875)<.08))return std::nullopt;
            double d=std::min({p.y,.8-p.y,1.-std::abs(p.z),p.x+.5,1.-p.x});
            if(blocked)d=std::min(d,std::abs(p.x-.1875)-.035);
            return d;
        };
        for(int n=0;n<100;++n)w.g21_process_physical_links(.05,7,sdf);
        const auto& link=w.g21_physical_links_.begin()->second;
        assert(w.core_.audit("hydro:water").exact()&&w.core_.parcels().empty());
        if(blocked||unknown){
            assert(link.a_to_b==0&&link.b_to_a==0&&
                w.core_.reservoir("A").litres==before_a&&w.core_.reservoir("B").litres==before_b);
        }else{
            assert(reverse?(link.b_to_a>0&&link.a_to_b==0):(link.a_to_b>0&&link.b_to_a==0));
            assert(w.core_.reservoir("A").litres+w.core_.reservoir("B").litres==before_a+before_b);
        }
        std::cout<<"G21_NEGOTIATED_FLOW_PASS solid="<<blocked<<" unknown="<<unknown
            <<" reverse="<<reverse<<" ab="<<link.a_to_b<<" ba="<<link.b_to_a<<" ledger=1\n";
        return true;
    }
    static bool rollback(){
        r14::G20Geometry g;g.initialize({0,0,0},0,7);
        g.closed.levels={20};g.closed.insert_cell({0,0,0});
        g.retained=make_basin("A",0,0,.20,28).geometry;
        g.search.closed_cm=20;g.search.target_cm=40;
        assert(g.enable_independent_owner_growth());
        g.exclusive_checkpoint.emplace(r14::G20Geometry::ExclusiveCutCheckpoint{g.closed,g.retained,g.search});
        g.closed.extend(40);g.retained.capacity.push_back({.40,56});g.retained.top_m=.40;
        assert(g.retry_exclusive_cut());
        assert(g.closed.levels.size()==1&&g.closed.contains_cell({0,0,0})&&
            g.retained.capacity.back().litres==28&&g.search.target_cm==40&&!g.exclusive_checkpoint);
        std::cout<<"G21_NEGOTIATED_ROLLBACK_PASS\n";return true;
    }
};
}
int main(){
    if(!G21RuntimeFixture::clearance(false)||!G21RuntimeFixture::clearance(true)||
       !G21RuntimeFixture::flow(false,false,false)||!G21RuntimeFixture::flow(false,false,true)||
       !G21RuntimeFixture::flow(true,false,false)||!G21RuntimeFixture::flow(false,true,false)||
       !G21RuntimeFixture::rollback())return 1;
    std::cout<<"G21_NEGOTIATED_BOUNDARY_PASS\n";return 0;
}
