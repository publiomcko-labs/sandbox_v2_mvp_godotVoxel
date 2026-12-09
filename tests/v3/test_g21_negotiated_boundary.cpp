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

    static bool prism_boundary(){
        auto w=world();
        auto a=make_basin("A",0,0,.5,210);
        a.geometry.slices.front().centers_xz={{0,-.375},{0,0},{0,.375}};
        index_certified_basin(a);insert(w,a,100);
        auto b=make_basin("B",.375,0,.5,210);
        b.geometry.slices.front().centers_xz={{.375,-.375},{.375,0},{.375,.375}};
        index_certified_basin(b);insert(w,b,100);
        const auto* plane=w.g21_active_prism("A","B",7);
        assert(plane&&plane->axis==0&&plane->negative&&std::abs(plane->coordinate-.1875)<1e-9);
        const auto* reciprocal=w.g21_active_prism("B","A",7);
        assert(reciprocal&&!reciprocal->negative&&reciprocal->coordinate==plane->coordinate);
        const auto probe=[&](const Id& owner,Vec3 p,bool reserve=true){
            return w.g21_owner_hits(owner,p,0,.20,.375,7,Id{},reserve);
        };
        // No actual peer column here: the old cell-only rule admitted
        // the wrapping arm. Both negotiated owners now reject it.
        const auto around=probe("A",{.75,.15,2.25});
        assert(around.size()==1&&around.front().logical_partition&&
               around.front().prism_overlap&&!around.front().usable);
        const auto reverse=probe("B",{-.375,.15,2.25});
        assert(reverse.size()==1&&reverse.front().logical_partition);
        assert(probe("A",{-.375,.15,2.25}).empty());
        assert(probe("A",{.75,.15,2.25},false).empty());
        // A stale in-flight publication cannot bypass the live plane,
        // even if it avoids every individual column of its peer.
        auto wrap=a.geometry;
        wrap.slices.front().centers_xz.push_back({.75,2.25});
        assert(!g20_domains_overlap(wrap,.375,b.geometry,.375));
        assert(w.g21_prism_growth_blockers("A",wrap,.375,7).contains("B"));
        // A measured extension on the owner side remains possible.
        auto legal=a.geometry;legal.slices.front().centers_xz.push_back({-.375,2.25});
        assert(w.g21_prism_growth_blockers("A",legal,.375,7).empty());
        // Real flood on known air: a logical hit is retained as an
        // ownership frontier, not a SDF obstruction or physical mouth.
        r14::G20Flood flood;flood.anchor=a.anchor;flood.bottom=0;flood.levels={20};
        flood.radius=8;
        const r14::G20OwnerQuery owners=[&](Vec3 p,double low,double high,double spacing){
            return w.g21_owner_hits("A",p,low,high,spacing,7,Id{},true);
        };
        const auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,.8-p.y,2.8-std::abs(p.x),2.8-std::abs(p.z)});
        };
        r14::RevisionCache cache(7);
        for(int turn=0;turn<300&&!flood.done;++turn){
            cache.next_frame(1800);flood.advance(7,sdf,cache,280,&owners);
        }
        assert(flood.done&&flood.node_count()>1);
        std::size_t logical=0;
        for(const auto& cell:flood.all_cells())assert(flood.world(cell).x+.1875<=.1875+1e-7);
        for(const auto& face:flood.owner_frontier)if(face.receipt.logical_partition){
            assert(!face.known_connection&&!face.receipt.usable);++logical;
        }
        assert(logical>0);
        // Peer growth changes its generation, not the agreed plane.
        auto& live=w.basins_.at("B");
        live.geometry.slices.front().centers_xz.push_back({.75,0});
        index_certified_basin(live);w.g21_update_owner_index("B");
        const auto* stable=w.g21_active_prism("A","B",7);
        assert(stable&&stable->coordinate==.1875);
        assert(!w.g21_active_prism("A","B",8));
        assert(w.core_.audit("hydro:water").exact());
        // A vertically stacked, nonoverlapping pair is not separated by
        // an invented horizontal ownership negotiation.
        auto stacked=world();
        insert(stacked,make_basin("L",0,0,.2,28),14);
        insert(stacked,make_basin("U",0,.3,.6,42),14);
        assert(!stacked.g21_active_prism("L","U",7));
        std::cout<<"G21_R8_PRISM_BOUNDARY_PASS logical="<<logical<<" ledger=1\n";return true;
    }

    static bool prism_formation(){
        auto w=world();
        auto peer=make_basin("peer",.75,0,.20,28);
        insert(w,peer,14);
        auto candidate=make_basin("candidate",0,0,.20,84);
        // Disjoint individual cells, but the bounding volume encloses
        // the peer: reproduces the interlocking birth missed by R7.
        candidate.geometry.slices.front().centers_xz={{0,0},{1.5,0},{1.5,.375}};
        index_certified_basin(candidate);
        const auto envelope=w.g21_prism_box(candidate);
        assert(envelope&&!g20_domains_overlap(candidate.geometry,.375,peer.geometry,.375));
        assert(w.g21_formation_prism_conflict(*envelope,w.basins_.at("peer"),7));
        const auto separated=make_basin("separate",1.5,0,.20,28);
        assert(!w.g21_formation_prism_conflict(*w.g21_prism_box(separated),w.basins_.at("peer"),7));
        const auto stacked=make_basin("stacked",.75,.30,.50,28);
        assert(!w.g21_formation_prism_conflict(*w.g21_prism_box(stacked),w.basins_.at("peer"),7));
        // Exercise the production formation transaction: real retained
        // parcel, deliberately injected completed conflicting receipt.
        // The test never creates a downstream owner by box geometry.
        auto floor=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,1.5-p.y,3.-std::abs(p.x),2.-std::abs(p.z)});
        };
        Opening feed;feed.id="prism_feed";feed.source=w.primary_id();
        feed.terrain_revision=7;feed.throat={0,.85,0};feed.exit=feed.throat;
        feed.outward={0,-1,0};feed.sill_m=.25;feed.area_m2=.09;
        feed.max_lps=20;feed.target_parcel_litres=3;feed.wet_connection_certified=true;
        w.core_.add_opening(feed);
        assert(w.motion_.step(.05,7,floor).emission.parcels_spawned==1);
        w.core_.close_opening(feed.id);
        for(int n=0;n<300&&!w.motion_.retention_candidate(w.core_.parcels().front().id);++n)
            w.motion_.step(.05,7,floor);
        assert(w.core_.parcels().size()==1);
        const auto p=w.core_.parcels().front();
        assert(w.motion_.retention_candidate(p.id));
        const auto at=w.motion_.state(p.id).retention.current;
        assert(std::abs(at.x)<.05&&std::abs(at.z)<.05);
        const auto key=ReservoirSystem::R14Key{static_cast<std::int32_t>(std::floor(at.x/4.0)),
            static_cast<std::int32_t>(std::floor(at.y/3.0)),
            static_cast<std::int32_t>(std::floor(at.z/4.0)),7};
        auto& progress=w.r14_incremental_[key];progress.selected=true;progress.revision=7;
        progress.geometry.initialize(candidate.anchor,0,7);
        progress.geometry.retained=candidate.geometry;progress.geometry.last=r14::CutVerdict::Closed;
        progress.bed.known=true;progress.bed.bottom_m=0;
        w.r14_witness_origins_[key]=p.position_m;w.r14_pending_keys_.insert(key);w.tick_=100;
        assert(w.step(.05,7,floor).ledger_exact);
        assert(w.basins_.size()==1&&w.core_.reservoir("peer").litres==14&&
            w.core_.audit("hydro:water").parcels==p.litres);
        assert(w.survey_reasons().at("g21_formation_prism_conflict")==1);
        assert(w.g21_formation_conflicts().empty()); // no fictitious cell receipt
        // Candidate growth across a corner which has not negotiated a
        // plane must not produce a new intersecting envelope either.
        auto diagonal=world();
        auto a=make_basin("A",0,0,.2,28);
        auto b=make_basin("B",.75,0,.2,28);b.anchor.z=.75;
        b.geometry.slices.front().centers_xz={{.75,.75}};
        index_certified_basin(b);insert(diagonal,a,14);insert(diagonal,b,14);
        assert(!diagonal.g21_active_prism("A","B",7));
        auto wrap=a.geometry;wrap.slices.front().centers_xz.push_back({1.5,1.5});
        assert(!g20_domains_overlap(wrap,.375,b.geometry,.375));
        assert(diagonal.g21_prism_growth_blockers("A",wrap,.375,7).contains("B"));
        std::cout<<"G21_R8_FORMATION_PRISM_PASS mobile="<<p.litres<<" ledger=1\n";return true;
    }

    static bool prism_migration(bool wet_conflict,bool dirty,bool missing_graph){
        auto w=world();
        const auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,1.-p.y,4.-std::abs(p.x),4.-std::abs(p.z)});
        };
        // Construct a known-connected L-shaped measured graph on the
        // left below .20; its upper dry arm goes around the right owner.
        // Use the actual G20 volume integrator on those SDF samples.
        r14::G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
        progress.geometry.initialize({0,0,0},0,7);
        auto& g=progress.geometry;auto& f=g.closed;
        f.levels={20,40};f.seed_done=true;f.done=true;
        const sandbox::fluids::DomainCell root{0,0,0},up{0,1,0},side{0,1,1},far{1,1,1},end{2,1,1};
        f.insert_cell(root);
        for(const auto& [child,parent]:std::vector<std::pair<sandbox::fluids::DomainCell,sandbox::fluids::DomainCell>>{
            {up,root},{side,up},{far,side},{end,far}}){
            f.insert_cell(child);f.set_parent(child,parent);
        }
        r14::G20VolumeCursor volume;r14::RevisionCache cache(7);
        bool measured=false;
        for(int n=0;n<20&&!measured;++n){cache.next_frame(1800);measured=volume.advance(f,0,7,sdf,cache);}
        assert(measured);volume.commit(f,g.retained);
        g.search.closed_cm=40;g.search.target_cm=50;
        assert(g.retained.capacity.size()==3&&g.enable_independent_owner_growth());
        auto a=make_basin("A",0,0,.4,g.retained.capacity.back().litres);
        a.geometry=g.retained;index_certified_basin(a);
        const Litres stored=wet_conflict?a.geometry.capacity.back().litres:
            a.geometry.capacity[1].litres/2;
        insert(w,a,stored);
        if(!missing_graph)w.g20_owner_progress_.emplace("A",std::move(progress));
        // B is lower and does not overlap any cell of the dry arm. Its
        // vertical envelope does intersect A's bounding box.
        auto b=make_basin("B",.75,0,.2,28);
        insert(w,b,14);
        const auto full_a=w.g21_prism_box(w.basins_.at("A")),full_b=w.g21_prism_box(w.basins_.at("B"));
        assert(full_a&&full_b&&w.g21_prism_overlap(*full_a,*full_b));
        assert(!g20_domains_overlap(a.geometry,.375,b.geometry,.375));
        assert(w.g21_prism_migrations_.size()==1);
        if(dirty)w.dirty_basins_.insert("B");
        const auto head=w.core_.reservoir("A").head();
        const auto cap=w.core_.reservoir("A").capacity.maximum();
        const auto gen=w.basins_.at("A").surface_generation;
        w.tick_=20;w.g21_process_prism_migrations(7,sdf);
        const bool expect=!wet_conflict&&!dirty&&!missing_graph;
        const auto& live=w.basins_.at("A");
        assert(w.core_.audit("hydro:water").exact()&&w.core_.parcels().empty()&&w.basins_.size()==2);
        assert(w.core_.reservoir("A").litres==stored&&w.core_.reservoir("B").litres==14&&
            std::abs(w.core_.reservoir("A").head()-head)<1e-8);
        if(expect){
            assert(w.g21_prism_migrations_.empty());
            assert(live.geometry.top_m==.20&&live.geometry.capacity.back().litres==a.geometry.capacity[1].litres);
            assert(live.surface_generation>gen&&w.g21_active_prism("A","B",7));
            assert(!w.g21_prism_overlap(*w.g21_prism_box(live),*full_b));
            const auto& resumed=w.g20_owner_progress_.at("A").geometry;
            assert(resumed.closed.node_count()==1&&resumed.independent_owner_growth&&
                resumed.search.retained_cm()==20&&resumed.search.target_cm>20);
            assert(!live.geometry.physical_sill&&live.outlets.empty());
        }else{
            assert(live.surface_generation==gen&&w.core_.reservoir("A").capacity.maximum()==cap&&
                !w.g21_active_prism("A","B",7)&&w.g21_prism_migrations_.size()==1);
            const auto count=w.survey_reasons_.contains("g21_prism_migration_unproved")?
                w.survey_reasons_.at("g21_prism_migration_unproved"):0;
            w.tick_=40;w.g21_process_prism_migrations(7,sdf);
            assert((w.survey_reasons_.contains("g21_prism_migration_unproved")?
                w.survey_reasons_.at("g21_prism_migration_unproved"):0)==count);
        }
        std::cout<<"G21_R8_DRY_PRISM_MIGRATION_PASS migrated="<<expect
            <<" wet="<<wet_conflict<<" dirty="<<dirty<<" missing_graph="<<missing_graph
            <<" capacity_before="<<cap<<" capacity_after="<<w.core_.reservoir("A").capacity.maximum()
            <<" ledger=1\n";
        return true;
    }

    static bool wet_prism_migration(int mode){
        auto w=world();
        using Cell=sandbox::fluids::DomainCell;
        const auto free=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,1.-p.y,4.-std::abs(p.x),4.-std::abs(p.z)});
        };
        // Both old graphs are real measured L-shaped paths at .20m,
        // with disjoint cells but interlocked envelopes. The plane
        // should re-label one cell to B, preserving the complete wet
        // footprint union. Fixture supplies graph topology explicitly.
        auto install=[&](const Id& id,double x,const std::vector<Cell>& nodes){
            r14::G20RuntimeCertificate proof;proof.selected=true;proof.revision=7;
            proof.geometry.initialize({x,0,0},0,7);
            auto& g=proof.geometry;auto& f=g.closed;
            f.levels={20};f.seed_done=true;f.done=true;
            for(std::size_t i=0;i<nodes.size();++i){
                f.insert_cell(nodes[i]);if(i)f.set_parent(nodes[i],nodes[i-1]);
            }
            r14::RevisionCache cache(7);cache.next_frame(1800);
            r14::G20VolumeCursor volume;
            assert(volume.advance(f,0,7,free,cache));volume.commit(f,g.retained);
            g.search.closed_cm=20;g.search.target_cm=30;
            assert(g.enable_independent_owner_growth());
            auto owner=make_basin(id,x,0,.20,g.retained.capacity.back().litres);
            owner.geometry=g.retained;index_certified_basin(owner);
            const Litres mass=owner.geometry.capacity.back().litres;
            insert(w,owner,(mode==3&&id=="B")?mass-2:mass);
            w.g20_owner_progress_.emplace(id,std::move(proof));
        };
        install("A",0,{{0,0,0},{0,0,1},{1,0,1},{2,0,1}});
        install("B",.75,{{0,0,0},{-1,0,0},{-1,0,-1},{-2,0,-1}});
        const auto& a=w.basins_.at("A");const auto& b=w.basins_.at("B");
        assert(w.g21_prism_overlap(*w.g21_prism_box(a),*w.g21_prism_box(b)));
        assert(!g20_domains_overlap(a.geometry,.375,b.geometry,.375));
        const auto ma=w.core_.reservoir("A").litres,mb=w.core_.reservoir("B").litres;
        const auto ha=w.core_.reservoir("A").head(),hb=w.core_.reservoir("B").head();
        const auto gen_a=a.surface_generation,gen_b=b.surface_generation;
        const auto physical_before=w.g21_physical_direct_litres_;
        const auto sampler=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(p.x>.20&&p.z>.13&&p.z<.24){
                if(mode==1)return -1.;
                if(mode==2)return std::nullopt;
            }
            return free(p,rev);
        };
        w.tick_=20;w.g21_process_prism_migrations(7,sampler);
        const bool success=mode==0;
        assert(w.core_.audit("hydro:water").exact()&&w.core_.parcels().empty()&&w.basins_.size()==2);
        assert(add_exact(w.core_.reservoir("A").litres,w.core_.reservoir("B").litres)==add_exact(ma,mb));
        assert(std::abs(w.core_.reservoir("A").head()-ha)<1e-7&&
            std::abs(w.core_.reservoir("B").head()-hb)<1e-7);
        assert(w.g21_physical_direct_litres_==physical_before);
        if(success){
            const auto* plane=w.g21_active_prism("A","B",7);
            assert(plane&&plane->axis==0&&std::abs(plane->coordinate-.1875)<1e-7);
            assert(!w.g21_prism_overlap(*w.g21_prism_box(a),*w.g21_prism_box(b)));
            assert(w.g21_prism_migrations_.empty()&&w.g21_physical_links_.contains({"A","B"}));
            // Tie between two grid cuts is resolved toward the smaller
            // coordinate. Both participants now have a different mass.
            assert(w.core_.reservoir("A").litres!=ma&&w.core_.reservoir("B").litres!=mb);
            assert(w.g20_owner_progress_.at("A").geometry.independent_owner_growth&&
                   w.g20_owner_progress_.at("B").geometry.independent_owner_growth);
        }else{
            assert(w.core_.reservoir("A").litres==ma&&w.core_.reservoir("B").litres==mb&&
                a.surface_generation==gen_a&&b.surface_generation==gen_b&&
                w.g21_prism_migrations_.size()==1&&!w.g21_active_prism("A","B",7));
            if(mode==2){
                assert(w.survey_reasons_.at("g21_prism_wet_migration_pending_sdf")==1);
                w.tick_=40;w.g21_process_prism_migrations(7,free);
                assert(w.basins_.at("A").surface_generation==gen_a);
                w.tick_=220;w.g21_process_prism_migrations(7,free);
                assert(w.g21_prism_migrations_.empty()&&w.core_.audit("hydro:water").exact());
            }
        }
        std::cout<<"G21_R8_WET_PRISM_MIGRATION_PASS mode="<<mode<<" migrated="<<success
            <<" old_a="<<ma<<" new_a="<<w.core_.reservoir("A").litres
            <<" old_b="<<mb<<" new_b="<<w.core_.reservoir("B").litres<<" ledger=1\n";
        return true;
    }

    static bool prism_face_flow(){
        struct Receipt {double area=0;std::size_t sections=0,probes=0;Litres moved=0;};
        auto run=[](int mode,bool reverse){
            auto w=world();
            for(const auto& id:{Id("A"),Id("B")}){
                auto owner=make_basin(id,id=="A"?0.:.375,0,.5,350);
                const double x=owner.anchor.x;
                owner.geometry.slices.front().centers_xz={{x,-.75},{x,-.375},{x,0},{x,.375},{x,.75}};
                index_certified_basin(owner);
                insert(w,owner,(id=="A")!=reverse?300:100);
            }
            assert(w.g21_active_prism("A","B",7));
            w.g21_register_physical_link("A","B",{.1875,.1,0},7,Id{},true);
            w.g21_register_physical_link("B","A",{.1875,.1,0},7,Id{},true);
            bool missing=false;
            const auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
                if(rev!=7||((missing||mode==4)&&std::abs(p.x-.1875)<.08)||
                   (mode==2&&p.z>.15&&std::abs(p.x-.1875)<.08))return std::nullopt;
                double d=std::min({p.y,.8-p.y,1.5-std::abs(p.z),p.x+.5,1.-p.x});
                if(mode==1)d=std::min(d,std::max(std::abs(p.x-.1875)-.025,.15-p.z));
                if(mode==3)d=std::min(d,std::abs(p.x-.1875)-.012);
                return d;
            };
            const auto start_a=w.core_.reservoir("A").litres;
            const auto start_b=w.core_.reservoir("B").litres;
            Receipt result;
            for(int n=0;n<20;++n){
                w.g21_process_physical_links(.05,7,sdf);
                const auto& link=w.g21_physical_links_.begin()->second;
                if(n==0){
                    result.area=link.area;result.sections=link.prism_sections.size();
                    result.probes=static_cast<std::size_t>(link.probes);
                    double sum=0;
                    for(std::size_t i=0;i<link.prism_sections.size();++i){
                        const auto& section=link.prism_sections[i];
                        sum+=.5*section.width_m*(section.high_m-section.low_m)*.6;
                        assert(section.a.x==0&&section.b.x==.375);
                        assert(section.high_m<=std::min(.5*start_a/350.,.5*start_b/350.));
                        for(std::size_t j=0;j<i;++j){
                            const auto& other=link.prism_sections[j];
                            const bool separated_z=std::abs(section.a.z-other.a.z)>=
                                .25*(section.width_m+other.width_m)-1e-7;
                            const bool separated_y=section.low_m>=other.high_m-1e-7||
                                other.low_m>=section.high_m-1e-7;
                            assert(separated_z||separated_y);
                        }
                    }
                    if(!link.prism_sections.empty())assert(std::abs(sum-result.area)<1e-10);
                    assert(result.probes<=1800+360); // bounded tube and legacy fallback samples
                }
                assert(w.core_.audit("hydro:water").exact()&&w.core_.parcels().empty());
                assert(reverse?link.a_to_b==0:link.b_to_a==0);
                assert(w.core_.reservoir("A").litres+w.core_.reservoir("B").litres==start_a+start_b);
                assert(reverse?w.core_.reservoir("B").head()>=w.core_.reservoir("A").head():
                    w.core_.reservoir("A").head()>=w.core_.reservoir("B").head());
            }
            const auto& live=w.g21_physical_links_.begin()->second;
            result.moved=reverse?live.b_to_a:live.a_to_b;
            // Residency loss at unchanged revision must revoke every
            // positive strip before any further integer debit.
            if(mode==0){
                missing=true;
                for(int n=0;n<5;++n){
                    w.g21_process_physical_links(.05,7,sdf);
                    assert((reverse?live.b_to_a:live.a_to_b)==result.moved);
                    assert(live.area==0&&live.prism_sections.empty()&&live.residual==0);
                }
                assert(w.core_.audit("hydro:water").exact());
            }
            std::cout<<"G21_R8_PRISM_FACE_FLOW mode="<<mode<<" reverse="<<reverse
                <<" sections="<<result.sections<<" area="<<result.area
                <<" probes="<<result.probes<<" moved="<<result.moved<<" ledger=1\n";
            return result;
        };
        const auto open=run(0,false),reverse=run(0,true),partial=run(1,false);
        const auto unknown=run(2,false),solid=run(3,false),missing=run(4,false);
        const double legacy=.6*std::pow(.2*(.5*100./350.*.5-r14::g20_cut_margin),2);
        assert(open.sections==5&&open.area>5*legacy&&open.moved>0);
        assert(reverse.sections==open.sections&&std::abs(reverse.area-open.area)<1e-10&&
            reverse.moved==open.moved);
        assert(partial.sections>0&&partial.sections<open.sections&&partial.area>0&&partial.area<open.area);
        assert(unknown.sections>0&&unknown.sections<open.sections&&unknown.area>0&&unknown.area<open.area);
        assert(solid.area==0&&solid.moved==0&&solid.sections==0);
        assert(missing.area==0&&missing.moved==0&&missing.sections==0);
        std::cout<<"G21_R8_PRISM_FACE_AREA_PASS old_single="<<legacy<<" multi="<<open.area
            <<" ratio="<<open.area/legacy<<" ledger=1\n";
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
    std::cout<<std::unitbuf;
    if(!G21RuntimeFixture::clearance(false)||!G21RuntimeFixture::clearance(true)||
       !G21RuntimeFixture::flow(false,false,false)||!G21RuntimeFixture::flow(false,false,true)||
       !G21RuntimeFixture::flow(true,false,false)||!G21RuntimeFixture::flow(false,true,false)||
       !G21RuntimeFixture::section_reuse()||!G21RuntimeFixture::frontier_resume()||
       !G21RuntimeFixture::prism_boundary()||!G21RuntimeFixture::prism_formation()||
       !G21RuntimeFixture::prism_migration(false,false,false)||
       !G21RuntimeFixture::prism_migration(true,false,false)||
       !G21RuntimeFixture::prism_migration(false,true,false)||
       !G21RuntimeFixture::prism_migration(false,false,true)||
       !G21RuntimeFixture::wet_prism_migration(0)||
       !G21RuntimeFixture::wet_prism_migration(1)||
       !G21RuntimeFixture::wet_prism_migration(2)||
       !G21RuntimeFixture::wet_prism_migration(3)||
       !G21RuntimeFixture::prism_face_flow()||
       !G21RuntimeFixture::rollback())return 1;
    std::cout<<"G21_NEGOTIATED_BOUNDARY_PASS\n";return 0;
}
