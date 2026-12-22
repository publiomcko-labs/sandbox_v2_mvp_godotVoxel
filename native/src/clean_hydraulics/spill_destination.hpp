#pragma once
#include "spill_evidence.hpp"
#include "scout_sink.hpp"
#include "spill_source.hpp"
namespace sandbox::clean_hydraulics {
// Read-only endpoint adapter. The route must already be geometrically
// certified; the caller supplies a current mod declaration snapshot.
inline SpillEndpoint spill_destination(DomainPublication& dom,
    const TickPoint& point,std::uint64_t source,std::uint64_t material,
    std::uint64_t revision,std::uint64_t generation,
    const std::vector<ScoutSinkDeclaration>& sinks){
    SpillEndpoint result{SpillDestination::Unknown,0,revision,generation};
    if(!source||!material||!generation||!dom.observe(revision))return result;
    const auto token=dom.token(source);
    if(!token||token->revision!=revision)return result;
    ScoutMotion motion{};
    for(std::size_t i=0;i<3;++i){
        if(point[i]<-34359738368LL||point[i]>=34359738368LL)return result;
        motion.position[i]=static_cast<double>(point[i])/16.0;
    }
    const auto sink=scout_sink(motion,material,revision,generation,sinks);
    const auto owner=dom.owner_at(point,revision);
    if(sink.state!=ScoutSinkState::None&&sink.state!=ScoutSinkState::Candidate)return result;
    if(owner){
        if(*owner==source||sink.state!=ScoutSinkState::None||!dom.token(*owner))return result;
        return {SpillDestination::ConnectedStorage,*owner,revision,generation};
    }
    // Suspended or unresolved ownership must not be mistaken for exterior.
    if(dom.may_intersect_other(motion.position,motion.position,source))return result;
    if(sink.state==ScoutSinkState::Candidate&&sink.id!=source)
        return {SpillDestination::VerifiedDrain,sink.id,revision,generation};
    return result;
}
// Unpublished source: no owner is excluded from the published topology.
inline SpillEndpoint spill_observed_destination(DomainPublication& dom,
    const SpillSource& source,const TickPoint& point,std::uint64_t material,
    std::uint64_t revision,std::uint64_t generation,bool available,
    const std::vector<ScoutSinkDeclaration>& sinks){
    SpillEndpoint result{SpillDestination::Unknown,0,revision,generation};
    if(!source.valid(revision,generation,available)||source.contains(point)||
       !material||!dom.observe(revision))return result;
    ScoutMotion motion{};
    for(std::size_t i=0;i<3;++i){
        if(point[i]<-34359738368LL||point[i]>=34359738368LL)return result;
        motion.position[i]=static_cast<double>(point[i])/16.0;
    }
    const auto sink=scout_sink(motion,material,revision,generation,sinks);
    const auto owner=dom.owner_at(point,revision);
    if(sink.state!=ScoutSinkState::None&&sink.state!=ScoutSinkState::Candidate)return result;
    if(owner){
        if(sink.state!=ScoutSinkState::None||!dom.token(*owner))return result;
        return {SpillDestination::ConnectedStorage,*owner,revision,generation};
    }
    if(dom.may_intersect_other(motion.position,motion.position,0))return result;
    if(sink.state==ScoutSinkState::Candidate)
        return {SpillDestination::VerifiedDrain,sink.id,revision,generation};
    return result;
}
}
