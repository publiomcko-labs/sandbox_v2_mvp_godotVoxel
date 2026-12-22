#pragma once
#include "spill_destination.hpp"
namespace sandbox::clean_hydraulics {
// Conservative chronological drain gate for an independently FREE route.
// Any possible earlier storage or competing sink blocks the bound.
// No claim of exact first intersection: swept AABB false positives are safe.
inline SpillEndpoint spill_observed_route_destination(DomainPublication& dom,
    const SpillSource& source,const std::vector<TickPoint>& points,
    std::uint64_t material,std::uint64_t revision,std::uint64_t generation,
    bool available,const std::vector<ScoutSinkDeclaration>& sinks){
    SpillEndpoint unknown{SpillDestination::Unknown,0,revision,generation};
    if(points.size()<2||points.size()>4096||sinks.size()>256)return unknown;
    const auto end=spill_observed_destination(dom,source,points.back(),material,
        revision,generation,available,sinks);
    if(end.kind!=SpillDestination::VerifiedDrain)return unknown;
    for(std::size_t n=1;n<points.size();++n){
        std::array<double,3> a{},b{};
        for(std::size_t i=0;i<3;++i){
            if(points[n-1][i]<-34359738368LL||points[n-1][i]>=34359738368LL||
               points[n][i]<-34359738368LL||points[n][i]>=34359738368LL)return unknown;
            a[i]=double(points[n-1][i])/16.0;b[i]=double(points[n][i])/16.0;
        }
        if(dom.may_intersect_other(a,b,0))return unknown;
        if(source.contains(points[n-1])||source.contains(points[n]))return unknown;
        for(const auto& d:sinks){
            if(!d.authorized||d.material!=material)continue;
            const auto lo=global_lo(d.cell);const auto size=edge(d.cell);
            bool overlap=true;
            for(std::size_t i=0;i<3;++i)
                if(std::max(points[n-1][i],points[n][i])<lo[i]||
                   std::min(points[n-1][i],points[n][i])>=lo[i]+size)overlap=false;
            if(overlap&&(!d.available||d.revision!=revision||d.generation!=generation||
                         d.id!=end.identity||n+1!=points.size()))return unknown;
        }
    }
    return end;
}
}
