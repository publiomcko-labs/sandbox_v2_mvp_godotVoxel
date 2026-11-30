#pragma once
// DFL4-R: event-only, bounded SDF proof for an annex connected to an existing
// finite owner. Sparse cells describe geometry, never store or tick litres.
#include "transport_core.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
namespace sandbox::fluids {
struct AnnexCell {
    int x=0,y=0,z=0;
    bool operator<(const AnnexCell& b)const{
        return std::tie(x,y,z)<std::tie(b.x,b.y,b.z);
    }
};
struct AnnexSurvey {
    std::string state="not_surveyed";
    std::map<AnnexCell,Litres> new_air;
    std::size_t probes=0;
    bool source_connected=false,unknown=false,open_boundary=false;
    bool certified()const{
        return state=="connected_annex" && source_connected &&
            !unknown && !open_boundary && !new_air.empty();
    }
};
// SourceMask identifies the initial finite owner's *already accounted*
// geometry. This is an overlap guard, never a substitute for SDF evidence.
template<class Sdf,class SourceMask>
AnnexSurvey survey_connected_annex(
        double x,double y,double z,double head,Sdf&& sdf,
        SourceMask&& original,std::size_t max_cells=8192,
        double spacing=0.75,int radius=12) {
    AnnexSurvey out;
    if(!std::isfinite(head)||head<=y||spacing<0.35||
       spacing>1.5||radius<3||radius>24||
       max_cells<64||max_cells>8192) {
        out.state="invalid_survey";return out;
    }
    auto quant=[&](double a,double b,double c)->AnnexCell {
        return {static_cast<int>(std::llround(a/spacing)),
                static_cast<int>(std::llround(b/spacing)),
                static_cast<int>(std::llround(c/spacing))};
    };
    auto point=[&](AnnexCell c)->std::array<double,3>{
        return {c.x*spacing,c.y*spacing,c.z*spacing};
    };
    const AnnexCell seed=quant(x,y,z);
    const double lower=std::min(y-2.25,head-8.0);
    constexpr double minimum_air=0.16;
    const std::array<AnnexCell,6> neighbors={{
        {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}
    }};
    std::map<AnnexCell,double> tested;
    auto known_air=[&](AnnexCell c,bool& air)->bool{
        if(const auto i=tested.find(c);i!=tested.end()){
            air=i->second>minimum_air;return true;
        }
        const auto p=point(c);
        double value=0; ++out.probes;
        if(!sdf(p[0],p[1],p[2],value)){
            out.unknown=true;return false;
        }
        tested.emplace(c,value);
        air=value>minimum_air;
        return true;
    };
    bool air=false;
    if(!known_air(seed,air)){out.state="annex_unknown";return out;}
    if(!air){out.state="annex_seed_solid";return out;}
    std::set<AnnexCell> visited{seed};
    std::deque<AnnexCell> queue{seed};
    const Litres full=static_cast<Litres>(
        std::llround(spacing*spacing*spacing*1000.0));
    while(!queue.empty()){
        if(visited.size()>max_cells){
            out.state="annex_work_budget";return out;
        }
        const auto c=queue.front();queue.pop_front();
        const auto p=point(c);
        const double value=tested.at(c);
        if(!original(p[0],p[1],p[2])){
            const Litres capacity=static_cast<Litres>(std::llround(
                full*std::clamp(0.5+value/(spacing*1.3),0.0,1.0)));
            if(capacity>0)out.new_air.emplace(c,capacity);
        }else {
            out.source_connected=true;
            continue;
        }
        for(const auto& d:neighbors){
            const AnnexCell n{c.x+d.x,c.y+d.y,c.z+d.z};
            if(visited.contains(n))continue;
            const auto q=point(n);
            if(q[1]>=head-0.16||q[1]<lower)continue;
            bool clear=false;
            if(!known_air(n,clear)){
                out.state="annex_unknown";return out;
            }
            if(!clear)continue;
            // A grid jump through rock is not a physical connection.
            double mid=0; ++out.probes;
            if(!sdf((p[0]+q[0])*0.5,
                    (p[1]+q[1])*0.5,
                    (p[2]+q[2])*0.5,mid)){
                out.unknown=true;out.state="annex_unknown";return out;
            }
            if(mid<=minimum_air)continue;
            if(original(q[0],q[1],q[2])){
                out.source_connected=true;
                continue; // source domain is already owned and may be huge
            }
            if(std::abs(n.x-seed.x)>radius ||
               std::abs(n.z-seed.z)>radius ||
               q[1]<lower+spacing*0.1) {
                out.open_boundary=true;
                out.state="annex_open_lower_or_lateral_boundary";
                return out;
            }
            visited.insert(n);queue.push_back(n);
        }
    }
    out.state=out.source_connected?"connected_annex":"separate_depression";
    return out;
}
// Add only newly SDF-certified non-overlapping local voxels to existing
// owner's monotone C(h). No volume is credited to the integer ledger.
inline CapacityCurve enlarged_annex_curve(
        const CapacityCurve& existing,
        const std::map<AnnexCell,Litres>& previous,
        const AnnexSurvey& survey,double spacing=0.75) {
    ensure(survey.certified(),"unknown/open annex cannot resize owner");
    // Integrate each measured SDF layer over its *vertical volume*.
    // Crediting the full cell at its centre (the retired implementation)
    // made C(h) jump discontinuously and could make its very first
    // bottom knot positive for deep excavations below the initial floor.
    std::map<double,Litres> layer_delta;
    for(const auto& [cell,volume]:survey.new_air){
        const auto it=previous.find(cell);
        const Litres old=it==previous.end()?0:it->second;
        if(volume>old) {
            const double centre=cell.y*spacing;
            layer_delta[centre]=checked_sum(
                layer_delta[centre],volume-old);
        }
    }
    if(layer_delta.empty())return existing;
    std::vector<double> levels;
    levels.reserve(existing.points.size()+layer_delta.size()*2);
    for(const auto& knot:existing.points)levels.push_back(knot.head_m);
    for(const auto& [centre,volume]:layer_delta) {
        (void)volume;
        levels.push_back(centre-spacing*0.5);
        levels.push_back(centre+spacing*0.5);
    }
    std::sort(levels.begin(),levels.end());
    levels.erase(std::unique(levels.begin(),levels.end()),levels.end());
    ensure(levels.size()<=256,"annex local capacity knot budget");
    std::vector<CapacityPoint> revised;
    revised.reserve(levels.size());
    for(const auto h:levels) {
        Litres addition=0;
        for(const auto& [centre,volume]:layer_delta) {
            const double f=std::clamp(
                (h-(centre-spacing*0.5))/spacing,0.0,1.0);
            const Litres partly=static_cast<Litres>(
                std::llround(static_cast<double>(volume)*f));
            addition=checked_sum(addition,partly);
        }
        const Litres total=checked_sum(
            existing.volume_at(h),addition);
        if(revised.empty()||total>revised.back().litres)
            revised.push_back({h,total});
    }
    ensure(revised.size()>=2 &&
           revised.front().litres==0,
           "annex must keep zero-volume lower bound");
    return CapacityCurve(std::move(revised));
}
} // namespace sandbox::fluids
