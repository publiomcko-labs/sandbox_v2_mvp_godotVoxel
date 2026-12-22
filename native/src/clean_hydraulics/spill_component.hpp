#pragma once
#include "demand.hpp"
#include "scout_sink.hpp"
#include "spill_destination.hpp"
namespace sandbox::clean_hydraulics {
// Positive connectivity only. Not a spill certificate: intervening storage,
// source identity and chronological destination arbitration remain separate.
struct ComponentDrainObservation {
    std::uint64_t destination=0;
    bool reachable=false;
    bool authorized=false;
    std::optional<std::int64_t> connectivity_ceiling;
};
inline ComponentDrainObservation observe_component_drain(
    const DemandDiscovery& discovery,const TickPoint& point,
    std::uint64_t material,std::uint64_t revision,std::uint64_t generation,
    const std::vector<ScoutSinkDeclaration>& sinks){
    if(!discovery.observed_member(point,revision))return {};
    ScoutMotion motion{};
    for(int i=0;i<3;++i)motion.position[i]=static_cast<double>(point[i])/16.0;
    const auto sink=scout_sink(motion,material,revision,generation,sinks);
    if(sink.state!=ScoutSinkState::Candidate)return {};
    const auto ceiling=discovery.observed_ceiling(revision);
    if(!ceiling)return {};
    return {sink.id,true,false,ceiling};
}
// Published topology is consulted without excluding any owner for an
// unpublished component. Endpoint clearance is not route clearance.
inline ComponentDrainObservation observe_unowned_component_drain(
    DomainPublication& dom,const DemandDiscovery& discovery,const TickPoint& point,
    std::uint64_t material,std::uint64_t revision,std::uint64_t generation,
    const std::vector<ScoutSinkDeclaration>& sinks){
    const auto observation=observe_component_drain(discovery,point,material,revision,generation,sinks);
    if(!observation.reachable||!dom.observe(revision)||dom.owner_at(point,revision))return {};
    std::array<double,3> p{};
    for(int i=0;i<3;++i)p[i]=static_cast<double>(point[i])/16.0;
    if(dom.may_intersect_other(p,p,0))return {};
    return observation;
}
}
