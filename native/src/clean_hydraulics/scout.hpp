#pragma once
#include "path.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutState { Running, PendingUnknown, Stale, ResourceLimit, ClosedMouth, ReceiverCandidate, PitCandidate, SinkCandidate, Unresolved, Invalid };
struct ScoutParameters {
    double gravity=9.81, step_m=0.25, friction=1.5, impact_retention=0.5, max_length_m=400;
    std::size_t max_steps=20000, max_roots=32768;
    bool valid() const {
        return std::isfinite(gravity)&&gravity>0&&gravity<=100
            &&std::isfinite(step_m)&&step_m>=0.0625&&step_m<=1
            &&std::isfinite(friction)&&friction>=0&&friction<=100
            &&std::isfinite(impact_retention)&&impact_retention>=0&&impact_retention<=1
            &&std::isfinite(max_length_m)&&max_length_m>=step_m&&max_length_m<=400
            &&max_steps>0&&max_steps<=20000&&max_roots>0&&max_roots<=32768;
    }
};
struct ScoutRequest {
    std::uint64_t source=0,mouth=0,revision=0,generation=0;
    TickPoint start{};
    std::array<double,3> outward{};
    double speed=0;
    ScoutParameters params{};
    std::uint64_t material=0; // zero reserved for legacy synthetic probes
    bool valid() const {
        if(!source||!mouth||!generation||!params.valid()||!std::isfinite(speed)||speed<0||speed>100)return false;
        constexpr auto lo=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
        constexpr auto hi=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
        double norm=0;
        for(std::size_t i=0;i<3;++i){
            if(start[i]<lo||start[i]>hi||!std::isfinite(outward[i])||std::abs(outward[i])>1)return false;
            norm+=outward[i]*outward[i];
        }
        return std::abs(norm-1)<=1e-6;
    }
};
// Request identity is not itself a geometry certificate. No candidate grants
// transport authority. Availability recovery requires external revalidation.
class ScoutLifecycle {
    ScoutRequest request_;
    ScoutState state_;
public:
    explicit ScoutLifecycle(ScoutRequest request):request_(request),state_(request.valid()?ScoutState::Running:ScoutState::Invalid){}
    ScoutState state()const{return state_;}
    const ScoutRequest& request()const{return request_;}
    ScoutState observe(std::uint64_t revision,std::uint64_t generation,bool available){
        if(state_==ScoutState::Invalid||state_==ScoutState::Stale)return state_;
        if(revision!=request_.revision||generation!=request_.generation)return state_=ScoutState::Stale;
        if(!available&&state_==ScoutState::Running)state_=ScoutState::PendingUnknown;
        return state_;
    }
    bool resume(std::uint64_t revision,std::uint64_t generation,bool dependencies_revalidated){
        observe(revision,generation,true);
        if(state_!=ScoutState::PendingUnknown||!dependencies_revalidated)return false;
        state_=ScoutState::Running;return true;
    }
};
}
