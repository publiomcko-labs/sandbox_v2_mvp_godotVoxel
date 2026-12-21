#pragma once
#include "scout_edge_departure.hpp"
namespace sandbox::clean_hydraulics {
// Restricted inclined seam: positive X, no reversal, two affine roots,
// matching face samples and a strictly receding destination plane.
template<class Provider> std::optional<ScoutEdgeDeparture> scout_inclined_departure(
    Provider&& get,const ScoutMotion& start,const std::array<double,3>& normal,
    double gravity,double friction,double dt,double reach,std::uint64_t revision){
    if(!std::isfinite(dt)||dt<=0||dt>1||!std::isfinite(reach)||reach<=0||reach>0.25)return std::nullopt;
    try{
        const auto end=scout_slide(start,normal,gravity,friction,dt);
        if(start.velocity[0]<=0||end.velocity[0]<=0)return std::nullopt;
        std::array<std::int32_t,3> root{};
        for(std::size_t i=0;i<3;++i){
            const double k=std::floor(start.position[i]);
            if(!std::isfinite(k)||k<=double(std::numeric_limits<std::int32_t>::min())||k>=double(std::numeric_limits<std::int32_t>::max()))return std::nullopt;
            root[i]=static_cast<std::int32_t>(k);
        }
        const double seam=double(root[0])+1;
        if(start.position[0]>=seam||end.position[0]<seam)return std::nullopt;
        double lo=0,hi=dt;
        for(int i=0;i<48;++i){
            const double mid=(lo+hi)*0.5;
            if(scout_slide(start,normal,gravity,friction,mid).position[0]<seam)lo=mid;else hi=mid;
        }
        auto m=scout_slide(start,normal,gravity,friction,hi);
        if(std::abs(m.position[0]-seam)>1e-10)return std::nullopt;
        const auto acc=scout_tangent({0,-gravity,0},normal);
        for(std::size_t i=1;i<3;++i){
            const double pad=std::max(std::abs(acc[i]-friction*start.velocity[i]),std::abs(acc[i]-friction*m.velocity[i]))*hi*hi/8+1e-7;
            if(std::min(start.position[i],m.position[i])-pad-(i==1?reach:0)<=root[i]||
               std::max(start.position[i],m.position[i])+pad>=double(root[i])+1)return std::nullopt;
        }
        auto adjacent=root;++adjacent[0];
        const auto a=get(root),b=get(adjacent);
        if(classify(a,Box{},revision).state==Geometry::Unknown||classify(b,Box{},revision).state==Geometry::Unknown)return std::nullopt;
        const double c=a.corners[0],d=b.corners[0];
        const std::array<double,3> g{double(a.corners[2])-c,double(a.corners[1])-c,double(a.corners[4])-c};
        const std::array<double,3> h{double(b.corners[2])-d,double(b.corners[1])-d,double(b.corners[4])-d};
        if(g[1]<=0.001||h[0]<=g[0]+0.001||h[1]!=g[1]||h[2]!=g[2]||d!=c+g[0])return std::nullopt;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
            const int i=z*4+x*2+y;
            if(double(a.corners[i])!=c+x*g[0]+y*g[1]+z*g[2]||
               double(b.corners[i])!=d+x*h[0]+y*h[1]+z*h[2])return std::nullopt;
        }
        const double norm=scout_norm(g);
        for(std::size_t i=0;i<3;++i)if(std::abs(g[i]/norm-normal[i])>1e-12)return std::nullopt;
        double value=c;
        for(std::size_t i=0;i<3;++i)value+=g[i]*(start.position[i]-root[i]);
        const double clearance=value/norm;
        if(value<=0.001001||value-g[1]*reach>=-0.001001||clearance>0.01)return std::nullopt;
        if(scout_dot(h,m.velocity)<=0.001)return std::nullopt;
        m.position[0]=seam;
        return ScoutEdgeDeparture{m,hi,clearance};
    }catch(const std::invalid_argument&){return std::nullopt;}
}
 // Signed horizontal face adapter. Reflect root indices and corner ordering
 // together; the existing positive-X certificate remains the sole proof.
template<class Provider> std::optional<ScoutEdgeDeparture> scout_oriented_departure(
    Provider&& get,const ScoutMotion& start,const std::array<double,3>& normal,
    double gravity,double friction,double dt,double reach,std::uint64_t revision,
    std::size_t axis,int sign){
    if((axis!=0&&axis!=2)||(sign!=1&&sign!=-1))return std::nullopt;
    const std::size_t other=2-axis;
    auto transform=[&](const std::array<double,3>& p){
        return std::array<double,3>{sign*p[axis],p[1],p[other]};
    };
    auto inverse=[&](const std::array<double,3>& p){
        std::array<double,3> out{};out[axis]=sign*p[0];out[1]=p[1];out[other]=p[2];return out;
    };
    auto provider=[&](const std::array<std::int32_t,3>& k){
        std::array<std::int32_t,3> root{};
        root[axis]=sign==1?k[0]:static_cast<std::int32_t>(-std::int64_t(k[0])-1);
        root[1]=k[1];root[other]=k[2];
        auto f=get(root);const auto corners=f.corners;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y){
            std::array<int,3> p{};p[axis]=sign==1?x:1-x;p[1]=y;p[other]=z;
            f.corners[z*4+x*2+y]=corners[p[2]*4+p[0]*2+p[1]];
        }
        return f;
    };
    auto e=scout_inclined_departure(provider,ScoutMotion{transform(start.position),transform(start.velocity)},
        transform(normal),gravity,friction,dt,reach,revision);
    if(e){e->motion.position=inverse(e->motion.position);e->motion.velocity=inverse(e->motion.velocity);}
    return e;
}
}
