#pragma once
#include "scout_planar_support.hpp"
namespace sandbox::clean_hydraulics {
struct ScoutEdgeDeparture {
    ScoutMotion motion;
    double supported_time,clearance;
};
// Restricted convex seam: horizontal affine floor followed by a descending
// affine plane. Zero drag, axial motion, two adjacent roots. At the seam
// release the tangent constraint; the subsequent ballistic arc must be
// independently certified. No unsupported slide is committed.
template<class Provider> std::optional<ScoutEdgeDeparture> scout_edge_departure(
    Provider&& get,const ScoutMotion& start,double gravity,double friction,
    double dt,double reach,std::uint64_t revision){
    if(!std::isfinite(gravity)||gravity<=0||gravity>100||friction!=0||
       !std::isfinite(dt)||dt<=0||dt>1||!std::isfinite(reach)||reach<=0||reach>0.25)return std::nullopt;
    for(double p:start.position)if(!std::isfinite(p))return std::nullopt;
    const double v=start.velocity[0];
    if(!std::isfinite(v)||v<=0||v>100||start.velocity[1]!=0||start.velocity[2]!=0)return std::nullopt;
    std::array<std::int32_t,3> root{};
    for(std::size_t i=0;i<3;++i){
        const double k=std::floor(start.position[i]);
        if(k<=double(std::numeric_limits<std::int32_t>::min())||k>=double(std::numeric_limits<std::int32_t>::max()))return std::nullopt;
        root[i]=static_cast<std::int32_t>(k);
    }
    const double x=start.position[0]-root[0],y=start.position[1]-root[1],z=start.position[2]-root[2];
    if(x<=0||y<=reach||y>=1||z<=0||z>=1)return std::nullopt;
    const double t=(1-x)/v;
    if(t<=0||t>dt)return std::nullopt;
    auto next=root;++next[0];
    const auto a=get(root),b=get(next);
    if(classify(a,Box{},revision).state==Geometry::Unknown||classify(b,Box{},revision).state==Geometry::Unknown)return std::nullopt;
    const double c=a.corners[0],gy=double(a.corners[1])-c;
    const double gx=double(b.corners[2])-double(b.corners[0]);
    if(!std::isfinite(gy)||!std::isfinite(gx)||gy<=0.001||gx<=0.001)return std::nullopt;
    for(int iz=0;iz<2;++iz)for(int ix=0;ix<2;++ix)for(int iy=0;iy<2;++iy){
        const int i=iz*4+ix*2+iy;
        if(double(a.corners[i])!=c+iy*gy||double(b.corners[i])!=c+iy*gy+ix*gx)return std::nullopt;
    }
    const double value=c+gy*y,clearance=value/gy;
    if(value<=0.001001||value-gy*reach>=-0.001001||clearance>0.01)return std::nullopt;
    // Positive field along the supported prefix; at the seam the forward
    // directional derivative is strictly positive, so support recedes.
    auto motion=start;
    motion.position[0]=double(root[0])+1;
    return ScoutEdgeDeparture{motion,t,clearance};
}
}
