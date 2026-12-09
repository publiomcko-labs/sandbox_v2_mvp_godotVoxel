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
    static bool formation_clearance(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto neighbor=retained("neighbor",.75,-.6,-.2,40);
        auto& g=neighbor.geometry;
        g.state="r14_spill_bounded";g.physical_sill=true;g.open_boundary=true;
        g.spill_head_m=-.2;g.top_m=.30;g.capacity.push_back({.30,100});
        sandbox::fluids::DomainFootprint clearance;
        clearance.head=.30;clearance.connected_volume=100;clearance.centers_xz={{0,0}};
        g.slices.push_back(clearance);
        g.spill_edges.push_back({2,.1,0,2.375,.1,0});
        g.spill_exits.push_back({2,.1,0,2.75,.1,0});
        g.spill_paths.push_back({{{2,.1,0}},{{2.375,.1,0}},{{2.75,.1,0}}});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;proof.sill_m=-.2;
        proof.flow_y=.1;proof.flow_area_m2=.04;proof.flow_width_m=.5;
        neighbor.r14_outlets.push_back(proof);neighbor.g20.refined=true;
        neighbor.g20.physical_sill=true;neighbor.spill_m=-.2;
        index_certified_basin(neighbor);insert(w,std::move(neighbor),40);
        assert(w.install_g20_lips(w.basins_.at("neighbor"),7)==1);
        const auto& installed=w.basins_.at("neighbor");
        assert(w.g21_formation_retention_top(installed,7)==-.2);
        assert(std::isinf(w.g21_formation_retention_top(installed,8)));
        w.dirty_basins_.insert("neighbor");
        assert(std::isinf(w.g21_formation_retention_top(installed,7)));
        w.dirty_basins_.erase("neighbor");
        const auto mouth_id=installed.outlets.front();
        const auto original_mouth=w.core_.opening(mouth_id).geometry;
        w.core_.suspend_opening_unknown(mouth_id);
        assert(std::isinf(w.g21_formation_retention_top(installed,7)));
        w.core_.close_opening(mouth_id);
        assert(std::isinf(w.g21_formation_retention_top(installed,7)));
        w.core_.recertify_opening(original_mouth);
        w.r14_uncrossed_invalid_.insert(mouth_id);
        assert(std::isinf(w.g21_formation_retention_top(installed,7)));
        w.r14_uncrossed_invalid_.erase(mouth_id);
        assert(w.g21_formation_retention_top(installed,7)==-.2);

        auto floor=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::max(p.y,std::min(p.x-.5,p.y+.6));
        };
        Opening feed;feed.id="formation_feed";feed.source=w.primary_id();
        feed.terrain_revision=7;feed.throat={0,.85,0};feed.exit=feed.throat;
        feed.outward={0,-1,0};feed.sill_m=.25;feed.area_m2=.09;
        feed.max_lps=20;feed.target_parcel_litres=3;feed.wet_connection_certified=true;
        w.core_.add_opening(feed);
        assert(w.motion_.step(.05,7,floor).emission.parcels_spawned==1);
        w.core_.close_opening(feed.id);
        for(int n=0;n<200&&!w.motion_.retention_candidate(w.core_.parcels().front().id);++n)
            w.motion_.step(.05,7,floor);
        assert(w.core_.parcels().size()==1);
        const auto parcel=w.core_.parcels().front();
        assert(w.motion_.retention_candidate(parcel.id));
        const auto at=w.motion_.state(parcel.id).retention.current;
        auto pocket=retained("candidate",at.x,0,.10,8);
        pocket.anchor.z=at.z;pocket.geometry.slices[0].centers_xz={{at.x,at.z}};
        index_certified_basin(pocket);
        const auto& owned=w.basins_.at("neighbor");
        assert(g20_domains_overlap(pocket.geometry,pocket.spacing_m,owned.geometry,owned.spacing_m));
        assert(!g20_domains_overlap(pocket.geometry,pocket.spacing_m,owned.geometry,owned.spacing_m,
                                    pocket.geometry.top_m,owned.geometry.spill_head_m));
        assert(!g20_parcel_contact(owned,parcel,w.core().reservoir("neighbor").head(),7,floor));
        assert(g20_parcel_contact(pocket,parcel,pocket.geometry.top_m,7,floor));
        const auto key=ReservoirSystem::R14Key{static_cast<std::int32_t>(std::floor(at.x/4.0)),
            static_cast<std::int32_t>(std::floor(at.y/3.0)),
            static_cast<std::int32_t>(std::floor(at.z/4.0)),7};
        auto& progress=w.r14_incremental_[key];progress.selected=true;progress.revision=7;
        progress.geometry.initialize(pocket.anchor,0,7);
        progress.geometry.retained=pocket.geometry;progress.geometry.last=r14::CutVerdict::Closed;
        progress.bed.known=true;progress.bed.bottom_m=0;
        w.r14_pending_keys_.insert(key);w.tick_=100;
        const auto report=w.step(.05,7,floor);
        assert(report.ledger_exact);
        const bool formed=w.basins().size()==2&&w.core().parcels().empty();
        std::cout<<"G21_FORMATION_DRY_OVERLAP formed="<<formed
                 <<" basins="<<w.basins().size()<<" mobile="<<w.core().audit("hydro:water").parcels
                 <<" already_owned="<<(w.survey_reasons().contains("already_owned")?w.survey_reasons().at("already_owned"):0)
                 <<" ledger=1"<<std::endl;
        assert(w.survey_reasons().at("g21_formation_dry_clearance_overlap_only")==1);
        if(formed){
            assert(w.core().reservoir("neighbor").litres==40);
            assert(w.g21_formation_conflicts().empty());
            std::size_t probes=0;
            auto counted=[&](Vec3 p,std::uint64_t rev){++probes;return floor(p,rev);};
            for(int i=0;i<100;++i)assert(w.step(.05,7,counted).ledger_exact);
            assert(probes==0);
            std::cout<<"G21_FORMATION_COLD_PASS idle_queries=0\n";
        }
        return formed;
    }
    // Two real SDF air pockets separated by a 3cm rock wall. The old
    // receiver's XZ sampling lattice is offset from the current parcel.
    // Both the geometric proof and actual formation run through the real
    // scheduler; the neighbor's existing retained curve is a fixture.
    static bool formation_lattice(bool stale){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        const double nx=stale?2.25:.375;
        auto neighbor=retained("neighbor",nx,0,.10,4);
        insert(w,std::move(neighbor),4);
        auto pockets=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::max(std::min({p.y,p.x+.25,.21-p.x,.30-std::abs(p.z)}),
                            std::min({p.y,p.x-(nx-.135),nx+.275-p.x,.30-std::abs(p.z)}));
        };
        Opening feed;feed.id="lattice_feed";feed.source=w.primary_id();
        feed.terrain_revision=7;feed.throat={.05,.85,0};feed.exit=feed.throat;
        feed.outward={0,-1,0};feed.sill_m=.25;feed.area_m2=.09;
        feed.max_lps=20;feed.target_parcel_litres=3;feed.wet_connection_certified=true;
        w.core_.add_opening(feed);
        assert(w.motion_.step(.05,7,pockets).emission.parcels_spawned==1);
        w.core_.close_opening(feed.id);
        for(int n=0;n<300&&!w.motion_.retention_candidate(w.core_.parcels().front().id);++n)
            w.motion_.step(.05,7,pockets);
        const auto parcel=w.core_.parcels().front();
        assert(w.motion_.retention_candidate(parcel.id));
        const auto at=w.motion_.state(parcel.id).retention.current;
        assert(std::abs(at.x-.05)<.02&&std::abs(at.z)<.02);
        assert(!g20_parcel_contact(w.basins_.at("neighbor"),parcel,.10,7,pockets));
        // Make the starting failure deterministic in both compilers by
        // completing the same ordinary retained SDF flood first.
        const auto key=ReservoirSystem::R14Key{static_cast<std::int32_t>(std::floor(at.x/4.0)),
            static_cast<std::int32_t>(std::floor(at.y/3.0)),
            static_cast<std::int32_t>(std::floor(at.z/4.0)),7};
        const Vec3 original=stale?Vec3{nx,.008,0}:parcel.position_m;
        auto& progress=w.r14_incremental_[key];
        r14::RevisionCache cache(7);
        r14::SurveyResult survey;
        for(int n=0;n<300&&!survey.retained_certified();++n){
            cache.next_frame(1800);
            survey=progress.tracked(original,nullptr,7,pockets,cache);
        }
        assert(survey.retained_certified());
        assert(g20_domains_overlap(survey.domain,survey.spacing_m,
                                    w.basins_.at("neighbor").geometry,.375));
        // No seed may cross a solid wall or use UNKNOWN. Test the actual
        // helper with a nearby but separated target as well as missing SDF.
        const auto& history=w.motion_.state(parcel.id).retention;
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        r14::RevisionCache missing(7);missing.next_frame();
        assert(!r14::g20_formation_seed(history,std::nullopt,7,unknown,missing,.05));
        r14::RevisionCache blocked(7);blocked.next_frame();
        auto wall=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(p.x<.01&&p.x>-.01)return -1.;
            return pockets(p,rev);
        };
        assert(!r14::g20_formation_seed(history,std::optional<Vec3>(Vec3{-.05,0,0}),7,wall,blocked,.05));
        w.r14_witness_origins_[key]=original;w.r14_pending_keys_.insert(key);w.tick_=100;
        for(int n=0;n<400&&!w.core_.parcels().empty();++n)
            assert(w.step(.05,7,pockets).ledger_exact);
        const bool formed=w.basins_.size()==2&&w.core_.parcels().empty();
        assert(w.core_.reservoir("neighbor").litres==4);
        std::cout<<"G21_FORMATION_LATTICE stale="<<stale<<" formed="<<formed
                 <<" mobile="<<w.core_.audit("hydro:water").parcels
                 <<" already_owned="<<(w.survey_reasons().contains("already_owned")?w.survey_reasons().at("already_owned"):0)
                 <<" ledger=1"<<std::endl;
        if(!formed){
            const auto& cut=w.g20_last_cut();
            std::cout<<"G21_FORMATION_LATTICE_DIAG anchor="<<cut.anchor.x<<","<<cut.anchor.y<<","<<cut.anchor.z
                     <<" cap="<<cut.capacity_litres<<" state="<<cut.state<<" seed="<<cut.seed_reason<<std::endl;
            for(const auto& [reason,count]:w.survey_reasons())std::cout<<reason<<"="<<count<<" ";
            std::cout<<std::endl;
            for(const auto& [patch,conflict]:w.g21_formation_conflicts()){
                (void)patch;std::cout<<"G21_LATTICE_CONFLICT "<<conflict.overlap.candidate.x<<","<<conflict.overlap.candidate.z
                    <<" vs "<<conflict.overlap.owner.x<<","<<conflict.overlap.owner.z<<std::endl;
            }
        }
        if(formed){
            assert(w.survey_reasons().at(stale?"g21_formation_current_reanchor":"g21_formation_lattice_reanchor")==1);
            // Check actual survey proof, not a translated old receipt.
            for(const auto& [owner,cert]:w.g20_owner_progress_){
                (void)owner;
                assert(cert.geometry.closed.fine_horizontal_edges);
            }
            const auto& other=w.basins_.at("neighbor");
            for(const auto& [id,basin]:w.basins_){
                if(id==other.id)continue;
                assert(basin.g20.fine_horizontal_edges);
                assert(!g20_domains_overlap(basin.geometry,basin.spacing_m,other.geometry,other.spacing_m));
            }
        }
        return formed;
    }
    // A real closed SDF cut, published at saturation; only the structural
    // trigger is reduced to make this deterministic and cheap. Same flood,
    // same SDF, scheduler and transaction as the human basin103.
    static bool existing_owner_node_limit(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,3.9-std::abs(p.x),3.9-std::abs(p.z),1.0-p.y});
        };
        r14::G20RuntimeCertificate progress;
        r14::RevisionCache cache(7);r14::SurveyResult survey;
        for(int n=0;n<300&&!survey.retained_certified();++n){
            cache.next_frame(1800);
            survey=progress.tracked({0,.008,0},nullptr,7,sdf,cache);
        }
        assert(survey.retained_certified()&&survey.domain.capacity.size()>=2);
        const auto old=survey.domain;
        const auto initial=old.capacity.back().litres;
        Basin owner=retained("large",0,old.bottom_m,old.top_m,initial);
        owner.geometry=old;owner.anchor=progress.geometry.closed.anchor;
        owner.g20=progress.diagnostic(cache);index_certified_basin(owner);
        insert(w,std::move(owner),initial);
        const auto cap=progress.geometry.closed.node_count()+32;
        progress.geometry.closed.max_nodes=cap;
        w.g20_owner_progress_.emplace("large",std::move(progress));
        for(int n=0;n<600&&w.core_.reservoir("large").capacity.maximum()==initial;++n)
            assert(w.step(.05,7,sdf).ledger_exact);
        const auto& actual=w.core_.reservoir("large");
        const auto& installed=w.basins_.at("large");
        const bool advanced=actual.capacity.maximum()>initial;
        assert(actual.litres==initial&&w.basins_.size()==1);
        assert(!installed.geometry.physical_sill&&installed.outlets.empty());
        if(advanced){
            assert(installed.g20.work_pages>0&&installed.g20.work_page_migrations>0);
            assert(installed.g20.nodes>cap);
            assert(r14_same_retained_prefix(old,installed.geometry));
        }
        std::cout<<"G21_EXISTING_NODE_LIMIT initial="<<initial<<" final="<<actual.capacity.maximum()
                 <<" threshold="<<cap<<" visited="<<w.g20_last_cut_.nodes
                 <<" state="<<installed.r14_status<<" advanced="<<advanced<<" ledger=1"<<std::endl;
        return advanced;
    }
    // Independent prior receipts in a genuinely connected, known-air
    // closed pocket. The replacement receipt is produced by the real G20
    // survey, not an injected outlet or a fabricated larger curve.
    // Two physically distinct pools inside one flood rectangle. The
    // right pool is lower and already owns its independently measured
    // retained prefix. The left pool has a real raised passage to it.
    // At the crossing the old flood investigates the right-hand prism,
    // then rejects publication of the enlarged cut as a whole.
    static bool existing_owner_directional_contact(bool invalidate=false){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double floor=std::max(p.x<0?0.0:-.20,.46-std::abs(p.x)*.85);
            return std::min({p.y-floor,p.x+2.2,2.2-p.x,.80-std::abs(p.z),1.2-p.y});
        };
        auto initial=[&](const char* id,Vec3 seed,double top){
            r14::G20RuntimeCertificate progress;
            r14::RevisionCache cache(7);r14::SurveyResult survey;
            for(int n=0;n<1800;++n){
                cache.next_frame(1800);
                survey=progress.tracked(seed,nullptr,7,sdf,cache);
                if(survey.retained_certified()&&survey.domain.top_m>=top)break;
            }
            assert(survey.retained_certified()&&survey.domain.top_m>=top);
            const auto cap=survey.domain.capacity.back().litres;
            Basin owner=retained(id,seed.x,survey.domain.bottom_m,survey.domain.top_m,cap);
            owner.geometry=survey.domain;owner.anchor=progress.geometry.closed.anchor;
            owner.bottom_m=survey.domain.bottom_m;owner.spill_m=survey.domain.top_m;
            owner.g20=progress.diagnostic(cache);index_certified_basin(owner);
            insert(w,std::move(owner),cap);
            w.g21_update_owner_index(id);
            return progress;
        };
        auto lower=initial("lower",{1.5,-.192,0},.09);
        (void)lower;
        auto upper=initial("upper",{-1.5,.008,0},.09);
        const auto initial_cap=w.core_.reservoir("upper").capacity.maximum();
        const auto initial_lower=w.core_.reservoir("lower").litres;
        assert(!g20_domains_overlap(w.basins_.at("upper").geometry,.375,w.basins_.at("lower").geometry,.375));
        // Freeze the lower certificate for this controlled witness; the
        // only active geometry demand is the saturated upper reservoir.
        w.g20_owner_progress_.emplace("upper",std::move(upper));
        // Deterministic demand driver: transfer only the newly certified
        // room from a finite test supply, using the actual integer ledger.
        // No geometric or hydraulic certificate is injected by this driver.
        Reservoir supply;supply.id="test_supply";supply.material="hydro:water";
        supply.terrain_revision=7;supply.litres=100000;
        supply.capacity=Capacity({{0,0},{2,100000}});w.core_.add_reservoir(supply);
        bool invalidated=false;
        for(int n=0;n<2200&&!w.basins_.at("upper").geometry.physical_sill;++n){
            const auto& owner=w.core_.reservoir("upper");
            w.core_.transfer_finite_owners("test_supply","upper",owner.capacity.maximum()-owner.litres,7);
            assert(w.step(.05,7,sdf).ledger_exact);
            if(invalidate&&!invalidated&&w.g20_owner_progress_.contains("upper")&&
               w.g20_owner_progress_.at("upper").geometry.opening){
                index_certified_basin(w.basins_.at("lower"));
                w.g21_update_owner_index("lower");invalidated=true;
            }
        }
        const auto& source=w.basins_.at("upper");
        const bool directional=source.geometry.physical_sill&&!source.outlets.empty()&&
            std::abs(source.geometry.spill_head_m-.46)<.02&&w.basins_.size()==2&&
            std::any_of(source.r14_outlets.begin(),source.r14_outlets.end(),[](const auto& p){return p.receiving_owner=="lower"&&p.flow_area_m2>0;})&&
            (!invalidate||(invalidated&&w.survey_reasons().contains("g21_owner_front_revision_resume")));
        std::cout<<"G21_OWNER_DIRECTIONAL_CONTACT initial="<<initial_cap
            <<" operative="<<w.core_.reservoir("upper").capacity.maximum()
            <<" lower="<<initial_lower<<" investigated="<<w.g20_last_cut_.investigated_capacity_litres
            <<" state="<<source.r14_status<<" sill="<<source.geometry.spill_head_m
            <<" mouths="<<source.outlets.size()<<" directional="<<directional<<" invalidated="<<invalidated<<" ledger=1"<<std::endl;
        if(!directional&&w.g20_owner_progress_.contains("upper")){
            const auto& p=w.g20_owner_progress_.at("upper");
            std::cout<<"G21_OWNER_PATH_DIAG anchor="<<p.geometry.closed.anchor.x<<","<<p.geometry.closed.anchor.z
                <<" paths="<<p.geometry.open_paths.size()<<" contacts="<<p.geometry.open_trial.owner_frontier.size()
                <<" refined="<<p.geometry.search.refined()<<" bracket="<<p.geometry.search.closed_cm<<":"<<p.geometry.search.open_cm
                <<" checked="<<p.geometry.open_owner_exterior.index<<" spill_mouths="<<p.spill.mouths.size()<<std::endl;
            for(const auto& path:p.geometry.open_paths){
                double clearance=1000;
                for(const auto& at:path.path)clearance=std::min(clearance,*sdf({at[0],path.proof.sill_m+.14,at[2]},7));
                std::cout<<"G21_OWNER_ROUTE_DIAG crest="<<path.proof.sill_m<<" drop="<<path.proof.drop_m
                    <<" path="<<path.path.size()<<" first="<<path.path.front()[0]<<","<<path.path.front()[2]
                    <<" last="<<path.path.back()[0]<<","<<path.path.back()[2]
                    <<" saddle="<<path.saddle[0]<<","<<path.saddle[2]<<" -> "<<path.saddle[3]<<","<<path.saddle[5]
                    <<" minclear="<<clearance<<std::endl;
            }
        }
        return directional;
    }
    // Prior small, disjoint receipts on a common bed, with the real
    // connected SDF available during owner demand. The new transaction
    // must happen while the joint survey is still a retained prefix.
    static bool independent_lower_outlet(bool high_first){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double bed=std::max({p.x>0?.20:p.x<-3?-.30:0.0,
                .46-std::abs(p.x)*.85,.24-std::abs(p.x+3)*.80});
            return std::min({p.y-bed,2.2-p.x,.60-std::abs(p.z),1.2-p.y});
        };
        insert(w,retained("low",-1.5,0,.10,4),4);
        insert(w,retained("high",.75,.20,.55,40),40);
        w.g21_update_owner_index("high");
        r14::G20Geometry geom;geom.initialize({-1.5,.0003,0},.0003,7);
        r14::RevisionCache cache(7);
        const r14::G20OwnerQuery owners=[&](Vec3 p,double lo,double hi,double spacing){
            return w.g21_owner_hits("low",p,lo,hi,spacing,7);
        };
        bool first_closed=false;
        for(int n=0;n<4000&&!geom.search.refined()&&!geom.search.owner_refined();++n){
            cache.next_frame(1800);
            const auto verdict=geom.advance(7,sdf,cache,&owners);
            if(!first_closed&&verdict==r14::CutVerdict::Closed){
                first_closed=true;
                if(high_first)geom.search.target_cm=70;
            }
        }
        const bool lower=geom.search.refined()&&geom.opening&&
            !geom.opening->receiving_owner&&std::abs(geom.opening->proof.sill_m-.24)<.03;
        assert(w.core_.audit("hydro:water").exact());
        std::cout<<"G21_OWNER_LOWER_INDEPENDENT high_first="<<high_first
            <<" proved="<<lower<<" bracket="<<geom.search.closed_cm<<":"<<geom.search.open_cm
            <<" owner_bound="<<geom.search.owner_cm
            <<" crest="<<(geom.opening?geom.opening->proof.sill_m:0)<<std::endl;
        return lower;
    }
    static bool owner_unknown_resume(){
        r14::G20Flood flood;flood.anchor={0,0,0};flood.bottom=0;flood.extend(10);
        r14::RevisionCache cache(7);
        bool available=false;
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||(!available&&p.x>.30&&p.y<.035))return std::nullopt;
            return std::min({p.y,.75-std::abs(p.x),.24-std::abs(p.z),.30-p.y});
        };
        const r14::G20OwnerQuery owners=[](Vec3 p,double lo,double hi,double){
            std::vector<r14::G20OwnerBoundary> result;
            if(p.x>.30)result.push_back({"other",7,2,{p.x,.020,p.z},lo,hi,.03,0,.10,true,true});
            return result;
        };
        bool unknown=false;
        for(int n=0;n<100&&!unknown;++n){
            cache.next_frame(1800);
            flood.advance(7,sdf,cache,280,&owners);
            unknown=cache.pending_unknown();
        }
        assert(unknown&&!flood.done);
        available=true;
        for(int n=0;n<100&&!flood.done;++n){
            cache.next_frame(1800);flood.advance(7,sdf,cache,280,&owners);
        }
        const bool resumed=flood.done&&!flood.owner_frontier.empty()&&
            !flood.contains_cell({1,0,0})&&flood.owner_frontier.front().receipt.generation==2;
        std::cout<<"G21_OWNER_UNKNOWN_RESUME unknown="<<unknown<<" resumed="<<resumed<<std::endl;
        return resumed;
    }
    static bool existing_owner_separated_lattice(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::max(std::min({p.y,p.x+.25,.21-p.x,.30-std::abs(p.z),.40-p.y}),
                            std::min({p.y-.08,p.x-.24,.65-p.x,.30-std::abs(p.z),.40-p.y}));
        };
        insert(w,retained("left",.05,0,.05,4),4);
        insert(w,retained("right",.375,.08,.18,4),4);
        assert(!g20_domains_overlap(w.basins_.at("left").geometry,.375,w.basins_.at("right").geometry,.375));
        w.g21_update_owner_index("left");w.g21_update_owner_index("right");
        r14::G20RuntimeCertificate progress;progress.revision=7;
        w.g20_owner_progress_.emplace("left",std::move(progress));
        Reservoir supply;supply.id="supply";supply.material="hydro:water";
        supply.terrain_revision=7;supply.litres=1000;supply.capacity=Capacity({{0,0},{1,1000}});
        w.core_.add_reservoir(supply);
        for(int n=0;n<1000;++n){
            const auto& owner=w.core_.reservoir("left");
            w.core_.transfer_finite_owners("supply","left",owner.capacity.maximum()-owner.litres,7);
            assert(w.step(.05,7,sdf).ledger_exact);
            if(w.survey_reasons().contains("g21_owner_recertified_disjoint"))break;
        }
        const auto& left=w.basins_.at("left");
        const auto& right=w.basins_.at("right");
        const bool separated=w.basins_.size()==2&&w.core_.reservoir("right").litres==4&&
            w.core_.reservoir("left").capacity.maximum()>4&&
            !g20_domains_overlap(left.geometry,left.spacing_m,right.geometry,right.spacing_m)&&
            w.survey_reasons().contains("g21_owner_recertified_disjoint")&&!left.geometry.physical_sill;
        std::cout<<"G21_OWNER_SEPARATED_LATTICE separated="<<separated<<" cap="<<w.core_.reservoir("left").capacity.maximum()
            <<" state="<<left.r14_status<<" ledger=1"<<std::endl;
        return separated;
    }
    static bool existing_owner_far_wet_route(bool alternate=false){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,p.x+.25,3.25-p.x,.24-std::abs(p.z),.30-p.y});
        };
        auto a=retained("left",0,0,.10,70);
        auto b=retained("right",3.,0,.10887,56);
        a.geometry.slices[0].centers_xz={{0,0},{.375,0},{.75,0},{1.125,0},{1.5,0}};
        b.geometry.slices[0].centers_xz={{1.875,0},{2.25,0},{2.625,0},{3.,0}};
        index_certified_basin(a);index_certified_basin(b);
        insert(w,std::move(a),70);insert(w,std::move(b),56);
        w.g21_update_owner_index("left");w.g21_update_owner_index("right");
        const auto& left=w.basins_.at("left");
        const auto& right=w.basins_.at("right");
        r14::RevisionCache cache(7);cache.next_frame(1800);
        assert(!g21_known_wet_line({0,.08,0},{3.,.08,0},7,sdf,cache));
        r14::G21OwnerWetWork work;
        auto state=r14::G21WetState::Pending;
        for(int n=0;n<100&&state==r14::G21WetState::Pending;++n){
            cache.next_frame(1800);
            state=g21_local_owner_wet(left,right,{1.875,.101,0},.10,7,sdf,cache,work);
        }
        assert(state==r14::G21WetState::Connected);
        assert(work.route.from.x>=1.125&&work.route.to.x<=2.625);
        assert(work.route.passage_upper<.10&&work.route.section_radius>0);
        assert(w.core_.audit("hydro:water").exact());
        // Inject a refined contact after the old one-shot lattice retry.
        // The actual owner-demand scheduler must be allowed a resolution
        // turn despite owner_recovery already being true.
        r14::G20RuntimeCertificate progress;progress.revision=7;progress.selected=true;
        progress.owner_recovery=true;progress.geometry.initialize(left.anchor,0,7);
        progress.geometry.search.closed_cm=10;progress.geometry.search.owner_cm=11;
        progress.geometry.search.target_cm=11;
        r14::G20OwnerBoundary receipt{"right",7,right.surface_generation,
            {1.875,.101,0},0,.10887,.10887,0,.10887,true,true};
        const r14::G20OwnerEdge actual{{{0,0,0},{0,0,0}},receipt,false};
        progress.geometry.unresolved_owner=actual;
        if(alternate){
            auto first=actual;first.receipt.target={3.,.101,0};
            progress.geometry.unresolved_owner=first;
            progress.geometry.unresolved_witnesses.push_back({first,{}});
            progress.geometry.unresolved_witnesses.push_back({actual,{}});
        }
        w.g20_owner_progress_.emplace("left",std::move(progress));
        for(int n=0;n<100&&!w.survey_reasons().contains("g21_owner_partial_union_started");++n)
            assert(w.step(.05,7,sdf).ledger_exact);
        const bool started=w.survey_reasons().contains("g21_owner_partial_union_started");
        const bool next=!alternate||w.survey_reasons().contains("g21_local_wet_next_face");
        std::cout<<"G21_FAR_OWNER_LOCAL_WET started="<<started<<" alternate="<<alternate
            <<" next="<<next<<" ledger=1"<<std::endl;
        return started&&next;
    }
    static bool wet_mouth_focus(bool dry){
        // The first overlapping prism is at the far end of right, more
        // than .8m from any installed left cell. Its physically measured
        // mouth is near the actual interface. The mouth is only a seed.
        auto a=retained("left",0,0,.10,70);
        auto b=retained("right",3.,0,.10887,56);
        a.geometry.slices[0].centers_xz={{0,0},{.375,0},{.75,0},{1.125,0},{1.5,0}};
        b.geometry.slices[0].centers_xz={{1.875,0},{2.25,0},{2.625,0},{3.,0}};
        b.geometry.physical_sill=true;b.geometry.spill_head_m=.10887;b.g20.refined=true;
        b.geometry.spill_edges.push_back({1.875,.10887,0,1.5,.10887,0});
        b.geometry.spill_exits.push_back({1.875,.10887,0,1.5,.10887,0});
        b.geometry.spill_paths.push_back({{{1.875,.10887,0}},{{1.5,.10887,0}}});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;
        proof.sill_m=.10887;proof.flow_area_m2=.04;proof.flow_width_m=.5;
        b.r14_outlets.push_back(proof);
        index_certified_basin(a);index_certified_basin(b);
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            double d=std::min({p.y,p.x+.25,3.25-p.x,.24-std::abs(p.z),.30-p.y});
            if(dry)d=std::min(d,std::max(std::abs(p.x-1.6875)-.02,p.y-.10887));
            return d;
        };
        r14::RevisionCache cache(7);cache.next_frame(1800);
        assert(!g21_owner_wet_point(a,{3.,.101,0},.10,7,sdf,cache));
        r14::G21OwnerWetWork work;
        auto state=r14::G21WetState::Pending;
        for(int n=0;n<20000&&state==r14::G21WetState::Pending;++n){
            cache.next_frame(1800);
            state=g21_local_owner_wet(a,b,{3.,.101,0},.10,7,sdf,cache,work);
        }
        assert(work.foci.size()>1);
        assert(std::hypot(work.foci.front().x-1.875,work.foci.front().z)<.2);
        if(!dry)assert(work.proof_kind=="LOCAL_SEGMENT"&&work.fallback_probes==0);
        // Adjacent pairs are selected from certified bands without
        // separate endpoint queries; the segment proves both endpoints.
        assert(work.endpoint_probes+work.fast_probes>0);
        if(dry)assert(state==r14::G21WetState::Frontier&&work.route.witness.empty());
        else assert(state==r14::G21WetState::Connected&&work.route.passage_upper<.10&&work.route.section_radius>0);
        std::cout<<"G21_MOUTH_FOCUS_DISCRIMINANT dry="<<dry<<" state="
            <<r14::g21_wet_state_name(state)<<" endpoint_probes="<<work.endpoint_probes<<std::endl;
        return true;
    }
    static bool wet_thin_band(){
        auto b=retained("thin",0,0,.10,4);
        // A clipped surface intersects a thin free band just beneath
        // the actual head; the old single midpoint was inside rock.
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y-.09,.20-p.y,.20-std::abs(p.x),.20-std::abs(p.z)});
        };
        r14::RevisionCache cache(7);cache.next_frame(1800);
        assert(!g21_known_wet_line({0,.075,0},{0,.075,0},7,sdf,cache));
        auto p=g21_owner_wet_point(b,{0,.10,0},.10,7,sdf,cache);
        assert(p&&p->y>.09&&p->y<.099);
        std::cout<<"G21_WET_THIN_BAND_PASS y="<<p->y<<std::endl;
        return true;
    }
    static bool joint_multiseed_geometry(){
        auto a=retained("large",0,0,.20,4);
        auto b=retained("deep",1.5,0,.20,4);
        a.geometry.bottom_m=0;a.bottom_m=0;
        b.geometry.bottom_m=-.20;b.bottom_m=-.20;b.anchor.y=-.20;
        b.geometry.capacity.front().head_m=-.20;
        a.geometry.slices[0].centers_xz={{0,0},{.375,0},{.75,0}};
        b.geometry.slices[0].centers_xz={{1.5,0}};
        r14::G20RuntimeCertificate progress;
        assert(g21_prepare_joint_geometry(progress,a,b,.195,7));
        assert(progress.geometry.closed.joint_seeds&&progress.geometry.closed.joint_seeds->beds.size()==2);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double left=std::min({p.y,p.x+.25,1.0-p.x,.24-std::abs(p.z),.40-p.y});
            const double right=std::min({p.y+.20,p.x-1.25,1.75-p.x,.24-std::abs(p.z),.40-p.y});
            const double bridge=std::min({p.y-.16,p.x-.65,1.6-p.x,.12-std::abs(p.z),.40-p.y});
            return std::max({left,right,bridge});
        };
        auto& f=progress.geometry.closed;
        f.extend(39);
        r14::RevisionCache cache(7);
        bool done=false;
        for(int n=0;n<2000&&!done;++n){cache.next_frame(1800);done=f.advance(7,sdf,cache,32);}
        assert(done&&f.joint_import_done);
        bool left=false,right=false;
        for(const auto& cell:f.all_cells()){
            const auto p=f.world(cell);
            if(p.x<1&&p.y<.15)left=true;
            if(p.x>1.25&&p.y<0)right=true;
        }
        assert(left&&right&&f.joint_imported>0);
        // Reintroduce identical certified inputs. The same cell set and
        // measured volume must result, never another copy of their capacity.
        auto dup=std::make_shared<r14::G21JointSeeds>(*f.joint_seeds);
        const auto original=dup->bands;dup->bands.insert(dup->bands.end(),original.begin(),original.end());
        r14::G20Flood repeated;repeated.anchor=f.anchor;repeated.bottom=f.bottom;
        repeated.spacing=f.spacing;repeated.radius=f.radius;repeated.joint_seeds=dup;
        repeated.extend(39);done=false;
        for(int n=0;n<2000&&!done;++n){cache.next_frame(1800);done=repeated.advance(7,sdf,cache,32);}
        const auto first=f.all_cells(),second=repeated.all_cells();
        assert(done&&first.size()==second.size());
        assert(std::equal(first.begin(),first.end(),second.begin(),[](const auto& x,const auto& y){
            return x.x==y.x&&x.y==y.y&&x.z==y.z;
        }));
        std::cout<<"G21_JOINT_MULTISEED_DOMAINS_PASS nodes="<<f.node_count()<<" imported="<<f.joint_imported<<" duplicate_nodes="<<repeated.node_count()<<std::endl;
        return true;
    }
    static bool joint_transaction(bool external){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double roof=external?.65-p.y:.40-p.y;
            const double left=std::min({p.y,p.x+.25,.94-p.x,.24-std::abs(p.z),roof});
            const double right=std::min({p.y+.20,p.x-.94,1.375-p.x,.24-std::abs(p.z),roof});
            const double bridge=std::min({p.y-.10,p.x-.70,1.20-p.x,.20-std::abs(p.z),roof});
            const double exterior=external?
                std::min({p.y-.25,.55-p.y,p.x-1.0,5.5-p.x,.20-std::abs(p.z)}):-1.0;
            return std::max({left,right,bridge,exterior});
        };
        auto a=retained("left",0,0,.20,1);
        auto b=retained("right",1.125,-.20,.21,1);
        auto measure=[&](Basin& owner,int cm,int columns){
            r14::G20Flood f;f.anchor=owner.anchor;f.bottom=owner.bottom_m;f.extend(cm);
            for(std::size_t j=0;j<f.levels.size();++j)for(int x=0;x<columns;++x){
                const sandbox::fluids::DomainCell cell{x,static_cast<int>(j),0};
                const auto d=sdf(f.world(cell),7);
                if(d&&*d>r14::g20_cut_margin)f.insert_cell(cell);
            }
            r14::G20VolumeCursor volume;r14::RevisionCache cache(7);bool done=false;
            for(int n=0;n<1000&&!done;++n){
                cache.next_frame(1800);done=volume.advance(f,0,7,sdf,cache);
            }
            assert(done);
            sandbox::fluids::DomainCertificate cert;cert.bottom_m=f.bottom;
            cert.capacity.push_back({f.bottom,0});volume.commit(f,cert);
            owner.geometry=std::move(cert);owner.spill_m=owner.geometry.top_m;
        };
        measure(a,20,3);measure(b,41,1);
        const Litres left_mass=a.geometry.capacity.back().litres;
        std::vector<CapacityPoint> knots;
        for(const auto& k:b.geometry.capacity)knots.push_back({k.head_m,k.litres});
        const Litres right_mass=Capacity(std::move(knots)).volume_at(.202);
        assert(left_mass>right_mass&&right_mass>0);
        b.geometry.physical_sill=true;b.geometry.spill_head_m=.202;b.g20.refined=true;
        const double end=external?3.0:.375;
        const double flow_y=external?.40:.26;
        const double opening_exit=external?end:.75;
        b.geometry.spill_edges.push_back({1.125,flow_y,0,opening_exit,flow_y,0});
        b.geometry.spill_exits.push_back({.75,flow_y,0,end,flow_y,0});
        b.geometry.spill_paths.push_back({{{1.125,flow_y,0}},{{.75,flow_y,0}},{{end,flow_y,0}}});
        r14::SillProof proof;proof.accepted=true;proof.candidate=0;proof.sill_m=.202;
        proof.flow_y=flow_y;proof.flow_width_m=.5;proof.flow_area_m2=.04;
        b.r14_outlets.push_back(proof);
        index_certified_basin(a);index_certified_basin(b);
        insert(w,std::move(a),left_mass);insert(w,std::move(b),right_mass);
        auto& left=w.basins_.at("left");auto& right=w.basins_.at("right");
        assert(w.install_g20_lips(right,7)==1);
        const Id prior_mouth=right.outlets.front();
        w.g21_update_owner_index("left");w.g21_update_owner_index("right");
        r14::G20RuntimeCertificate progress;
        assert(g21_prepare_joint_geometry(progress,left,right,.20,7));
        progress.owner_recovery=true;
        progress.owner_union_target=r14::G20OwnerBoundary{"right",7,right.surface_generation,{.9375,.19,0},
            -.20,.202,.202,-.20,.202,true,true};
        w.g20_owner_progress_.emplace("left",std::move(progress));
        for(int n=0;n<2000&&w.basins_.size()==2;++n){
            assert(w.step(.05,7,sdf).ledger_exact);
            if(w.basins_.at("left").publication_block)break;
        }
        const bool merged=w.basins_.size()==1;
        const auto& result=w.basins_.at("left");
        const auto& prior=w.core_.opening(prior_mouth);
        const bool preserved=prior.geometry.source=="left"&&
            prior.state==OutletState::Ready&&
            std::find(result.outlets.begin(),result.outlets.end(),prior_mouth)!=result.outlets.end();
        const auto& reasons=w.survey_reasons();
        const auto count=[&](const std::string& key){
            const auto it=reasons.find(key);return it==reasons.end()?std::size_t{0}:it->second;
        };
        std::cout<<"G21_JOINT_TRANSACTION external="<<external<<" merged="<<merged
            <<" state="<<(result.g20.joint?result.g20.joint->state:"none")
            <<" mass="<<w.core_.reservoir("left").litres<<" cap="<<w.core_.reservoir("left").capacity.maximum()
            <<" prior_mouth_source="<<prior.geometry.source<<" prior_state="<<static_cast<int>(prior.state)
            <<" preserved="<<preserved<<" external_proofs="<<count("g21_joint_external_mouth_proof_attempts")
            <<" internal_proofs="<<count("g21_joint_internal_mouths_proven")
            <<" scanned="<<count("g21_joint_old_mouth_scan")
            <<" preserved_count="<<count("g21_joint_external_mouths_preserved")<<std::endl;
        if(external)return merged&&preserved&&
            w.core_.reservoir("left").litres==add_exact(left_mass,right_mass)&&
            w.core_.reservoir("right").litres==0&&result.g20.joint&&
            result.g20.joint->internal_mouths==0&&result.g20.joint->provisional&&
            !result.geometry.physical_sill&&count("g21_joint_external_mouth_proof_attempts")>0&&
            count("g21_joint_external_mouths_preserved")>0&&w.core_.audit("hydro:water").exact();
        if(!merged||w.core_.reservoir("left").litres!=add_exact(left_mass,right_mass)||
           w.core_.reservoir("right").litres!=0||!result.outlets.empty()||!result.g20.joint||
           result.g20.joint->internal_mouths!=1||prior.state!=OutletState::Sealed||
           !result.g20.joint->provisional||result.geometry.physical_sill)return false;
        const auto initial=w.core_.reservoir("left").litres;
        for(int n=0;n<3;++n){
            const double radius=equivalent_radius(1);
            Opening feed;feed.id="joint_feed_"+std::to_string(n);feed.source=w.primary_id();
            feed.terrain_revision=7;feed.throat={-radius-.04,.20,0};feed.exit=feed.throat;
            feed.outward={1,0,0};feed.sill_m=.01;feed.area_m2=2;feed.max_lps=22;
            feed.target_parcel_litres=1;feed.wet_connection_certified=true;
            w.core_.add_opening(feed);
            assert(w.core_.step(.05,7,sdf).parcels_spawned==1);w.core_.close_opening(feed.id);
            assert(w.core_.parcels().size()==1);
            assert(g20_parcel_contact(result,w.core_.parcels().front(),w.core_.reservoir("left").head(),7,sdf));
            assert(w.core_.absorb_at(0,"left",1)==1&&w.core_.audit("hydro:water").exact());
        }
        std::cout<<"G21_JOINT_INTAKE_PASS retained="<<w.core_.reservoir("left").litres-initial<<" ledger=1\n";
        return w.core_.reservoir("left").litres==initial+3;
    }
    static bool joint_lower_sill_remap(){
        // Inject a completed synthetic geometric receipt to isolate atomic
        // topology release. This is not a terrain-search qualification.
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("left",0,0,.20,40),40);
        insert(w,retained("right",.375,0,.20,30),30);
        auto& a=w.basins_.at("left");auto& b=w.basins_.at("right");
        w.g21_update_owner_index("left");w.g21_update_owner_index("right");
        r14::G20RuntimeCertificate progress;
        assert(g21_prepare_joint_geometry(progress,a,b,.20,7));
        progress.owner_recovery=true;
        progress.owner_union_target=r14::G20OwnerBoundary{"right",7,b.surface_generation,{.1875,.12,0},0,.20,.20,0,.20,true,true};
        auto cert=a.geometry;cert.state="r14_spill_bounded";
        cert.physical_sill=true;cert.open_boundary=true;cert.spill_head_m=.15;cert.top_m=.22;
        cert.capacity={{0,0},{.15,45},{.22,60}};
        cert.slices.clear();
        for(const auto& k:cert.capacity)if(k.litres){
            sandbox::fluids::DomainFootprint slice;slice.head=k.head_m;slice.connected_volume=k.litres;
            slice.centers_xz={{0,0},{.375,0}};cert.slices.push_back(slice);
        }
        cert.spill_edges.push_back({2,.14,0,2.375,.14,0});
        cert.spill_exits.push_back({2,.14,0,2.75,.14,0});
        cert.spill_paths.push_back({{{2,.14,0}},{{2.375,.14,0}},{{2.75,.14,0}}});
        progress.geometry.retained=cert;
        progress.geometry.closed.extend(14);
        progress.geometry.closed.insert_cell({0,0,0});
        progress.geometry.search.closed_cm=14;progress.geometry.search.open_cm=15;
        progress.spill.done=true;
        r14::G20PhysicalPath path;path.proof.accepted=true;path.proof.candidate=0;
        path.proof.sill_m=.15;path.proof.flow_y=.14;path.proof.flow_area_m2=.04;path.proof.flow_width_m=.5;
        path.saddle=cert.spill_edges[0];path.exit=cert.spill_exits[0];path.path=cert.spill_paths[0];
        progress.geometry.certified_mouths.push_back(path);
        w.g20_owner_progress_.emplace("left",std::move(progress));
        bool unknown=true;
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||(unknown&&p.x>2.6))return std::nullopt;
            return 100.;
        };
        for(int n=0;n<8;++n)assert(w.step(.05,7,sdf).ledger_exact);
        assert(w.basins_.size()==2&&w.core_.reservoir("left").litres==40&&
            w.core_.reservoir("right").litres==30&&w.core_.parcels().empty());
        assert(w.basins_.at("left").g20.joint&&w.basins_.at("left").g20.joint->state=="EXCESS_PLACEMENT_PENDING");
        unknown=false;
        for(int n=0;n<100&&w.basins_.size()==2;++n)assert(w.step(.05,7,sdf).ledger_exact);
        const bool merged=w.basins_.size()==1;
        const auto& owner=w.basins_.at("left");const auto& stored=w.core_.reservoir("left");
        Litres mobile=0;for(const auto& p:w.core_.parcels())mobile=add_exact(mobile,p.litres);
        std::cout<<"G21_JOINT_LOWER_REMAP merged="<<merged<<" state="<<(owner.g20.joint?owner.g20.joint->state:"none")
            <<" stored="<<stored.litres<<" mobile="<<mobile<<" ledger=1\n";
        return merged&&owner.g20.joint&&owner.g20.joint->displaced==10&&owner.geometry.physical_sill&&
            std::abs(owner.geometry.spill_head_m-.15)<1e-8&&owner.outlets.size()==1&&
            stored.litres<=60&&add_exact(stored.litres,mobile)==70&&w.core_.reservoir("right").litres==0;
    }
    // Installed measured prefix, followed by contact with a separately
    // certified neighbour. Drive the ordinary owner scheduler with exact
    // finite supply, not a fabricated replacement curve.
    // No secondary owner, capacity curve, contact, path or connecting
    // mouth is preinstalled. Three small pulses create the owners by
    // gravity, retention history and the regular SDF publication path.
    // The finite test supply subsequently isolates hydraulic pressure
    // from feeder transport; it can fill only already certified room.
    static bool formed_three_owner_cascade(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},256);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double base=p.x<0?0.0:p.x<3?-.20:-.40;
            const double floor=std::max({base,.26-std::abs(p.x)*.85,.42-std::abs(p.x-3)*.85});
            return std::min({p.y-floor,p.x+2.7,5.7-p.x,1.0-std::abs(p.z),1.4-p.y});
        };
        std::array<Id,3> ids;
        const std::array<double,3> x={-1.5,1.5,4.5};
        auto diagnostic=[&](const char* phase){
            std::cout<<"G21_FORMED_CASCADE phase="<<phase<<" owners="<<w.basins_.size()
                <<" mobile="<<w.core_.audit("hydro:water").parcels
                <<" direct="<<w.g21_physical_direct_litres()
                <<" last="<<w.last_survey_reason()<<std::endl;
            for(const auto& [id,b]:w.basins_){
                const auto& o=w.core_.reservoir(id);
                std::cout<<"G21_FORMED_OWNER "<<id<<" anchor="<<b.anchor.x
                    <<" mass="<<o.litres<<" cap="<<o.capacity.maximum()
                    <<" retention="<<g21_retention_limit(b,o)<<" head="<<o.head()
                    <<" top="<<b.geometry.top_m<<" sill="<<b.geometry.spill_head_m
                    <<" state="<<b.r14_status<<" mouths="<<b.outlets.size()<<std::endl;
                for(const auto& m:b.outlets){
                    const auto& out=w.core_.opening(m);
                    std::cout<<"G21_FORMED_MOUTH "<<m<<" target="<<out.geometry.downstream_owner
                        <<" sill="<<out.geometry.sill_m<<" born="<<out.emitted_litres
                        <<" relay="<<out.relay_litres<<std::endl;
                }
            }
            for(const auto& [key,link]:w.g21_physical_links_)
                std::cout<<"G21_FORMED_LINK "<<key.first<<" "<<key.second<<" "<<link.state
                    <<" area="<<link.area<<" ab="<<link.a_to_b<<" ba="<<link.b_to_a<<std::endl;
            for(const auto& [reason,count]:w.survey_reasons())std::cout<<reason<<"="<<count<<" ";
            std::cout<<std::endl;
        };
        auto step=[&](){return w.step(.05,7,sdf).ledger_exact;};
        for(std::size_t i=0;i<ids.size();++i){
            Opening feed;feed.id="formed_feed:"+std::to_string(i);feed.source=w.primary_id();
            feed.terrain_revision=7;feed.throat={x[i],.85,0};feed.exit=feed.throat;
            feed.outward={0,-1,0};feed.sill_m=.25;feed.area_m2=.09;
            feed.max_lps=20;feed.target_parcel_litres=3;feed.wet_connection_certified=true;
            w.core_.add_opening(feed);
            if(!step())return false;
            w.core_.close_opening(feed.id);
            for(int k=0;k<1800&&w.basins_.size()<=i;++k)if(!step())return false;
            if(w.basins_.size()!=i+1){diagnostic("FORMATION_FAILED");return false;}
            for(const auto& [id,b]:w.basins_)
                if(std::abs(b.anchor.x-x[i])<.8)ids[i]=id;
            if(ids[i].empty()||!w.basins_.at(ids[i]).geometry.certified()){
                diagnostic("FORMATION_POSITION");return false;
            }
        }
        for(std::size_t i=0;i<ids.size();++i)for(std::size_t j=i+1;j<ids.size();++j){
            const auto& a=w.basins_.at(ids[i]);const auto& b=w.basins_.at(ids[j]);
            if(g20_domains_overlap(a.geometry,a.spacing_m,b.geometry,b.spacing_m)){
                diagnostic("FORMATION_OVERLAP");return false;
            }
        }
        diagnostic("THREE_FORMED");
        Reservoir supply;supply.id="formed_supply";supply.material="hydro:water";
        supply.terrain_revision=7;supply.litres=100000;
        supply.capacity=Capacity({{0,0},{2,100000}});w.core_.add_reservoir(supply);
        auto fill=[&](const Id& id){
            const auto& o=w.core_.reservoir(id);const auto& b=w.basins_.at(id);
            const Litres room=std::max<Litres>(0,g21_retention_limit(b,o)-o.litres);
            w.core_.transfer_finite_owners(supply.id,id,room,7);
        };
        auto has_mouth=[&](const Id& id,const Id& target){
            for(const auto& m:w.basins_.at(id).outlets)
                if(w.core_.opening(m).geometry.downstream_owner==target)return true;
            return false;
        };
        for(std::size_t i=0;i<2;++i){
            for(int n=0;n<2400&&!has_mouth(ids[i],ids[i+1]);++n){
                fill(ids[i]);if(!step()||w.basins_.size()!=3)return false;
            }
            if(!has_mouth(ids[i],ids[i+1])){diagnostic("DIRECTIONAL_FAILED");return false;}
        }
        diagnostic("DIRECTIONAL_CERTIFIED");
        // Drown both controls through independently measured receiving
        // capacity. No fixture may change their head or insert a connection.
        const auto old_a=g21_retention_limit(w.basins_.at(ids[0]),w.core_.reservoir(ids[0]));
        const auto old_b=g21_retention_limit(w.basins_.at(ids[1]),w.core_.reservoir(ids[1]));
        bool expanded_a=false,expanded_b=false;
        for(int n=0;n<4000;++n){
            fill(ids[2]);fill(ids[1]);fill(ids[0]);
            if(!step()||w.basins_.size()!=3)return false;
            expanded_a|=g21_retention_limit(w.basins_.at(ids[0]),w.core_.reservoir(ids[0]))>old_a;
            expanded_b|=g21_retention_limit(w.basins_.at(ids[1]),w.core_.reservoir(ids[1]))>old_b;
            if(expanded_a&&expanded_b)break;
        }
        if(!expanded_a||!expanded_b){diagnostic("DROWNED_EXPANSION_FAILED");return false;}
        diagnostic("DROWNED_EXPANSION");
        // The expansion phase intentionally filled C before B could rise.
        // That is not a forward hydraulic gradient. Establish a measured
        // A > B > C waterline with both connecting crests submerged, using
        // finite ledger transactions ONLY, then disconnect all test inputs.
        Reservoir sink;sink.id="formed_sink";sink.material="hydro:water";
        sink.terrain_revision=7;sink.capacity=Capacity({{0,0},{2,100000}});
        w.core_.add_reservoir(sink);
        const std::array<double,3> heads={1.05,.72,.53};
        std::array<Litres,3> start_mass{};
        for(std::size_t i=0;i<ids.size();++i){
            const auto& o=w.core_.reservoir(ids[i]);const auto& b=w.basins_.at(ids[i]);
            const Litres target=o.capacity.volume_at(heads[i]);
            if(o.capacity.maximum()<=target||g21_retention_limit(b,o)<=target||
               std::abs(o.capacity.head(target)-heads[i])>.005){
                diagnostic("INSUFFICIENT_MEASURED_HEAD");return false;
            }
            const auto delta=target-o.litres;
            if(delta>0&&w.core_.transfer_finite_owners(supply.id,o.id,delta,7)!=delta)return false;
            if(delta<0&&w.core_.transfer_finite_owners(o.id,sink.id,-delta,7)!=-delta)return false;
            start_mass[i]=w.core_.reservoir(ids[i]).litres;
        }
        const ReservoirSystem::G20LinkKey ab{ids[0],ids[1]},bc{ids[1],ids[2]};
        auto amounts=[&](const ReservoirSystem::G20LinkKey& key){
            const auto found=w.g21_physical_links_.find(key);
            return found==w.g21_physical_links_.end()?std::pair<Litres,Litres>{0,0}:
                std::make_pair(found->second.a_to_b,found->second.b_to_a);
        };
        const auto ab0=amounts(ab),bc0=amounts(bc);
        const auto direct0=w.g21_physical_direct_litres();
        diagnostic("FORWARD_GRADIENT");
        Litres moved_ab=0,moved_bc=0;
        for(int n=0;n<2400;++n){
            if(!step()||w.basins_.size()!=3)return false;
            const auto am=amounts(ab),bm=amounts(bc);
            moved_ab=am.first-ab0.first;moved_bc=bm.first-bc0.first;
            if(am.second!=ab0.second||bm.second!=bc0.second||
               !w.core_.parcels().empty()){
                diagnostic("UNEXPECTED_RETURN_OR_PARTICLE");return false;
            }
            const auto& a=w.core_.reservoir(ids[0]);
            const auto& b=w.core_.reservoir(ids[1]);
            const auto& c=w.core_.reservoir(ids[2]);
            if(a.litres!=start_mass[0]-moved_ab||
               b.litres!=start_mass[1]+moved_ab-moved_bc||
               c.litres!=start_mass[2]+moved_bc||
               a.head()+1e-8<b.head()||b.head()+1e-8<c.head()){
                diagnostic("INDIVIDUAL_LEDGER_OR_HEAD");return false;
            }
            if(moved_ab>=5&&moved_bc>=5)break;
        }
        const bool ok=moved_ab>=5&&moved_bc>=5&&
            w.g21_physical_direct_litres()-direct0==moved_ab+moved_bc&&
            w.core_.audit("hydro:water").exact();
        std::cout<<"G21_FORMED_FORWARD_BOTH "<<ok<<" ab="<<moved_ab
            <<" bc="<<moved_bc<<" reverse=0 particles=0"<<std::endl;
        diagnostic(ok?"PASS_BOTH_LINKS":"DIRECT_TRANSFER_FAILED");
        return ok;
    }
    static bool pending_peer_search(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double ridge=std::max(0.0,.10-std::abs(p.x-.375)*.64);
            return std::min({p.y-ridge,p.x+1.0,1.1-p.x,.8-std::abs(p.z),.8-p.y});
        };
        r14::G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
        progress.geometry.initialize({0,0,0},0,7);
        progress.bed.known=true;progress.bed.bottom_m=0;
        r14::RevisionCache cache(7);r14::SurveyResult survey;
        for(int n=0;n<800&&!survey.retained_certified();++n){
            cache.next_frame(1800);survey=progress.tracked({0,.008,0},nullptr,7,sdf,cache);
        }
        if(!survey.retained_certified())return false;
        const auto cap=survey.domain.capacity.back().litres;const double sill=survey.domain.top_m;
        auto a=retained("resume_a",0,0,sill,cap);
        a.geometry=survey.domain;a.geometry.physical_sill=true;a.geometry.spill_head_m=sill;
        a.geometry.state="r14_spill_bounded";a.geometry.open_boundary=true;
        a.g20=progress.diagnostic(cache);a.g20.refined=true;index_certified_basin(a);
        insert(w,std::move(a),cap);
        insert(w,retained("resume_b",.75,0,.20,40),1);
        w.g21_update_owner_index("resume_a");w.g21_update_owner_index("resume_b");
        if(g20_domains_overlap(w.basins_.at("resume_a").geometry,.375,
                               w.basins_.at("resume_b").geometry,.375))return false;
        Opening o;o.id="resume_control";o.source="resume_a";o.downstream_owner="resume_b";
        o.kind=OpeningKind::Overflow;o.terrain_revision=7;o.sill_m=sill;
        o.throat={.25,.16,0};o.exit={.5,.16,0};o.outward={1,0,0};
        o.wet_connection_certified=true;w.core_.add_opening(o);
        w.basins_.at("resume_a").outlets.push_back(o.id);
        w.spill_outlet_paths_[o.id]={{{0,.16,0}},{{.375,.16,0}},{{.75,.16,0}}};
        progress.geometry.retained=w.basins_.at("resume_a").geometry;
        w.g21_save_spill_resume("resume_a",std::move(progress));
        if(!w.g21_spill_resume_.contains("resume_a"))return false;
        // Named, dry control: permit exclusive geometric investigation,
        // but the old physical retention limit must remain unchanged.
        w.g21_capacity_pressure_["resume_a"]=w.tick_;
        bool grew=false;
        for(int n=0;n<2400&&w.g21_spill_resume_.contains("resume_a");++n){
            w.g21_capacity_pressure_["resume_a"]=w.tick_;
            w.g21_advance_spill_resume("resume_a",7,sdf);
            if(w.core_.reservoir("resume_a").capacity.maximum()>cap){grew=true;break;}
        }
        const auto& owner=w.core_.reservoir("resume_a");const auto& b=w.basins_.at("resume_a");
        const bool safe=w.core_.audit("hydro:water").exact()&&w.basins_.size()==2&&
            owner.litres==cap&&g21_retention_limit(b,owner)==cap&&
            !g20_domains_overlap(b.geometry,.375,w.basins_.at("resume_b").geometry,.375);
        std::cout<<"G21_PENDING_PEER_SEARCH "<<(grew&&safe)
            <<" initial="<<cap<<" measured="<<owner.capacity.maximum()
            <<" operative="<<g21_retention_limit(b,owner)<<" ledger="<<safe<<std::endl;
        return grew&&safe;
    }
    static bool drowned_control_resume(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double ridge=std::max(0.0,.10-std::abs(p.x-.375)*.64);
            return std::min({p.y-ridge,p.x+1.0,1.1-p.x,.8-std::abs(p.z),.8-p.y});
        };
        r14::G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
        progress.geometry.initialize({0,0,0},0,7);
        progress.bed.known=true;progress.bed.bottom_m=0;
        r14::RevisionCache cache(7);r14::SurveyResult survey;
        for(int n=0;n<800&&!survey.retained_certified();++n){
            cache.next_frame(1800);survey=progress.tracked({0,.008,0},nullptr,7,sdf,cache);
        }
        if(!survey.retained_certified())return false;
        const auto cap=survey.domain.capacity.back().litres;const double sill=survey.domain.top_m;
        auto a=retained("resume_a",0,0,sill,cap);
        a.geometry=survey.domain;a.geometry.physical_sill=true;a.geometry.spill_head_m=sill;
        a.geometry.state="r14_spill_bounded";a.geometry.open_boundary=true;
        a.g20=progress.diagnostic(cache);a.g20.refined=true;index_certified_basin(a);
        insert(w,std::move(a),cap);
        insert(w,retained("resume_b",.75,0,.20,40),40);
        w.g21_update_owner_index("resume_a");w.g21_update_owner_index("resume_b");
        if(g20_domains_overlap(w.basins_.at("resume_a").geometry,.375,
                               w.basins_.at("resume_b").geometry,.375))return false;
        Opening o;o.id="resume_control";o.source="resume_a";o.downstream_owner="resume_b";
        o.kind=OpeningKind::Overflow;o.terrain_revision=7;o.sill_m=sill;
        o.throat={.25,.16,0};o.exit={.5,.16,0};o.outward={1,0,0};
        o.wet_connection_certified=true;w.core_.add_opening(o);
        w.basins_.at("resume_a").outlets.push_back(o.id);
        w.spill_outlet_paths_[o.id]={{{0,.16,0}},{{.375,.16,0}},{{.75,.16,0}}};
        progress.geometry.retained=w.basins_.at("resume_a").geometry;
        w.g21_save_spill_resume("resume_a",std::move(progress));
        if(!w.g21_spill_resume_.contains("resume_a"))return false;
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        w.g21_advance_spill_resume("resume_a",7,unknown);
        if(w.core_.reservoir("resume_a").capacity.maximum()!=cap||
           !w.basins_.at("resume_a").geometry.physical_sill)return false;
        for(int n=0;n<2400&&w.g21_spill_resume_.contains("resume_a");++n){
            if(!w.step(.05,7,sdf).ledger_exact)return false;
        }
        const auto& owner=w.core_.reservoir("resume_a");const auto& b=w.basins_.at("resume_a");
        const bool published=w.survey_reasons().contains("g21_spill_resume_published");
        if(!published||owner.capacity.maximum()<=cap||b.geometry.physical_sill||
           !b.conditional_mouths.contains(o.id)||std::isfinite(b.conditional_external_sill_m)||
           b.outlets.size()!=1||w.basins_.size()!=2||
           g20_domains_overlap(b.geometry,.375,w.basins_.at("resume_b").geometry,.375)){
            std::cout<<"G21_DROWNED_RESUME_PENDING cap="<<owner.capacity.maximum()
                <<" initial="<<cap<<" state="<<b.r14_status<<" published="<<published
                <<" proof="<<w.survey_reasons().contains("g21_spill_resume_control_proved")
                <<" turns="<<w.survey_reasons().contains("g21_spill_resume_turn")
                <<" ready="<<(w.g21_spill_resume_.contains("resume_a")&&
                    w.g21_spill_resume_ready("resume_a",w.g21_spill_resume_.at("resume_a"),7))
                <<" outlet_state="<<static_cast<int>(w.core_.opening(o.id).state)
                <<" pending_destination="<<w.g21_downstream_pending_.contains(o.id)
                <<" narrow_route="<<w.survey_reasons().contains("g21_destination_wet_only:"+o.id)
                <<" route_solid="<<w.survey_reasons().contains("g21_destination_route_solid:"+o.id)
                <<" route_unknown="<<w.survey_reasons().contains("g21_destination_route_unknown:"+o.id)
                <<std::endl;
            return false;
        }
        // A new receiver generation must not inherit the old drowned proof.
        index_certified_basin(w.basins_.at("resume_b"));w.g21_update_owner_index("resume_b");
        w.g21_refresh_conditional_sills(7,unknown);
        if(b.conditional_external_sill_m!=sill)return false;
        w.tick_+=20;w.g21_refresh_conditional_sills(7,sdf);
        if(std::isfinite(b.conditional_external_sill_m))return false;
        Reservoir sink;sink.id="resume_sink";sink.material="hydro:water";
        sink.terrain_revision=7;sink.capacity=Capacity({{0,0},{1,1000}});w.core_.add_reservoir(sink);
        if(w.core_.transfer_finite_owners("resume_b","resume_sink",40,7)!=40)return false;
        w.g21_refresh_conditional_sills(7,sdf);
        const bool ok=b.conditional_external_sill_m==sill&&
            g21_retention_limit(b,owner)==owner.capacity.volume_at(sill)&&
            w.core_.opening(o.id).geometry.downstream_owner=="resume_b"&&
            !w.core_.opening(o.id).geometry.particle_route_certified&&
            w.core_.downstream_particle_blocks(w.core_.opening(o.id).geometry,owner.head())&&
            w.survey_reasons().contains("g21_destination_wet_only:"+o.id)&&
            w.core_.audit("hydro:water").exact();
        std::cout<<"G21_DROWNED_CONTROL_RESUME "<<ok<<" initial="<<cap
            <<" capacity="<<owner.capacity.maximum()<<" restored="<<g21_retention_limit(b,owner)<<std::endl;
        return ok;
    }
    static bool physical_remote_revision(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("remote_a",0,0,2,2000),1800);
        insert(w,retained("remote_b",.375,0,2,2000),900);
        w.g21_update_owner_index("remote_a");w.g21_update_owner_index("remote_b");
        w.g21_register_physical_link("remote_a","remote_b",{.1875,.5,0},7);
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
            if(rev!=7&&rev!=8)return std::nullopt;
            return 1.0;
        };
        for(int n=0;n<40;++n)w.g21_process_physical_links(.05,7,air);
        const auto before=w.g21_physical_direct_litres();
        if(before<=0)return false;
        const auto a_mass=w.core_.reservoir("remote_a").litres;
        const auto b_mass=w.core_.reservoir("remote_b").litres;
        w.on_edit({100,0,100},.25,true,8,air);
        if(!w.dirty_basins_.empty()||w.basins_.at("remote_a").revision!=8||
           w.basins_.at("remote_b").revision!=8||w.core_.reservoir("remote_a").terrain_revision!=8||
           w.core_.reservoir("remote_a").litres!=a_mass||w.core_.reservoir("remote_b").litres!=b_mass||
           w.g21_physical_links_.size()!=1)return false;
        const auto& receipt=w.g21_physical_links_.begin()->second;
        if(receipt.section||receipt.area!=0||receipt.revision!=8)return false;
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        for(int n=0;n<4;++n)w.g21_process_physical_links(.05,8,unknown);
        if(w.g21_physical_direct_litres()!=before)return false;
        for(int n=0;n<80;++n)w.g21_process_physical_links(.05,8,air);
        const auto resumed=w.g21_physical_direct_litres();
        if(resumed<=before)return false;
        w.on_edit({.1875,.5,0},.25,true,9,unknown);
        for(int n=0;n<4;++n)w.g21_process_physical_links(.05,9,unknown);
        const bool ok=w.dirty_basins_.size()==2&&w.g21_physical_links_.empty()&&
            w.g21_physical_direct_litres()==resumed&&w.core_.audit("hydro:water").exact();
        std::cout<<"G21_PHYSICAL_REMOTE_REVISION "<<ok<<" before="<<before
            <<" resumed="<<resumed<<" ledger=1"<<std::endl;
        return ok;
    }
    static bool physical_tube_clearance(){
        // A 2cm tube fits above the crest; a 6cm tube intersects it.
        // A thin wall between sample endpoints and unavailable terrain
        // must not be accepted as a widened section.
        const Vec3 a{-.375,.475,0},b{.375,.475,0};
        auto channel=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::min(p.y-(.42-std::abs(p.x)*.85),.2-std::abs(p.z));
        };
        auto wall=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            return std::min(*channel(p,rev),std::abs(p.x)-.001);
        };
        auto unknown=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(std::abs(p.x)<.06)return std::nullopt;
            return channel(p,rev);
        };
        r14::RevisionCache cache(7);cache.next_frame(1800);
        using E=r14::G21WetEdgeState;
        const auto positive=r14::g21_prove_wet_tube(a,b,.53,.02,7,channel,cache);
        const auto oversized=r14::g21_prove_wet_tube(a,b,.53,.06,7,channel,cache);
        r14::RevisionCache blocked(7);blocked.next_frame(1800);
        r14::RevisionCache missing(7);missing.next_frame(1800);
        const auto barrier=r14::g21_prove_wet_tube(a,b,.53,.02,7,wall,blocked);
        const auto unloaded=r14::g21_prove_wet_tube(a,b,.53,.02,7,unknown,missing);
        const bool ok=positive==E::Free&&oversized==E::Blocked&&
            barrier!=E::Free&&unloaded==E::Unknown;
        std::cout<<"G21_PHYSICAL_TUBE_CLEARANCE "<<ok<<std::endl;
        return ok;
    }
    static bool physical_receiver_full_sleep_wake(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("sleep_a",0,0,2,2000),1800);
        insert(w,retained("sleep_b",.375,0,1,1000),1000);
        w.g21_register_physical_link("sleep_a","sleep_b",{.1875,.5,0},7);
        std::size_t probes=0;
        auto air=[&](Vec3,std::uint64_t rev)->std::optional<double>{
            ++probes;if(rev!=7)return std::nullopt;
            return 1.0;
        };
        w.g21_process_physical_links(.05,7,air);
        const auto first_probes=probes;
        const auto& link=w.g21_physical_links_.at({"sleep_a","sleep_b"});
        if(!first_probes||link.awake||link.state!="RECEIVER_FULL"||link.a_to_b||
           !link.full_pressure_proved||!w.g21_recent_capacity_pressure("sleep_b"))return false;
        for(int n=0;n<80;++n){++w.tick_;w.g21_process_physical_links(.05,7,air);}
        if(probes!=first_probes||!w.g21_recent_capacity_pressure("sleep_b"))return false;
        Reservoir sink;sink.id="sleep_sink";sink.material="hydro:water";
        sink.terrain_revision=7;sink.capacity=Capacity({{0,0},{2,2000}});
        w.core_.add_reservoir(sink);
        if(w.core_.transfer_finite_owners("sleep_b","sleep_sink",100,7)!=100)return false;
        for(int n=0;n<1200&&w.core_.reservoir("sleep_b").litres<1000;++n)
            w.g21_process_physical_links(.05,7,air);
        if(link.a_to_b!=100||w.core_.reservoir("sleep_b").litres!=1000)return false;
        w.g21_process_physical_links(.05,7,air);
        const auto stopped_probes=probes;
        for(int n=0;n<80;++n)w.g21_process_physical_links(.05,7,air);
        const bool ok=probes==stopped_probes&&!link.awake&&link.state=="RECEIVER_FULL"&&
            w.core_.reservoir("sleep_a").litres==1700&&w.core_.audit("hydro:water").exact()&&
            w.g20_direct_litres()==0&&w.g21_physical_direct_litres()==100&&w.core_.parcels().empty();
        std::cout<<"G21_PHYSICAL_FULL_SLEEP_WAKE "<<ok<<" moved="<<link.a_to_b
            <<" cold_probes="<<(probes-stopped_probes)<<std::endl;
        return ok;
    }
    static bool mixed_passages(bool reverse,bool blocked,bool missing){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto left=retained("mixed_a",0,0,2,2000);
        auto right=retained("mixed_b",.375,0,2,2000);
        for(Basin* b:{&left,&right}){
            b->geometry.physical_sill=true;b->geometry.spill_head_m=.4;
            b->g21_full_storage_reserved=true;
        }
        insert(w,std::move(left),reverse?1100:1800);
        insert(w,std::move(right),reverse?1800:1100);
        auto& a=w.basins_.at("mixed_a");auto& b=w.basins_.at("mixed_b");
        // Explicitly prove the formerly clipped band is usable only when
        // full exclusive ownership has been established.
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return 1.0;
        };
        const Vec3 focus{.1875,.8,0};
        if(!g21_adjacent_wet_pair(a,b,focus,1.1,true,.8))return false;
        b.g21_full_storage_reserved=false;
        if(g21_adjacent_wet_pair(a,b,focus,1.1,true,.8))return false;
        b.g21_full_storage_reserved=true;
        if(!w.g21_section_band(a,{0,.8,0},1.1))return false;
        auto add=[&](Id id,double sill,double z){
            Opening o;o.id=std::move(id);o.source="mixed_a";o.downstream_owner="mixed_b";
            o.kind=OpeningKind::Overflow;o.terrain_revision=7;o.sill_m=sill;
            o.throat={.1875,sill+.1,z};o.exit={.2875,sill+.1,z};o.outward={1,0,0};
            o.wet_connection_certified=true;w.core_.add_opening(o);a.outlets.push_back(o.id);
            w.g21_register_physical_link(a.id,b.id,o.throat,7,o.id);
        };
        add("dry_high",1.5,.75);
        add("wet_low",.6,0);
        // Independent pending route must not veto the wet low passage.
        add("unknown_high",1.6,-.75);w.core_.suspend_opening_unknown("unknown_high");
        auto sdf=[&](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7||(missing&&std::abs(p.x-.1875)<.08))return std::nullopt;
            if(blocked)return std::abs(p.x-.1875)-.02;
            return air(p,rev);
        };
        for(int n=0;n<120;++n)w.g21_process_physical_links(.05,7,sdf);
        const auto& link=w.g21_physical_links_.at({"mixed_a","mixed_b"});
        const auto moved=add_exact(link.a_to_b,link.b_to_a);
        const bool ok=w.core_.audit("hydro:water").exact()&&w.core_.parcels().empty()&&
            w.g21_physical_links_.size()==1&&
            (blocked||missing?moved==0:(moved>0&&(reverse?link.a_to_b==0:link.b_to_a==0)))&&
            w.core_.opening("dry_high").emitted_litres==0;
        std::cout<<"G21_R7_MIXED_PASSAGES "<<ok<<" reverse="<<reverse<<" solid="<<blocked
            <<" unknown="<<missing<<" ab="<<link.a_to_b<<" ba="<<link.b_to_a
            <<" ledger="<<w.core_.audit("hydro:water").exact()<<std::endl;
        return ok;
    }
    static bool physical_three_owner_transfer(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("wet_a",0,0,2,2000),1800);
        insert(w,retained("wet_b",.375,0,2,2000),1100);
        insert(w,retained("wet_c",.75,0,2,2000),800);
        for(const auto& id:{"wet_a","wet_b","wet_c"})w.g21_update_owner_index(id);
        auto mouth=[&](const Id& a,const Id& b,double x){
            Opening o;o.id=a+":wet";o.source=a;o.downstream_owner=b;
            o.kind=OpeningKind::Overflow;o.terrain_revision=7;o.sill_m=.6;
            o.throat={x,.7,0};o.exit={x+.1,.7,0};o.outward={1,0,0};
            o.wet_connection_certified=true;w.core_.add_opening(o);
            w.basins_.at(a).outlets.push_back(o.id);
            w.spill_outlet_paths_[o.id]={{{x,.7,0}},{{x+.1,.7,0}},{{x+.1875,.7,0}}};
        };
        mouth("wet_a","wet_b",.1875);mouth("wet_b","wet_c",.5625);
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return 1.0;
        };
        w.g21_refresh_downstream(7,air);
        // Reciprocal witness for the same passage must not create a second link.
        w.g21_register_physical_link("wet_b","wet_a",{.1875,.7,0},7);
        if(w.g21_physical_links_.size()!=2)return false;
        for(int n=0;n<120;++n)if(!w.step(.05,7,air).ledger_exact)return false;
        const auto& ab=w.g21_physical_links_.at({"wet_a","wet_b"});
        const auto& bc=w.g21_physical_links_.at({"wet_b","wet_c"});
        if(ab.a_to_b<=0||bc.a_to_b<=0||ab.b_to_a||bc.b_to_a||
           !w.core_.parcels().empty()||w.basins_.size()!=3||
           w.core_.reservoir("wet_a").head()<w.core_.reservoir("wet_b").head()||
           w.core_.reservoir("wet_b").head()<w.core_.reservoir("wet_c").head())return false;
        // Raise C from an independent finite supply to reverse B/C, never
        // by changing C(h). Full C cannot accept further positive flow.
        Reservoir supply;supply.id="wet_supply";supply.material="hydro:water";
        supply.terrain_revision=7;supply.litres=2000;
        supply.capacity=Capacity({{0,0},{2,2000}});w.core_.add_reservoir(supply);
        const auto missing=2000-w.core_.reservoir("wet_c").litres;
        if(w.core_.transfer_finite_owners("wet_supply","wet_c",missing,7)!=missing)return false;
        for(int n=0;n<120&&bc.b_to_a==0;++n)if(!w.step(.05,7,air).ledger_exact)return false;
        if(bc.b_to_a<=0||!w.core_.parcels().empty())return false;
        const auto before=w.g21_physical_direct_litres();
        auto unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        for(int n=0;n<4;++n)w.g21_process_physical_links(.05,7,unknown);
        if(w.g21_physical_direct_litres()!=before)return false;
        auto wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::min(std::abs(p.x-.1875),std::abs(p.x-.5625))-.005;
        };
        for(int n=0;n<4;++n)w.g21_process_physical_links(.05,7,wall);
        if(w.g21_physical_direct_litres()!=before)return false;
        w.dirty_basins_.insert("wet_b");
        for(int n=0;n<4;++n)w.g21_process_physical_links(.05,8,air);
        const bool ok=w.g21_physical_direct_litres()==before&&w.core_.audit("hydro:water").exact()&&
            w.core_.parcels().empty()&&w.basins_.size()==3;
        std::cout<<"G21_PHYSICAL_THREE_OWNER_TRANSFER "<<ok<<" ab="<<ab.a_to_b
            <<" bc="<<bc.a_to_b<<" reverse="<<bc.b_to_a<<" direct="<<before<<std::endl;
        return ok;
    }
    static bool late_downstream_discovery(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("late_source",0,0,2,2000),2000);
        Opening mouth;mouth.id="late_mouth";mouth.source="late_source";
        mouth.kind=OpeningKind::Overflow;mouth.terrain_revision=7;
        mouth.sill_m=1;mouth.throat={.25,1.2,0};mouth.exit={.5,1.2,0};
        mouth.outward={1,0,0};mouth.area_m2=.1;mouth.wet_connection_certified=true;
        w.core_.add_opening(mouth);w.basins_.at("late_source").outlets.push_back(mouth.id);
        w.spill_outlet_paths_[mouth.id]={{{.25,1.2,0}},{{.5,1.2,0}},{{.75,1.2,0}}};
        w.g21_update_owner_index("late_source");
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return 1.0;
        };
        w.g21_refresh_downstream(7,air);
        if(!w.core_.opening(mouth.id).geometry.downstream_owner.empty())return false;
        insert(w,retained("late_target",.75,0,1.1,1100),1100);
        w.g21_update_owner_index("late_target");
        auto wall=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return p.y>1.13&&p.y<1.17?-0.01:0.02;
        };
        w.g21_refresh_downstream(7,wall);
        if(!w.core_.opening(mouth.id).geometry.downstream_owner.empty())return false;
        auto unknown=[](Vec3 p,std::uint64_t)->std::optional<double>{
            if(p.y<1.18)return std::nullopt;
            return 1.0;
        };
        w.g21_update_owner_index("late_target");
        w.g21_refresh_downstream(7,unknown);
        // UNKNOWN below the certified local corridor is a destination-only
        // veto. It must not suspend the local particle route.
        if(!w.core_.opening(mouth.id).geometry.downstream_owner.empty()||
           w.core_.opening(mouth.id).state==OutletState::Unknown||
           !w.g21_downstream_pending_.contains(mouth.id))return false;
        // Independently fail the local path at the actual mouth.
        auto local_unknown=[](Vec3,std::uint64_t)->std::optional<double>{return std::nullopt;};
        w.g21_update_owner_index("late_target");
        w.g21_refresh_downstream(7,local_unknown);
        if(w.core_.opening(mouth.id).state!=OutletState::Unknown||
           w.core_.step(.05,7,local_unknown).emitted_litres!=0)return false;
        w.g21_update_owner_index("late_target");
        w.g21_refresh_downstream(7,air);
        if(w.core_.opening(mouth.id).geometry.downstream_owner!="late_target")return false;
        if(w.core_.step(.05,7,air).emitted_litres!=0)return false;
        // A real change in downstream level reactivates the same mouth.
        Reservoir sink;sink.id="late_sink";sink.material="hydro:water";
        sink.terrain_revision=7;sink.capacity=Capacity({{0,0},{2,2000}});
        w.core_.add_reservoir(sink);
        if(w.core_.transfer_finite_owners("late_target","late_sink",800,7)!=800)return false;
        if(w.core_.step(.05,7,air).emitted_litres<=0)return false;
        const auto count=w.core_.parcels().size();
        w.dirty_basins_.insert("late_target");w.g21_update_owner_index("late_target");
        w.g21_refresh_downstream(7,air);
        if(w.core_.opening(mouth.id).state==OutletState::Unknown||
           !w.core_.opening(mouth.id).geometry.downstream_owner.empty()||
           !w.g21_downstream_pending_.contains(mouth.id))return false;
        // Destination is dirty, but local corridor is still known free.
        // The same opening may emit; never credit the dirty receiver.
        const auto target_mass=w.core_.reservoir("late_target").litres;
        w.refresh_openings(7,air);
        w.g21_refresh_downstream(7,air);
        const auto emitted=w.core_.step(.05,7,air).emitted_litres;
        const bool ok=w.core_.opening(mouth.id).state!=OutletState::Unknown&&
            emitted>0&&w.core_.parcels().size()>count&&
            w.core_.reservoir("late_target").litres==target_mass&&
            w.core_.audit("hydro:water").exact();
        std::cout<<"G21_LATE_DOWNSTREAM_DISCOVERY "<<ok<<" preserved="<<count
                 <<" unnamed_emitted="<<emitted<<" ledger=1"<<std::endl;
        return ok;
    }
    static bool existing_owner_independent_growth(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double ridge=std::max(0.0,.12-std::abs(p.x-.375)*.64);
            return std::min({p.y-ridge,p.x+1.0,1.1-p.x,.8-std::abs(p.z),.8-p.y});
        };
        r14::G20RuntimeCertificate progress;progress.selected=true;progress.revision=7;
        progress.geometry.initialize({0,0,0},0,7);
        progress.bed.known=true;progress.bed.bottom_m=0;
        r14::RevisionCache cache(7);r14::SurveyResult survey;
        for(int n=0;n<800&&!survey.retained_certified();++n){
            cache.next_frame(1800);
            survey=progress.tracked({0,.008,0},nullptr,7,sdf,cache);
        }
        if(!survey.retained_certified())return false;
        const auto initial_cap=survey.domain.capacity.back().litres;
        auto left=retained("independent_left",0,0,survey.domain.top_m,initial_cap);
        left.geometry=survey.domain;left.g20=progress.diagnostic(cache);index_certified_basin(left);
        insert(w,std::move(left),initial_cap);
        // Non-overlapping neighbour receipt, with head above the ridge:
        // a wet owner contact is not a directional free-fall proof.
        insert(w,retained("independent_right",.75,0,.20,4),4);
        w.g21_update_owner_index("independent_left");w.g21_update_owner_index("independent_right");
        if(g20_domains_overlap(w.basins_.at("independent_left").geometry,.375,
                               w.basins_.at("independent_right").geometry,.375))return false;
        if(!progress.geometry.enable_independent_owner_growth())return false;
        w.g20_owner_progress_.emplace("independent_left",std::move(progress));
        Reservoir supply;supply.id="independent_supply";supply.material="hydro:water";
        supply.terrain_revision=7;supply.litres=10000;
        supply.capacity=Capacity({{0,0},{2,10000}});w.core_.add_reservoir(supply);
        bool extended=false;
        for(int n=0;n<2400;++n){
            const auto& owner=w.core_.reservoir("independent_left");
            w.core_.transfer_finite_owners("independent_supply","independent_left",
                owner.capacity.maximum()-owner.litres,7);
            if(!w.step(.05,7,sdf).ledger_exact)return false;
            if(w.survey_reasons().contains("g21_independent_owner_capacity_extended")){
                extended=true;break;
            }
        }
        const auto& a=w.basins_.at("independent_left");
        const auto& b=w.basins_.at("independent_right");
        const auto& owner=w.core_.reservoir(a.id);
        const auto pending_it=w.g20_owner_progress_.find(a.id);
        if(pending_it==w.g20_owner_progress_.end()){
            std::cout<<"G21_INDEPENDENT_OWNER_GROWTH missing_progress state="<<a.r14_status
                <<" physical_sill="<<a.geometry.physical_sill
                <<" cap="<<owner.capacity.maximum()<<std::endl;
            return false; // report the failed contract, do not abort the rest
        }
        const auto& pending=pending_it->second;
        const bool ok=extended&&w.basins_.size()==2&&owner.capacity.maximum()>initial_cap&&
            w.core_.reservoir(b.id).litres==4&&!a.geometry.physical_sill&&
            !pending.owner_union_target&&pending.geometry.independent_contact_seen&&
            pending.geometry.unresolved_owner&&
            !g20_domains_overlap(a.geometry,a.spacing_m,b.geometry,b.spacing_m)&&
            w.core_.audit("hydro:water").exact();
        std::cout<<"G21_INDEPENDENT_OWNER_GROWTH "<<ok<<" initial="<<initial_cap
            <<" capacity="<<owner.capacity.maximum()<<" state="<<a.r14_status
            <<" contact="<<pending.geometry.independent_contact_seen<<std::endl;
        return ok;
    }
    static bool existing_owner_partial_union(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,p.x+.25,.625-p.x,.24-std::abs(p.z),.30-p.y});
        };
        insert(w,retained("left",0,0,.10,4),4);
        insert(w,retained("right",.375,0,.10,4),4);
        w.g21_update_owner_index("left");w.g21_update_owner_index("right");
        r14::G20RuntimeCertificate progress;progress.revision=7;
        w.g20_owner_progress_.emplace("left",std::move(progress));
        for(int n=0;n<1000&&w.basins_.size()==2;++n)
            assert(w.step(.05,7,sdf).ledger_exact);
        const bool joined=w.basins_.size()==1;
        const auto& owner=w.basins_.at("left");
        const bool partial=joined&&w.g20_owner_progress_.contains("left")&&
            w.core_.reservoir("left").litres==8&&owner.r14_status=="PENDING_G20_DEMAND";
        assert(w.core_.audit("hydro:water").exact());
        std::cout<<"G21_OWNER_PARTIAL_UNION joined="<<joined<<" partial="<<partial
            <<" state="<<owner.r14_status<<" cap="<<w.core_.reservoir("left").capacity.maximum()<<std::endl;
        return partial;
    }
    static bool existing_owner_union(){
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        auto sdf=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            return std::min({p.y,p.x+.25,.625-p.x,.24-std::abs(p.z),.30-p.y});
        };
        r14::G20RuntimeCertificate progress;
        r14::RevisionCache cache(7);r14::SurveyResult survey;
        for(int n=0;n<500&&!survey.certified();++n){
            cache.next_frame(1800);
            survey=progress.tracked({0,.008,0},nullptr,7,sdf,cache);
        }
        assert(survey.certified()&&!survey.domain.physical_sill);
        const double floor=survey.domain.bottom_m;
        const double x=progress.geometry.closed.anchor.x;
        auto a=retained("micro",x,floor,floor+.10,4);
        auto b=retained("neighbor",x+.375,floor,floor+.10,4);
        assert(!g20_domains_overlap(a.geometry,a.spacing_m,b.geometry,b.spacing_m));
        assert(g20_domains_overlap(survey.domain,.375,b.geometry,.375));
        assert(survey.domain.capacity.back().litres>=8);
        insert(w,std::move(a),4);insert(w,std::move(b),4);
        w.g20_owner_progress_.emplace("micro",std::move(progress));
        for(int n=0;n<100&&w.basins_.size()==2;++n)
            assert(w.step(.05,7,sdf).ledger_exact);
        const bool joined=w.basins_.size()==1;
        assert(w.core_.audit("hydro:water").exact());
        if(joined){
            assert(w.core_.reservoir("micro").litres==8);
            assert(w.core_.reservoir("neighbor").litres==0);
            assert(w.basins_.at("micro").outlets.empty());
        }else assert(w.core_.reservoir("micro").litres==4&&w.core_.reservoir("neighbor").litres==4);
        std::cout<<"G21_EXISTING_OWNER_UNION joined="<<joined<<" ledger=1 owners="<<w.basins_.size()<<std::endl;
        return joined;
    }
    static bool directional_deadband(){
        // Named drop with 1 mm free-fall depth: no particle if the
        // source/receiver head difference lies inside the 2 mm deadband.
        // The mouth remains at exactly 1.0; never adjust C(h).
        sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
        ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
        insert(w,retained("db_a",0,0,2,2000),1001);
        insert(w,retained("db_b",3,0,2,2000),999);
        Reservoir supply;supply.id="db_supply";supply.material="hydro:water";
        supply.terrain_revision=7;supply.litres=1000;
        supply.capacity=Capacity({{0,0},{2,2000}});w.core_.add_reservoir(supply);
        Opening o;o.id="db_drop";o.source="db_a";o.downstream_owner="db_b";
        o.kind=OpeningKind::Overflow;o.terrain_revision=7;o.sill_m=1.0;
        o.throat={1.,1.0,0};o.exit={1.25,1.0,0};o.outward={1,0,0};
        o.area_m2=.3;o.weir_width_m=4;o.max_lps=1000;o.target_parcel_litres=1;
        o.wet_connection_certified=true;w.core_.add_opening(o);
        w.basins_.at("db_a").outlets.push_back(o.id);
        w.spill_outlet_paths_[o.id]={{{1.,1.,0}},{{1.25,1.,0}},{{2.5,1.,0}}};
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
            return rev==7?std::optional<double>(100.):std::nullopt;
        };
        const auto& a=w.core_.reservoir("db_a");
        const bool boundary=w.core_.downstream_level_blocks(o,a.head())&&
            !w.core_.downstream_level_blocks(o,1.002001)&&
            w.core_.downstream_level_blocks(o,.998);
        if(!boundary)return false;
        for(int n=0;n<20;++n)if(w.core_.step(.05,7,air).emitted_litres)return false;
        if(w.core_.transfer_finite_owners("db_supply","db_a",99,7)!=99)return false;
        if(w.core_.downstream_level_blocks(o,a.head()))return false;
        Litres born=0;
        for(int n=0;n<20;++n)born+=w.core_.step(.05,7,air).emitted_litres;
        if(born<=0||a.head()<w.core_.reservoir("db_b").head())return false;
        const auto in_flight=w.core_.parcels().size();
        if(w.core_.transfer_finite_owners("db_supply","db_b",1,7)!=1)return false;
        // Receiver reaches the sill: the same physical route must not
        // produce both parcel and submerged flow.
        for(int n=0;n<20;++n)if(w.core_.step(.05,7,air).emitted_litres)return false;
        if(w.core_.parcels().size()!=in_flight||!w.core_.audit("hydro:water").exact())return false;
        // Use the real relay routine with an existing incoming parcel.
        w.core_.close_opening(o.id);
        const auto before=w.core_.parcels().front();
        SpatialIndex occupied;occupied.insert(before);
        Rpl2Report report;
        const auto moved=w.g21_relay_contact(w.basins_.at("db_a"),0,7,air,occupied,report);
        const bool ok=moved==0&&w.core_.parcels().front().id==before.id&&
            w.core_.parcels().front().litres==before.litres&&w.core_.audit("hydro:water").exact();
        std::cout<<"G21_DIRECTIONAL_DEADBAND "<<ok<<" tolerance="<<g20_head_equalization_m
            <<" born="<<born<<" boundary="<<boundary<<" preserved="<<in_flight<<std::endl;
        return ok;
    }
    static bool terminal_witness_relay(){
        // Action 47898151219/artifact 16096006041/end-F9.json SHA256
        // 0323753a194ea018ce2dbc4da013edaefbf33a31113fa8b72a41a8f0c92fdc9c.
        // Last eight serialized samples of the 735-point path.
        using Path=std::vector<std::array<double,3>>;
        const Path real={{{103.155,-1.890396,43.61507}},{{103.1443,-1.890396,43.59405}},
            {{103.1336,-1.890396,43.57303}},{{103.1229,-1.890396,43.55201}},
            {{103.1122,-1.890396,43.53099}},{{103.1015,-1.890396,43.50998}},
            {{103.0908,-1.890396,43.48896}},{{103.0801,-1.890396,43.46794}}};
        auto point=[](const std::array<double,3>& p){return Vec3{p[0],p[1],p[2]};};
        const Vec3 end=point(real.back()),edge=end-point(real[real.size()-2]);
        const Vec3 dir=unit(edge),axes{.1,.1,.1},pose=end+dir*.25;
        const bool legacy_veto=edge.norm()<.10;
        auto witness=[](const Path& path,Vec3 at,Vec3 body){
            return ReservoirSystem::crossed_exterior_witness(path,at,body);
        };
        Path subdivided{real.front()};
        for(std::size_t i=1;i<real.size();++i){
            const Vec3 a=point(real[i-1]),b=point(real[i]);
            for(int n=1;n<=4;++n){
                const Vec3 p=a+(b-a)*(static_cast<double>(n)/4);
                subdivided.push_back({p.x,p.y,p.z});
            }
        }
        const Path curved={{{-.15,0,-.04}},{{-.09,0,-.02}},{{-.04,0,0}},{{0,0,0}}};
        const Path vertical={{{0,.18,0}},{{0,.12,0}},{{0,.06,0}},{{0,0,0}}};
        const Path reversal={{{.16,0,0}},{{.02,0,0}},{{.04,0,0}}};
        const Path degenerate={{{-.2,0,0}},{{0,0,0}},{{0,0,0}}};
        const bool real_ok=witness(real,pose,axes),subdivision=witness(subdivided,pose,axes);
        const bool curve=witness(curved,{.25,0,0},axes)&&!witness(curved,{-.25,0,0},axes);
        const bool vert=witness(vertical,{0,-.25,0},axes)&&!witness(vertical,{.25,0,0},axes);
        const bool reverse=!witness(reversal,{.3,0,0},axes),deg=!witness(degenerate,{.3,0,0},axes);
        const bool inside=!witness(real,end-dir*.25,axes)&&!witness(real,end+dir*.05,axes);
        const bool classified=legacy_veto&&real_ok&&subdivision&&curve&&vert&&reverse&&deg&&inside;
        std::cout<<"G21_TERMINAL_WITNESS "<<classified<<" span="<<edge.norm()
            <<" legacy_veto="<<legacy_veto<<" real="<<real_ok<<" subdivided="<<subdivision
            <<" curve="<<curve<<" vertical="<<vert<<" reversal="<<reverse
            <<" degenerate="<<deg<<" inside="<<inside<<std::endl;
        if(!classified)return false;
        // Full production relay routine, captured suffix, synthetic SDF
        // and finite owner receipt. No claim of replaying the real terrain.
        for(int mode=0;mode<5;++mode){
            sandbox::fluids::StaticRecipe recipe;recipe.seed=12;
            ReservoirSystem w(recipe,{"hydro:water",1000,1},{"hydro:lava",3000,15},128);
            constexpr double sill=-1.89740868499943,flow=-1.75740868499943;
            auto basin=retained("terminal",114.1049,sill-1,sill,89532);
            basin.anchor.z=50.88719;
            basin.geometry.slices[0].centers_xz={{basin.anchor.x,basin.anchor.z}};
            basin.geometry.physical_sill=true;basin.g20.physical_sill=true;basin.g20.refined=true;
            basin.geometry.spill_head_m=sill;
            basin.geometry.top_m=sill+.24;basin.geometry.capacity.push_back({sill+.24,124030});
            if(mode==4){
                // Actual connected index extends over prospective births.
                for(int x=-12;x<=12;++x)for(int z=-12;z<=12;++z)
                    basin.geometry.slices[0].centers_xz.push_back({end.x+x*.375,end.z+z*.375});
            }
            index_certified_basin(basin);insert(w,std::move(basin),89532);
            Opening mouth;mouth.id="terminal:overflow:0";mouth.source="terminal";
            mouth.kind=OpeningKind::Overflow;mouth.terrain_revision=7;mouth.sill_m=sill;
            mouth.throat={103.2299,flow,44.11219};mouth.exit={103.2299,flow,44.01219};
            mouth.outward={0,0,-1};mouth.area_m2=.06;mouth.weir_width_m=.3;
            mouth.wet_connection_certified=true;
            w.core_.add_opening(mouth);w.basins_.at("terminal").outlets.push_back(mouth.id);
            w.spill_outlet_paths_[mouth.id]=real;
            auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
                return rev==7?std::optional<double>(100.):std::nullopt;
            };
            Opening feed;feed.id="terminal_feed";feed.source=w.primary_id();
            feed.terrain_revision=7;feed.throat={114.1049,sill+.3,50.88719};feed.exit=feed.throat;
            feed.outward={1,0,0};feed.sill_m=.01;feed.area_m2=2.;feed.max_lps=402.;
            feed.target_parcel_litres=20;feed.wet_connection_certified=true;
            w.core_.add_opening(feed);
            const auto emitted=w.core_.step(.05,7,air);
            if(emitted.parcels_spawned!=1||w.core_.parcels().size()!=1)return false;
            w.core_.close_opening(feed.id);
            const auto before=w.core_.parcels().front();
            SpatialIndex occupied;occupied.insert(before);
            if(mode==3){
                Parcel obstacle=before;obstacle.id=before.id+1000;
                obstacle.position_m=end+dir*.85;obstacle.half_axes_m={3,3,3};
                occupied.insert(obstacle);
            }
            std::size_t probes=0;
            auto sdf=[&](Vec3,std::uint64_t rev)->std::optional<double>{
                ++probes;
                if(rev!=7||mode==2)return std::nullopt;
                return mode==1?-1.:100.;
            };
            Rpl2Report report;
            const Litres moved=w.g21_relay_contact(w.basins_.at("terminal"),0,7,sdf,occupied,report);
            const auto& after=w.core_.parcels().front();
            const auto& stored=w.core_.reservoir("terminal");
            const auto& reasons=w.survey_reasons();
            auto count=[&](const std::string& key){
                const auto it=reasons.find(key);return it==reasons.end()?0:it->second;
            };
            const bool ledger=w.core_.audit("hydro:water").exact()&&stored.litres==89532&&
                std::abs(stored.head()-sill)<1e-8&&w.core_.parcels().size()==1&&
                before.litres==after.litres&&before.id==after.id;
            const bool passed=mode==0?moved==before.litres&&after.source_opening==mouth.id&&
                after.relay_origin_opening==feed.id&&probes>0&&witness(real,after.position_m,after.half_axes_m):
                moved==0&&after.source_opening==feed.id;
            std::cout<<"G21_TERMINAL_RELAY mode="<<mode<<" pass="<<(passed&&ledger)
                <<" litres="<<moved<<" probes="<<probes<<" ledger="<<ledger
                <<" witness_pass="<<count("g21_relay_guard_exterior_pass:"+mouth.id)
                <<" owned_veto="<<count("g21_relay_guard_owned_interior:"+mouth.id)
                <<" solid="<<count("g21_relay_solid")<<" unknown="<<count("g21_relay_unknown")
                <<" occupied="<<count("g21_relay_occupied")<<std::endl;
            if(!passed||!ledger)return false;
            if(mode==1&&!count("g21_relay_solid"))return false;
            if(mode==2&&!count("g21_relay_unknown"))return false;
            if(mode==3&&!count("g21_relay_occupied"))return false;
            if(mode==4&&!count("g21_relay_guard_owned_interior:"+mouth.id))return false;
        }
        std::cout<<"G21_TERMINAL_RELAY_PASS"<<std::endl;return true;
    }
    static bool exercise(bool overlap,bool dry_only=false,bool missing_mouth=false,Litres incoming=76){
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
            auto neighbor=retained("neighbor",.375,dry_only?.10:.09,.34,30);
            assert(!g20_domains_overlap(b.geometry,b.spacing_m,neighbor.geometry,neighbor.spacing_m));
            upper.centers_xz.emplace_back(.375,0);
            candidate.slices.push_back(upper);
            assert(g20_domains_overlap(candidate,b.spacing_m,neighbor.geometry,neighbor.spacing_m));
            insert(w,std::move(neighbor),10);
        }else if(!missing_mouth){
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
        if(missing_mouth){candidate.slices.push_back(upper);progress.geometry.retained=candidate;path.proof.flow_area_m2=0;path.proof.flow_width_m=0;}
        progress.geometry.certified_mouths.push_back(path);
        auto air=[](Vec3,std::uint64_t rev)->std::optional<double>{
            return rev==7?std::optional<double>(100.):std::nullopt;
        };
        for(int i=0;i<8;++i)assert(w.step(.05,7,air).ledger_exact);
        const auto& out=w.basins().at("micro");
        assert(w.core().reservoir("micro").litres==4);
        if(dry_only){
            assert(w.core().reservoir("micro").capacity.maximum()==101);
            assert(out.geometry.physical_sill&&out.outlets.size()==1);
            assert(out.r14_status=="SPILL_CERTIFIED"&&out.g20.physical_sill);
            assert(w.core().opening(out.outlets.front()).geometry.wet_connection_certified);
            assert(w.g20_owner_progress_.count("micro")==0);
            std::size_t probes=0;
            auto counted=[&](Vec3 p,std::uint64_t rev){++probes;return air(p,rev);};
            for(int i=0;i<100;++i)assert(w.step(.05,7,counted).ledger_exact);
            assert(probes==0);
            std::cout<<"G21_MICRO_DRY_CLEARANCE_PASS stored=4 capacity=101 outlets=1 idle_queries=0\n";
            // Actual integer debit and relay on this installed receipt.
            // The SDF is synthetic known air; no assertion about real terrain.
            const double rad=std::cbrt(3.0*static_cast<double>(incoming)/(4000.0*pi));
            Opening feed;feed.id="micro_feed";feed.source=w.primary_id();
            feed.terrain_revision=7;feed.throat={-rad-.04,rad+.04,0};
            feed.exit=feed.throat;feed.outward={1,0,0};feed.sill_m=.01;
            feed.area_m2=2.;feed.max_lps=(static_cast<double>(incoming)+.1)/.05;
            feed.target_parcel_litres=incoming;feed.wet_connection_certified=true;
            w.core_.add_opening(feed);
            assert(w.core_.step(.05,7,air).parcels_spawned==1);
            w.core_.close_opening(feed.id);
            const auto before=w.core_.parcels().front();
            assert(before.litres==incoming&&g20_parcel_contact(out,before,w.core().reservoir("micro").head(),7,air));
            const Litres cap=g21_retention_limit(out,w.core().reservoir("micro"));
            const Litres taken=w.core_.absorb_at(0,"micro",cap-4);
            assert(taken==cap-4&&taken<incoming);
            SpatialIndex occupied;occupied.insert(w.core_.parcels().front());
            Rpl2Report report;
            const Litres relay=w.g21_relay_contact(w.basins_.at("micro"),0,7,air,occupied,report);
            assert(relay==incoming-taken);
            assert(w.core().reservoir("micro").litres==cap);
            assert(w.core().parcels().size()==1&&w.core().parcels().front().id==before.id);
            assert(w.core().parcels().front().litres==relay&&w.core().parcels().front().relay_origin_opening==feed.id);
            assert(w.core().audit("hydro:water").exact());
            std::cout<<"G21_MICRO_RESIDUAL_RELAY_PASS input="<<incoming<<" retained="<<taken
                <<" relayed="<<relay<<" cap="<<cap<<" ledger=1\n";
            return true;
        }
        assert(w.core().reservoir("micro").capacity.maximum()==4);
        assert(!out.geometry.physical_sill&&out.outlets.empty());
        assert(w.survey_reasons().at("r14_retained_owner_resumes")==1);
        const bool coherent=out.r14_status!="SPILL_CERTIFIED"&&!out.g20.physical_sill&&
            out.g20.capacity_litres==4;
        std::cout<<"G21_MICRO_PUBLICATION case="<<(overlap?"overlap":"prefix")
                 <<" status="<<out.r14_status<<" diagnostic_sill="<<out.g20.physical_sill
                 <<" diagnostic_cap="<<out.g20.capacity_litres<<" operative_cap=4 outlets=0"
                 <<" coherent="<<coherent<<" ledger=1"<<std::endl;
        if(overlap&&!dry_only){
            // Emulate a new accepted geometry receipt for the implicated
            // neighbor; same mass and capacity, different certified prism.
            auto& neighbor=w.basins_.at("neighbor");
            neighbor.anchor.x=.75;
            for(auto& layer:neighbor.geometry.slices)layer.centers_xz={{.75,0}};
            index_certified_basin(neighbor);
            for(int i=0;i<8;++i)assert(w.step(.05,7,air).ledger_exact);
            assert(w.survey_reasons().at("r14_retained_owner_resumes")==2);
            assert(w.basins().at("micro").geometry.physical_sill);
            assert(w.basins().at("micro").outlets.size()==1);
            assert(w.core().reservoir("neighbor").litres==10);
            assert(w.core().reservoir("micro").litres==4);
            std::cout<<"G21_MICRO_BLOCKER_GENERATION_RESUME_PASS ledger=1\n";
        }
        return coherent;
    }
};
}
int main(){
    if(!G21RuntimeFixture::directional_deadband()||!G21RuntimeFixture::terminal_witness_relay())return 1;
    if(!G21RuntimeFixture::joint_multiseed_geometry()||!G21RuntimeFixture::joint_transaction(false)||!G21RuntimeFixture::joint_transaction(true)||!G21RuntimeFixture::joint_lower_sill_remap())return 1;
    const bool directional=G21RuntimeFixture::existing_owner_directional_contact();
    const bool resumed=G21RuntimeFixture::existing_owner_directional_contact(true);
    const bool lower_first=G21RuntimeFixture::independent_lower_outlet(false);
    const bool higher_first=G21RuntimeFixture::independent_lower_outlet(true);
    const bool formed_cascade=G21RuntimeFixture::formed_three_owner_cascade();
    const bool pending_peer=G21RuntimeFixture::pending_peer_search();
    const bool drowned_resume=G21RuntimeFixture::drowned_control_resume();
    const bool remote_revision=G21RuntimeFixture::physical_remote_revision();
    const bool physical_tube=G21RuntimeFixture::physical_tube_clearance();
    const bool physical_full=G21RuntimeFixture::physical_receiver_full_sleep_wake();
    const bool mixed=G21RuntimeFixture::mixed_passages(false,false,false)&&
        G21RuntimeFixture::mixed_passages(true,false,false)&&
        G21RuntimeFixture::mixed_passages(false,true,false)&&
        G21RuntimeFixture::mixed_passages(false,false,true);
    const bool physical_three=G21RuntimeFixture::physical_three_owner_transfer();
    const bool late_downstream=G21RuntimeFixture::late_downstream_discovery();
    std::cout<<"G21_MICRO_CASE_BEGIN existing_owner_independent_growth"<<std::endl;
    const bool independent_growth=G21RuntimeFixture::existing_owner_independent_growth();
    std::cout<<"G21_MICRO_CASE_END existing_owner_independent_growth "<<independent_growth<<std::endl;
    const bool partial_union=G21RuntimeFixture::existing_owner_partial_union();
    const bool far_wet=G21RuntimeFixture::existing_owner_far_wet_route()&&G21RuntimeFixture::existing_owner_far_wet_route(true)&&
        G21RuntimeFixture::wet_mouth_focus(false)&&G21RuntimeFixture::wet_mouth_focus(true)&&G21RuntimeFixture::wet_thin_band();
    const bool separated=G21RuntimeFixture::existing_owner_separated_lattice();
    const bool unknown=G21RuntimeFixture::owner_unknown_resume();
    const bool node_limit=G21RuntimeFixture::existing_owner_node_limit();
    const bool union_ok=G21RuntimeFixture::existing_owner_union();
    const bool formation=G21RuntimeFixture::formation_clearance();
    const bool aligned=G21RuntimeFixture::formation_lattice(false);
    const bool stale=G21RuntimeFixture::formation_lattice(true);
    const bool prefix=G21RuntimeFixture::exercise(false);
    const bool overlap=G21RuntimeFixture::exercise(true);
    const bool dry=G21RuntimeFixture::exercise(true,true,false,76);
    const bool dry10=G21RuntimeFixture::exercise(true,true,false,156);
    const bool mouth=G21RuntimeFixture::exercise(false,false,true);
    // Print exact failed predicate; do not collapse failures into one marker.
    if(!directional)std::cout<<"G21_MICRO_FAILED directional\n";
    if(!resumed)std::cout<<"G21_MICRO_FAILED resumed\n";
    if(!lower_first)std::cout<<"G21_MICRO_FAILED lower_first\n";
    if(!higher_first)std::cout<<"G21_MICRO_FAILED higher_first\n";
    if(!formed_cascade)std::cout<<"G21_MICRO_FAILED formed_cascade\n";
    if(!pending_peer)std::cout<<"G21_MICRO_FAILED pending_peer\n";
    if(!drowned_resume)std::cout<<"G21_MICRO_FAILED drowned_resume\n";
    if(!remote_revision)std::cout<<"G21_MICRO_FAILED remote_revision\n";
    if(!physical_tube)std::cout<<"G21_MICRO_FAILED physical_tube\n";
    if(!physical_full)std::cout<<"G21_MICRO_FAILED physical_full\n";
    if(!mixed)std::cout<<"G21_MICRO_FAILED mixed_passages\n";
    if(!physical_three)std::cout<<"G21_MICRO_FAILED physical_three\n";
    if(!late_downstream)std::cout<<"G21_MICRO_FAILED late_downstream\n";
    if(!independent_growth)std::cout<<"G21_MICRO_FAILED independent_growth\n";
    if(!partial_union)std::cout<<"G21_MICRO_FAILED partial_union\n";
    if(!far_wet)std::cout<<"G21_MICRO_FAILED far_wet\n";
    if(!separated)std::cout<<"G21_MICRO_FAILED separated\n";
    if(!unknown)std::cout<<"G21_MICRO_FAILED unknown\n";
    if(!node_limit)std::cout<<"G21_MICRO_FAILED node_limit\n";
    if(!union_ok)std::cout<<"G21_MICRO_FAILED union_ok\n";
    if(!formation)std::cout<<"G21_MICRO_FAILED formation\n";
    if(!aligned)std::cout<<"G21_MICRO_FAILED aligned\n";
    if(!stale)std::cout<<"G21_MICRO_FAILED stale\n";
    if(!prefix)std::cout<<"G21_MICRO_FAILED prefix\n";
    if(!overlap)std::cout<<"G21_MICRO_FAILED overlap\n";
    if(!dry)std::cout<<"G21_MICRO_FAILED dry\n";
    if(!dry10)std::cout<<"G21_MICRO_FAILED dry10\n";
    if(!mouth)std::cout<<"G21_MICRO_FAILED mouth\n";
    if(!directional||!resumed||!lower_first||!higher_first||!formed_cascade||!pending_peer||!drowned_resume||!remote_revision||!physical_tube||!physical_full||!mixed||!physical_three||!late_downstream||!independent_growth||!partial_union||!far_wet||!separated||!unknown||!node_limit||!union_ok||!formation||!aligned||!stale||!prefix||!overlap||!dry||!dry10||!mouth){std::cout<<"G21_MICRO_FALSE_PUBLICATION_REPRODUCED\n";return 1;}
    std::cout<<"G21_MICRO_PUBLICATION_PASS\n";return 0;
}
