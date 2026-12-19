#pragma once
#include <cstdint>
#include <limits>
namespace sandbox::clean_hydraulics {
enum class ScoutEvent { Terrain, Availability, Stock, Topology, Mod };
class ScoutEpoch {
    std::uint64_t revision_,epoch_=1;
    bool exhausted_=false;
public:
    explicit ScoutEpoch(std::uint64_t revision):revision_(revision){}
    std::uint64_t revision()const{return revision_;}
    std::uint64_t value()const{return exhausted_?0:epoch_;}
    bool matches(std::uint64_t revision,std::uint64_t epoch)const{
        return !exhausted_&&revision==revision_&&epoch!=0&&epoch==epoch_;
    }
    bool notify(ScoutEvent event,std::uint64_t revision){
        if(exhausted_||revision<revision_)return false;
        if(event!=ScoutEvent::Terrain&&revision!=revision_)return false;
        switch(event){
            case ScoutEvent::Terrain:
                if(revision==revision_)return true;
                break;
            case ScoutEvent::Availability:case ScoutEvent::Stock:
            case ScoutEvent::Topology:case ScoutEvent::Mod:break;
            default:return false;
        }
        if(epoch_==std::numeric_limits<std::uint64_t>::max()){
            exhausted_=true;return false;
        }
        revision_=revision;++epoch_;return true;
    }
};
}
