#pragma once
// DFL4-C: event-triggered, bounded SDF geometric certificate.
// This is NOT a fluid cellular solver/terrain streamer. No cell owns mass,
// advances water, or ticks: samples exist only while certifying a finite
// connected air domain at one authoritative terrain revision.
#include "transport_core.hpp"
#include <array>
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#include <limits>
#include <memory>
#include <initializer_list>

namespace sandbox::fluids {
struct DomainCell {
    int x=0,y=0,z=0;
    bool operator<(const DomainCell& b) const {
        return std::tie(x,y,z)<std::tie(b.x,b.y,b.z);
    }
};
// Identical vertical bands retain their exact individual heads and volumes,
// but share immutable column storage. Copy-on-write protects edit/remap and
// union construction. This is geometry metadata, never another mass owner.
class FootprintColumns {
public:
    using Storage=std::vector<std::pair<double,double>>;
    using iterator=Storage::iterator;
    using const_iterator=Storage::const_iterator;
    FootprintColumns()=default;
    FootprintColumns(std::initializer_list<Storage::value_type> init):
        data_(std::make_shared<Storage>(init)){}
    explicit FootprintColumns(Storage values):
        data_(std::make_shared<Storage>(std::move(values))){}
    const Storage& read()const{
        static const Storage empty;
        return data_?*data_:empty;
    }
    operator const Storage&()const{return read();}
    bool empty()const{return read().empty();}
    std::size_t size()const{return read().size();}
    const Storage::value_type& operator[](std::size_t i)const{return read()[i];}
    const_iterator begin()const{return read().begin();}
    const_iterator end()const{return read().end();}
    iterator begin(){return write().begin();}
    iterator end(){return write().end();}
    void push_back(const Storage::value_type& value){write().push_back(value);}
    void push_back(Storage::value_type&& value){write().push_back(std::move(value));}
    void reserve(std::size_t n){write().reserve(n);}
    void clear(){data_.reset();}
    const Storage::value_type& front()const{return read().front();}
    const Storage::value_type& back()const{return read().back();}
    template<class... Args> void emplace_back(Args&&... args){
        write().emplace_back(std::forward<Args>(args)...);
    }
    template<class It> iterator insert(iterator at,It first,It last){
        return write().insert(at,first,last);
    }
    iterator erase(iterator first,iterator last){return write().erase(first,last);}
    bool operator==(const FootprintColumns& other)const{
        return data_==other.data_||read()==other.read();
    }
    bool shares_storage(const FootprintColumns& other)const{return data_==other.data_;}
    void share_if_equal(const FootprintColumns& other){
        if(*this==other)data_=other.data_;
    }
private:
    Storage& write(){
        if(!data_)data_=std::make_shared<Storage>();
        else if(data_.use_count()!=1)data_=std::make_shared<Storage>(*data_);
        return *data_;
    }
    std::shared_ptr<Storage> data_;
};
struct DomainFootprint {
    double head=0;
    Litres connected_volume=0;
    FootprintColumns centers_xz;
};
// A known crossing of a local geometric partition; never a wall or a
// physical sill. Both endpoint samples and the crossing are SDF-known.
// A hydraulic transfer additionally requires a revisioned wet section.
struct DomainInterfaceFace {
    std::array<double,3> inside{},outside{};
    double low_m=0,high_m=0;
};
// A physical exterior column is not retained volume. Its lower cut
// was independently connected to a proved crest/drop/section; reuse
// only with a continuous SDF connection and the same terrain revision.
struct DomainPhysicalEscapeWitness {
    double cut_m=0;
    std::uint64_t revision=0;
};
struct DomainCertificate {
    std::string state="not_started";
    std::vector<CapacityPoint> capacity;
    std::vector<DomainFootprint> slices;
    double bottom_m=0,top_m=0,spill_head_m=0;
    bool unknown=false,open_boundary=false,source_aperture=false;
    bool physical_sill=false; // sampled rock crest, never the survey radius
    bool virtual_partition=false;
    std::vector<DomainInterfaceFace> virtual_faces;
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
    // Survey-exit edge causally connected through the proven rock crest.
    // Corresponding 1:1 to spill_edges. Its outer end is outside the
    // bounded pond component; it is NOT a physical sill by itself.
    std::vector<std::array<double,6>> spill_exits;
    // Geometrically connected SDF-sampled chain from pond to exterior.
    // Must be reproved at the actual flowing water surface before emission.
    std::vector<std::vector<std::array<double,3>>> spill_paths;
    std::map<std::pair<double,double>,DomainPhysicalEscapeWitness> physical_escape_columns;
    bool certified() const {
        return capacity.size()>=2 && !unknown &&
               (!open_boundary || physical_sill || virtual_partition);
    }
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
        std::map<DomainCell,DomainCell> predecessor;
        std::vector<std::pair<DomainCell,DomainCell>> outside_crossings;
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
                    if(outside_crossings.size()<64)
                        outside_crossings.emplace_back(node,next);
                    continue;
                }
                visited.insert(next);
                predecessor[next]=node;
                queue.push_back(next);
            }
        }
        if(breached && layer==0) {
            // No lower closed contour: an open slope is a reach, not a
            // fabricated finite reservoir at the sample window.
            out.open_boundary=true;
            out.state="domain_unbounded_at_floor";
            return out;
        }
        if(breached) {
            // The survey radius is only a work horizon, NOT a spill sill.
            // Backtrace causally connected air to a sample-window exit,
            // then prove an interior crest: air over the earlier pond,
            // air over a newly solid-supported lip, with both edge and
            // midpoint SDF positive at the prospective overflow height.
            // Each escape path must clear its HIGHEST supported rock crest:
            // hydraulic min-max saddle, never the first/minimum bump.
            // Select the lowest bottleneck among genuinely SDF-open exits.
            // Choosing a near-source low crest prematurely activated B
            // inside its own old wet footprint (GPU R4 false C=121 L).
            double minimum_sill=std::numeric_limits<double>::infinity();
            std::vector<std::array<double,6>> crossings;
            std::vector<std::array<double,6>> exits;
            std::vector<std::vector<std::array<double,3>>> paths;
            for(const auto& [inside,outside]:outside_crossings) {
                std::vector<DomainCell> chain;
                DomainCell cursor=inside;
                chain.push_back(cursor);
                while(!(cursor.x==seed.x &&cursor.y==seed.y &&
                         cursor.z==seed.z)) {
                    const auto it=predecessor.find(cursor);
                    if(it==predecessor.end())break;
                    cursor=it->second;
                    chain.push_back(cursor);
                    if(chain.size()>max_cells+1)break;
                }
                std::reverse(chain.begin(),chain.end());
                // The actual measured exit is the last directed edge,
                // not a vertex registered into the bounded component.
                chain.push_back(outside);
                double controlling_sill=
                    -std::numeric_limits<double>::infinity();
                std::array<double,6> controlling_edge{};
                for(std::size_t k=1;k<chain.size();++k) {
                    const auto before=chain[k-1];
                    const auto after=chain[k];
                    if(before.y!=after.y)continue;
                    const auto b=world(before),a=world(after);
                    const double below_y=b[1]-spacing;
                    double lower_before=0,lower_after=0;
                    ++out.sdf_probes;
                    if(!sample(b[0],below_y,b[2],lower_before)) {
                        out.unknown=true;
                        out.state="domain_sill_unknown";
                        return out;
                    }
                    ++out.sdf_probes;
                    if(!sample(a[0],below_y,a[2],lower_after)) {
                        out.unknown=true;
                        out.state="domain_sill_unknown";
                        return out;
                    }
                    if(lower_before<=clearance ||
                       lower_after>clearance)continue;
                    double crest_above=0;
                    ++out.sdf_probes;
                    if(!sample(a[0],a[1],a[2],crest_above)) {
                        out.unknown=true;
                        out.state="domain_sill_unknown";
                        return out;
                    }
                    if(crest_above<=clearance)continue;
                    // Linear SDF crossing is an approximation of the
                    // VoxelTools solid lip at this local resolution.
                    const double div=crest_above-lower_after;
                    if(div<=1e-9)continue;
                    const double crest=std::clamp(
                        below_y+spacing*(-lower_after/div),
                        below_y,a[1]);
                    const double sill=crest+0.10;
                    if(sill>controlling_sill) {
                        controlling_sill=sill;
                        controlling_edge={
                            b[0],b[1],b[2],a[0],a[1],a[2]};
                    }
                }
                if(!std::isfinite(controlling_sill))continue;
                if(controlling_sill<minimum_sill-0.05) {
                    minimum_sill=controlling_sill;
                    crossings.clear();
                    exits.clear();
                    paths.clear();
                }
                if(controlling_sill<=minimum_sill+0.05) {
                    crossings.push_back(controlling_edge);
                    std::vector<std::array<double,3>> surveyed_path;
                    surveyed_path.reserve(chain.size());
                    for(const auto& cell:chain)
                        surveyed_path.push_back(world(cell));
                    paths.push_back(std::move(surveyed_path));
                    const auto boundary_inner=world(inside);
                    const auto boundary_outer=world(outside);
                    exits.push_back({
                        boundary_inner[0],boundary_inner[1],boundary_inner[2],
                        boundary_outer[0],boundary_outer[1],boundary_outer[2]});
                }
            }
            if(crossings.empty()) {
                out.open_boundary=true;
                out.state="domain_horizon_without_physical_sill";
                return out;
            }
            out.physical_sill=true;
            out.spill_head_m=minimum_sill;
            for(std::size_t k=0;k<crossings.size();++k) {
                if(out.spill_edges.size()>=32)break;
                const auto& crossing=crossings[k];
                out.spill_edges.push_back(crossing);
                out.spill_exits.push_back(exits[k]);
                out.spill_paths.push_back(std::move(paths[k]));
                out.spill_frontier.push_back({
                    (crossing[0]+crossing[3])*0.5,
                    (crossing[1]+crossing[4])*0.5,
                    (crossing[2]+crossing[5])*0.5});
            }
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
            // The head threshold is the separately measured rock crest,
            // never the radius or the last sampled centre height.
            out.state="domain_physical_spill_sill";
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
