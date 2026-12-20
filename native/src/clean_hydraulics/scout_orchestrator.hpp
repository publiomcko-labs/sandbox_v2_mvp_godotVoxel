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
    ScoutRetry retry_;
    std::unique_ptr<ScoutMouthSource> scan_;
    std::unique_ptr<ScoutJob> job_;
    std::unique_ptr<ScoutJob> completed_;
    bool validating_=false;
    std::uint64_t generation_=0,epoch_=0;
public:
    ScoutOrchestrator(DomainPublication& dom,const Ledger& ledger,std::uint64_t revision):
        dom_(dom),ledger_(ledger),revision_(revision),snapshot_(dom,ledger,revision),queue_(revision),retry_(revision){}
    ScoutOrchestrator(const ScoutOrchestrator&)=delete;
    ScoutOrchestrator& operator=(const ScoutOrchestrator&)=delete;
    bool observe(std::uint64_t revision,std::uint64_t generation){
        retry_.observe(revision);
        const bool valid=snapshot_.observe_geometry(revision,generation);
        const auto epoch=valid?snapshot_.sync(revision):0;
        if(revision!=revision_||generation!=generation_||epoch!=epoch_||!epoch){
            // Retire jobs before clearing their queue entries.
            job_.reset();completed_.reset();validating_=false;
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
    // Exactly one cooperative operation per call. A completed observation
    // is retained until consumed; no transport authority is granted.
    template<class Provider,class Generation>
    bool advance(Provider& get,const std::vector<ScoutSinkDeclaration>& sinks,
        std::uint64_t revision,Generation&& current){
        if(!observe(revision,current())||completed_)return false;
        if(!job_){
            const auto request=queue_.activate();
            if(!request)return false;
            job_=std::make_unique<ScoutJob>(*request);
        }
        if(validating_){
            const auto status=job_->revalidate_destination(get,revision,1);
            if(!observe(revision,current()))return true;
            if(!job_)return true;
            if(status==DependencyState::Ready){
                queue_.finish(job_->request());completed_=std::move(job_);validating_=false;
            }else if(status==DependencyState::Unknown||status==DependencyState::Changed||status==DependencyState::Stale||status==DependencyState::Limit){
                if(status==DependencyState::Unknown)retry_.park(job_->request(),epoch_);
                queue_.finish(job_->request());job_.reset();validating_=false;
            }
            return true;
        }
        const auto work=snapshot_.advance_observed(*job_,get,sinks,revision,current);
        if(!observe(revision,current())||!job_)return true;
        if(work!=ScoutWork::Continue){
            if(work==ScoutWork::Complete&&job_->sealed()){
                // Candidate is not exposed until its dependency set is revalidated.
                validating_=true;
            }else{
                if(work==ScoutWork::Retry)retry_.park(job_->request(),epoch_);
                queue_.finish(job_->request());job_.reset();
            }
        }
        return true;
    }
    template<class Generation>
    ScoutEncounterResult take_destination(std::uint64_t revision,Generation&& current){
        if(!observe(revision,current())||!completed_)return {};
        const auto result=snapshot_.destination(*completed_,revision);
        completed_.reset();return result;
    }
    // Only an explicit availability event may restart parked work.
    // Rebuild the launch from a fresh certified scan, never reuse its prefix.
    template<class Provider,class FluidLookup>
    bool wake(std::size_t index,std::uint64_t material,double speed,ScoutParameters params,
        Provider& get,FluidLookup&& fluid){
        if(!scan_||!epoch_||snapshot_.sync(revision_)!=epoch_||!material)return false;
        const auto properties=fluid(material);
        if(!properties||!properties->valid())return false;
        const auto request=scan_->request(ledger_,index,material,revision_,speed,params,get);
        if(!request||snapshot_.sync(revision_)!=epoch_)return false;
        return retry_.wake_revalidated(queue_,*request,epoch_);
    }
    std::size_t waiting()const{return retry_.size();}
    bool active()const{return bool(job_);}
    bool result_ready()const{return bool(completed_);}
    void end_mouth_scan(){scan_.reset();}
    std::size_t pending()const{return queue_.size();}
};
}
