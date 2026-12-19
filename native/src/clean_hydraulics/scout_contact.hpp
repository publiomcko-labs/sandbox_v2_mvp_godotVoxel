#pragma once
#include "scout_step.hpp"
namespace sandbox::clean_hydraulics {
// Bracket the first uncertified prefix, not a proven physical impact.
// Every lower endpoint is backed by a complete prefix proof.
class ScoutContactBracket {
    TickPoint anchor_{};
    std::array<double,3> offset_{},v_{},a_{};
    std::uint64_t revision_;
    double lo_=0,hi_,trial_;
    unsigned rounds_=0;
    bool full_=true;
    std::optional<ScoutArcProof> proof_;
    PathState state_=PathState::Pending;
public:
    ScoutContactBracket(const ScoutMotion& start,double gravity,double duration,std::uint64_t rev)
        :v_(start.velocity),a_{0,-gravity,0},revision_(rev),hi_(duration),trial_(duration){
        constexpr auto lo=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
        constexpr auto hi=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
        (void)scout_ballistic(start,gravity,duration);
        for(std::size_t i=0;i<3;++i){
            const double p=start.position[i]*16;
            if(!std::isfinite(p)||p<double(lo)||p>double(hi))throw std::invalid_argument("contact position");
            anchor_[i]=static_cast<std::int64_t>(std::round(p));
            offset_[i]=(p-double(anchor_[i]))/16;
        }
        proof_.emplace(anchor_,v_,a_,trial_,rev,offset_);
    }
    template<class Provider> PathState advance(Provider&& get,std::uint64_t rev,std::size_t budget){
        if(rev!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        if(state_!=PathState::Pending)return state_;
        while(budget){
            --budget;
            if(!proof_){
                trial_=(lo_+hi_)*0.5;
                proof_.emplace(anchor_,v_,a_,trial_,rev,offset_);
                continue;
            }
            const auto s=proof_->advance(get,rev,1);
            if(s==PathState::Unknown)return state_=s;
            if(s==PathState::Pending)continue;
            if(s==PathState::Free){
                lo_=trial_;
                if(full_)return state_=PathState::Free;
            }else if(s==PathState::Inconclusive||s==PathState::Blocked)hi_=trial_;
            else return state_=s;
            full_=false;proof_.reset();
            if(++rounds_>=13)return state_=PathState::Inconclusive;
        }
        return state_;
    }
    // Zero lower bound means no positive prefix was proved.
    std::optional<std::array<double,2>> bracket()const{
        if(state_!=PathState::Inconclusive&&state_!=PathState::Free)return std::nullopt;
        return std::array<double,2>{lo_,hi_};
    }
};
}
