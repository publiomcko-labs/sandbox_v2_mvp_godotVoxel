#pragma once
#include "adaptive.hpp"
#include <algorithm>
#include <limits>
#include <set>
#include <map>
#include <iterator>
namespace sandbox::clean_hydraulics {
// Snapshot of caller-certified FREE leaves, not a live terrain certificate.
// One cubic tick = 1/4096 m^3. Heights are signed 1/16 m ticks.
enum class InverseState { Fit, Excess, Empty };
struct InverseResult { InverseState state; std::int64_t height, capacity_ml, excess_ml; };
class CapacityCurve {
    using Point=std::array<std::int64_t,3>;
    struct Knot {std::int64_t height,ticks,area;};
    std::vector<Knot> knots_;
    std::uint64_t revision_;
    std::map<std::int64_t,std::int64_t> events_;
    std::int64_t area_=0,ticks_=0,previous_=0;
    bool building_=false;
    bool sealed_=false;
    std::size_t count_=0;
public:
    // Incremental path requires externally validated disjoint ownership.
    explicit CapacityCurve(std::uint64_t revision):revision_(revision),building_(true){}
    bool stage_validated_cell(const CellKey& k){
        if(!building_||sealed_||count_>=262144||k.level<0||k.height_ticks)return false;
        const auto y=global_lo(k)[1],n=std::int64_t(edge(k));
        events_[y]+=n*n;events_[y+n]-=n*n;++count_;return true;
    }
    bool advance_build(std::size_t budget){
        if(!building_)return true;
        if(!budget)return false;
        sealed_=true;
        while(budget--&&!events_.empty()){
            const auto it=events_.begin();
            const auto height=it->first;
            if(!knots_.empty())ticks_+=area_*(height-previous_);
            area_+=it->second;
            knots_.push_back({height,ticks_,area_});previous_=height;
            events_.erase(it);
        }
        if(events_.empty()){building_=false;return true;}
        return false;
    }
    CapacityCurve(std::vector<CellKey> cells,std::uint64_t revision):revision_(revision){
        if(cells.size()>262144)throw std::invalid_argument("capacity cell limit");
        // Dyadic aligned cells overlap only if equal or ancestor/descendant.
        std::set<std::pair<Point,int>> keys;
        for(const auto& k:cells)if(k.level<0||k.height_ticks||!keys.emplace(global_lo(k),edge(k)).second)throw std::invalid_argument("invalid or duplicate cell");
        for(const auto& k:cells)for(int level=0;level<k.level;++level){
            auto parent=k;parent.level=level;const int s=16>>level;
            for(auto& v:parent.offset)v=(v/s)*s;
            if(keys.count({global_lo(parent),s}))throw std::invalid_argument("overlapping cells");
        }
        std::map<std::int64_t,std::int64_t> events;
        for(const auto& k:cells){
            const auto y=global_lo(k)[1],n=std::int64_t(edge(k));
            events[y]+=n*n;events[y+n]-=n*n;
        }
        std::int64_t area=0,ticks=0,previous=events.empty()?0:events.begin()->first;
        knots_.reserve(events.size());
        for(const auto& [height,delta]:events){
            ticks+=area*(height-previous);area+=delta;
            knots_.push_back({height,ticks,area});previous=height;
        }
    }
    InverseResult inverse(std::int64_t volume)const {
        if(building_)throw std::logic_error("capacity not certified");
        if(volume<0)throw std::invalid_argument("negative volume");
        if(knots_.empty())return {InverseState::Empty,0,0,volume};
        auto lo=knots_.front().height,hi=knots_.back().height;
        const auto maximum=millilitres(hi);
        if(volume>maximum)return {InverseState::Excess,hi,maximum,volume-maximum};
        while(lo<hi){const auto mid=lo+(hi-lo)/2;
            if(millilitres(mid)>=volume)hi=mid;else lo=mid+1;
        }
        return {InverseState::Fit,lo,millilitres(lo),0};
    }
    std::uint64_t revision()const{return revision_;}
    std::int64_t cubic_ticks(std::int64_t height)const{
        if(building_)throw std::logic_error("capacity not certified");
        const auto it=std::upper_bound(knots_.begin(),knots_.end(),height,
            [](std::int64_t h,const Knot& k){return h<k.height;});
        if(it==knots_.begin())return 0;
        const auto& k=*std::prev(it);
        if(!k.area)return k.ticks;
        return k.ticks+k.area*(height-k.height);
    }
    // Minimum integer stock sufficient to fill the exact geometric volume.
    std::int64_t required_millilitres(std::int64_t height)const{
        return (cubic_ticks(height)*1000000+4095)/4096;
    }
    std::int64_t millilitres(std::int64_t height)const{
        const auto n=cubic_ticks(height);
        // Constructor limit bounds n <= 262144*4096, hence product fits int64.
        return n*1000000/4096;
    }
};
}
