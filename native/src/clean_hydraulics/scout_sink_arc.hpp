#pragma once
#include "scout_sink.hpp"
#include "scout_arbitration.hpp"
namespace sandbox::clean_hydraulics {
// Conservative interval exclusion; an overlapping envelope is not a hit.
// Only an actual point inside a declaration establishes presence.
inline ScoutEncounterResult scout_sink_arc(const ScoutMotion& start,double gravity,
    double lo,double hi,std::uint64_t material,std::uint64_t revision,
    std::uint64_t generation,const std::vector<ScoutSinkDeclaration>& declarations){
    if(!material||!generation||declarations.size()>256||!std::isfinite(lo)||
        !std::isfinite(hi)||lo<0||hi<=lo||hi>1)return {ScoutEncounter::Unknown,0};
    try{
        const auto at=[&](double t){return t==0?start:scout_ballistic(start,gravity,t);};
        const auto a=at(lo),b=at(hi);
        std::array<double,3> lower{},upper{};
        for(std::size_t i=0;i<3;++i){
            lower[i]=16*std::min(a.position[i],b.position[i])-1e-7;
            upper[i]=16*std::max(a.position[i],b.position[i])+1e-7;
        }
        const double turn=start.velocity[1]/gravity;
        if(turn>lo&&turn<hi)upper[1]=std::max(upper[1],16*at(turn).position[1]+1e-7);
        std::uint64_t possible=0;bool multiple=false;
        for(const auto& d:declarations){
            if(!d.authorized||d.material!=material)continue;
            if(!d.id)return {ScoutEncounter::Unknown,0};
            const auto p=global_lo(d.cell);const auto e=edge(d.cell);
            bool overlap=true;
            for(std::size_t i=0;i<3;++i)
                if(upper[i]<double(p[i])||lower[i]>=double(p[i]+e))overlap=false;
            if(!overlap)continue;
            if(d.revision!=revision||d.generation!=generation||!d.available)return {ScoutEncounter::Unknown,0};
            if(possible&&possible!=d.id)multiple=true;
            possible=d.id;
        }
        if(!possible)return {};
        if(multiple)return {ScoutEncounter::Ambiguous,0};
        for(double t:{lo,(lo+hi)*0.5,hi}){
            const auto hit=scout_sink(at(t),material,revision,generation,declarations);
            if(hit.state==ScoutSinkState::Candidate&&hit.id==possible)return {ScoutEncounter::Sink,possible};
            if(hit.state!=ScoutSinkState::None)return {ScoutEncounter::Unknown,0};
        }
        return {ScoutEncounter::Ambiguous,0};
    }catch(const std::invalid_argument&){return {ScoutEncounter::Unknown,0};}
}
}
