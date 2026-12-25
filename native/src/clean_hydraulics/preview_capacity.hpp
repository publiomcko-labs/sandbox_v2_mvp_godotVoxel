#pragma once
#include "capacity.hpp"
#include "implicit_limits.hpp"
#include <optional>
#include <cmath>

namespace sandbox::clean_hydraulics {
// Bounded, retired observation for the isolated demo, NOT domain publication.
// It represents the admitted FREE cells at the observed ceiling, not an
// equilibrium/containment certificate or an assertion about lower connectivity.
// Presentation-only greedy run merge over sorted, disjoint native boxes.
// Never use this array for connectivity, capacity or boundary admission.
inline void append_visual_run(std::vector<std::int32_t>& out,const CellKey& k){
    const auto p=global_lo(k);const int n=edge(k),h=extent(k,1);
    if(out.size()>=6){
        const auto i=out.size()-6;
        if(out[i]==p[0]&&out[i+1]==p[1]&&out[i+3]==n&&out[i+4]==h&&
           std::int64_t(out[i+2])+out[i+5]==p[2]&&out[i+5]<=INT32_MAX-n){
            out[i+5]+=n;return;
        }
    }
    out.insert(out.end(),{int32_t(p[0]),int32_t(p[1]),int32_t(p[2]),n,h,n});
}
struct PreviewCapacity {
    // Full retired preview can represent the complete bounded DOM discovery.
    // The 4096-leaf live/debug sample and old proof-copy contract are separate.
    static constexpr std::size_t max_cells=65536, max_lab_cells=262144, max_levels=512;
    std::int64_t floor_ticks=0, ceiling_ticks=0;
    std::vector<std::int64_t> ml;
    std::vector<std::int32_t> cells; // x,y,z,width[,height] for read-only rendering
    int cell_stride=4;
    bool implicit_sdf=false;
    bool valid()const{
        if(floor_ticks<INT32_MIN||ceiling_ticks>INT32_MAX||ceiling_ticks<=floor_ticks||
           ceiling_ticks-floor_ticks>=std::int64_t(max_levels)||
           ml.size()!=std::size_t(ceiling_ticks-floor_ticks+1)||ml.front()!=0||
           ml.back()<=0||ml.back()>(implicit_sdf?implicit_capacity_limit_ml:4096000000LL))return false;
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
// Read-only fixed 12.5 cm surface-column rows; sorted and disjoint in XZ.
inline std::optional<PreviewCapacity> preview_surface_capacity(std::vector<std::int32_t> rows,std::int64_t ceiling){
    if(rows.empty()||rows.size()%6||rows.size()/6>PreviewCapacity::max_lab_cells||ceiling<INT32_MIN||ceiling>INT32_MAX)return {};
    PreviewCapacity p;p.cell_stride=6;p.ceiling_ticks=ceiling;p.floor_ticks=ceiling;
    std::int64_t prev_x=INT64_MIN,prev_end=INT64_MIN;
    for(std::size_t i=0;i<rows.size();i+=6){
        const std::int64_t x=rows[i],y=rows[i+1],z=rows[i+2],w=rows[i+3],h=rows[i+4],d=rows[i+5];
        if(w!=2||x%2||z%2||y%2||h<=0||d<=0||d%2||y+h!=ceiling||
           x<prev_x||(x==prev_x&&z<prev_end)||z+d>INT32_MAX)return {};
        prev_x=x;prev_end=z+d;p.floor_ticks=std::min(p.floor_ticks,y);
    }
    if(ceiling-p.floor_ticks<=0||ceiling-p.floor_ticks>=std::int64_t(PreviewCapacity::max_levels))return {};
    std::array<std::int64_t,PreviewCapacity::max_levels> events{};
    std::int64_t total_area=0;
    for(std::size_t i=0;i<rows.size();i+=6){
        const std::int64_t area=std::int64_t(rows[i+3])*rows[i+5];
        total_area+=area;if(total_area>4194304)return {};
        events[std::size_t(rows[i+1]-p.floor_ticks)]+=area;
    }
    std::int64_t area=0,ticks=0;
    for(auto h=p.floor_ticks;h<=ceiling;++h){
        p.ml.push_back(ticks*1000000/4096);
        area+=events[std::size_t(h-p.floor_ticks)];ticks+=area;
    }
    p.cells=std::move(rows);
    if(!p.valid())return {};
    return p;
}
inline std::optional<PreviewCapacity> preview_capacity(const std::vector<CellKey>& cells,
        std::int64_t ceiling,std::uint64_t revision,std::size_t cell_limit=PreviewCapacity::max_cells,bool compact=false){
    if(!cell_limit||cell_limit>PreviewCapacity::max_lab_cells||cells.empty()||cells.size()>cell_limit||ceiling>INT32_MAX||ceiling<INT32_MIN)return {};
    PreviewCapacity p;
    p.floor_ticks=ceiling;p.ceiling_ticks=ceiling;
    p.cell_stride=compact?5:4;
    p.cells.reserve(cells.size()*std::size_t(p.cell_stride));
    for(const auto& k:cells){
        const auto lo=global_lo(k);const auto n=edge(k);
        if((!compact&&(k.level<0||k.height_ticks))||lo[1]+extent(k,1)>ceiling)return {};
        for(std::size_t a=0;a<3;++a){
            if(lo[a]<INT32_MIN||lo[a]>INT32_MAX)return {};
            p.cells.push_back(static_cast<std::int32_t>(lo[a]));
        }
        p.cells.push_back(n);if(compact)p.cells.push_back(extent(k,1));p.floor_ticks=std::min(p.floor_ticks,lo[1]);
    }
    if(ceiling-p.floor_ticks<=0||ceiling-p.floor_ticks>=std::int64_t(PreviewCapacity::max_levels))return {};
    try{
        p.ml.reserve(static_cast<std::size_t>(ceiling-p.floor_ticks+1));
        if(!compact){
            CapacityCurve curve(cells,revision);
            for(auto h=p.floor_ticks;h<=ceiling;++h)p.ml.push_back(curve.millilitres(h));
        }else{
            using Point=std::array<std::int64_t,3>;
            std::set<Point> occupied_roots;
            std::set<std::pair<Point,int>> fine_cells;
            std::array<std::int64_t,PreviewCapacity::max_levels> events{};
            auto anchor=[](std::int64_t v,int n){return v/n*n-(v%n<0?n:0);};
            for(const auto& k:cells){
                const auto lo=global_lo(k);const int n=edge(k),h=extent(k,1);
                // Clipped cells end at H; full slabs/cubes may end below H.
                if(n<=16){
                    if(h!=n&&lo[1]+h!=ceiling)return {};
                    if(!fine_cells.emplace(lo,n).second)return {};
                }else{
                    if(h>16&&h!=n&&lo[1]+h!=ceiling)return {};
                    if(h<16&&lo[1]+h!=ceiling)return {};
                    for(int x=0;x<n;x+=16)for(int y=0;y<h;y+=16)for(int z=0;z<n;z+=16){
                        if(occupied_roots.size()>=262144||!occupied_roots.insert({lo[0]+x,lo[1]+y,lo[2]+z}).second)return {};
                    }
                }
                events[std::size_t(lo[1]-p.floor_ticks)]+=std::int64_t(n)*n;
                events[std::size_t(lo[1]+h-p.floor_ticks)]-=std::int64_t(n)*n;
            }
            for(const auto& [lo,n]:fine_cells){
                Point root{};for(int a=0;a<3;++a)root[a]=anchor(lo[a],16);
                if(occupied_roots.count(root))return {};
                for(int s=n*2;s<=16;s*=2){
                    Point parent{};for(int a=0;a<3;++a)parent[a]=anchor(lo[a],s);
                    if(fine_cells.count({parent,s}))return {};
                }
            }
            std::int64_t area=0,ticks=0;
            for(auto h=p.floor_ticks;h<=ceiling;++h){
                p.ml.push_back(ticks*1000000/4096);
                area+=events[std::size_t(h-p.floor_ticks)];ticks+=area;
            }
        }
    }catch(const std::exception&){return {};}
    if(!p.valid())return {};
    return p;
}
}
