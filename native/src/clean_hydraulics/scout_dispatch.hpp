#pragma once
#include "scout_scheduler.hpp"
#include "scout_budget.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutWork { Continue, Suspend, Complete };
class ScoutDispatch {
    ScoutScheduler& queue_;
    ScoutBudget& budget_;
    std::optional<ScoutRequest> current_;
public:
    ScoutDispatch(ScoutScheduler& q,ScoutBudget& b):queue_(q),budget_(b){}
    ScoutDispatch(const ScoutDispatch&)=delete;
    ScoutDispatch& operator=(const ScoutDispatch&)=delete;
    // Single worker; callback performs exactly one bounded operation.
    // Revision events must enter through observe before dispatch.
    void observe(std::uint64_t rev){
        queue_.observe(rev);
        if(current_&&current_->revision!=rev)current_.reset();
    }
    template<class Work,class Now> std::size_t advance(Work&& work,Now&& now,std::size_t limit){
        std::size_t done=0;
        while(done<std::min<std::size_t>(limit,4096)){
            if(!current_)current_=queue_.activate();
            if(!current_||!budget_.consume(1,now()))break;
            const auto result=work(*current_);++done;
            if(result==ScoutWork::Suspend){queue_.suspend(*current_);current_.reset();}
            else if(result==ScoutWork::Complete){queue_.finish(*current_);current_.reset();}
        }
        return done;
    }
};
}
