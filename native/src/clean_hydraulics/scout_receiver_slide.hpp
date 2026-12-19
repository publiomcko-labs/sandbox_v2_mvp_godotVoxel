#pragma once
#include "scout_receiver.hpp"
#include "scout_slide.hpp"
namespace sandbox::clean_hydraulics {
// Caller supplies a certified slide. Monotone intervals are split at
// velocity zeros and grid crossings; ambiguous numerical boundaries
// remain a limitation of this observational candidate.
template<class LevelProvider> ScoutReceiverResult scout_receiver_slide(DomainPublication& dom,
    const ScoutMotion& start,const std::array<double,3>& normal,double gravity,double friction,double dt,
    std::uint64_t source,std::uint64_t revision,LevelProvider&& level){
    if(!dom.observe(revision))return {ScoutReceiverState::Stale,0,0};
    if(!source)return {ScoutReceiverState::Unresolved,0,0};
    try{
        const auto end=scout_slide(start,normal,gravity,friction,dt);
        const auto at=[&](double t){return t==0?start:scout_slide(start,normal,gravity,friction,t);};
        std::vector<double> turns{0,dt};
        for(std::size_t i=0;i<3;++i){
            if((start.velocity[i]<0&&end.velocity[i]>0)||(start.velocity[i]>0&&end.velocity[i]<0)){
                double lo=0,hi=dt;
                for(int n=0;n<48;++n){
                    const double mid=(lo+hi)*0.5;
                    if((at(mid).velocity[i]>0)==(start.velocity[i]>0))lo=mid;else hi=mid;
                }
                turns.push_back((lo+hi)*0.5);
            }
        }
        std::sort(turns.begin(),turns.end());
        auto cuts=turns;
        for(std::size_t j=1;j<turns.size();++j){
            const auto a=at(turns[j-1]),b=at(turns[j]);
            for(std::size_t i=0;i<3;++i){
                const double x=a.position[i]*16,y=b.position[i]*16;
                if(!std::isfinite(x)||!std::isfinite(y)||std::min(x,y)<-34359738368.0||
                    std::max(x,y)>=34359738368.0||std::abs(y-x)>64)return {ScoutReceiverState::Unresolved,0,0};
                for(double k=std::floor(std::min(x,y))+1;k<std::max(x,y);++k){
                    double lo=turns[j-1],hi=turns[j];
                    for(int n=0;n<48;++n){
                        const double mid=(lo+hi)*0.5;
                        if((at(mid).position[i]*16<k)==(x<y))lo=mid;else hi=mid;
                    }
                    cuts.push_back((lo+hi)*0.5);
                }
            }
        }
        std::sort(cuts.begin(),cuts.end());
        cuts.erase(std::unique(cuts.begin(),cuts.end()),cuts.end());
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
            if(16*std::min(at(cuts[j]).position[1],at(cuts[j+1]).position[1])<double(*h)||
               m.position[1]*16<=double(*h))return {ScoutReceiverState::Candidate,*id,j};
        }
        return {};
    }catch(const std::invalid_argument&){return {ScoutReceiverState::Unresolved,0,0};}
}
}
