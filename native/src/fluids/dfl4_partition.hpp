#pragma once
// DFL4-C: transient connected-domain partition after a VoxelTools CSG edit.
// Geometry-only SDF samples, no long-lived voxel ownership, no fluid ticks.
#include "dfl4_domain.hpp"
#include <array>
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include <optional>
namespace sandbox::fluids {
struct PartitionComponent {
    CapacityCurve capacity;
    std::vector<DomainFootprint> slices;
    double center_x=0,center_z=0;
    std::size_t cells=0;
};
struct LocalPartition {
    std::string state="not_checked";
    std::vector<PartitionComponent> components;
    Litres total_capacity=0;
    std::size_t sdf_probes=0,old_wet_cells=0;
    bool known() const {return state=="connected" || state=="split";}
};
struct PartitionKey {
    int x=0,y=0,z=0;
    bool operator<(const PartitionKey& b) const {
        return std::tie(x,y,z)<std::tie(b.x,b.y,b.z);
    }
};
template<class PostSdf>
LocalPartition partition_old_wet_footprint(
        const std::vector<DomainFootprint>& old_slices,
        double origin_x,double origin_z,double bottom,double spacing,
        double current_head,std::size_t max_cells,PostSdf&& post) {
    ensure(spacing>=0.35 && spacing<=1.5 &&
           max_cells>=32 && max_cells<=8192 &&
           std::isfinite(origin_x)&&std::isfinite(origin_z)&&
           std::isfinite(bottom)&&std::isfinite(current_head),
           "invalid partition SDF geometry inputs");
    LocalPartition out;
    struct Cell {double x=0,y=0,z=0,sdf=0; Litres volume=0;};
    std::map<PartitionKey,Cell> cells;
    auto key=[&](double x,double y,double z)->PartitionKey {
        return {
            static_cast<int>(std::llround((x-origin_x)/spacing)),
            static_cast<int>(std::llround((y-bottom)/spacing-0.5)),
            static_cast<int>(std::llround((z-origin_z)/spacing))
        };
    };
    for(const auto& layer:old_slices) {
        if(layer.head>current_head+spacing*0.5)break;
        const double y=layer.head-spacing*0.5;
        for(const auto& [x,z]:layer.centers_xz) {
            ++out.old_wet_cells;
            if(out.old_wet_cells>max_cells) {
                out.state="partition_cell_budget";
                return out;
            }
            double value=0;
            ++out.sdf_probes;
            if(!post(x,y,z,value)) {
                out.state="partition_unknown";
                return out;
            }
            if(value<=0.16)continue;
            const auto id=key(x,y,z);
            const Litres voxel=static_cast<Litres>(std::llround(
                spacing*spacing*spacing*1000.0*
                std::clamp(0.5+value/(spacing*1.3),0.0,1.0)));
            if(voxel<=0)continue;
            cells.emplace(id,Cell{x,y,z,value,voxel});
        }
    }
    if(cells.empty()) {
        out.state="partition_all_solid";
        return out;
    }
    constexpr std::array<PartitionKey,6> offsets={{
        {1,0,0},{-1,0,0},{0,1,0},
        {0,-1,0},{0,0,1},{0,0,-1}
    }};
    std::set<PartitionKey> visited;
    for(const auto& [seed_id,seed]:cells) {
        (void)seed;
        if(visited.contains(seed_id))continue;
        std::map<int,DomainFootprint> levels;
        std::map<int,Litres> slice_volume;
        std::deque<PartitionKey> queue;
        queue.push_back(seed_id);
        visited.insert(seed_id);
        std::size_t count=0;
        double sum_x=0,sum_z=0;
        while(!queue.empty()) {
            const auto at=queue.front();
            queue.pop_front();
            const auto& node=cells.at(at);
            ++count;sum_x+=node.x;sum_z+=node.z;
            auto& layer=levels[at.y];
            layer.head=bottom+(at.y+1)*spacing;
            layer.centers_xz.emplace_back(node.x,node.z);
            slice_volume[at.y]=checked_sum(slice_volume[at.y],
                                            node.volume);
            for(const auto& delta:offsets) {
                const PartitionKey next{
                    at.x+delta.x,at.y+delta.y,at.z+delta.z};
                if(!cells.contains(next) || visited.contains(next))
                    continue;
                const auto& neighbor=cells.at(next);
                double between=0;
                ++out.sdf_probes;
                if(!post((node.x+neighbor.x)*0.5,
                         (node.y+neighbor.y)*0.5,
                         (node.z+neighbor.z)*0.5,between)) {
                    out.state="partition_edge_unknown";
                    return out;
                }
                if(between<=0.16)continue;
                visited.insert(next);
                queue.push_back(next);
            }
        }
        if(count<2) {
            out.state="partition_unresolved_tiny_component";
            return out;
        }
        std::vector<CapacityPoint> capacity{{bottom,0}};
        std::vector<DomainFootprint> footprints;
        Litres running=0;
        for(auto& [level,footprint]:levels) {
            running=checked_sum(running,slice_volume.at(level));
            if(running<=capacity.back().litres)continue;
            capacity.push_back({footprint.head,running});
            footprint.connected_volume=running;
            footprints.push_back(std::move(footprint));
        }
        if(capacity.size()<2) {
            out.state="partition_zero_capacity";
            return out;
        }
        out.total_capacity=checked_sum(out.total_capacity,running);
        out.components.push_back({
            CapacityCurve(std::move(capacity)),
            std::move(footprints),sum_x/count,sum_z/count,count
        });
    }
    out.state=out.components.size()==1?"connected":"split";
    return out;
}
struct PartitionAllocation {
    std::vector<Litres> assigned;
    Litres displacement=0;
    bool valid=false;
};
// Split the ORIGINAL integer volume without introducing a virtual source.
// All descendants initially share the pre-separation hydraulic head;
// rounding remainders are distributed deterministically by owner order.
inline PartitionAllocation apportion_partition(
        const LocalPartition& partition,Litres original) {
    ensure(original>=0,"negative owned mass in partition");
    PartitionAllocation allocation;
    if(!partition.known() || partition.components.empty())return allocation;
    const auto& components=partition.components;
    const Litres owned=std::min(original,partition.total_capacity);
    allocation.displacement=original-owned;
    double low=components.front().capacity.points.front().head_m;
    double high=components.front().capacity.points.back().head_m;
    for(const auto& part:components) {
        low=std::min(low,part.capacity.points.front().head_m);
        high=std::max(high,part.capacity.points.back().head_m);
    }
    for(int i=0;i<64;++i) {
        const double mid=(low+high)*0.5;
        Litres total=0;
        for(const auto& part:components)
            total=checked_sum(total,part.capacity.volume_at(mid));
        if(total>=owned)high=mid;
        else low=mid;
    }
    allocation.assigned.reserve(components.size());
    Litres sum=0;
    for(const auto& part:components) {
        const Litres v=part.capacity.volume_at(high);
        allocation.assigned.push_back(v);
        sum=checked_sum(sum,v);
    }
    while(sum>owned) {
        bool progressed=false;
        for(auto& v:allocation.assigned) {
            if(v>0 && sum>owned) {--v;--sum;progressed=true;}
        }
        if(!progressed)return allocation;
    }
    while(sum<owned) {
        bool progressed=false;
        for(std::size_t i=0;i<allocation.assigned.size();++i) {
            const auto max=components[i].capacity.maximum();
            if(allocation.assigned[i]<max && sum<owned) {
                ++allocation.assigned[i];++sum;progressed=true;
            }
        }
        if(!progressed)return allocation;
    }
    allocation.valid=true;
    return allocation;
}
} // namespace sandbox::fluids
