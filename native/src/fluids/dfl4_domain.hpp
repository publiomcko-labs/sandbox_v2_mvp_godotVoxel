#pragma once
// DFL4-C: event-triggered, bounded SDF geometric certificate.
// This is NOT a fluid cellular solver/terrain streamer. No cell owns mass,
// advances water, or ticks: samples exist only while certifying a finite
// connected air domain at one authoritative terrain revision.
#include "transport_core.hpp"
#include <array>
#include <cmath>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#include <limits>

namespace sandbox::fluids {
struct DomainCell {
    int x=0,y=0,z=0;
    bool operator<(const DomainCell& b) const {
        return std::tie(x,y,z)<std::tie(b.x,b.y,b.z);
    }
};
struct DomainFootprint {
    double head=0;
    Litres connected_volume=0;
    std::vector<std::pair<double,double>> centers_xz;
};
struct DomainCertificate {
    std::string state="not_started";
    std::vector<CapacityPoint> capacity;
    std::vector<DomainFootprint> slices;
    double bottom_m=0,top_m=0,spill_head_m=0;
    bool unknown=false,open_boundary=false,source_aperture=false;
    std::size_t sdf_probes=0,connected_cells=0;
    // One bounded, revisioned connected air component only up to the
    // current physical water head. This is a geometric certificate, not
    // a lattice of liquid state or an active solver.
    std::vector<DomainCell> wet_connected_cells;
    double wet_survey_top_m=0;
    // Revisioned, bounded air midpoints through the first outward
    // sill. Geometry metadata only: no owner, parcels or fluid cells.
    std::vector<std::array<double,3>> spill_frontier;
    // The actual directed SDF-known crossing of the surveyed boundary:
    // inside x/y/z and outside x/y/z. No dry point owns water.
    std::vector<std::array<double,6>> spill_edges;
    bool certified() const {return capacity.size()>=2 && !unknown;}
};
// SDF sampler(x,y,z, sdf) is true only for known authoritative terrain;
// source_cut(x,y,z) is true for the *known* causally owned upstream inlet.
// Other open boundaries cannot be assumed solid or used to fabricate a basin.
template<class Sampler,class SourceCut>
DomainCertificate survey_local_domain(
        double anchor_x,double anchor_z,double bottom,double upper,
        double spacing,int horizontal_radius,
        std::size_t max_cells,Sampler&& sample,SourceCut&& source_cut,
        double wet_head=std::numeric_limits<double>::infinity()) {
    ensure(spacing>=0.35 && spacing<=1.5 &&
           horizontal_radius>=3 && horizontal_radius<=24 &&
           max_cells>=64 && max_cells<=8192 &&
           std::isfinite(anchor_x) && std::isfinite(anchor_z) &&
           std::isfinite(bottom) && std::isfinite(upper) &&
           upper-bottom>=spacing,
           "invalid bounded SDF domain survey");
    DomainCertificate out;
    out.bottom_m=bottom;
    out.top_m=upper;
    out.spill_head_m=upper;
    out.capacity.push_back({bottom,0});
    const int levels=std::min(24,static_cast<int>(
        std::floor((upper-bottom)/spacing)));
    constexpr double clearance=0.16;
    const std::array<DomainCell,6> adj={
        DomainCell{1,0,0},DomainCell{-1,0,0},
        DomainCell{0,0,1},DomainCell{0,0,-1},
        DomainCell{0,1,0},DomainCell{0,-1,0}
    };
    auto world=[&](DomainCell c) {
        return std::array<double,3>{
            anchor_x+spacing*c.x,
            bottom+spacing*(static_cast<double>(c.y)+0.5),
            anchor_z+spacing*c.z};
    };
    std::map<DomainCell,double> sdf_cache;
    auto check=[&](DomainCell c,double& value)->bool {
        if(auto it=sdf_cache.find(c);it!=sdf_cache.end()) {
            value=it->second;return true;
        }
        const auto p=world(c);
        ++out.sdf_probes;
        if(!sample(p[0],p[1],p[2],value)) {
            out.unknown=true;
            out.state="domain_unknown";
            return false;
        }
        sdf_cache.emplace(c,value);
        return true;
    };
    const Litres full_voxel=static_cast<Litres>(
        std::llround(spacing*spacing*spacing*1000.0));
    for(int layer=0;layer<levels;++layer) {
        const auto height=bottom+spacing*(layer+1);
        std::set<DomainCell> visited;
        std::deque<DomainCell> queue;
        DomainCell seed{0,0,0};
        double seed_sdf=0;
        if(!check(seed,seed_sdf))return out;
        if(seed_sdf<=clearance) {
            out.state="domain_seed_solid";
            return out;
        }
        queue.push_back(seed);
        visited.insert(seed);
        bool breached=false;
        while(!queue.empty()) {
            if(visited.size()>max_cells) {
                out.state="domain_work_budget";
                out.open_boundary=true;
                return out;
            }
            const auto node=queue.front();queue.pop_front();
            const auto origin=world(node);
            for(const auto& d:adj) {
                const DomainCell next{node.x+d.x,node.y+d.y,node.z+d.z};
                if(next.y<0 || next.y>layer || visited.contains(next))
                    continue;
                const auto dest=world(next);
                if(source_cut(dest[0],dest[1],dest[2])) {
                    out.source_aperture=true;
                    continue;
                }
                double next_sdf=0;
                if(!check(next,next_sdf))return out;
                if(next_sdf<=clearance)continue;
                const bool outside=std::abs(next.x)>horizontal_radius ||
                                   std::abs(next.z)>horizontal_radius;
                double middle=0;
                ++out.sdf_probes;
                if(!sample((origin[0]+dest[0])*0.5,
                           (origin[1]+dest[1])*0.5,
                           (origin[2]+dest[2])*0.5,middle)) {
                    out.unknown=true;
                    out.state="domain_edge_unknown";
                    return out;
                }
                if(middle<=clearance)continue;
                if(outside) {
                    // Two air *centres* separated by solid are NOT an
                    // open spill corridor. Only the certified midpoint
                    // can register a real open boundary.
                    breached=true;
                    if(out.spill_frontier.size()<64) {
                        out.spill_frontier.push_back({
                            (origin[0]+dest[0])*0.5,
                            (origin[1]+dest[1])*0.5,
                            (origin[2]+dest[2])*0.5});
                        out.spill_edges.push_back({
                            origin[0],origin[1],origin[2],
                            dest[0],dest[1],dest[2]});
                    }
                    continue;
                }
                visited.insert(next);
                queue.push_back(next);
            }
        }
        if(breached && layer==0) {
            // An opening at the very first vertical slice has NO
            // measured lower closed contour and therefore no proven
            // saddle or finite depression. Do not invent capacity for
            // an unbounded air region at the survey floor.
            out.open_boundary=true;
            out.state="domain_unbounded_at_floor";
            return out;
        }
        // Only a new opening ABOVE independently bounded lower
        // contours can certify a transition to the outside domain.
        // Integrate the bounded cells up to that measured opening.
        Litres volume=0;
        DomainFootprint footprint;
        footprint.head=height;
        for(const auto& cell:visited) {
            double v=sdf_cache.at(cell);
            const auto weight=std::clamp(
                0.5+v/(spacing*1.3),0.0,1.0);
            const Litres litres=static_cast<Litres>(
                std::llround(static_cast<double>(full_voxel)*weight));
            volume=checked_sum(volume,litres);
            if(cell.y==layer && v>clearance) {
                const auto p=world(cell);
                footprint.centers_xz.emplace_back(p[0],p[2]);
            }
        }
        out.connected_cells=std::max(out.connected_cells,visited.size());
        if(height<=wet_head+spacing*0.35) {
            out.wet_connected_cells.assign(
                visited.begin(),visited.end());
            out.wet_survey_top_m=height;
        }
        if(volume>out.capacity.back().litres) {
            out.capacity.push_back({height,volume});
            footprint.connected_volume=volume;
            out.slices.push_back(std::move(footprint));
        }
        if(breached) {
            out.open_boundary=true;
            // Centre-to-centre edge at y=(layer centre), plus clearance,
            // is the observed physical saddle. The capacity reaches the
            // full layer top, allowing real head pressure over the lip.
            out.spill_head_m=height-spacing*0.5+0.10;
            out.state="domain_spill_boundary";
            break;
        }
    }
    if(out.capacity.size()<2) {
        if(out.state=="not_started")out.state="domain_zero_capacity";
        return out;
    }
    out.top_m=out.capacity.back().head_m;
    out.state=out.open_boundary?"domain_spill_known":
              "domain_bounded_closed";
    return out;
}
} // namespace sandbox::fluids
