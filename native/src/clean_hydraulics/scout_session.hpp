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
    bool observe(std::uint64_t revision,std::uint64_t generation){
        if(closing_||revision<revision_)return false;
        if(revision!=revision_||generation!=generation_||transitioning_){
            transitioning_=true;
            scout_->begin_close();
            if(!scout_->close_ready())return false;
            scout_.reset();dom_.reset();revision_=revision;build();generation_=generation;transitioning_=false;
        }
        return scout_->observe(revision,generation);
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
    // Explicit external input, never invoked by scout observation.
    template<class FluidLookup>
    LedgerResult admit_stock(std::uint64_t owner,std::uint64_t material,std::int64_t volume,
        FluidLookup&& fluid){
        if(closing_||transitioning_||!generation_||volume<=0||!material||!owner)return LedgerResult::Invalid;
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
        return ledger_.input({material,owner,LedgerOwner::Stock},volume);
    }
    void begin_close(){closing_=true;scout_->begin_close();}
    bool close_ready()const{return scout_->close_ready();}
};
}
