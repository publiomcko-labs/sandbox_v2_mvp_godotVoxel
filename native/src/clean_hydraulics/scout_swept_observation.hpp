#pragma once
#include "field_adapter.hpp"
#include "scout_path.hpp"
#include "scout_support_world.hpp"

namespace sandbox::clean_hydraulics {
// Actual collider identity is established separately by the engine owner.
// This is the independent C5 geometry half, never a hydraulic certificate.
struct ScoutSweptObservation {
    PathState envelope=PathState::Unknown;
    ScoutSupport support{};
    std::size_t operations=0;
    bool continuous_clear=false;
    bool authorized=false;
    bool certified=false;
};
inline ScoutSweptObservation scout_swept_observation(
    const Sdf16Capture& field,const std::array<double,3>& lower,
    const std::array<double,3>& upper,const std::array<double,3>& endpoint,
    bool contact,bool possible_recovery,std::uint64_t revision,std::size_t budget){
    ScoutSweptObservation out;
    if(!field.available||field.revision!=revision||budget==0||budget>256)return out;
    TickPoint lo{},hi{};
    for(unsigned i=0;i<3;++i){
        // The caller already expanded the actual observed motion by the sphere
        // radius and safe margin. Outward tick rounding preserves that volume.
        const double a=16*lower[i]-0.0001,b=16*upper[i]+0.0001;
        if(!std::isfinite(a)||!std::isfinite(b)||!std::isfinite(endpoint[i])||
            lower[i]>upper[i]||endpoint[i]<lower[i]||endpoint[i]>upper[i]||
            a<-34359738367.0||b>34359738367.0)return out;
        lo[i]=static_cast<std::int64_t>(std::floor(a));hi[i]=static_cast<std::int64_t>(std::ceil(b));
        if(hi[i]-lo[i]>64)return out;
    }
    const auto get=[&](const DependencyRoot& p){return field.read(p,revision);};
    // Reserve two root reads for the optional existing C5 support witness.
    // A support candidate is not a swept support proof.
    if(contact&&budget>=2){
        out.support=scout_support_world(get,endpoint,0.25,revision);
        out.operations=2;
    }
    ScoutEnvelopeProof proof(lo,hi,revision);
    out.envelope=PathState::Pending;
    while(out.operations<budget&&out.envelope==PathState::Pending){
        out.envelope=proof.advance(get,revision,1);
        ++out.operations;
    }
    // Even an entirely free box cannot authenticate an unobserved solver
    // recovery path, or turn a collision into a free-flight segment.
    out.continuous_clear=out.envelope==PathState::Free&&!contact&&!possible_recovery;
    return out;
}
}
