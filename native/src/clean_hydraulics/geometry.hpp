#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
namespace sandbox::clean_hydraulics {
// Coordinates are relative to one native voxel, in exact sixteenths.
struct Box { std::array<int,3> lo{0,0,0}, hi{16,16,16}; };
enum class Geometry { Free, Solid, Mixed, Unknown };
struct FieldCell {
    // ZXY ordering: z*4+x*2+y. Values decoded by the GEO authority.
    std::array<float,8> corners{};
    std::uint64_t revision=0;
    bool available=false;
};
struct Bounds { Geometry state=Geometry::Unknown; double lower=0, upper=0; };
inline bool valid(const Box& b) {
    for (int i=0;i<3;++i) if(b.lo[i]<0 || b.hi[i]>16 || b.lo[i]>b.hi[i]) return false;
    return true;
}
inline Bounds classify(const FieldCell& c,const Box& b,std::uint64_t revision) {
    if(!c.available || c.revision!=revision || !valid(b)) return {};
    for(float v:c.corners) if(!std::isfinite(v) || std::abs(v)>501.0f) return {};
    // Dyadic weights; decoded float inputs; double accumulation. Absolute
    // guard also covers the existing three-stage float GEO interpolation
    // at exactly representable local coordinates (no world-coordinate claim).
    constexpr double guard=0.001;
    double lo=std::numeric_limits<double>::infinity(), hi=-lo;
    for(int z:{b.lo[2],b.hi[2]}) for(int x:{b.lo[0],b.hi[0]}) for(int y:{b.lo[1],b.hi[1]}) {
        double sum=0;
        for(int iz=0;iz<2;++iz) for(int ix=0;ix<2;++ix) for(int iy=0;iy<2;++iy) {
            const int w=(iz?z:16-z)*(ix?x:16-x)*(iy?y:16-y);
            sum+=double(c.corners[iz*4+ix*2+iy])*double(w)/4096.0;
        }
        lo=std::min(lo,sum); hi=std::max(hi,sum);
    }
    // Exact all-zero / nonpositive native corners prove the mathematical
    // interpolant solid; float-authority equivalence near zero is deferred.
    if(std::all_of(c.corners.begin(),c.corners.end(),[](float v){return v==0;})) return {Geometry::Solid,0,0};
    lo-=guard; hi+=guard;
    return {lo>0?Geometry::Free:hi<=0?Geometry::Solid:Geometry::Mixed,lo,hi};
}
}
