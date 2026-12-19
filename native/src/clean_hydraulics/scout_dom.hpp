#pragma once
#include "publication.hpp"
namespace sandbox::clean_hydraulics {
// Volume provider must supply the authoritative material-specific stock,
// not transit, pending, or another material's volume.
template<class VolumeProvider>
std::optional<std::int64_t> scout_dom_level(DomainPublication& dom,
    std::uint64_t id,std::uint64_t material,std::uint64_t revision,VolumeProvider&& volume){
    if(!id||!material||!dom.observe(revision))return {};
    const auto token=dom.token(id);
    if(!token)return {};
    const auto stock=volume(id,material);
    if(!stock||*stock<=0)return {};
    const auto level=dom.level_for_volume(id,*token,*stock);
    if(!level||level->state!=InverseState::Fit)return {};
    // inverse rounds upward to a tick; subtract one for a conservative
    // submerged level unless the volume exactly matches that capacity.
    return level->height-(level->capacity_ml>*stock?1:0);
}
}
