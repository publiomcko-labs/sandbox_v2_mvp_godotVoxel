#pragma once
#include "scout_epoch.hpp"
#include "scout_ledger_destination.hpp"
namespace sandbox::clean_hydraulics {
// Single-threaded snapshot authority, bound to the lifetime of both producers.
class ScoutSnapshot {
    DomainPublication& dom_;
    const Ledger& ledger_;
    ScoutEpoch epoch_;
    std::uint64_t dom_version_,ledger_version_;
    std::uint64_t geo_generation_=0;
    bool geo_bound_=false;
public:
    ScoutSnapshot(DomainPublication& dom,const Ledger& ledger,std::uint64_t revision):
        dom_(dom),ledger_(ledger),epoch_(revision),dom_version_(dom.version()),ledger_version_(ledger.version()){}
private:
    std::uint64_t sync_producers(std::uint64_t revision){
        if(revision<epoch_.revision()||!dom_.observe(revision)||!dom_.version()||!ledger_.version())return 0;
        if(!epoch_.notify(ScoutEvent::Terrain,revision))return 0;
        if(dom_version_!=dom_.version()){
            if(!epoch_.notify(ScoutEvent::Topology,revision))return 0;
            dom_version_=dom_.version();
        }
        if(ledger_version_!=ledger_.version()){
            if(!epoch_.notify(ScoutEvent::Stock,revision))return 0;
            ledger_version_=ledger_.version();
        }
        return epoch_.value();
    }
public:
    // GEO7 zero means gated/faulted, not a valid generation. A transition
    // through zero invalidates previous destination epochs even if the same
    // generation is subsequently exposed. DOM generation remains independent.
    bool observe_geometry(std::uint64_t revision,std::uint64_t generation){
        if(!sync_producers(revision))return false;
        if(!geo_bound_||generation!=geo_generation_){
            if(!epoch_.notify(ScoutEvent::Availability,revision))return false;
            geo_bound_=true;geo_generation_=generation;
        }
        return generation!=0;
    }
    std::uint64_t sync(std::uint64_t revision){
        const auto value=sync_producers(revision);
        return geo_bound_&&!geo_generation_?0:value;
    }
    // Sample the existing coordinator before and after each cooperative
    // operation. No independent availability counter or geometry authority.
    template<class Provider,class Generation>
    ScoutWork advance_observed(ScoutJob& job,Provider& get,
        const std::vector<ScoutSinkDeclaration>& sinks,std::uint64_t revision,Generation&& current){
        const auto before=current();
        observe_geometry(revision,before);
        const auto work=advance(job,get,sinks,revision);
        const auto after=current();
        if(after!=before){
            observe_geometry(revision,after);
            // Retire even if the new generation is already available.
            return scout_ledger_destination(job,get,dom_,ledger_,sinks,revision,0);
        }
        return work;
    }
    bool notify(ScoutEvent event,std::uint64_t revision){
        return sync(revision)!=0&&epoch_.notify(event,revision);
    }
    template<class Provider> ScoutWork advance(ScoutJob& job,Provider& get,
        const std::vector<ScoutSinkDeclaration>& sinks,std::uint64_t revision){
        return scout_ledger_destination(job,get,dom_,ledger_,sinks,revision,sync(revision),geo_bound_?geo_generation_:0);
    }
    ScoutEncounterResult destination(const ScoutJob& job,std::uint64_t revision){
        return job.destination(sync(revision));
    }
};
}
