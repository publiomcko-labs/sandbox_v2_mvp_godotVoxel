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
        constexpr double dt=.05;
        constexpr int original_ticks=100, max_ticks=200;
        // Preserve the original 5s observation, then allow up to 10s.
        // Only a measured positive section and accumulated demand may
        // explain the old failure. No change to solver or geometry.
        const double initial_delta=std::abs(w.core_.reservoir("A").head()-
            w.core_.reservoir("B").head());
        double accumulated=0,initial_rate=0,initial_area=0;
        int first_litre_tick=0;
        for(int n=1;n<=max_ticks;++n){
            const auto pre_a=w.core_.reservoir("A").litres;
            const auto pre_b=w.core_.reservoir("B").litres;
            const double head_a=w.core_.reservoir("A").head();
            const double head_b=w.core_.reservoir("B").head();
            w.g21_process_physical_links(dt,7,sdf);
            const auto& live=w.g21_physical_links_.begin()->second;
            const Litres moved=add_exact(live.a_to_b,live.b_to_a);
            const double rate=.62*live.area*std::sqrt(2*gravity_mps2*std::abs(head_a-head_b))*1000.;
            if(n==1){initial_rate=rate;initial_area=live.area;}
            if(!first_litre_tick)accumulated+=rate*dt;
            const bool first=moved>0&&!first_litre_tick;
            if(first)first_litre_tick=n;
            if(n==1||n==original_ticks||n==max_ticks||first){
                std::cerr<<"G21_NEGOTIATED_FLOW_TRACE solid="<<blocked<<" unknown="<<unknown
                    <<" reverse="<<reverse<<" tick="<<n<<" state="<<live.state
                    <<" head_a="<<head_a<<" head_b="<<head_b<<" area="<<live.area
                    <<" rate_lps="<<rate<<" residual="<<live.residual
                    <<" accumulated_until_first="<<accumulated<<" ab="<<live.a_to_b
                    <<" ba="<<live.b_to_a<<" probes="<<live.probes<<"\n";
            }
            assert(w.core_.audit("hydro:water").exact()&&w.core_.parcels().empty());
            if(blocked||unknown){
                assert(moved==0&&w.core_.reservoir("A").litres==before_a&&
                    w.core_.reservoir("B").litres==before_b);
                continue;
            }
            assert(reverse?live.a_to_b==0:live.b_to_a==0);
            if(!first_litre_tick){
                assert(live.area>0&&live.state=="WET_FRACTIONAL_FLOW");
                assert(std::abs(live.residual-accumulated)<1e-8);
                assert(accumulated<1.0&&w.core_.reservoir("A").litres==pre_a&&
                    w.core_.reservoir("B").litres==pre_b);
            }else if(first){
                assert(accumulated>=1.0&&accumulated-rate*dt<1.0&&moved==1);
                assert(std::abs(live.residual-(accumulated-1.0))<1e-8);
            }
            if(n==original_ticks){
                // Quantitatively reproduce the 5s shortfall, not merely
                // relax the original assertion or increase the rate.
                const double common=.5*20./70.;
                const double radius=.2*(common*.5-r14::g20_cut_margin);
                const double expected_area=.6*radius*radius;
                const double expected_rate=.62*expected_area*std::sqrt(2*gravity_mps2*initial_delta)*1000.;
                assert(std::abs(initial_area-expected_area)<1e-9);
                assert(std::abs(initial_rate-expected_rate)<1e-8);
                assert(moved==0&&live.residual>0&&live.residual<1.0);
                assert(std::abs(live.residual-expected_rate*dt*original_ticks)<1e-8);
                std::cout<<"G21_NEGOTIATED_FRACTIONAL_SHORTFALL_PASS reverse="<<reverse
                    <<" rate_lps="<<initial_rate<<" residual_5s="<<live.residual<<"\n";
            }
        }
        const auto& link=w.g21_physical_links_.begin()->second;
        if(!blocked&&!unknown){
            const int expected_tick=static_cast<int>(std::ceil(1.0/(initial_rate*dt)));
            assert(first_litre_tick==expected_tick&&first_litre_tick>original_ticks&&first_litre_tick<=max_ticks);
            std::cout<<"G21_NEGOTIATED_FIRST_LITRE_PASS reverse="<<reverse
                <<" tick="<<first_litre_tick<<" expected_tick="<<expected_tick<<"\n";
        }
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
    static bool section_reuse(){
        auto run=[](bool reuse){
            auto w=world();
            insert(w,make_basin("A",0,0,.5,70),60);
            insert(w,make_basin("B",.375,0,.5,70),20);
            w.g21_register_physical_link("A","B",{.1875,.15,0},7,Id{},true);
            std::size_t probes=0;
            bool unavailable=false;
            auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
                ++probes;
                if(rev!=7||(unavailable&&std::abs(p.x-.1875)<.08))return std::nullopt;
                return std::min({p.y,.8-p.y,1.-std::abs(p.z),p.x+.5,1.-p.x});
            };
            int first=0;
            for(int n=1;n<=200;++n){
                auto& link=w.g21_physical_links_.begin()->second;
                if(!reuse)link.section_hint.reset();
                w.g21_process_physical_links(.05,7,sdf);
                if(!first&&link.a_to_b>0)first=n;
                assert(w.core_.audit("hydro:water").exact());
            }
            auto& link=w.g21_physical_links_.begin()->second;
            const auto measured=std::make_tuple(probes,first,link.a_to_b,link.residual,link.section_reuses);
            const auto transferred=link.a_to_b;
            // Same revision and heads, but current terrain unloaded.
            // No stale hint may authorize flow or retain fractional demand.
            unavailable=true;
            for(int n=0;n<20;++n){
                if(!reuse)link.section_hint.reset();
                w.g21_process_physical_links(.05,7,sdf);
                assert(link.a_to_b==transferred&&link.residual==0);
            }
            assert(w.core_.audit("hydro:water").exact());
            return measured;
        };
        const auto [cold_probes,cold_tick,cold_mass,cold_residual,cold_hits]=run(false);
        const auto [warm_probes,warm_tick,warm_mass,warm_residual,warm_hits]=run(true);
        const bool ok=warm_probes<=cold_probes&&warm_hits>0&&cold_hits==0&&
            cold_tick==warm_tick&&cold_mass==warm_mass&&
            std::abs(cold_residual-warm_residual)<1e-9&&warm_mass>0;
        std::cout<<"G21_R7_D_SECTION_REUSE "<<ok<<" baseline_probes="<<cold_probes
            <<" candidate_probes="<<warm_probes<<" hits="<<warm_hits
            <<" first="<<warm_tick<<" litres="<<warm_mass<<" ledger=1\n";
        return ok;
    }
    static bool frontier_resume(){
        // Reduced receipt of a radius64 completed nonjoint owner cut.
        // The verified flat edge has no physical crest. Lower bound
        // already one centimetre away, so direct paging is required.
        r14::G20Geometry g;g.initialize({0,0,0},0,7);
        g.closed.levels={10};g.closed.insert_cell({0,0,0});g.closed.seed_done=true;g.closed.done=true;
        g.retained=make_basin("A",0,0,.10,14).geometry;
        g.search.closed_cm=10;g.search.target_cm=11;
        assert(g.enable_independent_owner_growth());
        g.active_cm=11;g.trial=g.closed;g.trial.extend(11);
        g.trial.clear_graph();g.trial.radius=64;g.trial.seed_done=true;g.trial.done=true;
        const sandbox::fluids::DomainCell inside{64,1,0},outside{65,1,0};
        g.trial.insert_cell(inside);g.trial.frontier.emplace_back(inside,outside);
        g.exterior.index=1; // prior complete negative physical profile
        auto flat=[](Vec3 p,std::uint64_t)->std::optional<double>{return p.y;};
        r14::RevisionCache cache(7);
        bool admitted=false;
        for(int n=0;n<8;++n){
            cache.next_frame(1800);
            const auto v=g.advance(7,flat,cache);
            if(v==r14::CutVerdict::Closed||v==r14::CutVerdict::PhysicalOpen)return false;
            if(g.trial.contains_cell(outside)){admitted=true;break;}
        }
        const bool ok=admitted&&g.trial.horizontal_waves>0&&g.search.closed_cm==10&&
            g.search.open_cm==-1&&g.retained.capacity.back().litres==14&&!g.retained.physical_sill;
        std::cout<<"G21_R7_D_FRONTIER_RESUME "<<ok<<" waves="<<g.trial.horizontal_waves
            <<" edges="<<g.trial.horizontal_edges<<" old_volume="<<g.retained.capacity.back().litres<<"\n";
        return ok;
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
    std::cout<<std::unitbuf;
    if(!G21RuntimeFixture::clearance(false)||!G21RuntimeFixture::clearance(true)||
       !G21RuntimeFixture::flow(false,false,false)||!G21RuntimeFixture::flow(false,false,true)||
       !G21RuntimeFixture::flow(true,false,false)||!G21RuntimeFixture::flow(false,true,false)||
       !G21RuntimeFixture::section_reuse()||!G21RuntimeFixture::frontier_resume()||
       !G21RuntimeFixture::rollback())return 1;
    std::cout<<"G21_NEGOTIATED_BOUNDARY_PASS\n";return 0;
}
