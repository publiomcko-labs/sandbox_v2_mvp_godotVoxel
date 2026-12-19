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
public:
    ScoutSnapshot(DomainPublication& dom,const Ledger& ledger,std::uint64_t revision):
        dom_(dom),ledger_(ledger),epoch_(revision),dom_version_(dom.version()),ledger_version_(ledger.version()){}
    std::uint64_t sync(std::uint64_t revision){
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
    bool notify(ScoutEvent event,std::uint64_t revision){
        return sync(revision)!=0&&epoch_.notify(event,revision);
    }
    template<class Provider> ScoutWork advance(ScoutJob& job,Provider& get,
        const std::vector<ScoutSinkDeclaration>& sinks,std::uint64_t revision){
        return scout_ledger_destination(job,get,dom_,ledger_,sinks,revision,sync(revision));
    }
    ScoutEncounterResult destination(const ScoutJob& job,std::uint64_t revision){
        return job.destination(sync(revision));
    }
};
}
