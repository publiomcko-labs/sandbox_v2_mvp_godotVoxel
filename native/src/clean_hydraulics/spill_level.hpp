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
    const IncrementalProbe& probe_;
    const std::uint64_t observation_version_;
    const DemandDiscovery* discovery_=nullptr;
    bool current_observation()const{
        return discovery_&&probe_.observation_version()==observation_version_&&
            probe_.observation_discovery(revision_,true)==discovery_;
    }
    bool ready()const{return state_==SpillLevelState::Ready&&current_observation();}
    // Retained index broad phase. The old bounded copy scan may examine up
    // to 4096 cells; the borrowed path retains that per-query work bound.
    // Exhaustion is conservative overlap, never clearance.
    template<class Overlap>
    bool may_overlap(double low_x,double high_x,Overlap&& overlap)const{
        if(!ready()||!std::isfinite(low_x)||!std::isfinite(high_x))return true;
        if(!source_cells_.empty()){
            for(const auto& cell:source_cells_)if(overlap(cell))return true;
            return false;
        }
        constexpr double min_tick=-34359738368.0,max_tick=34359738368.0;
        if(low_x<min_tick||high_x>max_tick)return true;
        const auto& cells=discovery_->admitted();
        const TickPoint first{static_cast<std::int64_t>(std::floor(low_x))-16,
            std::numeric_limits<std::int64_t>::min(),std::numeric_limits<std::int64_t>::min()};
        std::size_t inspected=0;
        for(auto it=cells.lower_bound(first);it!=cells.end()&&double(it->first[0])<=high_x;++it){
            if(inspected++==4096||overlap(it->second))return true;
        }
        return false;
    }
    std::optional<MouthScan> mouths_;
    std::uint64_t revision_,generation_;
    std::int64_t ceiling_=0;
    SpillLevelState state_=SpillLevelState::Pending;
    const char* failure_reason_="";

public:
    SpillLevel(const IncrementalProbe& probe,std::uint64_t revision,
               std::uint64_t generation,bool available):
        probe_(probe),observation_version_(probe.observation_version()),revision_(revision),generation_(generation){
        discovery_=probe.observation_discovery(revision,available);
        if(!generation||!discovery_){state_=SpillLevelState::Inconclusive;return;}
        const auto ceiling=discovery_->observed_ceiling(revision);
        if(!ceiling){state_=SpillLevelState::Inconclusive;return;}
        ceiling_=*ceiling;
        boundary_.emplace(*discovery_,probe.observation_envelope(),revision,probe.fixed_visual_level()?1048576:262144);
    }
    // Preserve explicit caller copy limits as a separate bounded path.
    SpillLevel(const IncrementalProbe& probe,std::uint64_t revision,
               std::uint64_t generation,bool available,std::size_t limit):
        probe_(probe),observation_version_(probe.observation_version()),revision_(revision),generation_(generation){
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
        if(discovery_&&!current_observation())return state_=SpillLevelState::Stale;
        if(state_!=SpillLevelState::Pending||!budget||budget>4096)return state_;
        if(!mouths_){
            auto exact=[&](const Root& root){
                const auto expected=probe_.observation_field(root,revision);
                const auto actual=provider(root);
                if(!expected.available||!actual.available||actual.revision!=expected.revision||actual.corners!=expected.corners)
                    return FieldCell{};
                return actual;
            };
            const auto s=boundary_->advance(exact,revision,budget);
            if(s==BoundaryState::Pending)return state_;
            if(s!=BoundaryState::Complete){
                failure_reason_=s==BoundaryState::ResourceLimit?"BOUNDARY_TILE_LIMIT":"BOUNDARY_UNAVAILABLE";
                return state_=SpillLevelState::Inconclusive;
            }
            mouths_.emplace(*boundary_,source_cells_.empty());return state_;
        }
        const auto s=mouths_->advance(revision,budget);
        if(s==BoundaryState::Pending)return state_;
        return state_=s==BoundaryState::Complete?SpillLevelState::Ready:SpillLevelState::Inconclusive;
    }
    SpillLevel(const SpillLevel&)=delete;
    SpillLevel& operator=(const SpillLevel&)=delete;
    FieldCell retained_field(const Root& root)const{
        return ready()?probe_.observation_field(root,revision_):FieldCell{};
    }
    bool contains_source(const TickPoint& point)const{
        return ready()&&discovery_->observed_member(point,revision_);
    }
    // Conservative swept box; half-open source cells, closed segment bounds.
    bool may_cross_source(const TickPoint& a,const TickPoint& b)const{
        return may_overlap(double(std::min(a[0],b[0])),double(std::max(a[0],b[0])),[&](const CellKey& cell){
            const auto lo=global_lo(cell);const auto size=edge(cell);
            for(int i=0;i<3;++i)
                if(std::max(a[i],b[i])<lo[i]||std::min(a[i],b[i])>=lo[i]+size)return false;
            return true;
        });
    }
    // Conservative component-overlap gate, NOT source ownership.
    bool may_cross_admitted(const std::array<double,3>& a,const std::array<double,3>& b)const{
        for(std::size_t i=0;i<3;++i)
            if(!std::isfinite(a[i])||!std::isfinite(b[i]))return true;
        return may_overlap(std::min(a[0],b[0])*16-0.0001,std::max(a[0],b[0])*16+0.0001,[&](const CellKey& cell){
            const auto lo=global_lo(cell);const auto size=edge(cell);
            for(int i=0;i<3;++i)
                if(std::max(a[i],b[i])*16<double(lo[i])-0.0001||
                   std::min(a[i],b[i])*16>double(lo[i]+size)+0.0001)return false;
            return true;
        });
    }
    bool matches(std::uint64_t revision,std::uint64_t generation)const{
        return ready()&&revision==revision_&&generation==generation_;
    }
    bool authenticates(const DemandDiscovery& discovery,std::uint64_t revision,std::uint64_t generation)const{
        return matches(revision,generation)&&discovery_==&discovery;
    }
    const char* failure_reason()const{return failure_reason_;}
    std::int64_t ceiling()const{return ceiling_;}
    const BoundaryScan* boundary()const{return ready()?&*boundary_:nullptr;}
    const std::vector<Mouth>* mouths()const{return ready()?mouths_->result():nullptr;}
};
}
