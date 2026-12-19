#pragma once
#include "scout.hpp"
#include <map>
#include <tuple>
#include <optional>
namespace sandbox::clean_hydraulics {
enum class ScoutQueueState { Queued, Active, Suspended };
enum class ScoutSubmit { Accepted, Duplicate, Invalid, Limit };
class ScoutResume;
class ScoutScheduler {
    friend class ScoutResume;
    using Key=std::tuple<std::uint64_t,std::uint64_t,std::uint64_t>;
    struct Entry { ScoutRequest request; ScoutQueueState state; std::uint64_t order; };
    std::map<Key,Entry> entries_;
    std::size_t active_limit_,pending_limit_;
    std::uint64_t revision_,order_=0;
    std::size_t count(ScoutQueueState state)const{
        std::size_t n=0;for(const auto& e:entries_)if(e.second.state==state)++n;return n;
    }
public:
    explicit ScoutScheduler(std::uint64_t rev,std::size_t active=16,std::size_t pending=256):
        active_limit_(active),pending_limit_(pending),revision_(rev){
        if(!active||active>16||!pending||pending>256)throw std::invalid_argument("scout queue limits");
    }
    ScoutSubmit submit(const ScoutRequest& r){
        if(!r.valid()||r.revision!=revision_)return ScoutSubmit::Invalid;
        const Key k{r.source,r.mouth,r.material};
        if(entries_.count(k))return ScoutSubmit::Duplicate;
        if(entries_.size()>=active_limit_+pending_limit_||
           entries_.size()-count(ScoutQueueState::Active)>=pending_limit_||
           order_==std::numeric_limits<std::uint64_t>::max())return ScoutSubmit::Limit;
        entries_.emplace(k,Entry{r,ScoutQueueState::Queued,++order_});return ScoutSubmit::Accepted;
    }
    std::optional<ScoutRequest> activate(){
        if(count(ScoutQueueState::Active)>=active_limit_)return {};
        auto best=entries_.end();
        for(auto it=entries_.begin();it!=entries_.end();++it)
            if(it->second.state==ScoutQueueState::Queued&&(best==entries_.end()||it->second.order<best->second.order))best=it;
        if(best==entries_.end())return {};
        best->second.state=ScoutQueueState::Active;return best->second.request;
    }
    bool suspend(const ScoutRequest& r){
        auto it=entries_.find({r.source,r.mouth,r.material});
        if(it==entries_.end()||!matches(it->second,r)||it->second.state!=ScoutQueueState::Active)return false;
        if(entries_.size()-count(ScoutQueueState::Active)>=pending_limit_){entries_.erase(it);return false;}
        it->second.state=ScoutQueueState::Suspended;return true;
    }
private:
    bool resume(const ScoutRequest& r,bool revalidated){
        auto it=entries_.find({r.source,r.mouth,r.material});
        if(!revalidated||it==entries_.end()||!matches(it->second,r)||
           it->second.state!=ScoutQueueState::Suspended||order_==std::numeric_limits<std::uint64_t>::max())return false;
        it->second.state=ScoutQueueState::Queued;it->second.order=++order_;return true;
    }
public:
    bool finish(const ScoutRequest& r){
        auto it=entries_.find({r.source,r.mouth,r.material});
        if(it==entries_.end()||!matches(it->second,r))return false;
        entries_.erase(it);return true;
    }
    void observe(std::uint64_t rev){if(rev!=revision_){entries_.clear();revision_=rev;}}
    // Remove obsolete queued work only. Active and suspended work must
    // be retired by their resource owner before replacement.
    std::size_t retire_queued(std::uint64_t source,std::uint64_t generation){
        std::size_t removed=0;
        for(auto it=entries_.begin();it!=entries_.end();){
            if(std::get<0>(it->first)==source&&it->second.request.generation!=generation&&it->second.state==ScoutQueueState::Queued){
                it=entries_.erase(it);++removed;
            }else ++it;
        }
        return removed;
    }
    std::size_t size()const{return entries_.size();}
    std::size_t active()const{return count(ScoutQueueState::Active);}
private:
    static bool matches(const Entry& e,const ScoutRequest& r){
        return e.request.revision==r.revision&&e.request.generation==r.generation;
    }
};
}
