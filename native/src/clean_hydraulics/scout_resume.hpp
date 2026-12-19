#pragma once
#include "scout_scheduler.hpp"
#include "scout_dependencies.hpp"
namespace sandbox::clean_hydraulics {
// Own the dependency set for this request. The same instance must be used
// for discovery. This adapter does not yet own the motion controller.
class ScoutResume {
    ScoutRequest request_;
    ScoutDependencies deps_;
    bool suspended_=false,retired_=false;
public:
    explicit ScoutResume(ScoutRequest r):request_(r),deps_(r.revision,r.params.max_roots){
        if(!r.valid())throw std::invalid_argument("scout resume request");
    }
    template<class Provider> auto recording(Provider& get){return deps_.recording(get);}
    bool seal(){return !retired_&&deps_.seal();}
    bool suspend(ScoutScheduler& queue){
        if(retired_||suspended_||!queue.suspend(request_))return false;
        deps_.invalidate(request_.revision);suspended_=true;return true;
    }
    template<class Provider> DependencyState resume(ScoutScheduler& queue,Provider&& get,
        std::uint64_t rev,std::uint64_t generation,std::size_t budget){
        if(retired_||!suspended_)return DependencyState::Changed;
        if(rev!=request_.revision||generation!=request_.generation){
            deps_.invalidate(rev);queue.finish(request_);retired_=true;return DependencyState::Stale;
        }
        const auto s=deps_.revalidate(get,rev,std::min<std::size_t>(budget,4096));
        if(s==DependencyState::Ready){
            if(!deps_.usable()||!queue.resume(request_,true)){retired_=true;return DependencyState::Changed;}
            suspended_=false;
        }else if(s==DependencyState::Changed||s==DependencyState::Stale||s==DependencyState::Limit){
            queue.finish(request_);retired_=true;
        }
        return s;
    }
};
}
