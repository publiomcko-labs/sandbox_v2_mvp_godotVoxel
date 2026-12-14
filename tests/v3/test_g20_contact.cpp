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
    rf_fix0_cases();
    std::cout<<"G2F_ADJACENT_PROOF_EQUIVALENCE_PASS opportunities="<<opportunities<<" saved="<<saved<<"\n";
    std::cout<<"G20_3_LOWER_SURFACE_INTAKE_PASS\\n";
}
