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
}
