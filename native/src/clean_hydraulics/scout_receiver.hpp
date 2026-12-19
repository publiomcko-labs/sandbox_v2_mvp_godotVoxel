#pragma once
#include "publication.hpp"
#include "scout_motion.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutReceiverState { None, Candidate, PendingUnknown, Stale, Unresolved };
struct ScoutReceiverResult {
    ScoutReceiverState state=ScoutReceiverState::None;
    std::uint64_t owner=0;
    std::size_t sample=0;
};
// Ordered observations of already certified trajectory points. No interpolation
// between samples and no claim of continuous first intersection.
template<class LevelProvider> ScoutReceiverResult scout_receiver(DomainPublication& dom,
    const std::vector<ScoutMotion>& points,std::uint64_t source,std::uint64_t revision,
    LevelProvider&& level){
    if(!dom.observe(revision))return {ScoutReceiverState::Stale,0,0};
    if(!source||points.empty()||points.size()>4096)return {ScoutReceiverState::Unresolved,0,0};
    for(std::size_t j=0;j<points.size();++j){
        std::array<std::int64_t,3> p{};
        for(std::size_t i=0;i<3;++i){
            const double v=points[j].position[i]*16;
            if(!std::isfinite(v)||v<-34359738368.0||v>=34359738368.0)return {ScoutReceiverState::Unresolved,0,j};
            p[i]=static_cast<std::int64_t>(std::floor(v));
        }
        const auto id=dom.owner_at(p,revision);
        if(!id||*id==source)continue;
        const auto token=dom.token(*id);
        if(!token)return {ScoutReceiverState::PendingUnknown,0,j};
        const auto h=level(*id,*token);
        if(!h)return {ScoutReceiverState::PendingUnknown,0,j};
        if(points[j].position[1]*16<=double(*h))return {ScoutReceiverState::Candidate,*id,j};
    }
    return {};
}
// Continuous straight certified segment: enumerate all grid-plane crossings,
// then inspect each open interval. Caller must certify the actual segment.
template<class LevelProvider> ScoutReceiverResult scout_receiver_segment(DomainPublication& dom,
    const ScoutMotion& a,const ScoutMotion& b,std::uint64_t source,std::uint64_t revision,
    LevelProvider&& level){
    if(!dom.observe(revision))return {ScoutReceiverState::Stale,0,0};
    if(!source)return {ScoutReceiverState::Unresolved,0,0};
    std::vector<double> cuts{0,1};
    for(std::size_t i=0;i<3;++i){
        const double x=a.position[i]*16,y=b.position[i]*16;
        if(!std::isfinite(x)||!std::isfinite(y)||std::min(x,y)<-34359738368.0||
           std::max(x,y)>=34359738368.0||std::abs(y-x)>64)return {ScoutReceiverState::Unresolved,0,0};
        if(x==y)continue;
        for(double k=std::floor(std::min(x,y))+1;k<std::max(x,y);++k)cuts.push_back((k-x)/(y-x));
    }
    std::sort(cuts.begin(),cuts.end());
    cuts.erase(std::unique(cuts.begin(),cuts.end()),cuts.end());
    auto at=[&](double t){
        ScoutMotion m{};
        for(std::size_t i=0;i<3;++i)m.position[i]=a.position[i]+(b.position[i]-a.position[i])*t;
        return m;
    };
    for(std::size_t j=0;j<cuts.size();++j){
        auto hit=scout_receiver(dom,{at(cuts[j])},source,revision,level);
        if(hit.state!=ScoutReceiverState::None){hit.sample=j;return hit;}
        if(j+1==cuts.size())break;
        const auto m=at((cuts[j]+cuts[j+1])*0.5);
        std::array<std::int64_t,3> p{};
        for(std::size_t i=0;i<3;++i)p[i]=static_cast<std::int64_t>(std::floor(m.position[i]*16));
        const auto id=dom.owner_at(p,revision);
        if(!id||*id==source)continue;
        const auto token=dom.token(*id);
        if(!token)return {ScoutReceiverState::PendingUnknown,0,j};
        const auto h=level(*id,*token);
        if(!h)return {ScoutReceiverState::PendingUnknown,0,j};
        const double low=std::min(at(cuts[j]).position[1],at(cuts[j+1]).position[1])*16;
        if(low<double(*h)||m.position[1]*16<=double(*h))return {ScoutReceiverState::Candidate,*id,j};
    }
    return {};
}
}
