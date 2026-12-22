#pragma once
#include "spill_evidence.hpp"
namespace sandbox::clean_hydraulics {
// Bounded progressive evidence reducer. The driver supplies completed
// fixed-level observations; this class never infers exclusion from absence.
enum class SpillSearchState { Pending, Bounded, Exhausted, Stale, Invalid };
struct SpillInterval {
    SpillSearchState state=SpillSearchState::Pending;
    std::optional<std::int64_t> upper_ticks;
    std::uint64_t destination=0;
    bool authorized=false;
};
class SpillSearch {
    std::uint64_t revision_,generation_;
    std::int64_t level_,maximum_,stride_;
    std::size_t remaining_;
    SpillInterval result_;
public:
    SpillSearch(std::int64_t first,std::int64_t maximum,std::int64_t stride,
                std::size_t limit,std::uint64_t revision,std::uint64_t generation):
        revision_(revision),generation_(generation),level_(first),maximum_(maximum),
        stride_(stride),remaining_(limit){
        constexpr std::int64_t bound=34359738368LL;
        if(first< -bound||maximum>bound||first>maximum||stride<=0||
           stride>bound||!limit||limit>4096||!generation)
            throw std::invalid_argument("spill search bounds");
    }
    std::int64_t level()const{return level_;}
    SpillInterval advance(const SpillResult& evidence,bool level_complete,
                          std::uint64_t revision,std::uint64_t generation){
        if(revision!=revision_||generation!=generation_||evidence.state==SpillState::Stale)
            return result_={SpillSearchState::Stale,{},0,false};
        if(result_.state!=SpillSearchState::Pending)return result_;
        if(evidence.authorized)return result_={SpillSearchState::Invalid,{},0,false};
        if(evidence.state==SpillState::UpperBound){
            if(!evidence.upper_ticks||*evidence.upper_ticks!=level_||!evidence.destination)
                return result_={SpillSearchState::Invalid,{},0,false};
            return result_={SpillSearchState::Bounded,evidence.upper_ticks,evidence.destination,false};
        }
        if(evidence.upper_ticks)return result_={SpillSearchState::Invalid,{},0,false};
        if(!level_complete||evidence.state==SpillState::Pending)return result_;
        if(--remaining_==0||level_==maximum_)
            return result_={SpillSearchState::Exhausted,{},0,false};
        level_+=std::min(stride_,maximum_-level_);
        return result_;
    }
};
}
