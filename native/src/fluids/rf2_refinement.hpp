#pragma once
// RF-FIX-2: one swept piece, one immutable body, one revisioned tick.
// Reuse observations, not a verdict at a different clearance margin.
#include <array>
#include <cstddef>
#include <limits>
#include <optional>

namespace sandbox::rpl {
template<class State>
struct RF2RefinementObservation {
    std::size_t samples=0;
    double minimum=std::numeric_limits<double>::infinity();
    bool unknown=false;
    void record(std::optional<double> value){
        ++samples;
        if(!value)unknown=true;
        else if(*value<minimum)minimum=*value;
    }
    template<class Observe>
    State evaluate(double margin,Observe&& observe,std::size_t& saved){
        // body_state always samples all 17 offsets for a valid body.
        // Invalid bodies (no observations) keep the original path.
        if(samples==17){
            saved+=samples;
            if(minimum<=margin)return State::Solid;
            return unknown?State::Unknown:State::Free;
        }
        samples=0;minimum=std::numeric_limits<double>::infinity();unknown=false;
        return observe(*this);
    }
};
} // namespace sandbox::rpl
