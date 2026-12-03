#pragma once
// G20.1: temporal evidence only. No ownership, capacity, force or outlet.
#include "rpl0_core.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace sandbox::rpl {
struct RetentionConfig {
    double seconds=5.0;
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
    bool candidate(const RetentionConfig& config)const{
        return valid&&current_known&&current_floor&&
            age_s+1e-9>=config.seconds;
    }
    // Connected, SDF-swept parcel union: preserve regional evidence, not
    // summed ages. Different floor bands do not borrow age from one another.
    static RetentionHistory joined(const RetentionHistory& a,
                                    const RetentionHistory& b,
                                    const RetentionConfig& config){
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
} // namespace sandbox::rpl
