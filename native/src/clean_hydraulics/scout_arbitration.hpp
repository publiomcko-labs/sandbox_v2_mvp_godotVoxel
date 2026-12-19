#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <vector>
namespace sandbox::clean_hydraulics {
enum class ScoutEncounter { Clear, Receiver, Sink, Ambiguous, Unknown };
struct ScoutEncounterResult { ScoutEncounter kind=ScoutEncounter::Clear; std::uint64_t id=0; };
enum class ScoutArbitrationState { Pending, Clear, Candidate, Waiting, Unresolved, Stale };
class ScoutArbitration {
    struct Interval { double lo,hi; unsigned depth; };
    std::vector<Interval> pending_;
    std::uint64_t revision_,generation_;
    ScoutArbitrationState state_=ScoutArbitrationState::Pending;
    ScoutEncounterResult result_{};
    std::size_t operations_=0;
public:
    ScoutArbitration(double duration,std::uint64_t revision,std::uint64_t generation):
        revision_(revision),generation_(generation){
        if(!std::isfinite(duration)||duration<=0||duration>1||!generation)
            throw std::invalid_argument("arbitration interval");
        pending_.push_back({0,duration,0});
    }
    // Probe contract: Clear proves absence throughout the interval;
    // Receiver/Sink proves unique earliest encounter; Unknown blocks later intervals.
    template<class Probe> ScoutArbitrationState advance(Probe&& probe,std::uint64_t rev,
        std::uint64_t gen,std::size_t budget){
        if(rev!=revision_||gen!=generation_){result_={};return state_=ScoutArbitrationState::Stale;}
        if(state_!=ScoutArbitrationState::Pending)return state_;
        while(budget&&operations_<32768&&!pending_.empty()){
            --budget;++operations_;
            const auto i=pending_.back();
            const auto hit=probe(i.lo,i.hi);
            switch(hit.kind){
            case ScoutEncounter::Clear:pending_.pop_back();break;
            case ScoutEncounter::Unknown:return state_=ScoutArbitrationState::Waiting;
            case ScoutEncounter::Receiver:case ScoutEncounter::Sink:
                if(!hit.id)return state_=ScoutArbitrationState::Unresolved;
                result_=hit;return state_=ScoutArbitrationState::Candidate;
            case ScoutEncounter::Ambiguous:{
                if(i.depth>=16)return state_=ScoutArbitrationState::Unresolved;
                const double mid=(i.lo+i.hi)*0.5;
                pending_.pop_back();
                pending_.push_back({mid,i.hi,i.depth+1});
                pending_.push_back({i.lo,mid,i.depth+1});break;
            }
            }
        }
        if(pending_.empty())return state_=ScoutArbitrationState::Clear;
        if(operations_>=32768)return state_=ScoutArbitrationState::Unresolved;
        return state_;
    }
    void availability_event(){if(state_==ScoutArbitrationState::Waiting)state_=ScoutArbitrationState::Pending;}
    ScoutEncounterResult result()const{return state_==ScoutArbitrationState::Candidate?result_:ScoutEncounterResult{};}
};
}
