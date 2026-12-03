#include "fluids/rpl2_basins.hpp"
#include <cassert>
#include <iostream>
using namespace sandbox::rpl;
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
    std::cout<<"G20_3_LOWER_SURFACE_INTAKE_PASS\\n";
}
