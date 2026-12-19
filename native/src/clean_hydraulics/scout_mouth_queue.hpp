#pragma once
#include "scout_mouth_source.hpp"
#include "scout_scheduler.hpp"
namespace sandbox::clean_hydraulics {
template<class Provider>
ScoutSubmit scout_submit_mouth(ScoutScheduler& queue,ScoutMouthSource& source,const Ledger& ledger,
    std::size_t index,std::uint64_t material,std::uint64_t revision,double speed,ScoutParameters params,Provider&& get){
    const auto request=source.request(ledger,index,material,revision,speed,params,get);
    if(!request)return ScoutSubmit::Invalid;
    queue.retire_queued(request->source,request->generation);
    return queue.submit(*request);
}
}
