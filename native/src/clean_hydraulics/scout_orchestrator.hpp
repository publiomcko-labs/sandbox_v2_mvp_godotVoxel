#pragma once
#include "scout_snapshot.hpp"
#include "scout_mouth_source.hpp"
#include "scout_scheduler.hpp"
#include "fluid_properties.hpp"
namespace sandbox::clean_hydraulics {
// Admission foundation: borrow authoritative producers, own identity and queue.
// No public raw-request submission; only certified mouth scans can enqueue.
class ScoutOrchestrator {
    DomainPublication& dom_;
    const Ledger& ledger_;
    const std::uint64_t revision_;
    ScoutSnapshot snapshot_;
    ScoutMouthIdentity identity_;
    ScoutScheduler queue_;
    std::unique_ptr<ScoutMouthSource> scan_;
    std::uint64_t generation_=0,epoch_=0;
public:
    ScoutOrchestrator(DomainPublication& dom,const Ledger& ledger,std::uint64_t revision):
        dom_(dom),ledger_(ledger),revision_(revision),snapshot_(dom,ledger,revision),queue_(revision){}
    ScoutOrchestrator(const ScoutOrchestrator&)=delete;
    ScoutOrchestrator& operator=(const ScoutOrchestrator&)=delete;
    bool observe(std::uint64_t revision,std::uint64_t generation){
        const bool valid=snapshot_.observe_geometry(revision,generation);
        const auto epoch=valid?snapshot_.sync(revision):0;
        if(revision!=revision_||generation!=generation_||epoch!=epoch_||!epoch){
            // At this stage the queue owns no active jobs or GEO7 leases.
            scan_.reset();
            queue_.observe(revision_==0?1:0);
            queue_.observe(revision_);
        }
        generation_=generation;epoch_=epoch;
        return revision==revision_&&epoch!=0;
    }
    bool begin_mouth_scan(std::uint64_t source,Envelope envelope){
        if(!epoch_||snapshot_.sync(revision_)!=epoch_||scan_)return false;
        const auto token=dom_.token(source);
        if(!token)return false;
        scan_=std::make_unique<ScoutMouthSource>(dom_,source,*token,envelope,&identity_);
        return true;
    }
    template<class Provider> BoundaryState advance_scan(Provider& get,std::size_t budget){
        if(!scan_||!epoch_||snapshot_.sync(revision_)!=epoch_)return BoundaryState::Stale;
        return scan_->advance(get,revision_,budget);
    }
    template<class Provider,class FluidLookup>
    ScoutSubmit submit(std::size_t index,std::uint64_t material,double speed,
        ScoutParameters params,Provider& get,FluidLookup&& fluid){
        if(!scan_||!epoch_||snapshot_.sync(revision_)!=epoch_||!material)return ScoutSubmit::Invalid;
        const auto properties=fluid(material);
        if(!properties||!properties->valid())return ScoutSubmit::Invalid;
        const auto request=scan_->request(ledger_,index,material,revision_,speed,params,get);
        if(!request||snapshot_.sync(revision_)!=epoch_)return ScoutSubmit::Invalid;
        return queue_.submit(*request);
    }
    void end_mouth_scan(){scan_.reset();}
    std::size_t pending()const{return queue_.size();}
};
}
