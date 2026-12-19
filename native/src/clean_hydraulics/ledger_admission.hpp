#pragma once
#include "ledger.hpp"
namespace sandbox::clean_hydraulics {
// Owns the ledger; callers cannot bypass reservation accounting.
class LedgerAdmission {
public:
    using Volume=Ledger::Volume;
    struct Geometry { Volume capacity=0; bool valid=false; };
    struct Reservation { LedgerAccount source, target; Volume volume; };
private:
    Ledger ledger_;
    std::map<LedgerAccount,Geometry> geometry_;
    std::map<LedgerAccount,Volume> outgoing_,incoming_;
    std::map<std::uint64_t,Reservation> reservations_;
    std::map<std::uint64_t,Reservation> transit_;
    std::map<std::uint64_t,Reservation> closed_;
    std::map<std::uint64_t,Reservation> delivered_, parked_;
    std::map<std::uint64_t,std::vector<Ledger::Transfer>> redistribution_;
    static Volume get(const std::map<LedgerAccount,Volume>& m,const LedgerAccount& k){
        auto it=m.find(k);return it==m.end()?0:it->second;
    }
    static bool stock(const LedgerAccount& k){return k.valid()&&k.kind==LedgerOwner::Stock;}
public:
    static constexpr std::size_t reservation_limit=Ledger::history_limit/2;
    static constexpr std::size_t redistribution_limit=4096;
    const Ledger& ledger() const{return ledger_;}
    Volume reserved(const LedgerAccount& k) const{return get(outgoing_,k);}
    Volume committed(const LedgerAccount& k) const{return ledger_.balance(k)+get(incoming_,k);}
    LedgerResult geometry(const LedgerAccount& k,Geometry g){
        if(!stock(k)||g.capacity<0)return LedgerResult::Invalid;
        if(!geometry_.count(k)&&geometry_.size()>=Ledger::account_limit)return LedgerResult::ResourceLimit;
        geometry_[k]=g;return LedgerResult::Accepted;
    }
    LedgerResult input(const LedgerAccount& k,Volume v){
        if(!stock(k)||v<=0)return LedgerResult::Invalid;
        auto it=geometry_.find(k);
        if(it==geometry_.end()||!it->second.valid)return LedgerResult::Invalid;
        const auto c=committed(k);
        if(c>it->second.capacity||v>it->second.capacity-c)return LedgerResult::Insufficient;
        return ledger_.input(k,v);
    }
    LedgerResult reserve(std::uint64_t id,const Reservation& r){
        if(!id||id>=(std::uint64_t{1}<<62)||!stock(r.source)||!stock(r.target)||r.source==r.target||r.source.material!=r.target.material||r.volume<=0)return LedgerResult::Invalid;
        if(transit_.count(id)||closed_.count(id)||delivered_.count(id)||parked_.count(id))return LedgerResult::CommandConflict;
        auto old=reservations_.find(id);
        if(old!=reservations_.end()){
            const auto& a=old->second;
            return a.source==r.source&&a.target==r.target&&a.volume==r.volume?LedgerResult::Duplicate:LedgerResult::CommandConflict;
        }
        if(reservations_.size()+transit_.size()+closed_.size()+delivered_.size()+parked_.size()>=reservation_limit)return LedgerResult::ResourceLimit;
        auto s=geometry_.find(r.source),t=geometry_.find(r.target);
        if(s==geometry_.end()||t==geometry_.end()||!s->second.valid||!t->second.valid)return LedgerResult::Invalid;
        const auto c=committed(r.target);
        if(r.volume>ledger_.balance(r.source)-reserved(r.source)||c>t->second.capacity||r.volume>t->second.capacity-c)return LedgerResult::Insufficient;
        // Allocate before mutating counters; roll back newly allocated entries on exception.
        auto [o,oi]=outgoing_.try_emplace(r.source,0);
        try {
            auto [i,ii]=incoming_.try_emplace(r.target,0);
            try {reservations_.emplace(id,r);}
            catch(...){if(ii)incoming_.erase(i);throw;}
            o->second+=r.volume;i->second+=r.volume;
        }catch(...){if(oi)outgoing_.erase(o);throw;}
        return LedgerResult::Accepted;
    }
    Volume in_transit(std::uint64_t id) const{
        auto it=transit_.find(id);
        if(it==transit_.end())return 0;
        return ledger_.balance({it->second.source.material,id,LedgerOwner::Transit});
    }
    LedgerResult dispatch(std::uint64_t id){
        if(transit_.count(id)||delivered_.count(id))return LedgerResult::Duplicate;
        auto it=reservations_.find(id);
        if(it==reservations_.end())return LedgerResult::Invalid;
        const auto r=it->second;
        auto s=geometry_.find(r.source),t=geometry_.find(r.target);
        if(s==geometry_.end()||t==geometry_.end()||!s->second.valid||!t->second.valid||
           committed(r.target)>t->second.capacity)return LedgerResult::Invalid;
        const LedgerAccount owner{r.source.material,id,LedgerOwner::Transit};
        const auto result=ledger_.transfer(id*2,{{r.source,owner,r.volume}});
        if(result!=LedgerResult::Accepted)return result;
        auto o=outgoing_.find(r.source);
        o->second-=r.volume;
        if(!o->second)outgoing_.erase(o);
        transit_.insert(reservations_.extract(it));
        return LedgerResult::Accepted;
    }
    LedgerResult deliver(std::uint64_t id){
        if(delivered_.count(id))return LedgerResult::Duplicate;
        auto it=transit_.find(id);
        if(it==transit_.end())return LedgerResult::Invalid;
        const auto r=it->second;
        auto t=geometry_.find(r.target);
        if(t==geometry_.end()||!t->second.valid||committed(r.target)>t->second.capacity)return LedgerResult::Invalid;
        const LedgerAccount owner{r.source.material,id,LedgerOwner::Transit};
        const auto result=ledger_.transfer(id*2+1,{{owner,r.target,r.volume}});
        if(result!=LedgerResult::Accepted)return result;
        auto i=incoming_.find(r.target);
        i->second-=r.volume;
        if(!i->second)incoming_.erase(i);
        delivered_.insert(transit_.extract(it));
        return LedgerResult::Accepted;
    }
    // Topology plans are explicit. No active commitments may touch a stock.
    LedgerResult redistribute(std::uint64_t id,const std::vector<Ledger::Transfer>& plan){
        constexpr auto high=std::uint64_t{1}<<63;
        if(!id||id>=high||plan.empty())return LedgerResult::Invalid;
        auto old=redistribution_.find(id);
        if(old!=redistribution_.end())return old->second==plan?LedgerResult::Duplicate:LedgerResult::CommandConflict;
        if(plan.size()>Ledger::batch_limit||redistribution_.size()>=redistribution_limit)return LedgerResult::ResourceLimit;
        std::map<LedgerAccount,Volume> staged;
        auto touch=[&](const LedgerAccount& k)->Volume&{return staged.try_emplace(k,ledger_.balance(k)).first->second;};
        for(const auto& t:plan){
            if(!t.from.valid()||!t.to.valid()||t.from==t.to||t.from.material!=t.to.material||t.volume<=0||
               t.from.kind==LedgerOwner::Transit||t.to.kind==LedgerOwner::Transit)return LedgerResult::Invalid;
            for(const auto& k:{t.from,t.to})
                if(stock(k)&&(reserved(k)||get(incoming_,k)))return LedgerResult::Invalid;
            auto& f=touch(t.from);auto& v=touch(t.to);
            if(f<t.volume)return LedgerResult::Insufficient;
            if(v>std::numeric_limits<Volume>::max()-t.volume)return LedgerResult::Overflow;
            f-=t.volume;v+=t.volume;
        }
        for(const auto& [k,v]:staged){
            if(stock(k)&&v>ledger_.balance(k)){
                auto g=geometry_.find(k);
                if(g==geometry_.end()||!g->second.valid)return LedgerResult::Invalid;
                if(v>g->second.capacity)return LedgerResult::Insufficient;
            }
        }
        auto it=redistribution_.emplace(id,plan).first;
        try {
            auto result=ledger_.transfer(high|id,plan,true);
            if(result!=LedgerResult::Accepted)redistribution_.erase(it);
            return result;
        }catch(...){redistribution_.erase(it);throw;}
    }
    // Explicit recovery of a blocked transit into pending ownership.
    // Uses the reserved delivery command slot; never returns fluid implicitly.
    LedgerResult park(std::uint64_t id){
        if(parked_.count(id))return LedgerResult::Duplicate;
        auto it=transit_.find(id);
        if(it==transit_.end())return LedgerResult::Invalid;
        const auto r=it->second;
        auto g=geometry_.find(r.target);
        if(g!=geometry_.end()&&g->second.valid&&committed(r.target)<=g->second.capacity)return LedgerResult::Invalid;
        const LedgerAccount owner{r.source.material,id,LedgerOwner::Transit};
        const LedgerAccount pending{r.source.material,id,LedgerOwner::Pending};
        const auto result=ledger_.transfer(id*2+1,{{owner,pending,r.volume}});
        if(result!=LedgerResult::Accepted)return result;
        auto i=incoming_.find(r.target);
        i->second-=r.volume;
        if(!i->second)incoming_.erase(i);
        parked_.insert(transit_.extract(it));
        return LedgerResult::Accepted;
    }
    LedgerResult cancel(std::uint64_t id){
        auto it=reservations_.find(id);
        if(it==reservations_.end())return LedgerResult::Invalid;
        const auto& r=it->second;
        auto o=outgoing_.find(r.source),i=incoming_.find(r.target);
        o->second-=r.volume;i->second-=r.volume;
        if(!o->second)outgoing_.erase(o);
        if(!i->second)incoming_.erase(i);
        closed_.insert(reservations_.extract(it));
        return LedgerResult::Accepted;
    }
};
}
