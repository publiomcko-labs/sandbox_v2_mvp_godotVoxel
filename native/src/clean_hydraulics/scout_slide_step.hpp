#pragma once
#include "scout_slide.hpp"
namespace sandbox::clean_hydraulics {
class ScoutSlideStep {
    ScoutMotion start_,candidate_;
    std::array<double,3> normal_;
    double gravity_,friction_;
    std::uint64_t revision_;
    struct Interval {double lo,hi;unsigned depth;};
    std::vector<Interval> work_;
    std::optional<ScoutEnvelopeProof> proof_;
    PathState state_=PathState::Pending;
    ScoutMotion at(double t)const{
        return t==0?start_:scout_slide(start_,normal_,gravity_,friction_,t);
    }
    bool split(){
        const auto x=work_.back();
        if(x.depth>=12)return false;
        const double m=(x.lo+x.hi)*0.5;
        work_.pop_back();work_.push_back({m,x.hi,x.depth+1});work_.push_back({x.lo,m,x.depth+1});
        proof_.reset();return true;
    }
    ScoutEnvelope bounds(const Interval& x)const{
        const auto p=at(x.lo),q=at(x.hi);
        const double dt=x.hi-x.lo;
        ScoutEnvelope e;
        constexpr auto min=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+1;
        constexpr auto max=std::int64_t(std::numeric_limits<std::int32_t>::max())*16+15;
        const auto a=scout_tangent({0,-gravity_,0},normal_);
        for(std::size_t i=0;i<3;++i){
            // Velocity is monotone per axis for constant plane and drag.
            // Bound deviation from the chord by acceleration * dt^2 / 8.
            const double acc=std::max(std::abs(a[i]-friction_*p.velocity[i]),std::abs(a[i]-friction_*q.velocity[i]));
            const double pad=acc*dt*dt/8+1e-7;
            const double l=std::floor((std::min(p.position[i],q.position[i])-pad)*16);
            const double h=std::ceil((std::max(p.position[i],q.position[i])+pad)*16);
            if(!std::isfinite(l)||!std::isfinite(h)||l<double(min)||h>double(max)||h-l>64)
                throw std::invalid_argument("slide envelope");
            e.lo[i]=static_cast<std::int64_t>(l);e.hi[i]=static_cast<std::int64_t>(h);
        }
        return e;
    }
public:
    ScoutSlideStep(ScoutMotion start,std::array<double,3> normal,double gravity,double friction,double dt,std::uint64_t rev)
        :start_(start),candidate_(scout_slide(start,normal,gravity,friction,dt)),normal_(normal),gravity_(gravity),friction_(friction),revision_(rev){
        work_.reserve(13);work_.push_back({0,dt,0});
    }
    template<class Provider> PathState advance(Provider&& get,std::uint64_t rev,std::size_t budget){
        if(rev!=revision_||state_==PathState::Stale)return state_=PathState::Stale;
        if(state_!=PathState::Pending)return state_;
        while(budget){
            --budget;
            if(work_.empty())return state_=PathState::Free;
            if(!proof_){
                try{const auto e=bounds(work_.back());proof_.emplace(e.lo,e.hi,rev);}
                catch(const std::invalid_argument&){if(!split())return state_=PathState::Inconclusive;}
                continue;
            }
            const auto s=proof_->advance(get,rev,1);
            if(s==PathState::Free){work_.pop_back();proof_.reset();}
            else if(s==PathState::Blocked||s==PathState::Inconclusive){if(!split())return state_=PathState::Inconclusive;}
            else if(s!=PathState::Pending)return state_=s;
        }
        return state_;
    }
    std::optional<ScoutMotion> result()const{
        if(state_!=PathState::Free)return std::nullopt;
        return candidate_;
    }
};
}
