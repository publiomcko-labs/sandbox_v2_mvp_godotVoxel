#pragma once
// G20.1: temporal evidence only. No ownership, capacity, force or outlet.
#include "rpl0_core.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <optional>

namespace sandbox::rpl {
struct RetentionConfig {
    double seconds=2.0;
    double tolerance_m=0.05;
};
struct RetentionObservation {
    Vec3 lower{}; // observed lower surface, or actual vertical rock contact
    bool floor=false;
};
struct RetentionHistory {
    bool valid=false, current_known=false, current_floor=false;
    bool ever_floor=false;
    Vec3 minimum{}, current{};
    double age_s=0;
    std::uint64_t revision=0, resets=0;
    const char* reason="new";
    const char* last_reset_reason="none";
    // RF22B: separate provenance for a conservative, stationary local bed.
    bool alternate_floor=false;
    std::uint64_t alternate_owner=0;
    Litres alternate_litres=0;
    Vec3 alternate_pose{},alternate_axes{},alternate_anchor{};
    void pause(const char* why){
        current_known=false;
        current_floor=false;
        reason=why;
    }
    // A certified shape transition occupies no extra simulated interval.
    // Require a new floor observation without discarding the prior clock.
    void revalidate(const char* why){
        current_floor=false;reason=why;
    }
    void observe(const RetentionObservation& at,std::uint64_t rev,double dt,
                 const RetentionConfig& config,bool component_changed=false){
        // Central observations never inherit time from an alternate bed.
        if(alternate_floor){component_changed=true;alternate_floor=false;}
        const bool previous_known=current_known;
        const char* reset=nullptr;
        if(!valid)reset="initial";
        else if(revision!=rev)reset="terrain_revision";
        else if(component_changed)reset="component_reanchor";
        else if(at.lower.y<minimum.y-config.tolerance_m)
            reset="new_significant_minimum";
        if(reset){
            valid=true;revision=rev;minimum=at.lower;age_s=0;
            ++resets;reason=reset;last_reset_reason=reset;ever_floor=false;
        }else{
            if(previous_known)age_s+=dt;
            reason=previous_known?"retaining":"resumed_known";
        }
        current=at.lower;
        current_known=true;current_floor=at.floor;
        ever_floor=ever_floor||at.floor;
    }
    bool same_alternate_body(const Parcel& p,std::uint64_t rev)const{
        constexpr double numerical=1e-9;
        return alternate_floor&&revision==rev&&p.terrain_revision==rev&&
            alternate_owner==p.id&&alternate_litres==p.litres&&
            (p.position_m-alternate_pose).norm()<=numerical&&
            (p.half_axes_m-alternate_axes).norm()<=numerical;
    }
    void observe_alternate(const RetentionObservation& at,const Parcel& p,
            std::uint64_t rev,double dt,const RetentionConfig& config){
        if(!at.floor||!at.lower.finite()||p.terrain_revision!=rev){
            pause("alternate_invalid");return;
        }
        const bool same=valid&&current_known&&current_floor&&
            same_alternate_body(p,rev)&&(at.lower-alternate_anchor).norm()<=1e-9;
        alternate_floor=false;
        observe(at,rev,dt,config,!same);
        alternate_floor=true;
        if(!same){
            alternate_owner=p.id;alternate_litres=p.litres;
            alternate_pose=p.position_m;alternate_axes=p.half_axes_m;
            alternate_anchor=at.lower;
            reason=last_reset_reason="alternate_floor_reanchor";
        }
    }
    bool candidate(const RetentionConfig& config)const{
        return valid&&current_known&&current_floor&&
            age_s+1e-9>=config.seconds;
    }
    // Connected, SDF-swept parcel union: preserve regional evidence, not
    // summed ages. Different floor bands do not borrow age from one another.
    static RetentionHistory joined(const RetentionHistory& a,
                                    const RetentionHistory& b,
                                    const RetentionConfig& config){
        if(a.alternate_floor||b.alternate_floor){
            RetentionHistory h;h.resets=std::max(a.resets,b.resets)+1;
            h.last_reset_reason="merge_alternate_floor";h.pause("merge_revalidate");
            return h;
        }
        if(!a.valid&&!b.valid)return {};
        if(!a.valid||!b.valid||a.revision!=b.revision){
            auto h=a.valid?a:b;
            if(a.valid&&b.valid&&b.revision>a.revision)h=b;
            h.age_s=0;++h.resets;h.last_reset_reason="merge_unmatched_history";
            h.pause("merge_unmatched_history");
            return h;
        }
        auto h=a.minimum.y<=b.minimum.y?a:b;
        h.resets=std::max(a.resets,b.resets);
        if(std::abs(a.minimum.y-b.minimum.y)<=config.tolerance_m &&
           a.current_known&&b.current_known&&a.current_floor&&b.current_floor){
            h.age_s=std::max(a.age_s,b.age_s);
        }else{
            h.age_s=0;++h.resets;h.last_reset_reason="merge_floor_change";
        }
        h.revalidate("merge_revalidate");
        return h;
    }
};

// Only a known vertical air-to-rock crossing is a local floor witness.
// The lower surface is invariant under pure center re-seating when the
// actual occupied bottom is unchanged. Airborne observations cannot qualify.
template<class Sampler>
std::optional<RetentionObservation> retention_observe(const Parcel& p,
                  std::uint64_t rev,Sampler&& sample){
    Vec3 high=p.position_m-Vec3{0,p.half_axes_m.y,0};
    auto v=sample(high,rev);
    if(!v||!std::isfinite(*v)||*v<=0.0)return std::nullopt;
    const Vec3 lower=high;
    if(*v>0.25)return RetentionObservation{lower,false};
    for(int n=0;n<64 && high.y>lower.y-0.25;++n){
        const double step=std::clamp(*v*0.8,0.005,0.04);
        Vec3 low=high-Vec3{0,std::min(step,high.y-(lower.y-0.25)),0};
        auto w=sample(low,rev);
        if(!w||!std::isfinite(*w))return std::nullopt;
        if(*w<=0.0){
            for(int k=0;k<5;++k){
                Vec3 mid=(low+high)*0.5;
                auto m=sample(mid,rev);
                if(!m||!std::isfinite(*m))return std::nullopt;
                if(*m>0.0)high=mid;else low=mid;
            }
            return RetentionObservation{(high+low)*0.5,true};
        }
        high=low;v=w;
    }
    return RetentionObservation{lower,false};
}
// Only an explicit authority supplying fresh, resident trilinear cell values
// may use this helper. The vertical line is linear inside one unit cell;
// no global Lipschitz assumption and no sampled path across cell seams.
// BodyCertificate must prove the complete stationary AABB, not 17 probes.
enum class LocalFloorStatus {NoLocalWitness,Unknown,BodyUnproved,Certified};
struct LocalFloorResult {
    LocalFloorStatus status=LocalFloorStatus::NoLocalWitness;
    std::optional<RetentionObservation> observation{};
    std::size_t samples=0;
    // Bounded rejection diagnostics: counts are observational and do not
    // widen the candidate stencil, bracket, or body proof.
    std::array<std::size_t,9> rejection_reasons{}; // vertical-cell,horizontal-cell,upper-band,no-crossing,bracket,derivative-unknown,invalid-vertical-gradient,shallow-slope,body-unproved
    explicit LocalFloorResult(LocalFloorStatus s=LocalFloorStatus::NoLocalWitness):status(s){}
};
inline constexpr std::size_t rf22b_floor_attempt_limit=32;
inline bool rf22b_take_floor_attempt(std::size_t& attempts,std::size_t& deferred){
    if(attempts>=rf22b_floor_attempt_limit){++deferred;return false;}
    ++attempts;return true;
}
template<class Sampler,class BodyCertificate>
LocalFloorResult rf22b_local_floor(const Parcel& p,std::uint64_t rev,
        Sampler&& sample,BodyCertificate&& body_certificate){
    LocalFloorResult out;
    const auto a=p.half_axes_m;
    if(p.terrain_revision!=rev||!p.position_m.finite()||!a.finite()||
       a.x<=0.||a.y<=0.||a.z<=0.){
        out.status=LocalFloorStatus::Unknown;return out;
    }
    auto read=[&](Vec3 at)->std::optional<double>{
        ++out.samples;
        auto v=sample(at,rev);
        return v&&std::isfinite(*v)?v:std::nullopt;
    };
    constexpr double k=0.7071067811865475244;
    const std::array<Vec3,8> points={
        Vec3{a.x,0.,0.},Vec3{-a.x,0.,0.},Vec3{0.,0.,a.z},Vec3{0.,0.,-a.z},
        Vec3{k*a.x,-k*a.y,0.},Vec3{-k*a.x,-k*a.y,0.},
        Vec3{0.,-k*a.y,k*a.z},Vec3{0.,-k*a.y,-k*a.z}};
    constexpr double reach=.05,eps=.001;
    for(const auto& offset:points){
        const Vec3 high=p.position_m+offset,low=high-Vec3{0.,reach,0.};
        if(std::floor(high.y)!=std::floor(low.y)){++out.rejection_reasons[0];continue;}
        // Derivatives must be within the very same trilinear cell.
        if(std::floor(high.x-eps)!=std::floor(high.x+eps)||
           std::floor(high.z-eps)!=std::floor(high.z+eps)){
            ++out.rejection_reasons[1];continue;
        }
        const auto hv=read(high);
        if(!hv){out.status=LocalFloorStatus::Unknown;return out;}
        if(*hv<=.002||*hv>.025){++out.rejection_reasons[2];continue;}
        const auto lv=read(low);
        if(!lv){out.status=LocalFloorStatus::Unknown;return out;}
        if(*lv>=-1e-6){++out.rejection_reasons[3];continue;}
        const double gy=(*hv-*lv)/reach;
        if(!std::isfinite(gy)||gy<=0.){++out.rejection_reasons[6];continue;}
        const Vec3 floor{high.x,high.y-*hv/gy,high.z};
        // Re-use the G20 seed's original positive/negative bracket margins.
        // No candidate whose seed cannot be placed in known air.
        if(!floor.finite()||floor.y<low.y||floor.y>=high.y||
           std::floor(floor.y-.006)!=std::floor(high.y)||
           std::floor(floor.y+.008)!=std::floor(high.y)||
           gy*.006<=.001001){++out.rejection_reasons[4];continue;}
        const auto xp=read(floor+Vec3{eps,0.,0.});
        const auto xm=read(floor-Vec3{eps,0.,0.});
        const auto zp=read(floor+Vec3{0.,0.,eps});
        const auto zm=read(floor-Vec3{0.,0.,eps});
        if(!xp||!xm||!zp||!zm){++out.rejection_reasons[5];out.status=LocalFloorStatus::Unknown;return out;}
        const Vec3 gradient{(*xp-*xm)/(2.*eps),gy,(*zp-*zm)/(2.*eps)};
        const double length=gradient.norm();
        if(!std::isfinite(length)||length<=1e-10||gy/length<=.150001){++out.rejection_reasons[7];continue;}
        if(body_certificate(p,rev)!=GeometryState::Free){
            ++out.rejection_reasons[8];
            out.status=LocalFloorStatus::BodyUnproved;return out;
        }
        out.status=LocalFloorStatus::Certified;
        out.observation=RetentionObservation{floor,true};return out;
    }
    return out;
}
} // namespace sandbox::rpl
