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
    bool finished_=false;
    bool recovery_=false;
    bool approximate_=false;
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
    explicit ScoutJob(ScoutRequest r,bool recovery=false):request_(r),
        controller_(initial(r),r.params.gravity,r.params.step_m,r.params.max_length_m,
            r.params.max_steps,r.revision,r.generation),deps_(r.revision,r.params.max_roots),recovery_(recovery){}
    template<class Provider> ScoutWork advance(Provider& get,std::uint64_t rev,std::uint64_t gen){
        if(rev!=request_.revision||gen!=request_.generation){
            deps_.invalidate(rev);state_=ScoutControllerState::Stale;return ScoutWork::Complete;
        }
        if(finished_)return ScoutWork::Complete;
        auto read=deps_.recording(get);
        if(state_==ScoutControllerState::Running){
            state_=controller_.advance(read,rev,gen,1);
            if(state_==ScoutControllerState::Running)return ScoutWork::Continue;
            if(recovery_&&(state_==ScoutControllerState::ContactUnresolved||state_==ScoutControllerState::SlideObserved))return ScoutWork::Continue;
        }else if(recovery_&&state_==ScoutControllerState::ContactUnresolved&&!approximate_){
            if(controller_.begin_slide(read,request_.params.impact_retention,request_.params.friction,0.1,0.25,rev,gen)){
                approximate_=true;state_=ScoutControllerState::Running;return ScoutWork::Continue;
            }
        }else if(recovery_&&state_==ScoutControllerState::SlideObserved){
            if(controller_.confirm_slide(read,rev,gen)){
                state_=ScoutControllerState::Supported;return ScoutWork::Continue;
            }
        }else if(recovery_&&state_==ScoutControllerState::Supported){
            state_=controller_.evaluate_support(read,0.01,0.01,rev,gen);
            // Do not extend approximate contact recovery into a certified path.
        }else return ScoutWork::Complete;
        state_=controller_.state();
        finished_=true;
        if(state_!=ScoutControllerState::PendingUnknown&&state_!=ScoutControllerState::Stale)
            sealed_=deps_.seal();
        return ScoutWork::Complete;
    }
    ScoutControllerState state()const{return state_;}
    std::size_t steps()const{return controller_.steps();}
    std::size_t roots()const{return deps_.size();}
    bool sealed()const{return sealed_&&state_!=ScoutControllerState::Stale;}
    const auto& committed_arc()const{return controller_.committed_arc();}
    bool approximate()const{return approximate_;}
    const ScoutMotion& motion()const{return controller_.motion();}
};
}
