#pragma once
#include "extension.hpp"
#include <type_traits>
namespace sandbox::clean_hydraulics {
// Observational upper bound only. Destination authority belongs to the
// existing destination resolver, not the geometry or caller's envelope.
enum class SpillDestination { Unknown, ConnectedStorage, VerifiedDrain };
enum class SpillState { Pending, UpperBound, ConnectedStorage, Inconclusive, Stale };
struct SpillEndpoint {
    SpillDestination kind=SpillDestination::Unknown;
    std::uint64_t identity=0, revision=0, generation=0;
};
struct SpillResult {
    SpillState state=SpillState::Pending;
    std::optional<std::int64_t> upper_ticks;
    std::uint64_t destination=0;
    bool authorized=false;
};
class SpillEvidence {
    ExteriorRoute route_;
    TickPoint endpoint_;
    std::vector<TickPoint> points_;
    std::uint64_t revision_,generation_,source_;
    std::int64_t upper_;
    SpillResult result_;
public:
    // Boundary must be derived from the source's completed fixed-level
    // discovery. This contract does not independently authenticate ownership.
    SpillEvidence(const BoundaryScan& boundary,const BoundaryTile& tile,
                  const std::vector<TickPoint>& points,std::uint64_t generation,
                  std::uint64_t source,std::int64_t completed_level):
        route_(boundary,tile,points),endpoint_(points.back()),points_(points),
        revision_(boundary.revision()),generation_(generation),source_(source),
        upper_(tile.inside[1]+1){
        if(!generation||!source)throw std::invalid_argument("spill identity");
        for(const auto& p:points)upper_=std::max(upper_,p[1]);
        if(upper_>completed_level)throw std::invalid_argument("route above completed level");
        // Source reachability is proven only at the completed ceiling.
        upper_=completed_level;
    }
    template<class Provider,class Resolver>
    SpillResult advance(Provider&& provider,Resolver&& resolve,std::uint64_t revision,
                        std::uint64_t generation,std::size_t budget){
        if(revision!=revision_||generation!=generation_||result_.state==SpillState::Stale)
            return result_={SpillState::Stale,{},0,false};
        if(!budget)return result_;
        const auto state=route_.advance(provider,revision,budget);
        if(state==PathState::Pending)return result_={};
        if(state!=PathState::Free)return result_={SpillState::Inconclusive,{},0,false};
        // Re-resolve even after success; never retain an obsolete destination.
        const SpillEndpoint end=[&](){
            if constexpr(std::is_invocable_r_v<SpillEndpoint,Resolver,
                const std::vector<TickPoint>&,std::uint64_t,std::uint64_t>)
                return resolve(points_,revision,generation);
            else return resolve(endpoint_,revision,generation);
        }();
        if(end.revision!=revision||end.generation!=generation)
            return result_={SpillState::Stale,{},0,false};
        if(!end.identity||end.identity==source_)
            return result_={SpillState::Inconclusive,{},0,false};
        if(end.kind==SpillDestination::ConnectedStorage)
            return result_={SpillState::ConnectedStorage,{},end.identity,false};
        if(end.kind!=SpillDestination::VerifiedDrain)
            return result_={SpillState::Inconclusive,{},0,false};
        return result_={SpillState::UpperBound,upper_,end.identity,false};
    }
};
}
