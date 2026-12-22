#pragma once
#include "spill_level.hpp"
#include <type_traits>
#include <utility>
namespace sandbox::clean_hydraulics {
// Enumerate exact lateral/downward exterior tiles, not envelope limits.
// The producer proposes a route for each tile; SpillEvidence independently
// certifies it. Missing proposals never prove absence of an outlet.
enum class SpillProposalState { Pending, Ready, Rejected };
struct SpillProposal {
    SpillProposalState state=SpillProposalState::Pending;
    std::vector<TickPoint> points;
};
class SpillCandidates {
    const BoundaryScan& boundary_;
    const SpillLevel* level_=nullptr;
    std::int64_t ceiling_;
    std::size_t cursor_=0,remaining_;
    std::uint64_t revision_,generation_,source_;
    std::optional<SpillEvidence> active_;
    SpillResult result_;
    bool exhausted_=false;
    std::optional<BoundaryTile> pending_tile_;
    std::size_t proposal_polls_=0;
    static constexpr std::size_t max_proposal_polls_=20000;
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
    // Legacy synchronous callback is adapted to the asynchronous protocol.
    // A pending proposal retains the exact tile and does not consume another candidate.
    template<class Provider,class Propose,class Resolve>
    SpillResult advance(Provider&& provider,Propose&& propose,Resolve&& resolve,
                        std::uint64_t revision,std::uint64_t generation,std::size_t budget){
        if(revision!=revision_||generation!=generation_||!boundary_.result()||(level_&&!level_->matches(revision,generation))||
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
        if(!pending_tile_&&(!remaining_||cursor_==tiles->size())){
            exhausted_=true;return result_={SpillState::Inconclusive,{},0,false};
        }
        if(!pending_tile_){
            --remaining_;
            const auto& tile=(*tiles)[cursor_++];
            if(tile.kind!=BoundaryKind::FreeExterior||(tile.axis==1&&tile.direction>0)||
               tile.inside[1]+1>ceiling_)return result_={};
            pending_tile_=tile;proposal_polls_=0;
        }
        auto raw=propose(*pending_tile_,ceiling_);
        SpillProposal proposal;
        if constexpr(std::is_same_v<std::decay_t<decltype(raw)>,SpillProposal>){
            proposal=std::move(raw);
        }else{
            proposal.state=raw?SpillProposalState::Ready:SpillProposalState::Rejected;
            if(raw)proposal.points=std::move(*raw);
        }
        if(proposal.state==SpillProposalState::Pending){
            if(++proposal_polls_>=max_proposal_polls_){
                // Stop the entire search; caller must cancel/drain the producer.
                pending_tile_.reset();exhausted_=true;
                return result_={SpillState::Inconclusive,{},0,false};
            }
            return result_={};
        }
        const auto tile=*pending_tile_;pending_tile_.reset();
        if(proposal.state!=SpillProposalState::Ready||proposal.points.size()<2||proposal.points.size()>4096)return result_={};
        try{
            active_.emplace(boundary_,tile,proposal.points,generation_,source_,ceiling_);
        }catch(const std::invalid_argument&){return result_={};}
        return result_={};
    }
};
}
