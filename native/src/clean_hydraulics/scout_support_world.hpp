#pragma once
#include "scout_support.hpp"
namespace sandbox::clean_hydraulics {
// At most two roots for reach <= 0.25. Reject lateral seams and
// discontinuous shared samples; never infer detachment from unknown.
template<class Provider> ScoutSupport scout_support_world(Provider&& get,
    const std::array<double,3>& p,double reach,std::uint64_t revision){
    if(!std::isfinite(reach)||reach<=0||reach>0.25)return {};
    std::array<std::int32_t,3> root{};
    std::array<double,3> local{};
    for(std::size_t i=0;i<3;++i){
        if(!std::isfinite(p[i]))return {};
        const double k=std::floor(p[i]);
        if(k<=double(std::numeric_limits<std::int32_t>::min())||
           k>=double(std::numeric_limits<std::int32_t>::max()))return {};
        root[i]=static_cast<std::int32_t>(k);local[i]=p[i]-k;
    }
    if(local[0]<=0||local[2]<=0)return {};
    const auto f=get(root);
    if(classify(f,Box{},revision).state==Geometry::Unknown)return {ScoutSupportState::Unknown};
    if(local[1]>reach)return scout_support(f,local,reach,revision);
    auto lower_root=root;--lower_root[1];
    const auto g=get(lower_root);
    if(classify(g,Box{},revision).state==Geometry::Unknown)return {ScoutSupportState::Unknown};
    for(std::size_t i=0;i<8;i+=2)if(f.corners[i]!=g.corners[i+1])return {};
    const auto value=[&](const FieldCell& c,double y){
        double v=0;
        for(int z=0;z<2;++z)for(int x=0;x<2;++x){
            const auto i=z*4+x*2;
            v+=(x?local[0]:1-local[0])*(z?local[2]:1-local[2])*
                ((1-y)*c.corners[i]+y*c.corners[i+1]);
        }
        return v;
    };
    const double top=value(f,local[1]),seam=value(f,0),bottom=value(g,1+local[1]-reach);
    if(top<=0.001)return {};
    if(seam>0.001&&bottom>0.001)return {ScoutSupportState::FreeBelow};
    if(seam<-0.001&&local[1]>0){
        const double y=local[1]*(-seam)/(top-seam);
        const auto n=scout_surface(f,{local[0],y,local[2]},revision);
        if(n&&n->normal[1]>0.001)return {ScoutSupportState::Candidate,n->normal,local[1]-y};
    }
    if(seam>0.001&&bottom<-0.001){
        const double d=(reach-local[1])*seam/(seam-bottom);
        const auto n=scout_surface(g,{local[0],1-d,local[2]},revision);
        if(n&&n->normal[1]>0.001)return {ScoutSupportState::Candidate,n->normal,local[1]+d};
    }
    return {};
}
}
