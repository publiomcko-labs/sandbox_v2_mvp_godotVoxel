#pragma once
#include "scout_snapshot.hpp"
#include "scout_retry.hpp"
namespace sandbox::clean_hydraulics {
// Called only by the availability event consumer, after DOM revalidation.
// A retired source generation cannot be resurrected by a retry.
inline bool scout_availability_wake(ScoutSnapshot& snapshot,DomainPublication& dom,
    ScoutRetry& retry,ScoutScheduler& queue,std::uint64_t source,std::uint64_t mouth,
    std::uint64_t material,std::uint64_t revision){
    if(!source||!mouth||!material)return false;
    if(!snapshot.notify(ScoutEvent::Availability,revision))return false;
    const auto epoch=snapshot.sync(revision);
    const auto token=dom.token(source);
    if(!epoch)return false;
    return retry.wake(queue,source,mouth,revision,token?token->generation:0,epoch,material);
}
}
