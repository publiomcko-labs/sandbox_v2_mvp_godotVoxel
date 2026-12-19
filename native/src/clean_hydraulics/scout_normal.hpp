#pragma once
#include "scout_contact.hpp"
namespace sandbox::clean_hydraulics {
struct ScoutSurface { double value; std::array<double,3> normal; };
// Local coordinates in [0,1]. Candidate only: a gradient does not prove
// contact or a collision-free tangent path. Reject root boundaries because
// adjacent interpolants may have different derivatives.
inline std::optional<ScoutSurface> scout_surface(const FieldCell& f,
    const std::array<double,3>& p,std::uint64_t revision){
    if(classify(f,Box{},revision).state==Geometry::Unknown)return std::nullopt;
    for(double x:p)if(!std::isfinite(x)||x<=0||x>=1)return std::nullopt;
    double value=0;
    std::array<double,3> gradient{};
    for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
        const double c=f.corners[z*4+x*2+y];
        const std::array<double,3> w{x?p[0]:1-p[0],y?p[1]:1-p[1],z?p[2]:1-p[2]};
        value+=c*w[0]*w[1]*w[2];
        gradient[0]+=c*(x?1:-1)*w[1]*w[2];
        gradient[1]+=c*(y?1:-1)*w[0]*w[2];
        gradient[2]+=c*(z?1:-1)*w[0]*w[1];
    }
    const double norm=scout_norm(gradient);
    if(!std::isfinite(norm)||norm<=0.001||std::abs(value)>0.001)return std::nullopt;
    for(auto& x:gradient)x/=norm;
    return ScoutSurface{value,gradient};
}
}
