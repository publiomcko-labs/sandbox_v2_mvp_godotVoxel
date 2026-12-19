#pragma once
#include "scout_receiver_arc.hpp"
#include "scout_sink_arc.hpp"
namespace sandbox::clean_hydraulics {
// Observational only: the caller must supply a proven ballistic arc and
// consistent domain, level and mod snapshots for the entire arbitration.
template<class Level> ScoutEncounterResult scout_destination_interval(
    DomainPublication& dom,const ScoutMotion& start,double gravity,double lo,double hi,
    std::uint64_t source,std::uint64_t material,std::uint64_t rev,std::uint64_t gen,
    const std::vector<ScoutSinkDeclaration>& sinks,Level&& level){
    if(!std::isfinite(lo)||!std::isfinite(hi)||lo<0||hi<=lo||hi>1)
        return {ScoutEncounter::Unknown,0};
    try{
        const auto m=lo==0?start:scout_ballistic(start,gravity,lo);
        const auto receiver=scout_receiver_arc(dom,m,gravity,hi-lo,source,rev,level);
        const auto sink=scout_sink_arc(start,gravity,lo,hi,material,rev,gen,sinks);
        if(receiver.state==ScoutReceiverState::PendingUnknown||receiver.state==ScoutReceiverState::Stale||
            sink.kind==ScoutEncounter::Unknown)return {ScoutEncounter::Unknown,0};
        if(receiver.state==ScoutReceiverState::Unresolved||sink.kind==ScoutEncounter::Ambiguous)
            return {ScoutEncounter::Ambiguous,0};
        if(receiver.state==ScoutReceiverState::Candidate){
            if(sink.kind!=ScoutEncounter::Clear)return {ScoutEncounter::Ambiguous,0};
            return {ScoutEncounter::Receiver,receiver.owner};
        }
        return sink;
    }catch(const std::invalid_argument&){return {ScoutEncounter::Unknown,0};}
}
}
