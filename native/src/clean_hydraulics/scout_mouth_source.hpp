#pragma once
#include "scout_mouth.hpp"
#include "scout_mouth_identity.hpp"
namespace sandbox::clean_hydraulics {
class ScoutMouthSource {
    DomainPublication& dom_;
    std::uint64_t source_;
    DomainLifecycle::Token token_;
    std::unique_ptr<BoundaryScan> boundary_;
    std::unique_ptr<MouthScan> mouths_;
    ScoutMouthIdentity* identity_=nullptr;
    bool valid()const{
        const auto t=dom_.token(source_);
        return t&&t->authority==token_.authority&&t->revision==token_.revision&&t->generation==token_.generation;
    }
public:
    ScoutMouthSource(DomainPublication& dom,std::uint64_t source,DomainLifecycle::Token token,Envelope envelope,ScoutMouthIdentity* identity=nullptr):
        dom_(dom),source_(source),token_(token),boundary_(dom.boundary_for(source,token,envelope)),identity_(identity){}
    template<class Provider> BoundaryState advance(Provider&& get,std::uint64_t revision,std::size_t budget){
        if(!dom_.observe(revision)||!valid()||!boundary_)return BoundaryState::Stale;
        if(!budget)return BoundaryState::Pending;
        budget=std::min<std::size_t>(budget,4096);
        if(!mouths_){
            const auto state=boundary_->advance(get,revision,budget);
            if(state!=BoundaryState::Complete)return state;
            mouths_=std::make_unique<MouthScan>(*boundary_);
            return BoundaryState::Pending;
        }
        return mouths_->advance(revision,budget);
    }
    std::size_t size()const{
        if(!valid()||!mouths_||!mouths_->result())return 0;
        return mouths_->result()->size();
    }
    std::uint64_t source()const{return source_;}
    bool matches_anchor(std::size_t index,const ScoutMouthIdentity::Anchor& anchor)const{
        if(index>=size())return false;
        const auto& mouth=(*mouths_->result())[index];
        return mouth.axis==anchor.axis&&mouth.direction==anchor.direction&&mouth.anchor==anchor.point;
    }
    template<class Provider> std::optional<ScoutRequest> request(const Ledger& ledger,std::size_t index,
        std::uint64_t material,std::uint64_t revision,double speed,ScoutParameters params,Provider&& get){
        if(!dom_.observe(revision)||!valid()||!mouths_)return {};
        auto request=scout_mouth_request(dom_,ledger,*mouths_,index,source_,material,revision,speed,params,get);
        if(!request||!identity_)return request; // legacy synthetic scan-local path
        const auto id=identity_->identify(source_,revision,token_.generation,(*mouths_->result())[index]);
        if(!id)return {};
        request->mouth=*id;return request;
    }
};
}
