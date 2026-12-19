#pragma once
#include "scout_contact.hpp"
#include "scout_trilinear_impact.hpp"
#include "scout_slide_step.hpp"
#include "scout_support_world.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutControllerState { Running, PendingUnknown, Stale, ResourceLimit, ContactUnresolved };
class ScoutController {
    ScoutMotion motion_;
    double gravity_,step_,limit_,length_=0;
    std::uint64_t revision_,generation_;
    std::size_t max_steps_,steps_=0;
    std::optional<ScoutStep> pending_;
    std::optional<ScoutContactBracket> contact_;
    double contact_duration_=0;
    bool contact_ready_=false;
    std::optional<ScoutCrossing> impact_;
    ScoutControllerState state_=ScoutControllerState::Running;
public:
    ScoutController(ScoutMotion initial,double gravity,double step,double limit,
        std::size_t max_steps,std::uint64_t revision,std::uint64_t generation)
        :motion_(initial),gravity_(gravity),step_(step),limit_(limit),revision_(revision),
         generation_(generation),max_steps_(max_steps){
        if(!generation||!max_steps||max_steps>20000||!std::isfinite(limit)||limit<step||limit>400)
            throw std::invalid_argument("controller limits");
        (void)ScoutStep(initial,gravity,step,revision);
    }
    template<class Provider> ScoutControllerState advance(Provider&& get,std::uint64_t revision,
        std::uint64_t generation,std::size_t budget){
        if(revision!=revision_||generation!=generation_||state_==ScoutControllerState::Stale)
            return state_=ScoutControllerState::Stale;
        if(state_!=ScoutControllerState::Running)return state_;
        budget=std::min(budget,std::size_t(4096));
        while(budget){
            --budget;
            if(contact_ready_){
                const auto b=contact_->bracket();
                if(b&&(*b)[0]>0&&(*b)[1]<contact_duration_){
                    const auto end=scout_ballistic(motion_,gravity_,contact_duration_);
                    auto local=motion_;
                    std::array<std::int32_t,3> root{};
                    for(std::size_t i=0;i<3;++i){
                        root[i]=static_cast<std::int32_t>(std::floor(end.position[i]));
                        local.position[i]-=root[i];
                    }
                    const auto f=get(root);
                    if(classify(f,Box{},revision_).state==Geometry::Unknown)return state_=ScoutControllerState::PendingUnknown;
                    impact_=scout_trilinear_impact(f,local,gravity_,(*b)[0],contact_duration_,revision_);
                }
                return state_=ScoutControllerState::ContactUnresolved;
            }
            if(contact_){
                const auto c=contact_->advance(get,revision_,1);
                if(c==PathState::Pending)continue;
                if(c==PathState::Unknown)return state_=ScoutControllerState::PendingUnknown;
                if(c==PathState::Stale)return state_=ScoutControllerState::Stale;
                contact_ready_=true;continue;
            }
            if(!pending_){
                if(steps_>=max_steps_||step_>limit_-length_)
                    return state_=ScoutControllerState::ResourceLimit;
                try{pending_.emplace(motion_,gravity_,step_,revision_);}
                catch(const std::invalid_argument&){return state_=ScoutControllerState::ResourceLimit;}
                continue;
            }
            const auto s=pending_->advance(get,revision_,1);
            if(s==PathState::Pending)continue;
            if(s==PathState::Unknown)return state_=ScoutControllerState::PendingUnknown;
            if(s==PathState::Stale)return state_=ScoutControllerState::Stale;
            if(s!=PathState::Free){
                contact_duration_=pending_->duration();
                contact_.emplace(motion_,gravity_,contact_duration_,revision_);
                pending_.reset();continue;
            }
            const auto next=pending_->result();
            if(!next)return state_=ScoutControllerState::ContactUnresolved;
            motion_=*next;
            // Charge the conservative arc-length bound, not the chord.
            length_+=step_;++steps_;pending_.reset();
        }
        return state_;
    }
    std::optional<std::array<double,2>> contact_interval()const{
        if(state_!=ScoutControllerState::ContactUnresolved||!contact_)return std::nullopt;
        return contact_->bracket();
    }
    std::optional<ScoutCrossing> first_impact()const{
        if(state_!=ScoutControllerState::ContactUnresolved)return std::nullopt;
        return impact_;
    }
    // Diagnostic response only; never commit the zero crossing as free.
    std::optional<ScoutMotion> impact_response(double retention)const{
        const auto h=first_impact();
        if(!h||h->surface.normal[1]<=0.001)return std::nullopt;
        try{
            auto m=scout_ballistic(motion_,gravity_,(h->free_time+h->solid_time)*0.5);
            m.velocity=scout_impact(m.velocity,h->surface.normal,retention);
            return m;
        }catch(const std::invalid_argument&){return std::nullopt;}
    }
    const ScoutMotion& motion()const{return motion_;}
    std::size_t steps()const{return steps_;}
    double charged_length()const{return length_;}
};
}
