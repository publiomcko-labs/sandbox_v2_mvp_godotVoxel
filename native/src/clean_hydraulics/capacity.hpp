#pragma once
#include "adaptive.hpp"
#include <algorithm>
#include <limits>
#include <set>
namespace sandbox::clean_hydraulics {
// Snapshot of caller-certified FREE leaves, not a live terrain certificate.
// One cubic tick = 1/4096 m^3. Heights are signed 1/16 m ticks.
enum class InverseState { Fit, Excess, Empty };
struct InverseResult { InverseState state; std::int64_t height, capacity_ml, excess_ml; };
class CapacityCurve {
    using Point=std::array<std::int64_t,3>;
    std::vector<CellKey> cells_;
    std::uint64_t revision_;
public:
    CapacityCurve(std::vector<CellKey> cells,std::uint64_t revision):cells_(std::move(cells)),revision_(revision){
        if(cells_.size()>262144)throw std::invalid_argument("capacity cell limit");
        // Dyadic aligned cells overlap only if equal or ancestor/descendant.
        std::set<std::pair<Point,int>> keys;
        for(const auto& k:cells_)if(!keys.emplace(global_lo(k),edge(k)).second)throw std::invalid_argument("duplicate cell");
        for(const auto& k:cells_)for(int level=0;level<k.level;++level){
            auto parent=k;parent.level=level;const int s=16>>level;
            for(auto& v:parent.offset)v=(v/s)*s;
            if(keys.count({global_lo(parent),s}))throw std::invalid_argument("overlapping cells");
        }
    }
    InverseResult inverse(std::int64_t volume)const {
        if(volume<0)throw std::invalid_argument("negative volume");
        if(cells_.empty())return {InverseState::Empty,0,0,volume};
        auto lo=global_lo(cells_.front())[1], hi=lo;
        for(const auto& k:cells_){const auto y=global_lo(k)[1];lo=std::min(lo,y);hi=std::max(hi,y+edge(k));}
        const auto maximum=millilitres(hi);
        if(volume>maximum)return {InverseState::Excess,hi,maximum,volume-maximum};
        while(lo<hi){const auto mid=lo+(hi-lo)/2;
            if(millilitres(mid)>=volume)hi=mid;else lo=mid+1;
        }
        return {InverseState::Fit,lo,millilitres(lo),0};
    }
    std::uint64_t revision()const{return revision_;}
    std::int64_t cubic_ticks(std::int64_t height)const{
        std::int64_t total=0;
        for(const auto& k:cells_){const auto y=global_lo(k)[1];const auto s=std::int64_t(edge(k));
            const auto depth=height<=y?0:height>=y+s?s:height-y;
            const auto v=s*s*depth;
            if(v>std::numeric_limits<std::int64_t>::max()-total)throw std::overflow_error("capacity sum");
            total+=v;
        }return total;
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
