#pragma once
#include "scout_contact.hpp"
#include "scout_contact_approach.hpp"
#include "scout_trilinear_impact.hpp"
#include "scout_slide_step.hpp"
#include "scout_support_world.hpp"
#include "scout_planar_support.hpp"
#include "scout_transition.hpp"
#include "scout_edge_departure.hpp"
#include "scout_inclined_departure.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutControllerState { Running, PendingUnknown, Stale, ResourceLimit, ContactUnresolved, SlideObserved, Supported, RestCandidate };
class ScoutController {
    ScoutMotion motion_;
    struct Arc { ScoutMotion start; double duration; };
    std::optional<Arc> committed_arc_;
    struct SupportedArc { ScoutMotion start; std::array<double,3> normal; double friction,duration; };
    std::optional<SupportedArc> committed_slide_;
    bool certified_support_=false,edge_launch_=false;
    double gravity_,step_,limit_,length_=0;
    std::uint64_t revision_,generation_;
    std::size_t max_steps_,steps_=0;
    std::size_t geometry_ops_=0,contact_ops_=0;
    std::optional<ScoutStep> pending_;
    std::optional<ScoutContactBracket> contact_;
    std::optional<ScoutSlideStep> slide_;
    double slide_charge_=0;
    ScoutMotion slide_start_{};
    std::array<double,3> slide_normal_{};
    double slide_friction_=0,slide_dt_=0,slide_reach_=0;
    double contact_duration_=0;
    bool affine_recontact_=false;
    bool continuity_contact_=false,affine_checked_=false;
    unsigned affine_faces_=0;
    std::array<std::int32_t,3> affine_recontact_root_{};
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
    void enable_continuity_contact(){continuity_contact_=true;}
    template<class Provider> ScoutControllerState advance(Provider&& get,std::uint64_t revision,
        std::uint64_t generation,std::size_t budget){
        committed_arc_.reset();committed_slide_.reset();
        if(revision!=revision_||generation!=generation_||state_==ScoutControllerState::Stale)
            return state_=ScoutControllerState::Stale;
        if(state_!=ScoutControllerState::Running)return state_;
        budget=std::min(budget,std::size_t(4096));
        while(budget){
            --budget;++geometry_ops_;
            if(contact_||contact_ready_)++contact_ops_;
            if(slide_){
                // For the restricted affine path the swept probe certificate
                // proves positive clearance directly, without quantizing the
                // clearance shell into the generic 1/16m collision envelope.
                if(certified_support_){
                    if(!scout_planar_support_multi(get,slide_start_,slide_normal_,gravity_,slide_friction_,slide_dt_,slide_reach_,revision_))
                        return state_=ScoutControllerState::ContactUnresolved;
                    return state_=ScoutControllerState::SlideObserved;
                }
                const auto p=slide_->advance(get,revision_,1);
                if(p==PathState::Pending)continue;
                if(p==PathState::Unknown)return state_=ScoutControllerState::PendingUnknown;
                if(p==PathState::Stale)return state_=ScoutControllerState::Stale;
                if(p!=PathState::Free)return state_=ScoutControllerState::ContactUnresolved;
                return state_=ScoutControllerState::SlideObserved;
            }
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
            if(edge_launch_){
                if(steps_>=max_steps_||step_>limit_-length_)return state_=ScoutControllerState::ResourceLimit;
                // Short ballistic prefix from the convex seam. Exact affine
                // field on the destination root; concave field along gravity
                // implies its minimum is at an endpoint.
                const double dt=std::min(0.01,step_/(scout_norm(motion_.velocity)+gravity_));
                const double charge=scout_norm(motion_.velocity)*dt+0.5*gravity_*dt*dt;
                const auto next=scout_ballistic(motion_,gravity_,dt);
                std::array<std::int32_t,3> root{};
                for(std::size_t i=0;i<3;++i){
                    double k=std::floor(motion_.position[i]);
                    if(i!=1&&motion_.position[i]==k&&motion_.velocity[i]<0)--k;
                    if(k<double(std::numeric_limits<std::int32_t>::min())||k>double(std::numeric_limits<std::int32_t>::max())||
                       next.position[i]<k||next.position[i]>k+1){edge_launch_=false;return state_;}
                    if(i==1&&motion_.velocity[1]>0&&motion_.velocity[1]<gravity_*dt&&
                       motion_.position[1]+motion_.velocity[1]*motion_.velocity[1]/(2*gravity_)>=k+1){edge_launch_=false;return state_;}
                    root[i]=static_cast<std::int32_t>(k);
                }
                const auto f=get(root);
                if(classify(f,Box{},revision_).state==Geometry::Unknown)return state_=ScoutControllerState::PendingUnknown;
                const double c=f.corners[0];
                const std::array<double,3> g{double(f.corners[2])-c,double(f.corners[1])-c,double(f.corners[4])-c};
                if(g[1]<=0.001)return state_=ScoutControllerState::ContactUnresolved;
                for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
                    if(double(f.corners[z*4+x*2+y])!=c+x*g[0]+y*g[1]+z*g[2])
                        return state_=ScoutControllerState::ContactUnresolved;
                auto value=[&](const ScoutMotion& m){
                    double a=c;for(std::size_t i=0;i<3;++i)a+=g[i]*(m.position[i]-root[i]);return a;
                };
                if(value(motion_)>0.002&&value(next)<=0.0025){
                    // The exact affine proof can retain a local recontact
                    // witness before the generic quantized envelope loses
                    // its free prefix. No motion is committed here.
                    auto local=motion_;
                    for(std::size_t i=0;i<3;++i)local.position[i]-=root[i];
                    for(int n=1;n<=4;++n){
                        const double horizon=dt*n;
                        if(scout_contact_approach(f,local,gravity_,1,0,horizon,revision_)){
                            const double bound=scout_norm(motion_.velocity)*horizon+0.5*gravity_*horizon*horizon;
                            if(bound>step_||bound>limit_-length_)continue;
                            contact_duration_=horizon;affine_recontact_root_=root;affine_faces_=0;
                            affine_recontact_=true;edge_launch_=false;
                            return state_=ScoutControllerState::ContactUnresolved;
                        }
                    }
                }
                if(value(motion_)<=0.001001||value(next)<=0.001001){
                    // Hand back to the ordinary collision/contact pipeline
                    // without committing the rejected candidate.
                    edge_launch_=false;return state_;
                }
                if(charge>limit_-length_)return state_=ScoutControllerState::ResourceLimit;
                committed_arc_=Arc{motion_,dt};motion_=next;length_+=charge;++steps_;
                // Continue only while the exact local affine proof applies.
                return state_;
            }
            if(!pending_){
                if(steps_>=max_steps_||step_>limit_-length_)
                    return state_=ScoutControllerState::ResourceLimit;
                try{pending_.emplace(motion_,gravity_,step_,revision_);}
                catch(const std::invalid_argument&){return state_=ScoutControllerState::ResourceLimit;}
                continue;
            }
            // Fast exact affine witness, including stationary root faces.
            // Only enabled for the certified continuity job.
            if(continuity_contact_&&!affine_checked_){
                affine_checked_=true;
                const double dt=pending_->duration();
                const auto end=scout_ballistic(motion_,gravity_,dt);
                auto local=motion_;
                std::array<std::int32_t,3> root{};
                bool inside=true;
                unsigned faces=0;
                for(std::size_t i=0;i<3;++i){
                    const double k=std::floor(motion_.position[i]);
                    if(k<=double(std::numeric_limits<std::int32_t>::min())||k>=double(std::numeric_limits<std::int32_t>::max())){inside=false;break;}
                    root[i]=static_cast<std::int32_t>(k);local.position[i]-=k;
                    if(end.position[i]<k||end.position[i]>k+1)inside=false;
                    if(i==1&&motion_.velocity[1]>0&&motion_.velocity[1]<gravity_*dt&&motion_.position[1]+motion_.velocity[1]*motion_.velocity[1]/(2*gravity_)>k+1)inside=false;
                    if(local.position[i]==0&&motion_.velocity[i]==0&&i!=1)faces|=1u<<i;
                }
                if(inside){
                    const auto f=get(root);
                    if(classify(f,Box{},revision_).state==Geometry::Unknown)return state_=ScoutControllerState::PendingUnknown;
                    bool agree=true;
                    for(unsigned mask=1;mask<8;++mask){
                        if(mask&~faces)continue;
                        auto neighbor=root;
                        for(unsigned i=0;i<3;++i)if(mask&(1u<<i))--neighbor[i];
                        const auto other=get(neighbor);++geometry_ops_;
                        if(classify(other,Box{},revision_).state==Geometry::Unknown)return state_=ScoutControllerState::PendingUnknown;
                        const double dx=double(f.corners[2])-f.corners[0],dy=double(f.corners[1])-f.corners[0],dz=double(f.corners[4])-f.corners[0];
                        for(int z=0;z<2;++z)for(int x=0;x<2;++x)for(int y=0;y<2;++y)
                            if(double(other.corners[z*4+x*2+y])!=double(f.corners[0])+(x-((mask&1)?1:0))*dx+(y-((mask&2)?1:0))*dy+(z-((mask&4)?1:0))*dz)agree=false;
                    }
                    if(agree&&scout_contact_approach(f,local,gravity_,1,0,dt,revision_,faces)){
                        contact_duration_=dt;affine_recontact_root_=root;affine_faces_=faces;
                        affine_recontact_=true;pending_.reset();affine_checked_=false;++contact_ops_;
                        return state_=ScoutControllerState::ContactUnresolved;
                    }
                }
            }
            const auto s=pending_->advance(get,revision_,1);
            if(s==PathState::Pending)continue;
            if(s==PathState::Unknown)return state_=ScoutControllerState::PendingUnknown;
            if(s==PathState::Stale)return state_=ScoutControllerState::Stale;
            if(s!=PathState::Free){
                affine_checked_=false;
                contact_duration_=pending_->duration();
                contact_.emplace(motion_,gravity_,contact_duration_,revision_);
                pending_.reset();continue;
            }
            const auto next=pending_->result();
            if(!next)return state_=ScoutControllerState::ContactUnresolved;
            committed_arc_=Arc{motion_,pending_->duration()};
            motion_=*next;
            // Charge the conservative arc-length bound, not the chord.
            length_+=step_;++steps_;pending_.reset();affine_checked_=false;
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
    // Explicit restricted shell transition. The earlier half of the free
    // bracket is already covered by the prefix proof. The affine monotone
    // certificate extends it without a spatial jump. Publish the ballistic
    // arc separately, before any supported motion or receiver arbitration.
    template<class Provider> bool commit_contact_approach(Provider&& get,double retention,double friction,double reach,
        std::uint64_t revision,std::uint64_t generation){
        committed_arc_.reset();committed_slide_.reset();
        if(revision!=revision_||generation!=generation_){state_=ScoutControllerState::Stale;return false;}
        const auto b=contact_interval();
        if((!affine_recontact_&&(!b||(*b)[0]<=0))||slide_||!std::isfinite(friction)||friction<0||friction>100||
           !std::isfinite(reach)||reach<=0||reach>0.25)return false;
        if(steps_>=max_steps_||step_>limit_-length_){state_=ScoutControllerState::ResourceLimit;return false;}
        try{
            const auto end=scout_ballistic(motion_,gravity_,contact_duration_);
            auto local=motion_;
            std::array<std::int32_t,3> root{};
            for(std::size_t i=0;i<3;++i){
                const double k=std::floor(end.position[i]);
                if(k<double(std::numeric_limits<std::int32_t>::min())||k>double(std::numeric_limits<std::int32_t>::max()))return false;
                root[i]=static_cast<std::int32_t>(k);local.position[i]-=k;
            }
            if(affine_recontact_&&root!=affine_recontact_root_)return false;
            ++geometry_ops_;++contact_ops_;
            const auto f=get(root);
            if(classify(f,Box{},revision_).state==Geometry::Unknown){state_=ScoutControllerState::PendingUnknown;return false;}
            const auto approach=scout_contact_approach(f,local,gravity_,retention,affine_recontact_?0:(*b)[0]*0.5,contact_duration_,revision_,affine_recontact_?affine_faces_:0);
            if(!approach||approach->clearance>=reach)return false;
            if(affine_recontact_&&scout_norm(motion_.velocity)*approach->time+0.5*gravity_*approach->time*approach->time>step_)return false;
            auto next=scout_ballistic(motion_,gravity_,approach->time);
            next.velocity=approach->tangent.velocity;
            committed_arc_=Arc{motion_,approach->time};
            motion_=next;edge_launch_=false;affine_recontact_=false;certified_support_=true;slide_normal_=approach->crossing.surface.normal;
            slide_friction_=friction;slide_reach_=reach;
            length_+=step_;++steps_;
            contact_.reset();impact_.reset();contact_ready_=false;
            state_=ScoutControllerState::Supported;return true;
        }catch(const std::invalid_argument&){return false;}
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
    // Explicit diagnostic slide request; no physical commit until support
    // continuity is proved. Charge attempted distance and step on admission.
    template<class Provider> bool begin_slide(Provider&& get,double retention,double friction,double dt,double reach,
        std::uint64_t revision,std::uint64_t generation){
        if(revision!=revision_||generation!=generation_){state_=ScoutControllerState::Stale;return false;}
        if(state_!=ScoutControllerState::ContactUnresolved||slide_||steps_>=max_steps_)return false;
        const auto h=first_impact();const auto b=contact_interval();const auto response=impact_response(retention);
        if(!h||!b||!response||(*b)[0]<=0||!std::isfinite(dt)||dt<=0||dt>1)return false;
        try{
            auto m=scout_ballistic(motion_,gravity_,(*b)[0]);
            const auto support=scout_support_world(get,m.position,reach,revision_);
            if(support.state==ScoutSupportState::Unknown){state_=ScoutControllerState::PendingUnknown;return false;}
            if(support.state!=ScoutSupportState::Candidate||scout_dot(support.normal,h->surface.normal)<0.999999)return false;
            m.velocity=scout_tangent(response->velocity,support.normal);
            slide_charge_=step_+scout_norm(m.velocity)*dt+0.5*gravity_*dt*dt;
            if(slide_charge_>limit_-length_)return false;
            slide_.emplace(m,support.normal,gravity_,friction,dt,revision_);
            slide_start_=m;slide_normal_=support.normal;
            slide_friction_=friction;slide_dt_=dt;slide_reach_=reach;
            length_+=slide_charge_;++steps_;state_=ScoutControllerState::Running;return true;
        }catch(const std::invalid_argument&){return false;}
    }
    std::optional<ScoutMotion> observed_slide()const{
        if(state_!=ScoutControllerState::SlideObserved||!slide_)return std::nullopt;
        if(certified_support_)return scout_slide(slide_start_,slide_normal_,gravity_,slide_friction_,slide_dt_);
        return slide_->result();
    }
    template<class Provider> bool confirm_slide(Provider&& get,std::uint64_t revision,std::uint64_t generation){
        if(revision!=revision_||generation!=generation_){state_=ScoutControllerState::Stale;return false;}
        const auto next=observed_slide();
        if(!next)return false;
        if(certified_support_){
            ++geometry_ops_;
            if(!scout_planar_support_multi(get,slide_start_,slide_normal_,gravity_,slide_friction_,slide_dt_,slide_reach_,revision_))return false;
            committed_slide_=SupportedArc{slide_start_,slide_normal_,slide_friction_,slide_dt_};
        }else if(!scout_planar_support(get,slide_start_,slide_normal_,gravity_,slide_friction_,slide_dt_,slide_reach_,revision_))return false;
        motion_=*next;slide_.reset();contact_.reset();impact_.reset();contact_ready_=false;
        state_=ScoutControllerState::Supported;return true;
    }
    template<class Provider> bool continue_slide(Provider&& get,double dt,std::uint64_t revision,std::uint64_t generation){
        if(revision!=revision_||generation!=generation_){state_=ScoutControllerState::Stale;return false;}
        if(state_!=ScoutControllerState::Supported||!std::isfinite(dt)||dt<=0||dt>1)return false;
        const double charge=scout_norm(motion_.velocity)*dt+0.5*gravity_*dt*dt;
        if(steps_>=max_steps_||charge>limit_-length_){state_=ScoutControllerState::ResourceLimit;return false;}
        committed_slide_.reset();committed_arc_.reset();
        if(certified_support_){
            ++geometry_ops_;
            if(!scout_planar_support_multi(get,motion_,slide_normal_,gravity_,slide_friction_,dt,slide_reach_,revision_))return false;
        }else if(!scout_planar_support(get,motion_,slide_normal_,gravity_,slide_friction_,dt,slide_reach_,revision_))return false;
        try{slide_.emplace(motion_,slide_normal_,gravity_,slide_friction_,dt,revision_);}
        catch(const std::invalid_argument&){return false;}
        slide_start_=motion_;slide_dt_=dt;length_+=charge;++steps_;
        state_=ScoutControllerState::Running;return true;
    }
    // Explicit restricted edge transition. No generic support inference.
    template<class Provider> bool commit_edge_departure(Provider&& get,double dt,
        std::uint64_t revision,std::uint64_t generation,std::size_t axis=0,int sign=1){
        if(revision!=revision_||generation!=generation_){state_=ScoutControllerState::Stale;return false;}
        if(state_!=ScoutControllerState::Supported||!certified_support_||slide_)return false;
        if(steps_>=max_steps_){state_=ScoutControllerState::ResourceLimit;return false;}
        auto counted=[&](const auto& root){++geometry_ops_;return get(root);};
        const auto edge=scout_oriented_departure(counted,motion_,slide_normal_,gravity_,slide_friction_,dt,slide_reach_,revision_,axis,sign);
        if(!edge)return false;
        const double charge=scout_norm(motion_.velocity)*edge->supported_time+0.5*scout_norm(scout_tangent({0,-gravity_,0},slide_normal_))*edge->supported_time*edge->supported_time;
        if(charge>limit_-length_){state_=ScoutControllerState::ResourceLimit;return false;}
        committed_arc_.reset();
        committed_slide_=SupportedArc{motion_,slide_normal_,slide_friction_,edge->supported_time};
        motion_=edge->motion;length_+=charge;++steps_;
        certified_support_=false;edge_launch_=true;state_=ScoutControllerState::Running;return true;
    }
    template<class Provider> ScoutControllerState evaluate_support(Provider&& get,double rest_speed,double rest_acceleration,
        std::uint64_t revision,std::uint64_t generation){
        if(revision!=revision_||generation!=generation_||state_==ScoutControllerState::Stale)
            return state_=ScoutControllerState::Stale;
        if(state_!=ScoutControllerState::Supported)return state_;
        const auto support=scout_support_world(get,motion_.position,slide_reach_,revision_);
        const auto transition=scout_transition(motion_,support,gravity_,rest_speed,rest_acceleration);
        switch(transition.state){
        case ScoutTransition::PendingUnknown:return state_=ScoutControllerState::PendingUnknown;
        case ScoutTransition::BallisticCandidate:certified_support_=false;return state_=ScoutControllerState::Running;
        case ScoutTransition::RestCandidate:return state_=ScoutControllerState::RestCandidate;
        case ScoutTransition::SlideCandidate:return state_;
        default:return state_=ScoutControllerState::ContactUnresolved;
        }
    }
    std::size_t geometry_ops()const{return geometry_ops_;}
    std::size_t contact_ops()const{return contact_ops_;}
    ScoutControllerState state()const{return state_;}
    const auto& committed_arc()const{return committed_arc_;}
    const auto& committed_slide()const{return committed_slide_;}
    const ScoutMotion& motion()const{return motion_;}
    std::size_t steps()const{return steps_;}
    double charged_length()const{return length_;}
};
}
