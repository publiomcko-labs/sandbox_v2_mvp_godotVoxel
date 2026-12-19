#pragma once
#include "scout_scheduler.hpp"
#include <map>
namespace sandbox::clean_hydraulics {
class ScoutRetry {
    using Key=std::pair<std::uint64_t,std::uint64_t>;
    struct Entry { ScoutRequest request; std::uint64_t epoch; };
    std::map<Key,Entry> waiting_;
    std::uint64_t revision_;
public:
    explicit ScoutRetry(std::uint64_t rev):revision_(rev){}
    bool park(const ScoutRequest& r,std::uint64_t epoch){
        if(!r.valid()||r.revision!=revision_||!epoch||waiting_.size()>=256)return false;
        return waiting_.emplace(Key{r.source,r.mouth},Entry{r,epoch}).second;
    }
    // Explicit event only. Queue saturation retains the request for a later
    // capacity event. A changed generation requires a new source request.
    bool wake(ScoutScheduler& queue,std::uint64_t source,std::uint64_t mouth,
        std::uint64_t rev,std::uint64_t generation,std::uint64_t epoch){
        if(rev!=revision_||!epoch)return false;
        auto it=waiting_.find({source,mouth});
        if(it==waiting_.end())return false;
        if(it->second.request.generation!=generation){waiting_.erase(it);return false;}
        if(epoch<=it->second.epoch)return false;
        const auto status=queue.submit(it->second.request);
        if(status==ScoutSubmit::Accepted){waiting_.erase(it);return true;}
        if(status!=ScoutSubmit::Limit)waiting_.erase(it);
        return false;
    }
    void observe(std::uint64_t rev){if(rev!=revision_){waiting_.clear();revision_=rev;}}
    std::size_t size()const{return waiting_.size();}
};
}
