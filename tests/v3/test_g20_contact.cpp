#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
// Run the affected RF-FIX-0 safety contract in the existing CI-OPT-2 group.
// No new workflow or historical qualification campaign.
#define RF_FIX0_EMBEDDED
#include "test_rf_fix0.cpp"
#undef RF_FIX0_EMBEDDED
int main(){
    Basin b;b.anchor={0,0,0};b.bottom_m=0;b.spacing_m=0.375;b.g20.initialized=true;
    b.geometry.slices.push_back({0.05,7,{{0.0,0.0}}});
    b.geometry.slices.push_back({0.10,14,{{0.0,0.0}}});
    index_certified_basin(b);
    Parcel p;p.position_m={0,0.70,0};p.half_axes_m={0.15,0.67,0.15};p.litres=63;
    auto floor=[](Vec3 at,std::uint64_t rev)->std::optional<double>{
        if(rev!=7)return std::nullopt;
        return at.y;
    };
    assert(p.position_m.y>0.08+0.5);
    assert(g20_parcel_contact(b,p,0.08,7,floor));
    auto unknown=[](Vec3 at,std::uint64_t)->std::optional<double>{
        if(at.y<0.07)return std::nullopt;
        return at.y;
    };
    assert(!g20_parcel_contact(b,p,0.08,7,unknown));
    auto ceiling=[](Vec3 at,std::uint64_t)->std::optional<double>{
        if(at.y>0.2&&at.y<0.4)return -1.0;
        return at.y;
    };
    assert(!g20_parcel_contact(b,p,0.08,7,ceiling));
    p.position_m.y=1.40;
    assert(!g20_parcel_contact(b,p,0.08,7,floor));
    p.position_m={0.30,0.70,0};
    auto wall=[](Vec3 at,std::uint64_t)->std::optional<double>{
        if(at.x>0.1&&at.x<0.2)return -1.0;
        return at.y;
    };
    assert(!g20_parcel_contact(b,p,0.08,7,wall));
    assert(!g20_parcel_contact(b,p,0.08,8,floor));
    // The actual lower flank of a wide ellipsoid can reach the column
    // even though its lower centre is outside the unchanged 50cm reach.
    p.position_m={0.8,0.25,0};p.half_axes_m={0.8,0.2,0.15};
    G20ContactEvidence evidence;
    assert(g20_parcel_contact(b,p,0.08,7,floor,&evidence));
    assert(evidence.reason==G20ContactReason::Accepted&&evidence.probes>0);
    auto flank_wall=[](Vec3 at,std::uint64_t)->std::optional<double>{
        return at.x>0.2&&at.x<0.3?-1.0:at.y;
    };
    assert(!g20_parcel_contact(b,p,0.08,7,flank_wall,&evidence));
    assert(evidence.reason==G20ContactReason::Solid);
    p.position_m.x=8;
    assert(!g20_parcel_contact(b,p,0.08,7,floor,&evidence));
    assert(evidence.reason==G20ContactReason::Footprint&&evidence.probes==0);
    p.position_m.y=2;
    assert(!g20_parcel_contact(b,p,0.08,7,floor,&evidence));
    assert(evidence.reason==G20ContactReason::Height&&evidence.probes==0);
    // Exact positive adjacent sample reuse is equivalent for stable geometry.
    std::uint64_t opportunities=0,saved=0;
    for(int i=0;i<20;++i)for(int j=0;j<8;++j){
        Parcel trial;trial.position_m={0.0125*i,0.20+0.025*j,0};
        trial.half_axes_m={0.15,0.15,0.15};trial.litres=20;
        for(int kind=0;kind<4;++kind){
            auto probe=[kind](Vec3 at,std::uint64_t rev)->std::optional<double>{
                if(rev!=7||(kind==1&&at.y<0.07))return std::nullopt;
                if(kind==2&&at.y>0.13&&at.y<0.22)return -1.0;
                return at.y;
            };
            G20ContactEvidence off,on;
            const auto rev=static_cast<std::uint64_t>(kind==3?8:7);
            const bool a=g20_parcel_contact(b,trial,0.12,rev,probe,&off,false,true);
            const bool c=g20_parcel_contact(b,trial,0.12,rev,probe,&on,true,true);
            assert(a==c&&off.reason==on.reason);
            assert(off.probes==on.probes+on.reused_probes);
            assert(off.repeat_opportunities==on.repeat_opportunities);
            assert(off.reused_probes==0);
            opportunities+=off.repeat_opportunities;saved+=on.reused_probes;
        }
    }
    assert(opportunities>0&&saved==opportunities);
    p.position_m={0,0.25,0};p.half_axes_m={0.15,0.15,0.15};
    assert(g20_parcel_contact(b,p,0.12,7,floor,&evidence,true,true));
    assert(!g20_parcel_contact(b,p,0.12,8,floor,&evidence,true,true));
    assert(evidence.reason==G20ContactReason::Unknown);
    // A partial C(h) band can have a real hydraulic head below the first
    // whole-litre footprint. Intake is allowed only when the certified
    // connected column proves the actual waterline on both sides.
    Basin partial;partial.anchor={0,0,0};partial.bottom_m=0.55;
    partial.spacing_m=0.375;partial.g20.initialized=true;
    partial.geometry.capacity={{0.55168106199802336,0},
        {0.75168106199802343,12},{0.85168106199802329,36}};
    partial.geometry.slices.push_back({0.75168106199802343,12,{{0,0}}});
    partial.geometry.slices.push_back({0.85168106199802329,36,{{0,0}}});
    index_certified_basin(partial);
    Parcel arrival;arrival.position_m={0,0.60,0};
    arrival.half_axes_m={0.08258889836,0.035,0.08258889836};arrival.litres=1;
    auto connected=[](Vec3 at,std::uint64_t rev)->std::optional<double>{
        if(rev!=11)return std::nullopt;
        return at.y-0.55; // known level bed with certified air above it
    };
    const Capacity physical_capacity({{0.55168106199802336,0},
        {0.75168106199802343,12},{0.85168106199802329,36}});
    const double one_litre_head=physical_capacity.head(1);
    assert(std::abs(one_litre_head-0.56834772866469008)<1e-12);
    assert(physical_capacity.volume_at(one_litre_head)==1);
    assert(g20_parcel_contact(partial,arrival,one_litre_head,11,
                              connected,&evidence));
    assert(evidence.reason==G20ContactReason::Accepted&&evidence.probes>0);
    // A blocked first certified column must not veto a different connected
    // column whose complete path to this same water interface is known free.
    Basin multi_column=partial;
    multi_column.connected_index.insert({-1,0,0});
    auto one_column_blocked=[](Vec3 at,std::uint64_t rev)->std::optional<double>{
        if(rev!=11)return std::nullopt;
        if(at.x<-.30)return -1.0;
        return at.y-0.55;
    };
    assert(g20_parcel_contact(multi_column,arrival,one_litre_head,11,
                              one_column_blocked,&evidence));
    assert(evidence.reason==G20ContactReason::Accepted);
    assert(!g20_parcel_contact(partial,arrival,partial.bottom_m,11,
                               connected,&evidence));
    assert(evidence.reason==G20ContactReason::Footprint);
    auto blocked_waterline=[](Vec3 at,std::uint64_t rev)->std::optional<double>{
        if(rev!=11)return std::nullopt;
        if(at.y>=0.56734772866469008&&at.y<=0.56934772866469008)return -1.0;
        return at.y-0.55;
    };
    assert(!g20_parcel_contact(partial,arrival,one_litre_head,11,
                               blocked_waterline,&evidence));
    assert(evidence.reason==G20ContactReason::Solid);
    auto unknown_waterline=[](Vec3 at,std::uint64_t rev)->std::optional<double>{
        if(rev!=11|| (at.y>=0.56734772866469008&&at.y<=0.56934772866469008))
            return std::nullopt;
        return at.y-0.55;
    };
    assert(!g20_parcel_contact(partial,arrival,one_litre_head,11,
                               unknown_waterline,&evidence));
    assert(evidence.reason==G20ContactReason::Unknown);
    // The contact proof does not change the existing admission or debit
    // contract: only the available physical headroom is consumed, and the
    // exact remainder stays owned by the moving parcel.
    Core intake_core(64,1);intake_core.add_material({"hydro:water"});
    Reservoir source;source.id="rf22c:source";source.material="hydro:water";
    source.capacity=Capacity({{0,0},{10,1000}});source.litres=100;
    source.terrain_revision=11;intake_core.add_reservoir(source);
    Reservoir receiver;receiver.id="rf22c:receiver";receiver.material="hydro:water";
    receiver.capacity=physical_capacity;receiver.litres=1;receiver.terrain_revision=11;
    intake_core.add_reservoir(receiver);
    Opening mouth;mouth.id="rf22c:mouth";mouth.source=source.id;
    mouth.throat={0,0.8,0};mouth.exit=mouth.throat;mouth.outward={0,-1,0};
    mouth.terrain_revision=11;mouth.sill_m=0.1;mouth.area_m2=0.2;
    mouth.coefficient=1;mouth.max_lps=40;mouth.target_parcel_litres=2;
    mouth.wet_connection_certified=true;intake_core.add_opening(mouth);
    auto all_air=[](Vec3,std::uint64_t)->std::optional<double>{return 100.0;};
    const auto birth=intake_core.step(0.05,11,all_air);
    assert(birth.parcels_spawned==1&&birth.emitted_litres==2);
    intake_core.close_opening(mouth.id);
    auto& moving=const_cast<Parcel&>(intake_core.parcels().front());
    moving.position_m=arrival.position_m;moving.half_axes_m=arrival.half_axes_m;
    assert(intake_core.audit("hydro:water").exact());
    partial.g21_pending_external_sill_m=physical_capacity.head(2);
    const auto limit=g21_admission_limit(partial,intake_core.reservoir(receiver.id));
    assert(limit==2&&limit-intake_core.reservoir(receiver.id).litres==1);
    assert(g20_parcel_contact(partial,moving,intake_core.reservoir(receiver.id).head(),11,
                              connected,&evidence));
    assert(intake_core.absorb_at(0,receiver.id,limit-1)==1);
    assert(intake_core.parcels().size()==1&&intake_core.parcels().front().litres==1);
    assert(intake_core.reservoir(receiver.id).litres==2);
    assert(intake_core.reservoir(receiver.id).capacity.maximum()==36);
    assert(intake_core.reservoir(receiver.id).head()==physical_capacity.head(2));
    assert(intake_core.audit("hydro:water").exact());
    const Reservoir full=Reservoir{receiver.id,receiver.material,physical_capacity,36};
    partial.g21_pending_external_sill_m=physical_capacity.head(36);
    const auto full_limit=g21_admission_limit(partial,full);
    assert(full_limit==36&&std::max<Litres>(0,full_limit-full.litres)==0);
    assert(intake_core.audit("hydro:water").exact());
    std::cout<<"RF22C_CONTACT_C_H_PARTIAL_ADMISSION_MASS_PASS head="
             <<one_litre_head<<" partial=1 full_headroom=0 ledger=exact\n";
    rf_fix0_cases();
    std::cout<<"G2F_ADJACENT_PROOF_EQUIVALENCE_PASS opportunities="<<opportunities<<" saved="<<saved<<"\n";
    std::cout<<"G20_3_LOWER_SURFACE_INTAKE_PASS\\n";
}
