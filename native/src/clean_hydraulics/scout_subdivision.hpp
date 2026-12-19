#pragma once
#include "scout_arc.hpp"
#include <optional>
namespace sandbox::clean_hydraulics {
class ScoutArcProof {
    struct Interval { double begin,end; unsigned depth; };
    TickPoint anchor_;
    std::array<double,3> v_,a_,offset_;
    std::uint64_t revision_;
    std::vector<Interval> work_;
    std::optional<ScoutEnvelopeProof> proof_;
    PathState state_=PathState::Pending;
    bool split(){
        const auto x=work_.back();
        if(x.depth>=12)return false;
        const double mid=(x.begin+x.end)*0.5;
        work_.pop_back();
        work_.push_back({mid,x.end,x.depth+1});
        work_.push_back({x.begin,mid,x.depth+1});
        proof_.reset();return true;
    }
    ScoutEnvelope envelope(const Interval& x)const{
        // Re-anchor at nearest tick; cover rounding error by one full tick.
        TickPoint start=anchor_;
        std::array<double,3> velocity{};
        for(std::size_t i=0;i<3;++i){
            const double offset=offset_[i]+v_[i]*x.begin+0.5*a_[i]*x.begin*x.begin;
            start[i]+=static_cast<std::int64_t>(std::round(offset*16));
            velocity[i]=v_[i]+a_[i]*x.begin;
        }
        return ballistic_envelope(start,velocity,a_,x.end-x.begin,0.0625);
    }
public:
    ScoutArcProof(TickPoint anchor,std::array<double,3> v,std::array<double,3> a,double dt,std::uint64_t revision,std::array<double,3> offset={})
        :anchor_(anchor),v_(v),a_(a),offset_(offset),revision_(revision){
        if(!std::isfinite(dt)||dt<=0||dt>1)throw std::invalid_argument("arc duration");
        constexpr auto lo=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
        constexpr auto hi=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
        for(std::size_t i=0;i<3;++i)
            if(anchor[i]<lo||anchor[i]>hi||!std::isfinite(offset_[i])||std::abs(offset_[i])>0.03125||!std::isfinite(v[i])||!std::isfinite(a[i])
                ||std::abs(v[i])>100||std::abs(a[i])>100||std::abs(v[i]+a[i]*dt)>100)
                throw std::invalid_argument("arc input");
        work_.reserve(13);work_.push_back({0,dt,0});
    }
    template<class Provider> PathState advance(Provider&& get,std::uint64_t rev,std::size_t budget){
        if(rev!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        if(state_==PathState::Free||state_==PathState::Inconclusive)return state_;
        while(budget){
            --budget;
            if(work_.empty())return state_=PathState::Free;
            if(!proof_){
                try{const auto e=envelope(work_.back());proof_.emplace(e.lo,e.hi,rev);}
                catch(const std::invalid_argument&){if(!split())return state_=PathState::Inconclusive;}
                continue;
            }
            const auto s=proof_->advance(get,rev,1);
            if(s==PathState::Unknown)return state_=s;
            if(s==PathState::Free){work_.pop_back();proof_.reset();}
            else if(s==PathState::Blocked||s==PathState::Inconclusive){
                // Solid anywhere in a bounding box is not proof of arc contact.
                if(!split())return state_=PathState::Inconclusive;
            }
        }
        return state_=PathState::Pending;
    }
};
}
