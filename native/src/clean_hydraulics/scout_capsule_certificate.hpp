#pragma once
#include "scout_geo_lease.hpp"
#include "scout_dependencies.hpp"
#include "scout_support_world.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <vector>

namespace sandbox::clean_hydraulics {
// A tighter conservative capsule proof. The existing 0.001 field guard
// and 0.027 swept radius are unchanged. Subdivision adds precision,
// not a smaller geometric clearance or a sample-based positive result.
using CapsulePoint = std::array<double,3>;
inline CapsulePoint cap_sub(const CapsulePoint& a,const CapsulePoint& b){
    return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};
}
inline double cap_dot(const CapsulePoint& a,const CapsulePoint& b){
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
inline double cap_norm(const CapsulePoint& a){return std::sqrt(cap_dot(a,a));}
inline bool cap_finite(const CapsulePoint& p){
    return std::all_of(p.begin(),p.end(),[](double v){return std::isfinite(v);});
}
enum class CapsuleState { Free, Blocked, Inconclusive, Unknown, Limit };
enum class CapsuleContact { None, Supported, RecoverySupported, PenetrationRecovery, Unresolved };
struct CapsuleEvidence {
    CapsuleState capsule=CapsuleState::Unknown;
    CapsuleContact contact=CapsuleContact::None;
    std::size_t operations=0;
    bool eligible=false;
};
// Dyadic coordinates (1/256 native voxel) and the same guarded trilinear
// extrema calculation as GEO's 1/16 classifier. No point interpolation
// is used to assert a positive box.
struct CapsuleBox { std::array<int,3> lo{0,0,0},hi{256,256,256}; };
inline Bounds capsule_bounds(const FieldCell& field,const CapsuleBox& box,std::uint64_t rev){
    if(classify(field,Box{},rev).state==Geometry::Unknown)return {};
    double lo=std::numeric_limits<double>::infinity(),hi=-lo;
    for(int z:{box.lo[2],box.hi[2]})for(int x:{box.lo[0],box.hi[0]})for(int y:{box.lo[1],box.hi[1]}){
        double value=0;
        for(int dz=0;dz<2;++dz)for(int dx=0;dx<2;++dx)for(int dy=0;dy<2;++dy)
            value+=double(field.corners[dz*4+dx*2+dy])*double((dz?z:256-z)*(dx?x:256-x)*(dy?y:256-y))/16777216.0;
        lo=std::min(lo,value);hi=std::max(hi,value);
    }
    if(std::all_of(field.corners.begin(),field.corners.end(),[](float v){return v==0;}))return {Geometry::Solid,0,0};
    lo-=0.001;hi+=0.001;
    return {lo>0?Geometry::Free:hi<=0?Geometry::Solid:Geometry::Mixed,lo,hi};
}
// Closest-point candidate is used only to choose a separating axis or a
// strict intersection witness. Its optimality is never assumed for FREE.
inline int capsule_box_relation(const CapsulePoint& a,const CapsulePoint& b,const CapsuleBox& cell,double radius){
    CapsulePoint lo{},hi{},d=cap_sub(b,a);
    std::array<double,8> cuts{};std::size_t n=2;cuts[0]=0;cuts[1]=1;
    for(std::size_t axis=0;axis<3;++axis){
        lo[axis]=double(cell.lo[axis])/256;hi[axis]=double(cell.hi[axis])/256;
        if(d[axis]!=0)for(double bound:{lo[axis],hi[axis]}){
            const double t=(bound-a[axis])/d[axis];if(t>0&&t<1)cuts[n++]=t;
        }
    }
    for(std::size_t i=1;i<n;++i){const double v=cuts[i];std::size_t j=i;while(j&&cuts[j-1]>v){cuts[j]=cuts[j-1];--j;}cuts[j]=v;}
    CapsulePoint best{},closest{};double best2=std::numeric_limits<double>::infinity();
    const auto consider=[&](double t){
        CapsulePoint p{},q{};
        for(std::size_t i=0;i<3;++i){p[i]=a[i]+d[i]*t;q[i]=std::clamp(p[i],lo[i],hi[i]);}
        const auto v=cap_sub(p,q);const double dist=cap_dot(v,v);
        if(dist<best2){best2=dist;best=p;closest=q;}
    };
    for(std::size_t k=1;k<n;++k){
        const double l=cuts[k-1],h=cuts[k],m=(l+h)*0.5;
        double aa=0,bb=0;
        for(std::size_t i=0;i<3;++i){
            const double p=a[i]+d[i]*m;
            if(p<lo[i]||p>hi[i]){
                aa+=d[i]*d[i];bb+=d[i]*(a[i]-(p<lo[i]?lo[i]:hi[i]));
            }
        }
        consider(l);consider(h);
        if(aa>0)consider(std::clamp(-bb/aa,l,h));
    }
    const auto axis=cap_sub(best,closest);
    double box_max=0;
    for(std::size_t i=0;i<3;++i)box_max+=axis[i]*(axis[i]>0?hi[i]:lo[i]);
    const double gap=std::min(cap_dot(axis,a),cap_dot(axis,b))-box_max;
    // All coordinates in this calculation are root-local; the strict
    // arithmetic guards make boundary ambiguity remain intersecting.
    if(gap>radius*cap_norm(axis)+1e-10)return -1; // proved disjoint
    if(best2<radius*radius-1e-10)return 1; // actual interior point witness
    return 0;
}
template<class Provider> CapsuleEvidence scout_capsule_certificate(Provider&& get,
    const CapsulePoint& start,const CapsulePoint& end,bool contact,bool recovery,
    const CapsulePoint& contact_normal,std::uint64_t rev,std::size_t budget){
    CapsuleEvidence out;
    if(!budget||budget>256||!cap_finite(start)||!cap_finite(end)||!cap_finite(contact_normal))return out;
    constexpr double radius=0.027,physical_radius=0.025,field_guard=0.001;
    DependencyRoot lo{},hi{};
    for(std::size_t i=0;i<3;++i){
        const double l=std::floor(std::min(start[i],end[i])-radius-1e-8-((contact||recovery)&&i==1?0.25:0.0));
        const double h=std::floor(std::max(start[i],end[i])+radius+1e-8);
        if(l<double(std::numeric_limits<std::int32_t>::min())||h>=double(std::numeric_limits<std::int32_t>::max())||h-l>4)return out;
        lo[i]=static_cast<std::int32_t>(l);hi[i]=static_cast<std::int32_t>(h);
    }
    // Read every root of the closed outer enclosure, even blocked pieces.
    // All reads use the same exact dependency provider.
    std::map<DependencyRoot,FieldCell> fields;
    bool affine=true,first=true;CapsulePoint gradient{};double anchor=0;
    for(std::int64_t z=lo[2];z<=hi[2];++z)for(std::int64_t x=lo[0];x<=hi[0];++x)for(std::int64_t y=lo[1];y<=hi[1];++y){
        if(out.operations==budget){out.capsule=CapsuleState::Limit;return out;}
        ++out.operations;
        const DependencyRoot root{static_cast<std::int32_t>(x),static_cast<std::int32_t>(y),static_cast<std::int32_t>(z)};
        const auto f=get(root);if(classify(f,Box{},rev).state==Geometry::Unknown)return out;
        fields.emplace(root,f);
        const double c=f.corners[0];
        const CapsulePoint g{double(f.corners[2])-c,double(f.corners[1])-c,double(f.corners[4])-c};
        for(int dz=0;dz<2;++dz)for(int dx=0;dx<2;++dx)for(int dy=0;dy<2;++dy)
            if(double(f.corners[dz*4+dx*2+dy])!=c+dx*g[0]+dy*g[1]+dz*g[2])affine=false;
        if(first){gradient=g;anchor=c;first=false;}
        if(g!=gradient||c!=anchor+g[0]*double(x-lo[0])+g[1]*double(y-lo[1])+g[2]*double(z-lo[2]))affine=false;
    }
    // Exact common affine field: the capsule's support-plane distance
    // attains its extrema at the segment endpoints plus/minus its radius.
    // Supported contact uses the actual physical sphere (0.025) AND
    // proves the entire padded shell contains only this one support plane.
    // A truly penetrated sphere is NEVER a certified route segment.
    if(affine){
        const CapsulePoint origin{double(lo[0]),double(lo[1]),double(lo[2])};
        const double a=anchor+cap_dot(gradient,cap_sub(start,origin));
        const double b=anchor+cap_dot(gradient,cap_sub(end,origin));
        const double norm=cap_norm(gradient),minimum=std::min(a,b),maximum=std::max(a,b);
        if(minimum-norm*radius>field_guard+1e-10)out.capsule=CapsuleState::Free;
        else if(minimum-norm*radius<-field_guard-1e-10)out.capsule=CapsuleState::Blocked;
        else out.capsule=CapsuleState::Inconclusive;
        if(!contact&&!recovery){out.eligible=out.capsule==CapsuleState::Free;return out;}
        out.contact=CapsuleContact::Unresolved;
        if(norm<=0.001||gradient[1]<=0.001||minimum<=field_guard)return out;
        const double nlen=cap_norm(contact_normal);
        const bool aligned=nlen>0.9&&cap_dot(gradient,contact_normal)/(norm*nlen)>=0.999999;
        // Support must actually be near the sphere, not inferred from a
        // distant plane. Preserve the existing C5 0.25 support probe.
        const bool near=maximum/norm<=radius+1e-10&&maximum-gradient[1]*0.25<-field_guard;
        const bool physical_clear=minimum-norm*physical_radius>field_guard+1e-10;
        if(recovery&&b>=a+1e-10&&minimum-norm*physical_radius<-field_guard) {
            out.contact=CapsuleContact::PenetrationRecovery;return out;
        }
        if(near&&aligned&&physical_clear&&(!recovery||b>=a)){
            out.contact=recovery?CapsuleContact::RecoverySupported:CapsuleContact::Supported;
            out.eligible=true;
        }
        return out;
    }
    // Non-affine: adaptively cover the actual sphere capsule. Splitting
    // can only reduce over-coverage; mixed/uncertain regions never pass.
    bool unknown=false;
    for(const auto& item:fields){
        const auto& root=item.first;const auto& f=item.second;
        CapsulePoint a{},b{};for(std::size_t i=0;i<3;++i){a[i]=start[i]-root[i];b[i]=end[i]-root[i];}
        std::vector<CapsuleBox> stack;stack.push_back({});
        while(!stack.empty()){
            if(out.operations==budget){out.capsule=CapsuleState::Limit;return out;}
            ++out.operations;
            const auto box=stack.back();stack.pop_back();
            const int relation=capsule_box_relation(a,b,box,radius);
            if(relation<0)continue;
            const auto bounds=capsule_bounds(f,box,rev);
            if(bounds.state==Geometry::Free)continue;
            if(bounds.state==Geometry::Unknown)return out;
            if(bounds.state==Geometry::Solid&&relation>0){out.capsule=CapsuleState::Blocked;return out;}
            std::size_t axis=0;
            for(std::size_t i=1;i<3;++i)if(box.hi[i]-box.lo[i]>box.hi[axis]-box.lo[axis])axis=i;
            if(box.hi[axis]-box.lo[axis]<=1){unknown=true;continue;}
            auto left=box,right=box;const int mid=(box.lo[axis]+box.hi[axis])/2;
            left.hi[axis]=mid;right.lo[axis]=mid;stack.push_back(right);stack.push_back(left);
        }
    }
    out.capsule=unknown?CapsuleState::Inconclusive:CapsuleState::Free;
    out.contact=contact||recovery?CapsuleContact::Unresolved:CapsuleContact::None;
    out.eligible=out.capsule==CapsuleState::Free&&!contact&&!recovery;
    return out;
}
}
