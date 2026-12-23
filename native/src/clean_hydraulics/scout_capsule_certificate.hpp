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
    CapsuleState physical=CapsuleState::Inconclusive; // independently guarded 0.025 sphere
    bool support_normal=false;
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
// Trilinear polynomial in root-local coordinates. The mixed Taylor
// remainder is exact; the linear part is bounded over the *whole* capsule
// and separately over the clipped root AABB. Neither endpoints nor sampled
// gradients alone establish clearance. All field values retain the guard.
struct CapsulePolynomial {
    double c=0,x=0,y=0,z=0,xy=0,xz=0,yz=0,xyz=0;
    explicit CapsulePolynomial(const FieldCell& f){
        const auto& v=f.corners;
        c=v[0];x=double(v[2])-c;y=double(v[1])-c;z=double(v[4])-c;
        xy=double(v[3])-c-x-y;xz=double(v[6])-c-x-z;yz=double(v[5])-c-y-z;
        xyz=double(v[7])-c-x-y-z-xy-xz-yz;
    }
    double value(const CapsulePoint& p)const{
        return c+x*p[0]+y*p[1]+z*p[2]+xy*p[0]*p[1]+xz*p[0]*p[2]+yz*p[1]*p[2]+xyz*p[0]*p[1]*p[2];
    }
    CapsulePoint gradient(const CapsulePoint& p)const{
        return {x+xy*p[1]+xz*p[2]+xyz*p[1]*p[2],y+xy*p[0]+yz*p[2]+xyz*p[0]*p[2],z+xz*p[0]+yz*p[1]+xyz*p[0]*p[1]};
    }
    double remainder(const CapsulePoint& center,const CapsulePoint& extent)const{
        return std::abs(xy+xyz*center[2])*extent[0]*extent[1]+
            std::abs(xz+xyz*center[1])*extent[0]*extent[2]+
            std::abs(yz+xyz*center[0])*extent[1]*extent[2]+
            std::abs(xyz)*extent[0]*extent[1]*extent[2];
    }
};
struct CapsuleInterval { double lo=0,hi=0; bool intersects=false; };
inline CapsuleInterval cap_taylor_bounds(const CapsulePolynomial& f,const CapsulePoint& a,const CapsulePoint& b,double radius){
    CapsulePoint lo{},hi{},center{},extent{};
    for(std::size_t i=0;i<3;++i){
        lo[i]=std::max(0.0,std::min(a[i],b[i])-radius);
        hi[i]=std::min(1.0,std::max(a[i],b[i])+radius);
        if(lo[i]>hi[i])return {};
        center[i]=(lo[i]+hi[i])*0.5;extent[i]=(hi[i]-lo[i])*0.5;
    }
    const auto g=f.gradient(center);
    const double value=f.value(center),pa=cap_dot(g,cap_sub(a,center)),pb=cap_dot(g,cap_sub(b,center));
    const double linear_pad=radius*cap_norm(g);
    double box_pad=0;for(std::size_t i=0;i<3;++i)box_pad+=std::abs(g[i])*extent[i];
    const double rem=f.remainder(center,extent)+1e-8; // root-local FP guard in addition to SDF guard
    return {value+std::max(-box_pad,std::min(pa,pb)-linear_pad)-rem,
        value+std::min(box_pad,std::max(pa,pb)+linear_pad)+rem,true};
}
// Exact point witness can only reject. The chosen points are inside a
// constituent sphere of the capsule and the same root; lack of any witness
// is NOT clearance. Guarded negative SDF distinguishes real penetration
// from an obstruction solely in the padded shell.
inline bool cap_negative_point(const CapsulePolynomial& f,const CapsulePoint& a,const CapsulePoint& b,double radius,const CapsulePoint& normal){
    for(double t:{0.0,0.5,1.0}){
        CapsulePoint p{};for(std::size_t i=0;i<3;++i)p[i]=a[i]+(b[i]-a[i])*t;
        CapsulePoint clamped{};
        for(std::size_t i=0;i<3;++i)clamped[i]=std::clamp(p[i],0.0,1.0);
        const auto g=f.gradient(clamped);
        for(const auto& dir:{g,normal,CapsulePoint{0,1,0},CapsulePoint{0,0,0}}){
            const double n=cap_norm(dir);
            CapsulePoint q=p;
            if(n>0)for(std::size_t i=0;i<3;++i)q[i]-=radius*0.9999*dir[i]/n;
            bool inside=true;for(double v:q)inside=inside&&v>=0&&v<=1;
            if(inside&&cap_norm(cap_sub(q,p))<radius&&f.value(q)<-0.001-1e-8)return true;
        }
    }
    return false;
}
// Bound the normalized gradient over the complete swept outer AABB by
// the convex hull of a gradient interval box. A common upward normal
// cone retains the 0.999999 alignment criterion, even on curved SDF.
inline bool cap_normal_cone(const CapsulePolynomial& f,const CapsulePoint& a,const CapsulePoint& b,const CapsulePoint& normal,bool recovery){
    CapsulePoint lo{},hi{};
    for(std::size_t i=0;i<3;++i){
        lo[i]=std::max(0.0,std::min(a[i],b[i])-0.027);
        hi[i]=std::min(1.0,std::max(a[i],b[i])+0.027);
        if(lo[i]>hi[i])return true;
    }
    const double inf=std::numeric_limits<double>::infinity();
    CapsulePoint gl{inf,inf,inf},gh{-inf,-inf,-inf};
    for(double x:{lo[0],hi[0]})for(double y:{lo[1],hi[1]})for(double z:{lo[2],hi[2]}){
        const auto g=f.gradient({x,y,z});
        for(std::size_t i=0;i<3;++i){gl[i]=std::min(gl[i],g[i]-1e-8);gh[i]=std::max(gh[i],g[i]+1e-8);}
    }
    if(gl[1]<=0.001)return false;
    double proj_min=inf,perp_max=0,along_min=inf;
    const auto motion=cap_sub(b,a);
    for(double x:{gl[0],gh[0]})for(double y:{gl[1],gh[1]})for(double z:{gl[2],gh[2]}){
        const CapsulePoint g{x,y,z};
        const double along=cap_dot(g,normal);
        CapsulePoint perp{};for(std::size_t i=0;i<3;++i)perp[i]=g[i]-along*normal[i];
        proj_min=std::min(proj_min,along);perp_max=std::max(perp_max,cap_norm(perp));
        along_min=std::min(along_min,cap_dot(g,motion));
    }
    constexpr double cos_min=0.999999;
    return proj_min>0.001&&perp_max+1e-10<=proj_min*std::sqrt(1/(cos_min*cos_min)-1)&&
        (!recovery||along_min>=0);
}
// Dedicated physical-only precommit proof. Independent of the support
// classification: never derives a positive result from an outer block.
// Exact same 0.025 sphere, 0.001 SDF guard and 256-operation cap.
template<class Provider> CapsuleEvidence scout_physical_sweep(Provider&& get,
    const CapsulePoint& a,const CapsulePoint& b,std::uint64_t rev,std::size_t budget){
    CapsuleEvidence out;
    if(!budget||budget>256||!cap_finite(a)||!cap_finite(b))return out;
    constexpr double radius=0.025;
    DependencyRoot lo{},hi{};
    for(std::size_t i=0;i<3;++i){
        const double l=std::floor(std::min(a[i],b[i])-radius-1e-8),h=std::floor(std::max(a[i],b[i])+radius+1e-8);
        if(l<double(std::numeric_limits<std::int32_t>::min())||h>=double(std::numeric_limits<std::int32_t>::max())||h-l>4)return out;
        lo[i]=static_cast<std::int32_t>(l);hi[i]=static_cast<std::int32_t>(h);
    }
    std::map<DependencyRoot,FieldCell> fields;
    for(std::int64_t z=lo[2];z<=hi[2];++z)for(std::int64_t x=lo[0];x<=hi[0];++x)for(std::int64_t y=lo[1];y<=hi[1];++y){
        if(out.operations==budget){out.capsule=out.physical=CapsuleState::Limit;return out;}++out.operations;
        const DependencyRoot r{static_cast<std::int32_t>(x),static_cast<std::int32_t>(y),static_cast<std::int32_t>(z)};
        auto f=get(r);if(classify(f,Box{},rev).state==Geometry::Unknown)return out;
        fields.emplace(r,f);
    }
    bool mixed=false;
    for(const auto& [root,f]:fields){
        if(budget-out.operations<4){out.capsule=out.physical=CapsuleState::Limit;return out;}out.operations+=4;
        for(std::size_t axis=0;axis<3;++axis){
            auto next=root;++next[axis];const auto other=fields.find(next);
            if(other==fields.end())continue;
            const std::size_t stride=axis==0?2u:axis==1?1u:4u;
            for(std::size_t i=0;i<8;++i)if((i&stride)==0&&f.corners[i+stride]!=other->second.corners[i])return out;
        }
        CapsulePoint p{},q{};for(std::size_t i=0;i<3;++i){p[i]=a[i]-root[i];q[i]=b[i]-root[i];}
        if(capsule_box_relation(p,q,CapsuleBox{},radius)<0)continue;
        const CapsulePolynomial poly(f);
        const auto bound=cap_taylor_bounds(poly,p,q,radius);
        if(bound.intersects&&bound.lo>0.001)continue;
        if(cap_negative_point(poly,p,q,radius,{0,0,0})){out.capsule=out.physical=CapsuleState::Blocked;return out;}
        std::vector<CapsuleBox> stack;stack.push_back({});
        while(!stack.empty()){
            if(out.operations==budget){out.capsule=out.physical=CapsuleState::Limit;return out;}++out.operations;
            const auto box=stack.back();stack.pop_back();
            const int relation=capsule_box_relation(p,q,box,radius);if(relation<0)continue;
            const auto bounds=capsule_bounds(f,box,rev);
            if(bounds.state==Geometry::Unknown)return out;
            if(bounds.state==Geometry::Free)continue;
            if(bounds.state==Geometry::Solid&&relation>0){out.capsule=out.physical=CapsuleState::Blocked;return out;}
            std::size_t axis=0;
            for(std::size_t i=1;i<3;++i)if(box.hi[i]-box.lo[i]>box.hi[axis]-box.lo[axis])axis=i;
            if(box.hi[axis]-box.lo[axis]<=1){mixed=true;continue;}
            auto left=box,right=box;const int mid=(box.lo[axis]+box.hi[axis])/2;
            left.hi[axis]=mid;right.lo[axis]=mid;stack.push_back(right);stack.push_back(left);
        }
    }
    out.capsule=out.physical=mixed?CapsuleState::Inconclusive:CapsuleState::Free;
    return out;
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
        if(minimum-norm*physical_radius>field_guard+1e-10)out.physical=CapsuleState::Free;
        else if(minimum-norm*physical_radius<-field_guard-1e-10)out.physical=CapsuleState::Blocked;
        if(!contact&&!recovery){out.eligible=out.capsule==CapsuleState::Free;return out;}
        out.contact=CapsuleContact::Unresolved;
        if(norm<=0.001||gradient[1]<=0.001||minimum<=field_guard)return out;
        const double nlen=cap_norm(contact_normal);
        const bool aligned=nlen>0.9&&cap_dot(gradient,contact_normal)/(norm*nlen)>=0.999999;
        out.support_normal=aligned;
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
    // Curved field: use the exact Taylor remainder to cheaply eliminate
    // free capsules and separate physical penetration from shell contact.
    // Bounds on whole offset lines + all gradients in the outer enclosure
    // give a sufficient continuous curved-support witness. Exact shared
    // faces must agree before any cross-root positive result.
    bool outer_free=true,physical_free=true,outer_blocked=false,physical_blocked=false;
    bool normal_ok=cap_norm(contact_normal)>0.9,near_seen=false,below_seen=false,near_ok=true,below_ok=true;
    CapsulePoint normal{};
    if(normal_ok){const double n=cap_norm(contact_normal);for(std::size_t i=0;i<3;++i)normal[i]=contact_normal[i]/n;}
    for(const auto& item:fields){
        const auto& root=item.first;const auto& f=item.second;
        // Shared face samples are the same physical points.
        for(std::size_t axis=0;axis<3;++axis){
            auto next=root;++next[axis];const auto other=fields.find(next);
            if(other==fields.end())continue;
            const int stride=axis==0?2:axis==1?1:4;
            for(std::size_t i=0;i<8;++i)if((int(i)&stride)==0&&f.corners[i+static_cast<std::size_t>(stride)]!=other->second.corners[i])return out;
        }
        // Charge multiple bounded analytic subqueries; do not raise the
        // previous per-piece operation cap to make the fixture pass.
        constexpr std::size_t analytic_cost=8;
        if(budget-out.operations<analytic_cost){out.capsule=CapsuleState::Limit;return out;}
        out.operations+=analytic_cost;
        CapsulePoint a{},b{};for(std::size_t i=0;i<3;++i){a[i]=start[i]-root[i];b[i]=end[i]-root[i];}
        const CapsulePolynomial poly(f);
        const auto outer=cap_taylor_bounds(poly,a,b,radius),physical=cap_taylor_bounds(poly,a,b,physical_radius);
        if(outer.intersects&&capsule_box_relation(a,b,CapsuleBox{},radius)>=0){
            outer_free=outer_free&&outer.lo>field_guard;
            outer_blocked=outer_blocked||cap_negative_point(poly,a,b,radius,normal);
            if(contact||recovery)normal_ok=normal_ok&&cap_normal_cone(poly,a,b,normal,recovery);
        }
        if(physical.intersects&&capsule_box_relation(a,b,CapsuleBox{},physical_radius)>=0){
            physical_free=physical_free&&physical.lo>field_guard;
            physical_blocked=physical_blocked||cap_negative_point(poly,a,b,physical_radius,normal);
        }
        if(contact||recovery){
            CapsulePoint near_a=a,near_b=b,below_a=a,below_b=b;
            for(std::size_t i=0;i<3;++i){near_a[i]-=radius*normal[i];near_b[i]-=radius*normal[i];}
            below_a[1]-=0.25;below_b[1]-=0.25;
            const auto near=cap_taylor_bounds(poly,near_a,near_b,0),below=cap_taylor_bounds(poly,below_a,below_b,0);
            if(near.intersects){near_seen=true;near_ok=near_ok&&near.hi<=0;}
            if(below.intersects){below_seen=true;below_ok=below_ok&&below.hi<-field_guard;}
        }
    }
    out.physical=physical_blocked?CapsuleState::Blocked:physical_free?CapsuleState::Free:CapsuleState::Inconclusive;
    out.capsule=outer_blocked?CapsuleState::Blocked:outer_free?CapsuleState::Free:CapsuleState::Inconclusive;
    out.support_normal=normal_ok&&(contact||recovery);
    out.contact=contact||recovery?CapsuleContact::Unresolved:CapsuleContact::None;
    if(physical_blocked){
        out.capsule=CapsuleState::Blocked;
        // Proven penetration is never eligible, even when corrective motion
        // is outward. Do not relabel it as continuous supported travel.
        if(recovery)out.contact=CapsuleContact::PenetrationRecovery;
        return out;
    }
    if((contact||recovery)&&physical_free&&normal_ok&&near_seen&&near_ok&&below_seen&&below_ok){
        out.contact=recovery?CapsuleContact::RecoverySupported:CapsuleContact::Supported;
        out.eligible=true;
        return out;
    }
    if(outer_blocked)return out;
    if(outer_free){out.physical=CapsuleState::Free;out.eligible=!contact&&!recovery;return out;}
    // Fall back to the unchanged dyadic proof for ambiguous outer bounds.
    // Inner clearance and support are never inferred from an outer failure.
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
            if(bounds.state==Geometry::Unknown){out.capsule=CapsuleState::Unknown;return out;}
            if(bounds.state==Geometry::Solid&&relation>0){
                out.capsule=CapsuleState::Blocked;
                if(capsule_box_relation(a,b,box,physical_radius)>0){
                    out.physical=CapsuleState::Blocked;
                    if(recovery)out.contact=CapsuleContact::PenetrationRecovery;
                }
                return out;
            }
            std::size_t axis=0;
            for(std::size_t i=1;i<3;++i)if(box.hi[i]-box.lo[i]>box.hi[axis]-box.lo[axis])axis=i;
            if(box.hi[axis]-box.lo[axis]<=1){unknown=true;continue;}
            auto left=box,right=box;const int mid=(box.lo[axis]+box.hi[axis])/2;
            left.hi[axis]=mid;right.lo[axis]=mid;stack.push_back(right);stack.push_back(left);
        }
    }
    out.capsule=unknown?CapsuleState::Inconclusive:CapsuleState::Free;
    if(out.capsule==CapsuleState::Free)out.physical=CapsuleState::Free;
    out.eligible=out.capsule==CapsuleState::Free&&!contact&&!recovery;
    return out;
}
}
