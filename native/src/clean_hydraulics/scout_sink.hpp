#pragma once
#include "scout_receiver.hpp"
namespace sandbox::clean_hydraulics {
enum class ScoutSinkState { None, Candidate, PendingUnknown, Stale, Unresolved };
struct ScoutSinkResult { ScoutSinkState state=ScoutSinkState::None; std::uint64_t id=0; };
struct ScoutSinkDeclaration {
    std::uint64_t id=0,material=0,revision=0,generation=0;
    CellKey cell{};
    bool authorized=false,available=false;
};
// Explicit mod declarations only. A certified point and a current external
// authorization snapshot are required; this is not a mass disposal operation.
inline ScoutSinkResult scout_sink(const ScoutMotion& point,std::uint64_t material,
    std::uint64_t revision,std::uint64_t generation,const std::vector<ScoutSinkDeclaration>& declarations){
    if(!material||!generation||declarations.size()>256)return {ScoutSinkState::Unresolved,0};
    std::array<double,3> p{};
    for(std::size_t i=0;i<3;++i){
        p[i]=point.position[i]*16;
        if(!std::isfinite(p[i])||p[i]<-34359738368.0||p[i]>=34359738368.0)return {ScoutSinkState::Unresolved,0};
    }
    ScoutSinkResult result{};
    for(const auto& d:declarations){
        if(!d.authorized||d.material!=material)continue;
        if(!d.id)return {ScoutSinkState::Unresolved,0};
        bool inside=true;
        try{
            const auto lo=global_lo(d.cell);const auto s=edge(d.cell);
            for(std::size_t i=0;i<3;++i)
                if(p[i]<double(lo[i])||p[i]>=double(lo[i]+s))inside=false;
        }catch(const std::invalid_argument&){return {ScoutSinkState::Unresolved,0};}
        if(!inside)continue;
        if(d.revision!=revision||d.generation!=generation)return {ScoutSinkState::Stale,0};
        if(!d.available)return {ScoutSinkState::PendingUnknown,0};
        if(result.id&&result.id!=d.id)return {ScoutSinkState::Unresolved,0};
        result={ScoutSinkState::Candidate,d.id};
    }
    return result;
}
}
