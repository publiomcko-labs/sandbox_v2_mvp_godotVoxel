#pragma once
#include "incremental_probe.hpp"
#include "spill_search.hpp"
namespace sandbox::clean_hydraulics {
// One completed progressive level. Observational only; caller retains
// immutable geometry and revalidates generation throughout the scan.
enum class SpillLevelState { Pending, Ready, Inconclusive, Stale };
class SpillLevel {
    std::optional<BoundaryScan> boundary_;
    std::vector<CellKey> source_cells_;
    const DemandDiscovery* discovery_=nullptr;
    std::optional<MouthScan> mouths_;
    std::uint64_t revision_,generation_;
    std::int64_t ceiling_=0;
    SpillLevelState state_=SpillLevelState::Pending;
public:
    SpillLevel(const IncrementalProbe& probe,std::uint64_t revision,
               std::uint64_t generation,bool available,std::size_t limit=4096):
        revision_(revision),generation_(generation){
        std::vector<CellKey> cells;Envelope envelope{};
        if(!generation||!probe.observation_cells(cells,envelope,ceiling_,revision,available,limit)){
            state_=SpillLevelState::Inconclusive;return;
        }
        source_cells_=cells;
        discovery_=probe.observation_discovery(revision,available);
        boundary_.emplace(std::move(cells),envelope,revision);
    }
    template<class Provider>
    SpillLevelState advance(Provider&& provider,std::uint64_t revision,
                            std::uint64_t generation,bool available,std::size_t budget){
        if(revision!=revision_||generation!=generation_||!available)
            return state_=SpillLevelState::Stale;
        if(state_!=SpillLevelState::Pending||!budget||budget>4096)return state_;
        if(!mouths_){
            const auto s=boundary_->advance(provider,revision,budget);
            if(s==BoundaryState::Pending)return state_;
            if(s!=BoundaryState::Complete)return state_=SpillLevelState::Inconclusive;
            mouths_.emplace(*boundary_);return state_;
        }
        const auto s=mouths_->advance(revision,budget);
        if(s==BoundaryState::Pending)return state_;
        return state_=s==BoundaryState::Complete?SpillLevelState::Ready:SpillLevelState::Inconclusive;
    }
    bool contains_source(const TickPoint& point)const{
        if(state_!=SpillLevelState::Ready)return false;
        for(const auto& cell:source_cells_){
            const auto lo=global_lo(cell);const auto size=edge(cell);
            bool inside=true;
            for(int i=0;i<3;++i)if(point[i]<lo[i]||point[i]>=lo[i]+size)inside=false;
            if(inside)return true;
        }
        return false;
    }
    // Conservative swept box; half-open source cells, closed segment bounds.
    bool may_cross_source(const TickPoint& a,const TickPoint& b)const{
        if(state_!=SpillLevelState::Ready)return true;
        for(const auto& cell:source_cells_){
            const auto lo=global_lo(cell);const auto size=edge(cell);
            bool overlap=true;
            for(int i=0;i<3;++i)
                if(std::max(a[i],b[i])<lo[i]||std::min(a[i],b[i])>=lo[i]+size)overlap=false;
            if(overlap)return true;
        }
        return false;
    }
    // Continuous conservative component-overlap gate. Admitted cells are
    // reachability evidence, NOT a separately authenticated source owner.
    // Closed bounds intentionally keep face contacts unresolved.
    bool may_cross_admitted(const std::array<double,3>& a,const std::array<double,3>& b)const{
        if(state_!=SpillLevelState::Ready)return true;
        for(std::size_t i=0;i<3;++i)
            if(!std::isfinite(a[i])||!std::isfinite(b[i]))return true;
        for(const auto& cell:source_cells_){
            const auto lo=global_lo(cell);const auto size=edge(cell);
            bool overlap=true;
            for(std::size_t i=0;i<3;++i)
                if(std::max(a[i],b[i])*16<double(lo[i])-0.0001||
                   std::min(a[i],b[i])*16>double(lo[i]+size)+0.0001)overlap=false;
            if(overlap)return true;
        }
        return false;
    }
    bool matches(std::uint64_t revision,std::uint64_t generation)const{
        return state_==SpillLevelState::Ready&&revision==revision_&&generation==generation_;
    }
    bool authenticates(const DemandDiscovery& discovery,std::uint64_t revision,std::uint64_t generation)const{
        return matches(revision,generation)&&discovery_==&discovery;
    }
    std::int64_t ceiling()const{return ceiling_;}
    const BoundaryScan* boundary()const{return state_==SpillLevelState::Ready?&*boundary_:nullptr;}
    const std::vector<Mouth>* mouths()const{return state_==SpillLevelState::Ready?mouths_->result():nullptr;}
};
}
