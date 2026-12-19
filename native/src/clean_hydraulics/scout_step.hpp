#pragma once
#include "scout_motion.hpp"
namespace sandbox::clean_hydraulics {
// One proposed step. No position/velocity commit until the entire arc is free.
// Exact tick anchor plus one-tick margin covers initial quantization.
class ScoutStep {
    ScoutMotion initial_,candidate_;
    std::uint64_t revision_;
    std::optional<ScoutArcProof> proof_;
    PathState state_=PathState::Pending;
    double duration_;
public:
    ScoutStep(ScoutMotion initial,double gravity,double step,std::uint64_t revision)
        :initial_(initial),revision_(revision),duration_(scout_step_duration(initial.velocity,gravity,step)){
        TickPoint anchor{};
        constexpr auto lo=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
        constexpr auto hi=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
        for(std::size_t i=0;i<3;++i){
            const double p=initial.position[i]*16;
            if(!std::isfinite(p)||p<double(lo)||p>double(hi))throw std::invalid_argument("step position");
            anchor[i]=static_cast<std::int64_t>(std::round(p));
            // ScoutArcProof currently accepts exact tick anchors only.
            if(p!=double(anchor[i]))throw std::invalid_argument("step requires exact anchor");
        }
        candidate_=scout_ballistic(initial,gravity,duration_);
        proof_.emplace(anchor,initial.velocity,std::array<double,3>{0,-gravity,0},duration_,revision);
    }
    template<class Provider> PathState advance(Provider&& get,std::uint64_t revision,std::size_t budget){
        if(revision!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        // UNKNOWN recovery is intentionally not automatic at this layer.
        if(state_==PathState::Unknown)return state_;
        return state_=proof_->advance(get,revision,budget);
    }
    const ScoutMotion& initial()const{return initial_;}
    std::optional<ScoutMotion> result()const{
        if(state_!=PathState::Free)return std::nullopt;
        return candidate_;
    }
    double duration()const{return duration_;}
};
}
