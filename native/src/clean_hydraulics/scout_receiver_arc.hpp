#pragma once
#include "scout_receiver.hpp"
namespace sandbox::clean_hydraulics {
// Caller supplies a certified ballistic arc. Partition by grid planes,
// including the vertical turning point; inspect level within each interval.
template<class LevelProvider> ScoutReceiverResult scout_receiver_arc(DomainPublication& dom,
    const ScoutMotion& start,double gravity,double dt,std::uint64_t source,std::uint64_t revision,
    LevelProvider&& level){
    if(!dom.observe(revision))return {ScoutReceiverState::Stale,0,0};
    if(!source||!std::isfinite(dt)||dt<=0||dt>1)return {ScoutReceiverState::Unresolved,0,0};
    try{
        const auto end=scout_ballistic(start,gravity,dt);
        const auto at=[&](double t){return t==0?start:scout_ballistic(start,gravity,t);};
        std::vector<double> cuts{0,dt};
        const double turn=start.velocity[1]/gravity;
        if(turn>0&&turn<dt)cuts.push_back(turn);
        for(std::size_t i=0;i<3;++i){
            const double x=start.position[i]*16,y=end.position[i]*16;
            double lo=std::min(x,y),hi=std::max(x,y);
            if(i==1&&turn>0&&turn<dt)hi=std::max(hi,scout_ballistic(start,gravity,turn).position[1]*16);
            if(!std::isfinite(lo)||!std::isfinite(hi)||lo<-34359738368.0||hi>=34359738368.0||hi-lo>64)
                return {ScoutReceiverState::Unresolved,0,0};
            for(double k=std::floor(lo)+1;k<hi;++k){
                const double d=k/16-start.position[i],v=start.velocity[i];
                if(i!=1){
                    if(v!=0){const double t=d/v;if(t>0&&t<dt)cuts.push_back(t);}
                }else{
                    const double disc=v*v-2*gravity*d;
                    if(disc<0)continue;
                    const double q=std::sqrt(disc);
                    for(double t:{(v-q)/gravity,(v+q)/gravity})if(t>0&&t<dt)cuts.push_back(t);
                }
            }
        }
        std::sort(cuts.begin(),cuts.end());
        cuts.erase(std::unique(cuts.begin(),cuts.end()),cuts.end());
        for(std::size_t j=0;j<cuts.size();++j){
            auto hit=scout_receiver(dom,{at(cuts[j])},source,revision,level);
            if(hit.state!=ScoutReceiverState::None){hit.sample=j;return hit;}
            if(j+1==cuts.size())break;
            const auto m=scout_ballistic(start,gravity,(cuts[j]+cuts[j+1])*0.5);
            std::array<std::int64_t,3> p{};
            for(std::size_t i=0;i<3;++i)p[i]=static_cast<std::int64_t>(std::floor(m.position[i]*16));
            const auto id=dom.owner_at(p,revision);
            if(!id||*id==source)continue;
            const auto token=dom.token(*id);
            if(!token)return {ScoutReceiverState::PendingUnknown,0,j};
            const auto h=level(*id,*token);
            if(!h)return {ScoutReceiverState::PendingUnknown,0,j};
            const double low=16*std::min(at(cuts[j]).position[1],
                at(cuts[j+1]).position[1]);
            if(low<double(*h)||m.position[1]*16<=double(*h))return {ScoutReceiverState::Candidate,*id,j};
        }
        return {};
    }catch(const std::invalid_argument&){return {ScoutReceiverState::Unresolved,0,0};}
}
}
