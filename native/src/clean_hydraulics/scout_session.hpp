#pragma once
#include "scout_orchestrator.hpp"
#include "incremental_probe.hpp"
namespace sandbox::clean_hydraulics {
// One owner per world session. Stock survives geometry revision changes;
// domain publications and scout attempts do not.
class ScoutSession {
    Ledger ledger_;
    ScoutBudget budget_;
    std::unique_ptr<DomainPublication> dom_;
    std::unique_ptr<ScoutOrchestrator> scout_;
    std::uint64_t revision_;
    bool closing_=false;
    std::uint64_t generation_=0;
    std::uint64_t next_domain_=1;
    bool transitioning_=false;
    bool recovering_=false;
    std::vector<ScoutOrchestrator::RecoveryIntent> intents_;
    std::uint64_t recovery_generation_=0;
    std::uint64_t staged_id_=0;
    std::shared_ptr<const IncrementalProbe> export_probe_;
    std::unique_ptr<IncrementalProbe::Export> export_;
    void build(){
        dom_=std::make_unique<DomainPublication>(revision_);
        scout_=std::make_unique<ScoutOrchestrator>(*dom_,ledger_,revision_,budget_,1);
    }
public:
    explicit ScoutSession(std::uint64_t revision):revision_(revision){build();}
    ScoutSession(const ScoutSession&)=delete;
    ScoutSession& operator=(const ScoutSession&)=delete;
    const Ledger& ledger()const{return ledger_;}
    DomainPublication& domains(){return *dom_;}
    ScoutOrchestrator& scout(){return *scout_;}
    ScoutBudget& budget(){return budget_;}
    std::uint64_t revision()const{return revision_;}
    bool domain_visible()const{return !closing_&&!transitioning_&&generation_!=0;}
    bool domain_visible_at(std::uint64_t revision,std::uint64_t generation)const{
        return domain_visible()&&revision==revision_&&generation==generation_;
    }
    // A raw unpublished observation may initialize only a genuinely empty
    // unobserved session. Never use observe() to replace existing topology,
    // pending publication, stock or recovery at a different epoch.
    bool prepare_unpublished_observation(std::uint64_t revision,std::uint64_t generation){
        if(!generation||revision!=revision_||closing_||transitioning_||recovering_||
           dom_->publication_pending()||staged_id_||export_||export_probe_)return false;
        if(domain_visible_at(revision,generation))return true;
        if(generation_||dom_->size()||ledger_.accounts()||!intents_.empty()||!scout_->close_ready())return false;
        return observe(revision,generation);
    }
    // Explicit experimental rebind after an ordinary edit or streaming
    // transition. Unlike the historical admission, this may advance a
    // previously observed but entirely empty epoch. Never retire or replace
    // live or historical authoritative stock, topology, queues, or leases.
    bool prepare_empty_preview_observation(std::uint64_t revision,std::uint64_t generation){
        if(!generation||revision<revision_||generation<generation_||
           closing_||transitioning_||recovering_||recovery_generation_||
           dom_->publication_pending()||staged_id_||export_||export_probe_||
           dom_->size()||dom_->version()!=1||ledger_.accounts()||ledger_.version()!=1||
           !intents_.empty()||!scout_->close_ready()||budget_.metrics().bytes||
           budget_.metrics().active||budget_.metrics().pending)return false;
        if(domain_visible_at(revision,generation))return true;
        return observe(revision,generation);
    }
    bool observe(std::uint64_t revision,std::uint64_t generation){
        if(closing_||revision<revision_)return false;
        if(recovering_&&revision==revision_)return false;
        if(recovering_){recovering_=false;recovery_generation_=0;}
        if(revision!=revision_||generation!=generation_)intents_.clear();
        if(revision!=revision_||generation!=generation_||transitioning_){
            transitioning_=true;staged_id_=0;export_.reset();export_probe_.reset();dom_->cancel_publication();
            scout_->begin_close();
            if(!scout_->close_ready())return false;
            scout_.reset();dom_.reset();revision_=revision;build();generation_=generation;transitioning_=false;
        }
        return scout_->observe(revision,generation);
    }
    // Explicit availability-only transition. Caller must authenticate the event
    // and drain old owned leases. Ordinary observe remains destructive.
    bool begin_availability_recovery(std::uint64_t revision,std::uint64_t generation){
        if(closing_||transitioning_||recovering_||revision!=revision_||!generation||generation<=generation_)return false;
        if(intents_.empty())intents_=scout_->recovery_intents();
        recovering_=true;transitioning_=true;recovery_generation_=generation;
        staged_id_=0;export_.reset();export_probe_.reset();
        dom_->suspend_all(revision_);
        scout_->begin_close();
        return true;
    }
    bool retarget_availability_recovery(std::uint64_t revision,std::uint64_t generation){
        if(closing_||!recovering_||revision!=revision_||generation<=recovery_generation_)return false;
        recovery_generation_=generation;
        return true;
    }
    bool finish_availability_recovery(std::uint64_t revision,std::uint64_t generation){
        if(closing_||!recovering_||revision!=revision_||generation!=recovery_generation_||!scout_->close_ready())return false;
        scout_.reset();
        scout_=std::make_unique<ScoutOrchestrator>(*dom_,ledger_,revision_,budget_,1);
        generation_=generation;recovering_=false;transitioning_=false;recovery_generation_=0;
        return scout_->observe(revision,generation);
    }
    // Recertification compares the complete original read set; changed
    // geometry cannot reactivate an old stock account's domain.
    template<class Provider,class Current>
    DependencyState recertify_domain(std::uint64_t owner,Provider&& get,Current&& current,std::size_t limit){
        if(!domain_visible()||current()!=generation_)return DependencyState::Stale;
        limit=std::min<std::size_t>(limit,256);
        if(!limit||!budget_.consume(limit,ScoutBudget::Clock::now()))return DependencyState::Pending;
        auto checked=[&](const DependencyRoot& root){
            if(current()!=generation_)return FieldCell{};
            auto f=get(root);return current()==generation_?f:FieldCell{};
        };
        auto state=dom_->resume(owner,checked,revision_,limit);
        if(current()!=generation_){observe(revision_,current());return DependencyState::Stale;}
        return state;
    }
    void abort_availability_recovery(){
        recovering_=false;recovery_generation_=0;intents_.clear();
        transitioning_=true;dom_->suspend_all(revision_);scout_->begin_close();
    }
    std::uint64_t recovery_source(std::size_t index)const{return index<intents_.size()?intents_[index].request.source:0;}
    std::size_t recovery_intent_count()const{return intents_.size();}
    template<class Provider,class Fluid>
    ScoutSubmit restore_intent(std::size_t intent,std::size_t mouth,Provider& get,Fluid&& fluid){
        if(!domain_visible()||intent>=intents_.size())return ScoutSubmit::Invalid;
        const auto status=scout_->restore_intent(intents_[intent],mouth,get,fluid);
        if(status==ScoutSubmit::Accepted)intents_.erase(intents_.begin()+intent);
        return status;
    }
    template<class Capture,class Current,class Retain,class Fluid>
    ScoutSubmit restore_owned_intent(std::size_t intent,std::size_t mouth,Capture&& capture,Current&& current,Retain&& retain,Fluid&& fluid){
        if(!domain_visible()||intent>=intents_.size()||current()!=generation_)return ScoutSubmit::Invalid;
        const auto status=scout_->restore_owned(intents_[intent],mouth,capture,current,retain,fluid);
        if(current()!=generation_){observe(revision_,current());return ScoutSubmit::Invalid;}
        if(status==ScoutSubmit::Accepted)intents_.erase(intents_.begin()+intent);
        return status;
    }
    std::uint64_t allocate_domain(){
        if(closing_||transitioning_||!generation_||next_domain_==std::numeric_limits<std::uint64_t>::max())return 0;
        return next_domain_++;
    }
    // Structural gate only: small publications, live proof revalidation,
    // no stock creation. Large publication requires incremental staging.
    template<class Provider,class Current>
    ClaimState publish_probe(std::uint64_t& id,const IncrementalProbe& probe,
        std::uint64_t revision,std::uint64_t generation,Provider&& get,Current&& current){
        id=0;
        if(!generation||current()!=generation||!observe(revision,generation))return ClaimState::Stale;
        std::vector<CellKey> cells;
        std::map<DependencyRoot,FieldCell> reads;
        if(!probe.publication_data(cells,reads,revision,64))return ClaimState::ResourceLimit;
        auto checked=[&](const DependencyRoot& root){
            if(current()!=generation)return FieldCell{};
            auto field=get(root);
            return current()==generation?field:FieldCell{};
        };
        const auto allocated=allocate_domain();
        if(!allocated)return ClaimState::ResourceLimit;
        const auto result=dom_->publish(allocated,cells,reads,checked,revision);
        if(current()!=generation){observe(revision,current());return ClaimState::Stale;}
        if(result==ClaimState::Accepted)id=allocated;
        return result;
    }
    ClaimState begin_probe_publication(std::shared_ptr<const IncrementalProbe> probe,std::uint64_t revision,std::uint64_t generation){
        if(!observe(revision,generation))return ClaimState::Stale;
        if(staged_id_||!probe)return ClaimState::Invalid;
        const auto id=allocate_domain();
        if(!id)return ClaimState::ResourceLimit;
        export_probe_=std::move(probe);
        export_=std::make_unique<IncrementalProbe::Export>(*export_probe_);
        staged_id_=id;
        return ClaimState::Accepted;
    }
    template<class Provider,class Current>
    DependencyState advance_probe_publication(std::uint64_t& id,Provider&& get,Current&& current,std::size_t limit){
        id=0;
        if(!staged_id_||closing_||transitioning_)return DependencyState::Changed;
        if(current()!=generation_){observe(revision_,current());return DependencyState::Stale;}
        limit=std::min<std::size_t>(limit,256);
        if(!limit||!budget_.consume(limit,ScoutBudget::Clock::now()))return DependencyState::Pending;
        if(export_){
            const auto status=export_->advance(revision_,limit);
            if(status==DependencyState::Pending)return status;
            if(status!=DependencyState::Ready){export_.reset();export_probe_.reset();staged_id_=0;return status;}
            const auto claim=dom_->begin_publication(staged_id_,std::move(export_->cells),std::move(export_->reads),revision_);
            export_.reset();export_probe_.reset();
            if(claim!=ClaimState::Accepted){staged_id_=0;return DependencyState::Changed;}
            return DependencyState::Pending;
        }
        auto checked=[&](const DependencyRoot& root){
            if(current()!=generation_)return FieldCell{};
            const auto field=get(root);
            return current()==generation_?field:FieldCell{};
        };
        const auto status=dom_->advance_publication(checked,revision_,limit);
        if(current()!=generation_){observe(revision_,current());return DependencyState::Stale;}
        if(status==DependencyState::Ready)id=staged_id_;
        if(status!=DependencyState::Pending)staged_id_=0;
        return status;
    }
    // Explicit external input, never invoked by scout observation.
    template<class FluidLookup>
    LedgerResult admit_stock(std::uint64_t command,std::uint64_t owner,std::uint64_t material,std::int64_t volume,
        FluidLookup&& fluid){
        if(closing_||transitioning_||!generation_||volume<=0||!material||!owner)return LedgerResult::Invalid;
        if(!command)return LedgerResult::Invalid;
        const LedgerAccount account{material,owner,LedgerOwner::Stock};
        if(const auto prior=ledger_.input_receipt(command,account,volume))return *prior;
        const auto properties=fluid(material);
        const auto token=dom_->token(owner);
        if(!properties||!properties->valid()||!token||ledger_.has_other_stock(owner,material))
            return LedgerResult::Invalid;
        const auto balance=ledger_.balance({material,owner,LedgerOwner::Stock});
        if(volume>std::numeric_limits<std::int64_t>::max()-balance)return LedgerResult::Overflow;
        const auto level=dom_->level_for_volume(owner,*token,balance+volume);
        if(!level||level->state!=InverseState::Fit)return LedgerResult::Invalid;
        const auto capacity=dom_->capacity(owner,*token,level->height);
        if(!capacity||*capacity<balance+volume)return LedgerResult::Invalid;
        return ledger_.input_once(command,account,volume);
    }
    void begin_close(){intents_.clear();closing_=true;staged_id_=0;export_.reset();export_probe_.reset();dom_->cancel_publication();scout_->begin_close();}
    bool close_ready()const{return scout_->close_ready();}
};
}
