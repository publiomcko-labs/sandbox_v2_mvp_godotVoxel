#pragma once
#include "scout_controller.hpp"
#include "scout_dependencies.hpp"
#include "scout_dispatch.hpp"
#include "scout_destination.hpp"
#include "scout_destination_slide.hpp"
namespace sandbox::clean_hydraulics {
// Observational ballistic job. Contact recovery and destination arbitration
// are separate integration gates; no transport authority is issued here.
class ScoutJob {
    ScoutRequest request_;
    ScoutController controller_;
    ScoutDependencies deps_;
    ScoutControllerState state_=ScoutControllerState::Running;
    std::size_t arbitration_ops_=0,revalidation_ops_=0;
    bool sealed_=false;
    bool finished_=false;
    bool recovery_=false;
    bool continuity_=false;
    unsigned edge_attempt_=0;
    bool approximate_=false;
    std::optional<ScoutArbitration> arbitration_;
    ScoutEncounterResult destination_{};
    bool destination_terminal_=false;
    std::uint64_t destination_epoch_=0;
    std::uint64_t destination_material_=0;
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
    explicit ScoutJob(ScoutRequest r,bool recovery=false,bool continuity=false):request_(r),
        controller_(initial(r),r.params.gravity,r.params.step_m,r.params.max_length_m,
            r.params.max_steps,r.revision,r.generation),deps_(r.revision,r.params.max_roots),recovery_(recovery),continuity_(continuity&&!recovery){if(continuity_)controller_.enable_continuity_contact();}
    template<class Provider> ScoutWork advance(Provider& get,std::uint64_t rev,std::uint64_t gen){
        if(state_==ScoutControllerState::Stale||rev!=request_.revision||gen!=request_.generation){
            deps_.invalidate(rev);state_=ScoutControllerState::Stale;finished_=true;sealed_=false;
            destination_={};destination_terminal_=true;return ScoutWork::Complete;
        }
        if(finished_)return ScoutWork::Complete;
        auto read=deps_.recording(get);
        if(state_==ScoutControllerState::Running){
            state_=controller_.advance(read,rev,gen,1);
            if(state_==ScoutControllerState::Running)return ScoutWork::Continue;
            if((recovery_||continuity_)&&(state_==ScoutControllerState::ContactUnresolved||state_==ScoutControllerState::SlideObserved))return ScoutWork::Continue;
        }else if(continuity_&&state_==ScoutControllerState::ContactUnresolved){
            if(controller_.commit_contact_approach(read,request_.params.impact_retention,request_.params.friction,0.25,rev,gen)){
                edge_attempt_=0;state_=ScoutControllerState::Supported;return ScoutWork::Continue;
            }
        }else if(continuity_&&state_==ScoutControllerState::Supported){
            if(edge_attempt_<4){
                const unsigned attempt=edge_attempt_++;
                if(controller_.commit_edge_departure(read,0.1,rev,gen,attempt<2?0:2,attempt%2?1:-1)){
                    edge_attempt_=0;state_=ScoutControllerState::Running;return ScoutWork::Continue;
                }
                if(controller_.state()==ScoutControllerState::Supported)return ScoutWork::Continue;
            }else if(controller_.continue_slide(read,0.1,rev,gen)){
                edge_attempt_=0;state_=ScoutControllerState::Running;return ScoutWork::Continue;
            }
        }else if(continuity_&&state_==ScoutControllerState::SlideObserved){
            if(controller_.confirm_slide(read,rev,gen)){
                edge_attempt_=0;state_=ScoutControllerState::Supported;return ScoutWork::Continue;
            }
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
    // One cooperative operation: either advance geometry or arbitrate a
    // previously committed arc. Destination snapshots must remain stable.
    template<class Provider,class Level> ScoutWork advance_destination(Provider& get,
        DomainPublication& dom,Level&& level,std::uint64_t material,
        const std::vector<ScoutSinkDeclaration>& sinks,std::uint64_t rev,std::uint64_t gen,
        std::uint64_t epoch=0){
        if(!epoch||!material||(request_.material&&request_.material!=material)||(destination_epoch_&&(destination_epoch_!=epoch||destination_material_!=material))){
            destination_={};destination_terminal_=true;finished_=true;sealed_=false;
            deps_.invalidate(rev);state_=ScoutControllerState::Stale;return ScoutWork::Complete;
        }
        destination_epoch_=epoch;destination_material_=material;
        if(rev!=request_.revision||gen!=request_.generation){
            destination_={};destination_terminal_=true;
            return advance(get,rev,gen);
        }
        if(destination_terminal_)return ScoutWork::Complete;
        if(arbitration_){
            ++arbitration_ops_;
            const auto& arc=controller_.committed_arc();
            const auto& slide=controller_.committed_slide();
            if(!arc&&!slide){destination_terminal_=true;finished_=true;sealed_=false;return ScoutWork::Complete;}
            const auto status=arbitration_->advance([&](double lo,double hi){
                if(slide)return scout_destination_slide_interval(dom,slide->start,slide->normal,request_.params.gravity,slide->friction,lo,hi,request_.source,material,rev,gen,sinks,level);
                return scout_destination_interval(dom,arc->start,request_.params.gravity,
                    lo,hi,request_.source,material,rev,gen,sinks,level);
            },rev,gen,1);
            if(status==ScoutArbitrationState::Pending)return ScoutWork::Continue;
            if(status==ScoutArbitrationState::Waiting){
                // Discovery is not sealed: retire this attempt and restart on
                // availability event rather than resume an unauthenticated prefix.
                deps_.invalidate(rev);destination_terminal_=true;finished_=true;
                state_=ScoutControllerState::PendingUnknown;return ScoutWork::Retry;
            }
            if(status==ScoutArbitrationState::Clear){arbitration_.reset();return ScoutWork::Continue;}
            destination_terminal_=true;finished_=true;
            if(status==ScoutArbitrationState::Candidate&&!approximate_){
                sealed_=deps_.seal();
                if(sealed_)destination_=arbitration_->result();
            }
            return ScoutWork::Complete;
        }
        const auto before=controller_.motion();
        const auto work=advance(get,rev,gen);
        if(work==ScoutWork::Continue&&!approximate_){
            // Receipts can remain visible during unsuccessful edge probes.
            // Only a newly committed motion is eligible for arbitration.
            if(controller_.motion().position!=before.position||controller_.motion().velocity!=before.velocity){
                if(controller_.committed_arc())arbitration_.emplace(controller_.committed_arc()->duration,rev,gen);
                else if(controller_.committed_slide())arbitration_.emplace(controller_.committed_slide()->duration,rev,gen);
                else {finished_=true;sealed_=false;destination_terminal_=true;return ScoutWork::Complete;}
            }
        }
        if(work==ScoutWork::Complete&&state_==ScoutControllerState::PendingUnknown)return ScoutWork::Retry;
        return work;
    }
    // A waiting discovery must be replaced by a fresh job on availability.
    template<class Provider> DependencyState revalidate_destination(Provider& get,std::uint64_t rev,std::size_t budget){
        // A sealed terminal path without a destination is also an observation.
        // Revalidate its geometry exactly as for a positive candidate.
        if(!finished_||!sealed_)return DependencyState::Changed;
        ++revalidation_ops_;
        const auto status=deps_.revalidate(get,rev,budget);
        if(status==DependencyState::Changed||status==DependencyState::Stale||status==DependencyState::Limit)destination_={};
        return status;
    }
    ScoutEncounterResult destination(std::uint64_t epoch=0)const{return epoch&&epoch==destination_epoch_&&deps_.usable()?destination_:ScoutEncounterResult{};}
    const ScoutRequest& request()const{return request_;}
    std::size_t geometry_ops()const{return controller_.geometry_ops();}
    std::size_t contact_ops()const{return controller_.contact_ops();}
    std::size_t arbitration_ops()const{return arbitration_ops_;}
    std::size_t revalidation_ops()const{return revalidation_ops_;}
    ScoutControllerState state()const{return state_;}
    std::size_t steps()const{return controller_.steps();}
    std::size_t roots()const{return deps_.size();}
    bool sealed()const{return sealed_&&state_!=ScoutControllerState::Stale;}
    const auto& committed_arc()const{return controller_.committed_arc();}
    const auto& committed_slide()const{return controller_.committed_slide();}
    bool approximate()const{return approximate_;}
    const ScoutMotion& motion()const{return controller_.motion();}
};
}
