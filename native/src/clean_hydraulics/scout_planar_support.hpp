#pragma once
#include "scout_slide_step.hpp"
#include "scout_support_world.hpp"
namespace sandbox::clean_hydraulics {
// Restricted continuous support certificate: exact affine root, constant
// tangent plane, entire trajectory and vertical probe inside that root.
template<class Provider> bool scout_planar_support(Provider&& get,const ScoutMotion& start,
    const std::array<double,3>& normal,double gravity,double friction,double dt,double reach,
    std::uint64_t revision){
    if(!std::isfinite(reach)||reach<=0||reach>0.25)return false;
    try{
        const auto end=scout_slide(start,normal,gravity,friction,dt);
        const auto a=scout_tangent({0,-gravity,0},normal);
        std::array<std::int32_t,3> root{};
        for(std::size_t i=0;i<3;++i){
            const double k=std::floor(start.position[i]);
            if(!std::isfinite(k)||k<double(std::numeric_limits<std::int32_t>::min())||k>double(std::numeric_limits<std::int32_t>::max()))return false;
            root[i]=static_cast<std::int32_t>(k);
            const double acc=std::max(std::abs(a[i]-friction*start.velocity[i]),std::abs(a[i]-friction*end.velocity[i]));
            const double pad=acc*dt*dt/8+1e-7;
            if(std::min(start.position[i],end.position[i])-pad-(i==1?reach:0)<=k||
               std::max(start.position[i],end.position[i])+pad>=k+1)return false;
        }
        const auto f=get(root);
        if(classify(f,Box{},revision).state==Geometry::Unknown)return false;
        const double c=f.corners[0];
        const std::array<double,3> g{double(f.corners[2])-c,double(f.corners[1])-c,double(f.corners[4])-c};
        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
            if(double(f.corners[z*4+x*2+y])!=c+x*g[0]+y*g[1]+z*g[2])return false;
        const double norm=scout_norm(g);
        if(norm<=0.001||g[1]<=0.001)return false;
        for(std::size_t i=0;i<3;++i)if(std::abs(g[i]/norm-normal[i])>1e-12)return false;
        double value=c;
        for(std::size_t i=0;i<3;++i)value+=g[i]*(start.position[i]-root[i]);
        return value>0.001001&&value-g[1]*reach<-0.001001;
    }catch(const std::invalid_argument&){return false;}
}
}
