#pragma once
#include "capacity.hpp"
#include <optional>
#include <cmath>

namespace sandbox::clean_hydraulics {
// Bounded, retired observation for the isolated demo, NOT domain publication.
// It represents the admitted FREE cells at the observed ceiling, not an
// equilibrium/containment certificate or an assertion about lower connectivity.
struct PreviewCapacity {
    // Full retired preview can represent the complete bounded DOM discovery.
    // The 4096-leaf live/debug sample and old proof-copy contract are separate.
    static constexpr std::size_t max_cells=65536, max_lab_cells=262144, max_levels=512;
    std::int64_t floor_ticks=0, ceiling_ticks=0;
    std::vector<std::int64_t> ml;
    std::vector<std::int32_t> cells; // x,y,z,edge for read-only rendering
    bool valid()const{
        if(floor_ticks<INT32_MIN||ceiling_ticks>INT32_MAX||ceiling_ticks<=floor_ticks||
           ceiling_ticks-floor_ticks>=std::int64_t(max_levels)||
           ml.size()!=std::size_t(ceiling_ticks-floor_ticks+1)||ml.front()!=0||
           ml.back()<=0||ml.back()>4096000000LL)return false;
        return std::is_sorted(ml.begin(),ml.end());
    }
    std::int64_t maximum()const{return ml.empty()?0:ml.back();}
    // Interpolation inside a single 1/16-m height interval of the actual
    // piecewise-linear cell-volume curve; integer mL remains the only stock.
    double height(std::int64_t v)const{
        if(v<=0)return double(floor_ticks)/16.0;
        const auto at=std::lower_bound(ml.begin(),ml.end(),v);
        if(at==ml.end())return double(ceiling_ticks)/16.0;
        const auto i=std::size_t(at-ml.begin());
        if(!i)return double(floor_ticks)/16.0;
        const auto delta=ml[i]-ml[i-1];
        const auto fraction=delta?double(v-ml[i-1])/double(delta):0.0;
        return (double(floor_ticks)+double(i-1)+fraction)/16.0;
    }
};
inline std::optional<PreviewCapacity> preview_capacity(const std::vector<CellKey>& cells,
        std::int64_t ceiling,std::uint64_t revision,std::size_t cell_limit=PreviewCapacity::max_cells){
    if(!cell_limit||cell_limit>PreviewCapacity::max_lab_cells||cells.empty()||cells.size()>cell_limit||ceiling>INT32_MAX||ceiling<INT32_MIN)return {};
    PreviewCapacity p;
    p.floor_ticks=ceiling;p.ceiling_ticks=ceiling;
    p.cells.reserve(cells.size()*4);
    for(const auto& k:cells){
        const auto lo=global_lo(k);const auto n=edge(k);
        if(lo[1]+n>ceiling)return {};
        for(std::size_t a=0;a<3;++a){
            if(lo[a]<INT32_MIN||lo[a]>INT32_MAX)return {};
            p.cells.push_back(static_cast<std::int32_t>(lo[a]));
        }
        p.cells.push_back(n);p.floor_ticks=std::min(p.floor_ticks,lo[1]);
    }
    if(ceiling-p.floor_ticks<=0||ceiling-p.floor_ticks>=std::int64_t(PreviewCapacity::max_levels))return {};
    try{
        CapacityCurve curve(cells,revision);
        p.ml.reserve(static_cast<std::size_t>(ceiling-p.floor_ticks+1));
        for(auto h=p.floor_ticks;h<=ceiling;++h)p.ml.push_back(curve.millilitres(h));
    }catch(const std::exception&){return {};}
    if(!p.valid())return {};
    return p;
}
}
