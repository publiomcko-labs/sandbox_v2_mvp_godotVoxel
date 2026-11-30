#pragma once
// DFL4-B: pre-edit virtual CSG certificate using the same signed-distance
// min/max semantics as the VoxelTools gameplay brush. Geometry-only preview,
// NOT a second voxel streamer or writable source of terrain.
#include "dfl4_domain.hpp"
#include <cmath>
#include <cstdint>
#include <utility>
namespace sandbox::fluids {
struct VirtualBrush {
    double x=0,y=0,z=0,radius=1.5;
    bool add=false;
    void audit() const {
        ensure(radius>=0.5 && radius<=8.0 &&
               std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z),
               "invalid CSG preview brush");
    }
};
template<class SourceSampler>
class VirtualPostEditSdf {
    SourceSampler sample_original_;
    VirtualBrush brush_;
public:
    VirtualPostEditSdf(SourceSampler sample,VirtualBrush brush)
        :sample_original_(std::move(sample)),brush_(brush) {
        brush_.audit();
    }
    bool operator()(double x,double y,double z,double& value) const {
        double original=0;
        if(!sample_original_(x,y,z,original))return false;
        const double distance=std::sqrt((x-brush_.x)*(x-brush_.x)+
                                        (y-brush_.y)*(y-brush_.y)+
                                        (z-brush_.z)*(z-brush_.z));
        const double signed_sphere=distance-brush_.radius;
        value=brush_.add?std::min(original,signed_sphere):
                         std::max(original,-signed_sphere);
        return true;
    }
};
struct CapacityDisplacement {
    Litres owned=0,post_capacity=0,required_relocation=0;
    bool known=false;
    bool fits_without_transfer() const {
        return known && owned<=post_capacity;
    }
};
inline CapacityDisplacement classify_capacity_displacement(
        Litres owned,const DomainCertificate& post) {
    ensure(owned>=0,"negative finite owned litres");
    CapacityDisplacement out;
    out.owned=owned;
    out.known=post.certified();
    if(!out.known)return out;
    out.post_capacity=post.capacity.back().litres;
    out.required_relocation=std::max<Litres>(
        0,owned-out.post_capacity);
    return out;
}
} // namespace sandbox::fluids
