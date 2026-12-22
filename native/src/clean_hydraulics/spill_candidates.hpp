#pragma once
#include "spill_level.hpp"
namespace sandbox::clean_hydraulics {
// Enumerate exact lateral/downward exterior tiles, not envelope limits.
// The producer proposes a route for each tile; SpillEvidence independently
// certifies it. Missing proposals never prove absence of an outlet.
class SpillCandidates {
    const BoundaryScan& boundary_;
    const SpillLevel* level_=nullptr;
    std::int64_t ceiling_;
    std::size_t cursor_=0,remaining_;
    std::uint64_t revision_,generation_,source_;
    std::optional<SpillEvidence> active_;
    SpillResult result_;
    bool exhausted_=false;
    static const BoundaryScan& require_boundary(const SpillLevel& level){
        if(!level.boundary())throw std::invalid_argument("spill level not ready");
        return *level.boundary();
    }
public:
    // Also accepts a completed fixed-level boundary from an authenticated caller.
    SpillCandidates(const BoundaryScan& boundary,std::int64_t ceiling,std::uint64_t revision,
                    std::uint64_t generation,std::uint64_t source,std::size_t limit):
        boundary_(boundary),ceiling_(ceiling),remaining_(limit),revision_(revision),generation_(generation),source_(source){
        if(!source||!generation||!limit||limit>262144||!boundary.result()||boundary.revision()!=revision)
            throw std::invalid_argument("spill candidates");
    }
    SpillCandidates(const SpillLevel& level,std::uint64_t revision,
                    std::uint64_t generation,std::uint64_t source,std::size_t limit):
        boundary_(require_boundary(level)),level_(&level),ceiling_(level.ceiling()),remaining_(limit),revision_(revision),generation_(generation),source_(source){
        if(!source||!generation||!limit||limit>262144||!level.boundary()||
           level.boundary()->revision()!=revision)throw std::invalid_argument("spill candidates");
    }
    bool exhausted()const{return exhausted_;}
    // Proposal callback returns optional vector<TickPoint>; one bounded
    // proposal invocation per call. Asynchronous producers must retain
    // their own pending state; this interface accepts completed proposals.
    template<class Provider,class Propose,class Resolve>
    SpillResult advance(Provider&& provider,Propose&& propose,Resolve&& resolve,
                        std::uint64_t revision,std::uint64_t generation,std::size_t budget){
        if(revision!=revision_||generation!=generation_||(level_&&!level_->boundary())||
           result_.state==SpillState::Stale)return result_={SpillState::Stale,{},0,false};
        if(!budget||budget>4096)return result_;
        if(result_.state==SpillState::UpperBound){
            auto r=active_->advance(provider,resolve,revision,generation,budget);
            if(r.state==SpillState::UpperBound||r.state==SpillState::Stale)return result_=r;
            active_.reset();return result_={};
        }
        if(exhausted_)return result_;
        if(active_){
            auto r=active_->advance(provider,resolve,revision,generation,budget);
            if(r.state==SpillState::Pending||r.state==SpillState::UpperBound||r.state==SpillState::Stale)
                return result_=r;
            active_.reset();return result_={};
        }
        const auto* tiles=boundary_.result();
        if(!tiles)return result_={SpillState::Stale,{},0,false};
        if(!remaining_||cursor_==tiles->size()){
            exhausted_=true;return result_={SpillState::Inconclusive,{},0,false};
        }
        --remaining_;
        const auto& tile=(*tiles)[cursor_++];
        if(tile.kind!=BoundaryKind::FreeExterior||(tile.axis==1&&tile.direction>0)||
           tile.inside[1]+1>ceiling_)return result_={};
        auto points=propose(tile,ceiling_);
        if(!points||points->size()<2||points->size()>4096)return result_={};
        try{
            active_.emplace(boundary_,tile,*points,generation_,source_,ceiling_);
        }catch(const std::invalid_argument&){return result_={};}
        return result_={};
    }
};
}
