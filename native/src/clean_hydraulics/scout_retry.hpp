#pragma once
#include "scout_scheduler.hpp"
#include "scout_budget.hpp"
#include <map>
namespace sandbox::clean_hydraulics {
class ScoutRetry {
    using Key=std::tuple<std::uint64_t,std::uint64_t,std::uint64_t>;
    struct Entry { ScoutRequest request; std::uint64_t epoch; std::uint64_t reservation; };
    std::map<Key,Entry> waiting_;
    std::uint64_t revision_;
    ScoutBudget* budget_=nullptr;
    std::uint64_t next_reservation_=0;
    void erase(std::map<Key,Entry>::iterator it){if(budget_)budget_->release(it->second.reservation);waiting_.erase(it);}
    void clear(){while(!waiting_.empty())erase(waiting_.begin());}
public:
    explicit ScoutRetry(std::uint64_t rev):revision_(rev){}
    ScoutRetry(std::uint64_t rev,ScoutBudget& budget):revision_(rev),budget_(&budget){}
    ~ScoutRetry(){clear();}
    ScoutRetry(const ScoutRetry&)=delete;
    ScoutRetry& operator=(const ScoutRetry&)=delete;
    bool park(const ScoutRequest& r,std::uint64_t epoch,std::uint64_t reservation=0){
        if(!r.valid()||r.revision!=revision_||!epoch||waiting_.size()>=256)return false;
        const Key key{r.source,r.mouth,r.material};
        if(waiting_.count(key))return false;
        if(budget_&&!budget_->reserve(reservation,512,false))return false;
        try{waiting_.emplace(key,Entry{r,epoch,reservation});}
        catch(...){if(budget_)budget_->release(reservation);throw;}
        return true;
    }
    bool park_auto(const ScoutRequest& r,std::uint64_t epoch,std::uint64_t base){
        // Caller allocates an exclusive 256-ID namespace for this registry.
        if(!base||base>std::numeric_limits<std::uint64_t>::max()-255)return false;
        for(std::size_t i=0;i<256;++i){
            const auto id=base+(next_reservation_++%256);
            if(park(r,epoch,id))return true;
            if(waiting_.count({r.source,r.mouth,r.material}))return false;
        }
        return false;
    }
    // Explicit event only. Queue saturation retains the request for a later
    // capacity event. A changed generation requires a new source request.
    bool wake(ScoutScheduler& queue,std::uint64_t source,std::uint64_t mouth,
        std::uint64_t rev,std::uint64_t generation,std::uint64_t epoch,std::uint64_t material=0){
        if(rev!=revision_||!epoch)return false;
        auto it=waiting_.find({source,mouth,material});
        if(it==waiting_.end())return false;
        if(it->second.request.generation!=generation){erase(it);return false;}
        if(epoch<=it->second.epoch)return false;
        const auto status=queue.submit(it->second.request);
        if(status==ScoutSubmit::Accepted){erase(it);return true;}
        if(status!=ScoutSubmit::Limit)erase(it);
        return false;
    }
    bool wake_revalidated(ScoutScheduler& queue,const ScoutRequest& fresh,std::uint64_t epoch){
        if(!fresh.valid()||fresh.revision!=revision_||!epoch)return false;
        auto it=waiting_.find({fresh.source,fresh.mouth,fresh.material});
        if(it==waiting_.end())return false;
        if(it->second.request.generation!=fresh.generation){erase(it);return false;}
        if(epoch<=it->second.epoch)return false;
        const auto status=queue.submit(fresh);
        if(status!=ScoutSubmit::Limit)erase(it);
        return status==ScoutSubmit::Accepted;
    }
    // Transfer ownership of the existing reservation only on successful enqueue.
    // The receiver must release it when its queue entry retires.
    template<class Adopt>
    bool wake_transfer(ScoutScheduler& queue,const ScoutRequest& fresh,std::uint64_t epoch,Adopt&& adopt){
        if(!budget_||!fresh.valid()||fresh.revision!=revision_||!epoch)return false;
        auto it=waiting_.find({fresh.source,fresh.mouth,fresh.material});
        if(it==waiting_.end())return false;
        if(it->second.request.generation!=fresh.generation){erase(it);return false;}
        if(epoch<=it->second.epoch)return false;
        const auto status=queue.submit(fresh);
        if(status==ScoutSubmit::Accepted){
            try{if(!adopt(it->second.reservation)){queue.finish(fresh);return false;}}
            catch(...){queue.finish(fresh);throw;}
            waiting_.erase(it);return true;
        }
        if(status!=ScoutSubmit::Limit)erase(it);
        return false;
    }
    void observe(std::uint64_t rev){if(rev!=revision_){clear();revision_=rev;}}
    std::vector<ScoutRequest> intents()const{
        std::vector<ScoutRequest> result;
        result.reserve(waiting_.size());
        for(const auto& entry:waiting_)result.push_back(entry.second.request);
        return result;
    }
    std::size_t size()const{return waiting_.size();}
};
}
