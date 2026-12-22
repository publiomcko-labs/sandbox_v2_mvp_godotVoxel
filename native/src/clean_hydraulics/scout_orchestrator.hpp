#pragma once
#include "scout_snapshot.hpp"
#include "scout_mouth_source.hpp"
#include "scout_scheduler.hpp"
#include "fluid_properties.hpp"
#include "scout_geo_lease.hpp"
#include <exception>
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
    std::unique_ptr<ScoutRetry> retry_;
    std::unique_ptr<ScoutMouthSource> scan_;
    std::unique_ptr<ScoutJob> job_;
    std::unique_ptr<ScoutJob> completed_;
    bool validating_=false;
    bool continuity_=true;
    std::unique_ptr<ScoutGeoLease> lease_,scan_lease_;
    bool closing_=false,owned_scan_call_=false;
    ScoutBudget* budget_=nullptr;
    std::uint64_t active_reservation_=0;
    bool reserved_=false,scan_reserved_=false,identity_reserved_=false;
    bool owned_call_=false;
    std::uint64_t lease_owner_=0,scan_owner_=0;
    bool charge(std::size_t ops){return !budget_||budget_->consume(ops,ScoutBudget::Clock::now());}
    std::map<std::tuple<std::uint64_t,std::uint64_t,std::uint64_t>,std::uint64_t> pending_reservations_;
    static auto key(const ScoutRequest& r){return std::make_tuple(r.source,r.mouth,r.material);}
    bool reserve_pending(const ScoutRequest& r){
        if(!budget_)return true;
        if(pending_reservations_.count(key(r)))return false;
        for(std::uint64_t i=2;i<258;++i){
            const auto id=active_reservation_+i;
            if(!budget_->reserve(id,512,false))continue;
            try{pending_reservations_.emplace(key(r),id);}
            catch(...){budget_->release(id);throw;}
            return true;
        }
        return false;
    }
    void release_pending(const ScoutRequest& r){
        const auto it=pending_reservations_.find(key(r));
        if(it!=pending_reservations_.end()){budget_->release(it->second);pending_reservations_.erase(it);}
    }
    void clear_pending(){
        for(const auto& entry:pending_reservations_)budget_->release(entry.second);
        pending_reservations_.clear();
    }
    void park(const ScoutRequest& r){
        if(budget_)retry_->park_auto(r,epoch_,active_reservation_+258);
        else retry_->park(r,epoch_);
    }
    void release_active(){
        if(lease_&&!lease_->drained()){lease_->retire();return;}
        lease_.reset();lease_owner_=0;
        if(reserved_){budget_->release(active_reservation_);reserved_=false;}
    }
    void retire_job(){job_.reset();release_active();}
    std::uint64_t generation_=0,epoch_=0;
public:
    ScoutOrchestrator(DomainPublication& dom,const Ledger& ledger,std::uint64_t revision):
        dom_(dom),ledger_(ledger),revision_(revision),snapshot_(dom,ledger,revision),queue_(revision),retry_(std::make_unique<ScoutRetry>(revision)){}
    // Reservation ID is allocated by the shared session resource owner.
    ScoutOrchestrator(DomainPublication& dom,const Ledger& ledger,std::uint64_t revision,
        ScoutBudget& budget,std::uint64_t reservation):
        ScoutOrchestrator(dom,ledger,revision){
        if(!reservation||reservation>std::numeric_limits<std::uint64_t>::max()-514)throw std::invalid_argument("scout reservation");
        budget_=&budget;active_reservation_=reservation;
        retry_=std::make_unique<ScoutRetry>(revision,budget);
    }
    ~ScoutOrchestrator(){if((lease_&&lease_->size())||(scan_lease_&&scan_lease_->size()))std::terminate();if(lease_)lease_->retire();scan_lease_.reset();job_.reset();completed_.reset();release_active();end_mouth_scan();clear_pending();if(identity_reserved_)budget_->release_storage(active_reservation_+514);}
    ScoutOrchestrator(const ScoutOrchestrator&)=delete;
    ScoutOrchestrator& operator=(const ScoutOrchestrator&)=delete;
    bool observe(std::uint64_t revision,std::uint64_t generation){
        if(closing_)return false;
        retry_->observe(revision);
        const bool valid=snapshot_.observe_geometry(revision,generation);
        const auto epoch=valid?snapshot_.sync(revision):0;
        if(revision!=revision_||generation!=generation_||epoch!=epoch_||!epoch){
            // Retire jobs before clearing their queue entries.
            completed_.reset();retire_job();validating_=false;
            end_mouth_scan();clear_pending();
            queue_.observe(revision_==0?1:0);
            queue_.observe(revision_);
        }
        if(revision!=revision_)identity_.retire_all();
        generation_=generation;epoch_=epoch;
        return revision==revision_&&epoch!=0;
    }
    // Session policy may only change before any scan, admission or retained work.
    bool configure_continuity(bool enabled){
        if(closing_||scan_||scan_lease_||job_||completed_||lease_||queue_.size()||retry_->size())return false;
        continuity_=enabled;return true;
    }
    std::size_t mouth_count() const {return scan_?scan_->size():0;}
    bool begin_mouth_scan(std::uint64_t source,Envelope envelope){
        if(!epoch_||snapshot_.sync(revision_)!=epoch_||scan_||scan_lease_||closing_)return false;
        const auto token=dom_.token(source);
        if(!token)return false;
        if(budget_&&!identity_reserved_){
            if(!budget_->reserve_storage(active_reservation_+514,4u*1024u*1024u))return false;
            identity_reserved_=true;
        }
        if(budget_&&!budget_->reserve(active_reservation_+1,8u*1024u*1024u,false))return false;
        scan_reserved_=budget_!=nullptr;
        try{scan_=std::make_unique<ScoutMouthSource>(dom_,source,*token,envelope,&identity_);}
        catch(...){end_mouth_scan();throw;}
        return true;
    }
    template<class Provider> BoundaryState advance_scan(Provider& get,std::size_t budget){
        if(!scan_||!epoch_||snapshot_.sync(revision_)!=epoch_||(scan_lease_&&!owned_scan_call_))return BoundaryState::Stale;
        if(!budget)return BoundaryState::Pending;
        if(budget_){
            budget=std::min<std::size_t>(budget,256);
            while(budget&&!charge(budget))budget/=2;
            if(!budget)return BoundaryState::Pending;
        }
        return scan_->advance(get,revision_,budget);
    }
    template<class Provider,class FluidLookup>
    ScoutSubmit submit(std::size_t index,std::uint64_t material,double speed,
        ScoutParameters params,Provider& get,FluidLookup&& fluid){
        if(!scan_||!epoch_||snapshot_.sync(revision_)!=epoch_||!material||(scan_lease_&&!owned_scan_call_))return ScoutSubmit::Invalid;
        if(!charge(1))return ScoutSubmit::Limit;
        const auto properties=fluid(material);
        if(!properties||!properties->valid())return ScoutSubmit::Invalid;
        auto request=scan_->request(ledger_,index,material,revision_,speed,params,get);
        if(!request||snapshot_.sync(revision_)!=epoch_)return ScoutSubmit::Invalid;
        if(budget_&&pending_reservations_.count(key(*request)))return ScoutSubmit::Duplicate;
        if(!reserve_pending(*request))return ScoutSubmit::Limit;
        try{
            const auto status=queue_.submit(*request);
            if(status!=ScoutSubmit::Accepted)release_pending(*request);
            return status;
        }catch(...){release_pending(*request);throw;}
    }
    // Exactly one cooperative operation per call. A completed observation
    // is retained until consumed; no transport authority is granted.
    template<class Provider,class Generation>
    bool advance(Provider& get,const std::vector<ScoutSinkDeclaration>& sinks,
        std::uint64_t revision,Generation&& current){
        if(!observe(revision,current())||completed_||(lease_&&!job_)||((lease_owner_||scan_lease_)&&!owned_call_))return false;
        if(!job_&&!queue_.size())return false;
        if(budget_&&!budget_->consume(1,ScoutBudget::Clock::now()))return false;
        if(!job_){
            // Conservative accounting estimate, not allocator measurement.
            constexpr std::size_t bytes=8u*1024u*1024u;
            if(budget_&&!budget_->reserve(active_reservation_,bytes,true))return false;
            reserved_=budget_!=nullptr;
            const auto request=queue_.activate();
            if(!request){release_active();return false;}
            release_pending(*request);
            try{job_=std::make_unique<ScoutJob>(*request,false,continuity_);}
            catch(...){queue_.finish(*request);release_active();throw;}
        }
        if(validating_){
            const auto status=job_->revalidate_destination(get,revision,1);
            if(!observe(revision,current()))return true;
            if(!job_)return true;
            if(status==DependencyState::Ready){
                queue_.finish(job_->request());completed_=std::move(job_);validating_=false;
            }else if(status==DependencyState::Unknown||status==DependencyState::Changed||status==DependencyState::Stale||status==DependencyState::Limit){
                if(status==DependencyState::Unknown)park(job_->request());
                queue_.finish(job_->request());retire_job();validating_=false;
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
                if(work==ScoutWork::Retry)park(job_->request());
                queue_.finish(job_->request());retire_job();
            }
        }
        return true;
    }
    // Runtime owns the unique owner ID and must drain before destroying
    // this session. No new owned job can start while retirement is pending.
    template<class Capture,class Generation,class Retain>
    bool advance_owned(Capture&& capture,Generation&& current,Retain&& retain,
        const std::vector<ScoutSinkDeclaration>& sinks,std::uint64_t revision,std::uint64_t owner){
        if(!observe(revision,current())||completed_||!owner||owner==scan_owner_)return false;
        if((!job_&&lease_)||(job_&&lease_owner_!=owner))return false;
        auto get=[&](const DependencyRoot& root){
            if(!lease_){lease_=std::make_unique<ScoutGeoLease>(owner,revision,generation_);lease_owner_=owner;}
            return lease_->read(capture,current,retain,root);
        };
        owned_call_=true;
        lease_owner_=owner;
        try{const bool result=advance(get,sinks,revision,current);owned_call_=false;if(!job_&&!lease_)lease_owner_=0;return result;}
        catch(...){owned_call_=false;if(!job_&&!lease_)lease_owner_=0;throw;}
    }
    template<class Release> std::size_t drain_owned(Release&& release,std::size_t limit){
        if(!lease_||job_||completed_)return 0;
        lease_->retire();
        std::size_t count=0;
        while(count<std::min<std::size_t>(limit,256)&&!lease_->drained()&&charge(1)){
            if(!lease_->drain(release,1))break;
            ++count;
        }
        if(lease_->drained())release_active();
        return count;
    }
    // Owned scan covers discovery and launch admission. Keep its roots
    // until every admitted attempt has retired or been consumed.
    bool begin_owned_scan(std::uint64_t source,Envelope envelope,std::uint64_t owner){
        if(!owner||owner==lease_owner_||!begin_mouth_scan(source,envelope))return false;
        try{scan_lease_=std::make_unique<ScoutGeoLease>(owner,revision_,generation_);scan_owner_=owner;}
        catch(...){end_mouth_scan();throw;}
        return true;
    }
private:
    template<class Capture,class Current,class Retain,class Work>
    auto with_owned_scan(Capture&& capture,Current&& current,Retain&& retain,Work&& work){
        auto get=[&](const DependencyRoot& root){
            if(!scan_lease_||!scan_)return FieldCell{};
            return scan_lease_->read(capture,current,retain,root);
        };
        owned_scan_call_=true;
        try{auto result=work(get);owned_scan_call_=false;return result;}
        catch(...){owned_scan_call_=false;throw;}
    }
public:
    template<class Capture,class Current,class Retain>
    BoundaryState advance_owned_scan(Capture&& capture,Current&& current,Retain&& retain,std::size_t limit){
        if(!observe(revision_,current())||!scan_lease_||!scan_)return BoundaryState::Stale;
        const auto result=with_owned_scan(capture,current,retain,[&](auto& get){return advance_scan(get,limit);});
        return observe(revision_,current())&&scan_?result:BoundaryState::Stale;
    }
    // Observational launch only: reuse authoritative mouth admission without
    // enqueueing the historical solver or granting transport authority.
    template<class Capture,class Current,class Retain,class Fluid>
    std::optional<ScoutRequest> prepare_observation_owned(std::size_t index,std::uint64_t material,double speed,ScoutParameters params,
        Capture&& capture,Current&& current,Retain&& retain,Fluid&& fluid){
        if(!observe(revision_,current())||!scan_lease_||!scan_||job_||completed_||lease_||queue_.size()||!material)return {};
        if(!charge(1))return {};
        const auto properties=fluid(material);
        if(!properties||!properties->valid())return {};
        auto request=with_owned_scan(capture,current,retain,[&](auto& get){
            return scan_->request(ledger_,index,material,revision_,speed,params,get);
        });
        if(!observe(revision_,current())||!scan_||snapshot_.sync(revision_)!=epoch_)return {};
        return request;
    }
    template<class Capture,class Current,class Retain,class Fluid>
    ScoutSubmit submit_owned(std::size_t index,std::uint64_t material,double speed,ScoutParameters params,
        Capture&& capture,Current&& current,Retain&& retain,Fluid&& fluid){
        if(!observe(revision_,current())||!scan_lease_||!scan_)return ScoutSubmit::Invalid;
        const auto result=with_owned_scan(capture,current,retain,[&](auto& get){return submit(index,material,speed,params,get,fluid);});
        return observe(revision_,current())&&scan_?result:ScoutSubmit::Invalid;
    }
    template<class Capture,class Current,class Retain,class Fluid>
    bool wake_owned(std::size_t index,std::uint64_t material,double speed,ScoutParameters params,
        Capture&& capture,Current&& current,Retain&& retain,Fluid&& fluid){
        if(!observe(revision_,current())||!scan_lease_||!scan_)return false;
        const auto result=with_owned_scan(capture,current,retain,[&](auto& get){return wake(index,material,speed,params,get,fluid);});
        return observe(revision_,current())&&scan_&&result;
    }
    template<class Release> std::size_t drain_scan(Release&& release,std::size_t limit){
        if(!scan_lease_||scan_||job_||completed_||queue_.size())return 0;
        scan_lease_->retire();
        std::size_t count=0;
        while(count<std::min<std::size_t>(limit,256)&&!scan_lease_->drained()&&charge(1)){
            if(!scan_lease_->drain(release,1))break;
            ++count;
        }
        if(scan_lease_->drained()){scan_lease_.reset();scan_owner_=0;end_mouth_scan();}
        return count;
    }
    void begin_close(){
        closing_=true;completed_.reset();retire_job();validating_=false;
        end_mouth_scan();clear_pending();
        queue_.observe(revision_==0?1:0);
        retry_->observe(revision_==0?1:0);
        epoch_=0;
    }
    bool close_ready()const{return !scan_lease_&&!lease_&&!job_&&!completed_&&!scan_&&!queue_.size()&&!retry_->size();}
    bool cleanup_pending()const{return lease_&&!job_&&!completed_;}
    template<class Generation>
    ScoutEncounterResult take_destination(std::uint64_t revision,Generation&& current){
        if(!observe(revision,current())||!completed_)return {};
        const auto result=snapshot_.destination(*completed_,revision);
        completed_.reset();release_active();return result;
    }
    // Only an explicit availability event may restart parked work.
    // Rebuild the launch from a fresh certified scan, never reuse its prefix.
    template<class Provider,class FluidLookup>
    bool wake(std::size_t index,std::uint64_t material,double speed,ScoutParameters params,
        Provider& get,FluidLookup&& fluid){
        if(!scan_||!epoch_||snapshot_.sync(revision_)!=epoch_||!material||(scan_lease_&&!owned_scan_call_))return false;
        if(!charge(1))return false;
        const auto properties=fluid(material);
        if(!properties||!properties->valid())return false;
        auto request=scan_->request(ledger_,index,material,revision_,speed,params,get);
        if(!request||snapshot_.sync(revision_)!=epoch_)return false;
        if(!budget_)return retry_->wake_revalidated(queue_,*request,epoch_);
        return retry_->wake_transfer(queue_,*request,epoch_,[&](std::uint64_t id){
            return pending_reservations_.emplace(key(*request),id).second;
        });
    }
    // Explicit maintenance, only with no outstanding references. GEO7
    // availability changes alone do not retire DOM mouth identities.
    std::size_t reclaim_identities(std::size_t limit){
        if(scan_||scan_lease_||lease_||job_||completed_||queue_.size()||retry_->size()||!epoch_)return 0;
        limit=std::min<std::size_t>(limit,256);
        if(!limit||!charge(limit))return 0;
        return identity_.retire_stale([&](std::uint64_t source,std::uint64_t revision,std::uint64_t generation){
            const auto token=dom_.token(source);
            return token&&token->revision==revision&&token->generation==generation;
        },limit);
    }
    struct RecoveryIntent {ScoutRequest request;ScoutMouthIdentity::Anchor anchor;};
    std::vector<RecoveryIntent> recovery_intents()const{
        std::vector<RecoveryIntent> result;
        for(const auto& request:retry_->intents()){
            const auto anchor=identity_.anchor(request.source,request.revision,request.generation,request.mouth);
            if(anchor)result.push_back({request,*anchor});
        }
        return result;
    }
    template<class Provider,class Fluid>
    ScoutSubmit restore_intent(const RecoveryIntent& intent,std::size_t index,Provider& get,Fluid&& fluid){
        if(!scan_||scan_->source()!=intent.request.source||intent.request.revision!=revision_||!scan_->matches_anchor(index,intent.anchor))return ScoutSubmit::Invalid;
        const auto token=dom_.token(intent.request.source);
        if(!token||token->generation==intent.request.generation)return ScoutSubmit::Invalid;
        return submit(index,intent.request.material,intent.request.speed,intent.request.params,get,fluid);
    }
    template<class Capture,class Current,class Retain,class Fluid>
    ScoutSubmit restore_owned(const RecoveryIntent& intent,std::size_t index,Capture&& capture,Current&& current,Retain&& retain,Fluid&& fluid){
        if(!observe(revision_,current())||!scan_lease_||!scan_)return ScoutSubmit::Invalid;
        const auto result=with_owned_scan(capture,current,retain,[&](auto& get){return restore_intent(intent,index,get,fluid);});
        return observe(revision_,current())&&scan_?result:ScoutSubmit::Invalid;
    }
    std::size_t waiting()const{return retry_->size();}
    std::size_t job_geometry_ops()const{return job_?job_->geometry_ops():0;}
    std::size_t job_contact_ops()const{return job_?job_->contact_ops():0;}
    std::size_t job_arbitration_ops()const{return job_?job_->arbitration_ops():0;}
    std::size_t job_revalidation_ops()const{return job_?job_->revalidation_ops():0;}
    bool job_validating()const{return validating_;}
    std::size_t job_steps()const{return job_?job_->steps():0;}
    std::size_t job_roots()const{return job_?job_->roots():0;}
    const ScoutMotion* debug_motion()const{return job_?&job_->motion():nullptr;}
    bool active()const{return bool(job_);}
    bool result_ready()const{return bool(completed_);}
    void end_mouth_scan(){scan_.reset();if(scan_lease_){scan_lease_->retire();return;}if(scan_reserved_){budget_->release(active_reservation_+1);scan_reserved_=false;}}
    std::size_t pending()const{return queue_.size();}
};
}
