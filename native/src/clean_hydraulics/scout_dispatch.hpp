#pragma once
#include "scout_scheduler.hpp"
#include "scout_budget.hpp"
#include "scout_retry.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutWork { Continue, Suspend, Complete, Retry };
class ScoutDispatch {
    ScoutScheduler& queue_;
    ScoutBudget& budget_;
    std::optional<ScoutRequest> current_;
    std::uint64_t reservation_;
    std::size_t bytes_;
    bool reserved_=false;
    ScoutRetry* retry_=nullptr;
    std::uint64_t retry_epoch_=0,retry_reservation_=0;
    std::size_t retry_rejected_=0;
    void release(){if(reserved_){budget_.release(reservation_);reserved_=false;}}
public:
    ScoutDispatch(ScoutScheduler& q,ScoutBudget& b,std::uint64_t reservation=1,std::size_t bytes=4096):queue_(q),budget_(b),reservation_(reservation),bytes_(bytes){if(!reservation||!bytes)throw std::invalid_argument("dispatch reservation");}
    ~ScoutDispatch(){if(current_)queue_.finish(*current_);release();}
    ScoutDispatch(const ScoutDispatch&)=delete;
    ScoutDispatch& operator=(const ScoutDispatch&)=delete;
    void configure_retry(ScoutRetry& retry,std::uint64_t epoch,std::uint64_t reservation){
        if(!epoch||!reservation||reservation==reservation_)throw std::invalid_argument("retry context");
        retry_=&retry;retry_epoch_=epoch;retry_reservation_=reservation;
    }
    std::size_t retry_rejected()const{return retry_rejected_;}
    // Single worker; callback performs exactly one bounded operation.
    // Revision events must enter through observe before dispatch.
    void observe(std::uint64_t rev){
        queue_.observe(rev);
        if(retry_)retry_->observe(rev);
        if(current_&&current_->revision!=rev){current_.reset();release();}
    }
    template<class Work,class Now> std::size_t advance(Work&& work,Now&& now,std::size_t limit){
        std::size_t done=0;
        while(done<std::min<std::size_t>(limit,4096)){
            if(!current_){
                if(!budget_.reserve(reservation_,bytes_,true))break;
                reserved_=true;current_=queue_.activate();
                if(!current_){release();break;}
            }
            if(!current_||!budget_.consume(1,now()))break;
            const auto result=work(*current_);++done;
            if(result==ScoutWork::Suspend){queue_.suspend(*current_);current_.reset();release();}
            else if(result==ScoutWork::Retry){
                if(!retry_||!retry_->park_auto(*current_,retry_epoch_,retry_reservation_))++retry_rejected_;
                queue_.finish(*current_);current_.reset();release();
            }
            else if(result==ScoutWork::Complete){queue_.finish(*current_);current_.reset();release();}
        }
        return done;
    }
};
}
