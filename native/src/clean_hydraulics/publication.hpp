#pragma once
#include "dependencies.hpp"
#include "ownership.hpp"
#include "mouth.hpp"
#include <memory>
namespace sandbox::clean_hydraulics {
// Single-threaded registry; reservations survive suspension. Revision change
// invalidates the entire registry; rebuilding requires a new registry.
class DomainPublication {
    struct Entry {
        DomainLifecycle life;
        Dependencies deps;
        CapacityCurve curve;
        std::vector<CellKey> leaves;
        Entry(std::uint64_t rev,const std::vector<CellKey>& cells):life(rev),deps(rev),curve(cells,rev),leaves(cells){}
    };
    std::uint64_t revision_;
    DomainOwnership ownership_;
    std::map<std::uint64_t,std::unique_ptr<Entry>> entries_;
    bool stale_=false;
    std::uint64_t version_=1;
    void changed(){if(version_){if(version_==std::numeric_limits<std::uint64_t>::max())version_=0;else ++version_;}}
public:
    explicit DomainPublication(std::uint64_t rev):revision_(rev),ownership_(rev){}
    std::uint64_t version()const{return version_;}
    bool observe(std::uint64_t rev){
        if(rev!=revision_&&!stale_){stale_=true;changed();ownership_.valid(rev);for(auto& e:entries_)e.second->deps.invalidate(e.second->life,rev);}
        return !stale_;
    }
    // Caller supplies completed geometry and its complete read set.
    template<class Provider> ClaimState publish(std::uint64_t id,const std::vector<CellKey>& cells,const std::map<DependencyRoot,FieldCell>& reads,Provider&& get,std::uint64_t rev){
        if(!observe(rev))return ClaimState::Stale;
        if(!id||cells.empty()||entries_.count(id))return ClaimState::Invalid;
        if(entries_.size()>=16||reads.size()>32768)return ClaimState::ResourceLimit;
        std::unique_ptr<Entry> e;
        try{e=std::make_unique<Entry>(rev,cells);}catch(const std::invalid_argument&){return ClaimState::Invalid;}
        for(const auto& k:cells){const auto it=reads.find(k.root);if(it==reads.end()||classify(it->second,box_of(k),rev).state!=Geometry::Free)return ClaimState::Invalid;}
        for(const auto& r:reads)if(!e->deps.record(r.first,r.second))return ClaimState::Invalid;
        if(!e->deps.seal()||e->deps.advance(get,e->life,rev,reads.size())!=DependencyState::Ready||!e->life.certify(e->life.token()))return ClaimState::Invalid;
        auto it=entries_.emplace(id,std::move(e)).first;
        try{const auto s=ownership_.claim(id,cells,rev);if(s!=ClaimState::Accepted)entries_.erase(it);else changed();return s;}catch(...){entries_.erase(it);throw;}
    }
    void suspend(std::uint64_t id,std::uint64_t rev){if(!observe(rev))return;const auto it=entries_.find(id);if(it!=entries_.end()){auto& e=*it->second;const auto before=e.life.token().generation;e.deps.invalidate(e.life,rev);if(before!=e.life.token().generation)changed();}}
    template<class Provider> DependencyState resume(std::uint64_t id,Provider&& get,std::uint64_t rev,std::size_t budget){
        if(!observe(rev))return DependencyState::Stale;
        const auto it=entries_.find(id);if(it==entries_.end())return DependencyState::Changed;
        auto& e=*it->second;const auto before=e.life.token().generation;const auto s=e.deps.advance(get,e.life,rev,budget);
        if(s==DependencyState::Ready&&!e.life.usable(e.life.token())&&!e.life.certify(e.life.token())){changed();return DependencyState::Changed;}
        if(before!=e.life.token().generation)changed();
        return s;
    }
    std::optional<DomainLifecycle::Token> token(std::uint64_t id)const{const auto it=entries_.find(id);if(stale_||it==entries_.end())return {};const auto t=it->second->life.token();if(!it->second->life.usable(t))return {};return t;}
    std::optional<std::int64_t> capacity(std::uint64_t id,DomainLifecycle::Token t,std::int64_t height)const{const auto it=entries_.find(id);if(stale_||it==entries_.end()||!it->second->life.usable(t))return {};return it->second->curve.millilitres(height);}
    std::optional<std::int64_t> required_capacity(std::uint64_t id,DomainLifecycle::Token t,std::int64_t height)const{
        const auto it=entries_.find(id);
        if(stale_||it==entries_.end()||!it->second->life.usable(t))return {};
        return it->second->curve.required_millilitres(height);
    }
    std::unique_ptr<BoundaryScan> boundary_for(std::uint64_t id,DomainLifecycle::Token t,Envelope envelope)const{
        const auto it=entries_.find(id);
        if(stale_||it==entries_.end()||!it->second->life.usable(t))return {};
        return std::make_unique<BoundaryScan>(it->second->leaves,envelope,t.revision);
    }
    std::optional<InverseResult> level_for_volume(std::uint64_t id,DomainLifecycle::Token t,std::int64_t volume)const{
        const auto it=entries_.find(id);
        if(volume<0||stale_||it==entries_.end()||!it->second->life.usable(t))return {};
        return it->second->curve.inverse(volume);
    }
    std::optional<std::uint64_t> owner_at(const std::array<std::int64_t,3>& p,std::uint64_t rev){
        if(!observe(rev))return {};
        return ownership_.owner_at(p,rev);
    }
    std::size_t size()const{return entries_.size();}
};
}
