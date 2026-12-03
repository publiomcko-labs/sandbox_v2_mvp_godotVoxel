#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <optional>
using namespace sandbox::rpl;
static auto dry=[](Vec3,std::uint64_t)->std::optional<double>{return 100.0;};
static sandbox::fluids::StaticRecipe recipe(){
    sandbox::fluids::StaticRecipe s;s.seed=12;return s;
}
static ReservoirSystem system(){
    return ReservoirSystem(recipe(),
        {"hydro:water",1000,1},{"hydro:lava",3000,15},128);
}
static Opening test_lip(const ReservoirSystem& world){
    Opening o;
    o.id="focal:test_shore";
    o.source=world.primary_id();
    o.terrain_revision=7;
    o.throat={0,0.85,0};o.exit={0,0.85,0};
    o.outward={0,-1,0};
    o.sill_m=0.25;
    o.area_m2=0.09;o.max_lps=20;
    o.target_parcel_litres=3;
    o.wet_connection_certified=true;
    return o;
}
static auto bowl=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
    if(rev!=7)return std::nullopt;
    const double radius=std::hypot(p.x,p.z);
    const double floor=radius>3.0&&radius<5.0?2.2:
                       radius>=5.0?-1.0:0.0;
    return p.y-floor;
};
// Controlled fixture driver: saturate only with real RPL0 births in a
// known-free part of this test basin. No direct litre assignment/injection,
// and no speculative survey. This driver isolates the owner geometry gate;
// the separate G20 runtime test exercises normal parcel intake.
template<class Sampler>
static void saturate(ReservoirSystem& model,const Id& id,Sampler&& sdf){
    Opening inlet=test_lip(model);
    inlet.id="focal:controlled_saturation";
    inlet.throat={0,0.3,0};inlet.exit={0,0.3,0};
    inlet.outward={1,0,0};inlet.area_m2=0.40;
    inlet.target_parcel_litres=20;
    for(int i=0;i<1000;++i){
        const auto& owner=model.core().reservoir(id);
        const auto remaining=owner.capacity.maximum()-owner.litres;
        if(remaining==0)break;
        inlet.max_lps=std::min(5000.0,static_cast<double>(remaining)/0.05);
        if(model.core().openings().contains(inlet.id))model.core().recertify_opening(inlet);
        else model.core().add_opening(inlet);
        model.core().step(0.05,7,sdf);
        for(std::size_t p=0;p<model.core().parcels().size();){
            const auto parcel=model.core().parcels()[p];
            if(parcel.source_opening!=inlet.id){++p;continue;}
            assert(certify_basin_intake(parcel.position_m,model.core().reservoir(id).head(),7,sdf,0.001));
            assert(model.core().absorb_at(p,id,parcel.litres)==parcel.litres);
        }
        assert(model.core().audit("hydro:water").exact());
    }
    model.core().close_opening(inlet.id);
    assert(model.core().reservoir(id).litres==model.core().reservoir(id).capacity.maximum());
}
int main(){
    // An unbounded flat channel can qualify temporally, but cannot mint
    // a finite reservoir from the investigation horizon.
    {
        auto model=system();
        auto flat=[](Vec3 p,std::uint64_t)->std::optional<double>{return p.y;};
        auto o=test_lip(model);
        model.core().add_opening(o);
        assert(model.step(0.05,7,flat).ledger_exact);
        model.core().close_opening(o.id);
        for(int i=0;i<260;++i){
            const auto step=model.step(0.05,7,flat);
            assert(step.ledger_exact);
            assert(model.basins().empty());
        }
        assert(model.survey_reasons().contains("g20_temporal_candidate_selected"));
        assert(model.last_temporal_candidate().age_s>=5.0-1e-9);
        assert(model.core().audit("hydro:water").exact());
        std::cout<<"G20_1_OPEN_CHANNEL_NO_OWNER_PASS\n";
    }

    // G19: certified capacity saturation changes geometry CPU scheduling,
    // not physical capacity or allowable spill. Four turns retain exactly
    // the prior number of bounded surveys, with at least one independent
    // mobile-region turn even when a provisional owner cannot absorb.
    {
        assert(!r14_capacity_exhausted(0,100));
        assert(!r14_capacity_exhausted(99,100));
        assert(r14_capacity_exhausted(100,100));
        assert(r14_capacity_exhausted(120,100));
        std::size_t normal_regions=0,normal_owners=0;
        std::size_t pressure_regions=0,pressure_owners=0;
        for(std::uint64_t tick=0;tick<20;++tick){
            normal_regions+=r14_parcel_region_turn(tick,false);
            normal_owners+=r14_owner_region_turn(tick,false);
            pressure_regions+=r14_parcel_region_turn(tick,true);
            pressure_owners+=r14_owner_region_turn(tick,true);
            // The old two-survey burst remains two on the fourth tick;
            // pressure never increases total calls on any frame.
            const int before=
                (r14_parcel_region_turn(tick,false)?1:0)+
                (r14_owner_region_turn(tick,false)?1:0);
            const int after=
                (r14_parcel_region_turn(tick,true)?1:0)+
                (r14_owner_region_turn(tick,true)?1:0);
            assert(before==after);
        }
        assert(normal_regions==20 && normal_owners==5);
        assert(pressure_regions==5 && pressure_owners==20);
        assert(normal_regions+normal_owners==
               pressure_regions+pressure_owners);
    }
    // G17: independent FIFO fairness despite a permanently UNKNOWN first
    // owner; insertion/removal must not lose the persistent cursor.
    {
        std::map<int,int> pending{{1,10},{2,20},{3,30}};
        std::optional<int> last;
        for(int round=0;round<4;++round)
            for(int id=1;id<=3;++id){
                const auto choice=r14_fair_pending_turn(pending,last);
                assert(choice!=pending.end());
                assert(choice->first==id);
            }
        pending.erase(2);
        assert(r14_fair_pending_turn(pending,last)->first==1);
        assert(r14_fair_pending_turn(pending,last)->first==3);
        pending.emplace(2,20);
        assert(r14_fair_pending_turn(pending,last)->first==1);
        assert(r14_fair_pending_turn(pending,last)->first==2);
        assert(r14_fair_pending_turn(pending,last)->first==3);
        pending.clear();
        assert(r14_fair_pending_turn(pending,last)==pending.end());
    }
    // A partial capacity must be a strict extension of the same certified
    // lower SDF layers, not a replacement from an incompatible lattice.
    {
        sandbox::fluids::DomainCertificate base,next;
        base.capacity={{0.1,0},{0.475,100}};
        sandbox::fluids::DomainFootprint layer;
        layer.head=0.475;
        layer.centers_xz={{0.0,0.0},{0.375,0.0}};
        base.slices.push_back(layer);
        next=base;
        next.capacity.push_back({0.85,210});
        auto next_layer=layer;
        next_layer.head=0.85;
        next.slices.push_back(next_layer);
        assert(r14_same_retained_prefix(base,next));
        next.capacity[1].litres=99;
        assert(!r14_same_retained_prefix(base,next));
        next.capacity[1].litres=100;
        next.slices[0].centers_xz.push_back({0.75,0.0});
        assert(!r14_same_retained_prefix(base,next));
    }
    {
        // G16 GPU witness: the saddle is at x91, but the exterior path
        // is not actually outside the certified basin until x103.
        // Early self-return is NOT an external receipt. This test does
        // not move any mass or invent a basin / pressure / sill.
        const std::vector<std::array<double,3>> exterior={
            {91.274,2.515,26.964},{91.649,2.515,26.964},
            {103.274,2.515,26.964},{103.649,2.515,26.964}};
        const Vec3 axes{0.3,0.2,0.3};
        assert(!ReservoirSystem::crossed_exterior_witness(
            exterior,{92.1,2.7,26.964},axes));
        assert(!ReservoirSystem::crossed_exterior_witness(
            exterior,{103.4,2.7,26.964},axes));
        assert(ReservoirSystem::crossed_exterior_witness(
            exterior,{103.9,2.7,26.964},axes));
        assert(!ReservoirSystem::crossed_exterior_witness(
            exterior,{103.9,2.7,29.1},axes));
        assert(!ReservoirSystem::crossed_exterior_witness(
            {{91.274,2.515,26.964}},
            {103.9,2.7,26.964},axes));
    }
    {
        auto model=system();
        model.set_revision(7);
        assert(model.core().audit("hydro:water").exact());
        assert(model.core().parcels().empty());
        assert(model.basins().empty());
        // Source edits in untouched solid must not create ownership.
        auto rock=[](Vec3,std::uint64_t)->std::optional<double>{return -1;};
        assert(model.on_edit({recipe().center_x+recipe().radius,
                              recipe().head-1,recipe().center_z},
                            1.5,false,7,rock)==0);
        assert(model.core().parcels().empty());
        assert(model.core().audit("hydro:water").exact());
    }
    {
        auto model=system();
        model.set_revision(7);
        auto o=test_lip(model);
        model.core().add_opening(o);
        auto first=model.step(0.05,7,bowl);
        assert(first.ledger_exact);
        assert(model.core().parcels().size()>=1);
        model.core().close_opening(o.id);
        bool retained_owner=false,certified=false;
        for(int n=0;n<2400;++n){
            if(!model.basins().empty() && !model.basins().begin()->second.geometry.physical_sill)
                saturate(model,model.basins().begin()->first,bowl);
            auto q=model.step(0.05,7,bowl);
            assert(q.ledger_exact);
            if(!model.basins().empty()){
                if(!retained_owner){
                    const auto& first_basin=model.basins().begin()->second;
                    assert(model.received_from_outlet().at(first_basin.id).at(o.id)==1);
                    assert(model.core().reservoir(first_basin.id).litres==1);
                }
                retained_owner=true;
                if(model.basins().begin()->second.geometry.physical_sill){
                    certified=true;
                    break;
                }
                // A provisional retained owner is permitted before the
                // independent physical exterior path is certified.
                assert(model.basins().begin()->second.outlets.empty());
            }
        }
        // Positive proof, NOT an optional assertion: actual SDF-connected
        // rock crest, automatically minted owner and physically absorbed
        // nonzero litres. Synthetic SDF is a CORE fixture only; GPU still
        // requires real VoxelTool SDF and A->B->C delivery.
        if(!certified){
            std::cerr<<"R14_FORMATION_DEFERRED status="
                     <<model.last_survey_reason()<<" probes="
                     <<model.last_survey_probes()<<" reasons=";
            for(const auto& [reason,count]:model.survey_reasons())
                std::cerr<<reason<<":"<<count<<",";
            std::cerr<<"\\n";
        }
        assert(retained_owner && certified);
        assert(model.basins().size()==1);
        const auto& basin=model.basins().begin()->second;
        assert(basin.geometry.certified());
        assert(basin.geometry.physical_sill);
        assert(basin.geometry.spill_edges.size()>=1);
        const auto& owner=model.core().reservoir(basin.id);
        assert(owner.litres>0);
        assert(owner.capacity.maximum()>=owner.litres);
        // The test lip is capped at 20 L/s: over a 50 ms tick its first
        // owner is exactly 1L, not the 3L target parcel size.
        assert(model.received_litres().at(basin.id)>0);
        // Initial physical 1L receipt was checked before demand.
        // Subsequent test-driver births are separately ledger-audited.
        assert(model.received_from_outlet().at(basin.id).at(o.id)==1);
        assert(model.core().audit("hydro:water").exact());
    }
    // Lower SDF-closed capacity must absorb physical arrivals without an
    // invented outlet when upper sill/exterior samples are not resident.
    {
        auto model=system();
        model.set_revision(7);
        auto lip=test_lip(model);
        lip.id="focal:pending_sill";
        model.core().add_opening(lip);
        // Rock rim >4m: increasing resident SDF height from 1.7 to 2.7m
        // reveals strictly more closed C(h), but cannot prove any spill.
        double resident_top=1.70;
        auto retained_sdf=[&](Vec3 p,std::uint64_t rev)
                ->std::optional<double>{
            if(rev!=7 || p.y>resident_top)return std::nullopt;
            const double radial=std::hypot(p.x,p.z);
            const double floor=radial>3.0&&radial<5.0?4.2:
                               radial>=5.0?-1.0:0.0;
            return p.y-floor;
        };
        auto first=model.step(0.05,7,retained_sdf);
        assert(first.ledger_exact);
        model.core().close_opening(lip.id);
        bool formed=false;
        for(int n=0;n<400;++n){
            const auto step=model.step(0.05,7,retained_sdf);
            assert(step.ledger_exact);
            if(!model.basins().empty()){
                formed=true;
                break;
            }
        }
        if(!formed){
            std::cerr<<"R14_RETAINED_DIAG reason="
                     <<model.last_survey_reason()
                     <<" survey="<<model.last_survey_probes();
            for(const auto& [why,count]:model.survey_reasons())
                std::cerr<<" "<<why<<"="<<count;
            for(const auto& parcel:model.core().parcels())
                std::cerr<<" parcel="<<parcel.id<<":"<<parcel.position_m.x
                    <<","<<parcel.position_m.y<<","<<parcel.position_m.z
                    <<" litres="<<parcel.litres;
            std::cerr<<"\\n";
        }
        assert(formed);
        const auto& basin=model.basins().begin()->second;
        assert(basin.r14_status!="SPILL_CERTIFIED");
        assert(basin.outlets.empty());
        assert(basin.geometry.capacity.size()>=2);
        assert(basin.geometry.state=="r14_retained_pending");
        assert(model.core().reservoir(basin.id).litres>0);
        const Id established_id=basin.id;
        const Litres cold_volume=model.core().reservoir(established_id).litres;
        const Litres initial_capacity=
            model.core().reservoir(established_id).capacity.maximum();
        resident_top=2.70; // same terrain revision; UNKNOWN becomes known
        // A cold owner must not spend work or change C(h) merely because
        // higher SDF became resident. Actual fill is the new authorization.
        for(int n=0;n<100;++n){
            const auto q=model.step(0.05,7,retained_sdf);
            assert(q.ledger_exact);
            assert(model.core().reservoir(established_id).capacity.maximum()==initial_capacity);
            assert(model.core().reservoir(established_id).litres==cold_volume);
        }
        saturate(model,established_id,retained_sdf);
        const Litres initial_volume=model.core().reservoir(established_id).litres;
        bool extended=false;
        for(int n=0;n<1600;++n){
            const auto q=model.step(0.05,7,retained_sdf);
            assert(q.ledger_exact);
            assert(model.basins().contains(established_id));
            assert(model.core().reservoir(established_id).litres==
                   initial_volume);
            if(model.core().reservoir(established_id).capacity.maximum()>
               initial_capacity){
                extended=true;
                break;
            }
        }
        if(!extended){
            std::cerr<<"G17_INCREMENTAL_EXTENSION_DIAG max_old="
                     <<initial_capacity<<" max_now="
                     <<model.core().reservoir(established_id)
                        .capacity.maximum();
            for(const auto& [name,count]:model.survey_reasons())
                std::cerr<<" "<<name<<"="<<count;
            std::cerr<<"\\n";
        }
        assert(extended);
        assert(model.basins().at(established_id).outlets.empty());
        assert(model.core().audit("hydro:water").exact());
    }
    {
        auto model=system();
        auto no_data=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        const auto q=model.step(0.05,7,no_data);
        assert(q.ledger_exact);
        assert(q.formed==0&&model.basins().empty());
        assert(model.core().audit("hydro:lava").exact());
    }
    {
        auto model=system();
        model.set_revision(7);
        const Vec3 edit{recipe().center_x+recipe().radius,
                        recipe().head-1,recipe().center_z};
        // Fully known air on a physical coast cut, not a route or receiver.
        const auto opened=model.on_edit(edit,1.5,false,7,dry);
        assert(opened==1);
        auto q=model.step(0.05,7,dry);
        assert(q.ledger_exact);
        // Unrelated edit changes the terrain revision: an unchanged physical
        // aperture is re-certified automatically without a second brush.
        q=model.step(0.05,8,dry);
        assert(q.ledger_exact);
        assert(model.core().opening("rpl:lake-opening:0").geometry.
               terrain_revision==8);
        assert(model.core().opening("rpl:lake-opening:0").emitted_litres>0);
        auto no_data=[](Vec3,std::uint64_t)->std::optional<double>{
            return std::nullopt;
        };
        model.step(0.05,9,no_data);
        assert(model.core().opening("rpl:lake-opening:0").state==
               OutletState::Unknown);
        for(int t=0;t<22;++t){
            q=model.step(0.05,9,dry);
            assert(q.ledger_exact);
        }
        assert(model.core().opening("rpl:lake-opening:0").geometry.
               terrain_revision==9);
        assert(model.core().opening("rpl:lake-opening:0").state!=
               OutletState::Unknown);
        const auto emitted=model.core().audit("hydro:water").parcels;
        assert(emitted>0);
        assert(model.core().reservoir(model.primary_id()).litres==
               recipe().capacity_litres(recipe().head)-emitted);
        // Multiple outlets must not fabricate source ownership.
        model.on_edit({edit.x,edit.y,edit.z+8},1.5,false,7,dry);
        for(int n=0;n<5;++n){
            q=model.step(0.05,7,dry);assert(q.ledger_exact);
        }
        assert(model.core().audit("hydro:water").exact());
    }
    {
        // A 5L moving owner may partially fill a 3L finite volume. It must
        // retain 2L with correctly scaled ellipsoid and exactly one owner.
        auto model=system();
        auto o=test_lip(model);
        o.max_lps=100;o.target_parcel_litres=5;
        model.core().add_opening(o);
        model.step(0.05,7,dry);
        assert(!model.core().parcels().empty());
        const auto original=model.core().parcels().front();
        assert(original.litres==5);
        Reservoir small;
        small.id="test:partial";small.material="hydro:water";
        small.capacity=Capacity({{0,0},{1,3}});
        model.core().add_reservoir(small);
        const auto accepted=model.core().absorb_at(0,small.id,5);
        assert(accepted==3);
        assert(model.core().reservoir(small.id).litres==3);
        assert(model.core().parcels().front().litres==2);
        const auto& residual=model.core().parcels().front();
        const double old_volume=original.half_axes_m.x*
            original.half_axes_m.y*original.half_axes_m.z;
        const double new_volume=residual.half_axes_m.x*
            residual.half_axes_m.y*residual.half_axes_m.z;
        assert(std::abs(new_volume/old_volume-0.4)<1e-8);
        assert(model.core().audit("hydro:water").exact());
    }
    {
        // Known rock-walled basin has finite connected capacity without a
        // finite escape saddle. It must be cold/static with ZERO outlets.
        auto sealed=[](Vec3 p,std::uint64_t rev)->std::optional<double>{
            if(rev!=7)return std::nullopt;
            const double radius=std::hypot(p.x,p.z);
            if(radius>3.1)return -1.0;
            return p.y;
        };
        auto model=system();
        auto o=test_lip(model);
        model.core().add_opening(o);
        model.step(0.05,7,sealed);
        model.core().close_opening(o.id);
        bool formed=false;
        for(int i=0;i<160;++i){
            const auto q=model.step(0.05,7,sealed);
            assert(q.ledger_exact);
            if(!model.basins().empty()){formed=true;break;}
        }
        assert(formed);
        const auto& basin=model.basins().begin()->second;
        assert(basin.outlets.empty());
        assert(!basin.geometry.open_boundary);
        assert(model.core().reservoir(basin.id).litres>0);
        assert(model.core().audit("hydro:water").exact());
    }
    {
        // Real 10x orifice cross-section is not inferred from the stress flag.
        // Wide, known SDF air can certify 2.7m²; a 30cm thin cut must
        // retain the original safe 0.27m². No fake fluid volume permitted.
        const auto origin=recipe();
        const Vec3 margin{origin.center_x+origin.radius,
                          origin.head-0.35,origin.center_z};
        auto wide=ReservoirSystem(origin,
            {"hydro:water",1000,1},{"hydro:lava",3000,15},128,10);
        assert(wide.on_edit(margin,1.5,false,7,dry)==1);
        const double area=wide.core().opening("rpl:lake-opening:0").
                          geometry.area_m2;
        assert(area>2.0&&area<=2.7+1e-9);
        assert(std::abs(wide.core().opening("rpl:lake-opening:0").
                        geometry.throat.y-(origin.head-2.75))<1e-9);
        // A shallow semicircular test misses a physically open horizontal
        // channel with submerged vertical clearance. The RPL3 10x source
        // must certify real slit area, not leave 10x at the 1x 0.27m².
        auto slit=[&](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::abs(p.y-(origin.head-1.75))<0.32?100.0:-1.0;
        };
        auto channel=ReservoirSystem(origin,
            {"hydro:water",1000,1},{"hydro:lava",3000,15},128,10);
        assert(channel.on_edit(margin,1.5,false,7,slit)==1);
        const auto& certified=channel.core().opening("rpl:lake-opening:0").
                              geometry;
        assert(std::abs(certified.throat.y-(origin.head-1.75))<1e-9);
        assert(certified.area_m2>=0.99&&certified.area_m2<2.0);
        // Reject an invented deeper outlet when the excavated lower
        // channel is actually solid; same bounded SDF geometry both modes.
        auto deep_rock=[&](Vec3 p,std::uint64_t)
            ->std::optional<double>{
            return p.y>=origin.head-1.75-0.001?100.0:-1.0;
        };
        auto blocked_below=ReservoirSystem(origin,
            {"hydro:water",1000,1},{"hydro:lava",3000,15},128,1);
        assert(blocked_below.on_edit(margin,1.5,false,7,deep_rock)==1);
        assert(std::abs(blocked_below.core().opening("rpl:lake-opening:0").
                        geometry.throat.y-(origin.head-1.75))<1e-9);
        auto reference=ReservoirSystem(origin,
            {"hydro:water",1000,1},{"hydro:lava",3000,15},128,1);
        assert(reference.on_edit(margin,1.5,false,7,dry)==1);
        assert(std::abs(reference.core().opening("rpl:lake-opening:0").
                        geometry.throat.y-(origin.head-2.75))<1e-9);
        assert(std::abs(reference.core().opening("rpl:lake-opening:0").
                        geometry.area_m2-0.27)<1e-9);
        auto narrow=[](Vec3 p,std::uint64_t)->std::optional<double>{
            return std::abs(p.y-(recipe().head-0.35))<0.15?100.0:-1.0;
        };
        auto thin=ReservoirSystem(origin,
            {"hydro:water",1000,1},{"hydro:lava",3000,15},128,10);
        assert(thin.on_edit(margin,1.5,false,7,narrow)==1);
        assert(std::abs(thin.core().opening("rpl:lake-opening:0").
                        geometry.area_m2-0.27)<1e-9);
        assert(wide.core().audit("hydro:water").exact());
        assert(thin.core().audit("hydro:water").exact());
    }
    {
        // Cold C basin must absorb water as C(h) rises across surveyed
        // SDF-connected strata, without per-frame floods or new owners.
        Basin rising;
        rising.anchor={10.0,-3.9,20.0};
        rising.bottom_m=-4.0;
        rising.spacing_m=0.75;
        rising.geometry.open_boundary=true;
        rising.geometry.wet_connected_cells={{0,0,0}};
        rising.geometry.slices.push_back(
            {-3.25,100,{{10.0,20.0}}});
        rising.geometry.slices.push_back(
            {-2.50,200,{{10.0,20.0},{10.75,20.0}}});
        // Breached exterior of the last surveyed level is NOT C's
        // connected reservoir; it must remain available to distinct owners.
        rising.geometry.slices.push_back(
            {-1.75,300,{{30.0,20.0}}});
        index_certified_basin(rising);
        assert(rising.connected_index.contains({0,0,0}));
        assert(rising.connected_index.contains({1,1,0}));
        assert(!rising.connected_index.contains({27,2,0}));
        assert(rising.connected_index.size()==3);
    }
    {
        // A native 20L cold basin's head can coincide with the
        // solid SDF bed (SDF=0 at y=0). The real arriving parcel at
        // y=0.2 must be admitted once its indexed wet component matches,
        // without sampling the solid floor as an alleged contact point.
        const auto floor=[](Vec3 p,std::uint64_t rev)
            ->std::optional<double>{
            if(rev!=17)return std::nullopt;
            return p.y;
        };
        assert(certify_basin_intake({0,0.20,0},0.0,17,floor));
        assert(certify_basin_intake({0,0.04,0},0.0,17,
            [](Vec3 p,std::uint64_t)->std::optional<double>{
                return p.y+1.0;
            }));
        assert(!certify_basin_intake({0,0.20,0},0.0,18,floor));
        assert(!certify_basin_intake({0,0.20,0},0.0,17,
            [](Vec3,std::uint64_t)->std::optional<double>{
                return -1.0;
            }));
        assert(!certify_basin_intake({0,0.80,0},0.0,17,floor));
        // A thin rock barrier between the two known-free endpoints
        // also invalidates the contact, not merely the endpoints.
        assert(!certify_basin_intake({0,0.4,0},0.0,17,
            [](Vec3 p,std::uint64_t)->std::optional<double>{
                if(p.y>0.18&&p.y<0.28)return -1.0;
                return 2.0;
            }));
    }
    std::cout<<"RPL2_BASINS_GCC_MSVC_FOCAL_PASS\n";
}
