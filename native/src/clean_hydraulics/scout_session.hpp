#pragma once
#include "scout_orchestrator.hpp"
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
        if(revision!=revision_){
            scout_->begin_close();
            if(!scout_->close_ready())return false;
            scout_.reset();dom_.reset();revision_=revision;build();
        }
        return scout_->observe(revision,generation);
    }
    void begin_close(){closing_=true;scout_->begin_close();}
    bool close_ready()const{return scout_->close_ready();}
};
}
