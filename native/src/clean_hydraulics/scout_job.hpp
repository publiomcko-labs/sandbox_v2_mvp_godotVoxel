#pragma once
#include "scout_controller.hpp"
#include "scout_dependencies.hpp"
#include "scout_dispatch.hpp"
namespace sandbox::clean_hydraulics {
// Observational ballistic job. Contact recovery and destination arbitration
// are separate integration gates; no transport authority is issued here.
class ScoutJob {
    ScoutRequest request_;
    ScoutController controller_;
    ScoutDependencies deps_;
    ScoutControllerState state_=ScoutControllerState::Running;
    bool sealed_=false;
    static ScoutMotion initial(const ScoutRequest& r){
        if(!r.valid())throw std::invalid_argument("scout job request");
        ScoutMotion m;
        for(std::size_t i=0;i<3;++i){
            m.position[i]=static_cast<double>(r.start[i])/16.0;
            m.velocity[i]=r.outward[i]*r.speed;
        }
        return m;
    }
public:
    explicit ScoutJob(ScoutRequest r):request_(r),
        controller_(initial(r),r.params.gravity,r.params.step_m,r.params.max_length_m,
            r.params.max_steps,r.revision,r.generation),deps_(r.revision,r.params.max_roots){}
    template<class Provider> ScoutWork advance(Provider& get,std::uint64_t rev,std::uint64_t gen){
        if(rev!=request_.revision||gen!=request_.generation){
            deps_.invalidate(rev);state_=ScoutControllerState::Stale;return ScoutWork::Complete;
        }
        if(state_!=ScoutControllerState::Running)return ScoutWork::Complete;
        auto read=deps_.recording(get);
        state_=controller_.advance(read,rev,gen,1);
        if(state_==ScoutControllerState::Running)return ScoutWork::Continue;
        if(state_!=ScoutControllerState::PendingUnknown&&state_!=ScoutControllerState::Stale)
            sealed_=deps_.seal();
        return ScoutWork::Complete;
    }
    ScoutControllerState state()const{return state_;}
    std::size_t steps()const{return controller_.steps();}
    std::size_t roots()const{return deps_.size();}
    bool sealed()const{return sealed_;}
    const ScoutMotion& motion()const{return controller_.motion();}
};
}
