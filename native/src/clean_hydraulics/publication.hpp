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
        std::array<std::int64_t,3> bounds_lo{},bounds_hi{};
        bool bounds_ready=false;
        void extend_bounds(const CellKey& k){
            const auto p=global_lo(k);
            const auto n=edge(k);
            for(std::size_t i=0;i<3;++i){
                bounds_lo[i]=bounds_ready?std::min(bounds_lo[i],p[i]):p[i];
                bounds_hi[i]=bounds_ready?std::max(bounds_hi[i],p[i]+n):p[i]+n;
            }
            bounds_ready=true;
        }
        Entry(std::uint64_t rev):life(rev),deps(rev),curve(rev){}
        Entry(std::uint64_t rev,const std::vector<CellKey>& cells):life(rev),deps(rev),curve(cells,rev),leaves(cells){}
    };
    std::uint64_t revision_;
    DomainOwnership ownership_;
    std::map<std::uint64_t,std::unique_ptr<Entry>> entries_;
    bool stale_=false;
    std::unique_ptr<Entry> staged_;
    std::uint64_t staged_id_=0;
    std::size_t staged_cursor_=0;
    bool staged_curve_ready_=false;
    std::map<DependencyRoot,FieldCell> staged_reads_;
    bool staged_sealed_=false;
    std::uint64_t version_=1;
    void changed(){if(version_){if(version_==std::numeric_limits<std::uint64_t>::max())version_=0;else ++version_;}}
public:
    explicit DomainPublication(std::uint64_t rev):revision_(rev),ownership_(rev){}
    std::uint64_t version()const{return version_;}
    bool observe(std::uint64_t rev){
        if(rev!=revision_&&!stale_){cancel_publication();stale_=true;changed();ownership_.valid(rev);for(auto& e:entries_)e.second->deps.invalidate(e.second->life,rev);}
        return !stale_;
    }
    void cancel_publication(){staged_reads_.clear();staged_sealed_=false;ownership_.cancel_claim();staged_.reset();staged_id_=0;staged_cursor_=0;staged_curve_ready_=false;}
    bool publication_pending()const{return bool(staged_);}
    // Input buffers transfer ownership; proof and capacity preparation are sliced.
    ClaimState begin_publication(std::uint64_t id,std::vector<CellKey> cells,
        std::map<DependencyRoot,FieldCell> reads,std::uint64_t rev){
        if(!observe(rev))return ClaimState::Stale;
        if(staged_||!id||cells.empty()||entries_.count(id))return ClaimState::Invalid;
        if(entries_.size()>=16||reads.size()>32768)return ClaimState::ResourceLimit;
        std::unique_ptr<Entry> e;
        try{e=std::make_unique<Entry>(rev);e->leaves=std::move(cells);}catch(const std::invalid_argument&){return ClaimState::Invalid;}
        if(!ownership_.begin_claim(id,e->leaves.size(),rev))return ClaimState::ResourceLimit;
        staged_reads_=std::move(reads);staged_sealed_=false;
        staged_=std::move(e);staged_id_=id;staged_cursor_=0;staged_curve_ready_=false;return ClaimState::Accepted;
    }
    template<class Provider> DependencyState advance_publication(Provider&& get,std::uint64_t rev,std::size_t budget){
        if(!observe(rev))return DependencyState::Stale;
        if(!staged_)return DependencyState::Changed;
        if(!budget)return DependencyState::Pending;
        while(staged_cursor_<staged_->leaves.size()&&budget){
            --budget;
            const auto& leaf=staged_->leaves[staged_cursor_];
            const auto proof=staged_reads_.find(leaf.root);
            if(proof==staged_reads_.end()||classify(proof->second,box_of(leaf),rev).state!=Geometry::Free){
                cancel_publication();return DependencyState::Changed;
            }
            const auto claim=ownership_.stage_cell(staged_->leaves[staged_cursor_],rev);
            if(claim!=ClaimState::Accepted){cancel_publication();return claim==ClaimState::ResourceLimit?DependencyState::Limit:DependencyState::Changed;}
            if(!staged_->curve.stage_validated_cell(staged_->leaves[staged_cursor_])){cancel_publication();return DependencyState::Limit;}
            staged_->extend_bounds(leaf);
            ++staged_cursor_;
        }
        if(!budget)return DependencyState::Pending;
        if(!staged_curve_ready_){staged_curve_ready_=staged_->curve.advance_build(budget);return DependencyState::Pending;}
        if(!staged_sealed_){
            while(budget&&!staged_reads_.empty()){
                --budget;
                const auto it=staged_reads_.begin();
                if(!staged_->deps.record(it->first,it->second)){cancel_publication();return DependencyState::Changed;}
                staged_reads_.erase(it);
            }
            if(!staged_reads_.empty())return DependencyState::Pending;
            if(!staged_->deps.seal()){cancel_publication();return DependencyState::Changed;}
            staged_sealed_=true;return DependencyState::Pending;
        }
        const auto state=staged_->deps.advance(get,staged_->life,rev,budget);
        if(state!=DependencyState::Ready){
            if(state!=DependencyState::Pending)cancel_publication();
            return state;
        }
        if(!staged_->life.certify(staged_->life.token())){cancel_publication();return DependencyState::Changed;}
        const auto id=staged_id_;
        auto it=entries_.emplace(id,std::move(staged_)).first;
        staged_id_=0;staged_cursor_=0;
        try{
            if(!ownership_.commit_claim(rev)){entries_.erase(it);ownership_.cancel_claim();return DependencyState::Changed;}
            changed();return DependencyState::Ready;
        }catch(...){entries_.erase(it);ownership_.cancel_claim();throw;}
    }
    // Caller supplies completed geometry and its complete read set.
    template<class Provider> ClaimState publish(std::uint64_t id,const std::vector<CellKey>& cells,const std::map<DependencyRoot,FieldCell>& reads,Provider&& get,std::uint64_t rev){
        if(!observe(rev))return ClaimState::Stale;
        if(staged_||!id||cells.empty()||entries_.count(id))return ClaimState::Invalid;
        if(entries_.size()>=16||reads.size()>32768)return ClaimState::ResourceLimit;
        std::unique_ptr<Entry> e;
        try{e=std::make_unique<Entry>(rev,cells);}catch(const std::invalid_argument&){return ClaimState::Invalid;}
        for(const auto& k:cells){const auto it=reads.find(k.root);if(it==reads.end()||classify(it->second,box_of(k),rev).state!=Geometry::Free)return ClaimState::Invalid;}
        for(const auto& k:cells)e->extend_bounds(k);
        for(const auto& r:reads)if(!e->deps.record(r.first,r.second))return ClaimState::Invalid;
        if(!e->deps.seal()||e->deps.advance(get,e->life,rev,reads.size())!=DependencyState::Ready||!e->life.certify(e->life.token()))return ClaimState::Invalid;
        auto it=entries_.emplace(id,std::move(e)).first;
        try{const auto s=ownership_.claim(id,cells,rev);if(s!=ClaimState::Accepted)entries_.erase(it);else changed();return s;}catch(...){entries_.erase(it);throw;}
    }
    // At most 16 published entries; hide all tokens before any recertification.
    void suspend_all(std::uint64_t rev){
        cancel_publication();
        if(!observe(rev))return;
        for(auto& entry:entries_)suspend(entry.first,rev);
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
    // Conservative broad phase only. Suspended entries remain candidates.
    // Missing bounds or invalid coordinates never authorize a skip.
    bool may_intersect_other(const std::array<double,3>& a,const std::array<double,3>& b,std::uint64_t source)const{
        for(std::size_t i=0;i<3;++i)
            if(!std::isfinite(a[i])||!std::isfinite(b[i]))return true;
        for(const auto& item:entries_){
            if(item.first==source)continue;
            const auto& e=*item.second;
            if(!e.bounds_ready)return true;
            bool overlap=true;
            for(std::size_t i=0;i<3;++i){
                if(std::max(a[i],b[i])*16<double(e.bounds_lo[i])||
                   std::min(a[i],b[i])*16>double(e.bounds_hi[i]))overlap=false;
            }
            if(overlap)return true;
        }
        return false;
    }
    std::size_t size()const{return entries_.size();}
};
}
