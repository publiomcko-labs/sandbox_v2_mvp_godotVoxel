#pragma once
#include "scout_dom.hpp"
#include "scout.hpp"
#include "mouth.hpp"
namespace sandbox::clean_hydraulics {
// Mouth IDs are scoped to the completed scan and source generation.
// Recheck the actual launch tile, not merely the aggregate sill.
template<class Provider>
std::optional<ScoutRequest> scout_mouth_request(DomainPublication& dom,const Ledger& ledger,
    const MouthScan& scan,std::size_t index,std::uint64_t source,std::uint64_t material,
    std::uint64_t revision,double speed,ScoutParameters params,Provider&& get){
    if(!dom.observe(revision)||scan.revision()!=revision)return {};
    const auto* mouths=scan.result();
    const auto token=dom.token(source);
    if(!mouths||index>=mouths->size()||!token)return {};
    const auto& m=(*mouths)[index];
    const auto level=scout_ledger_level(dom,ledger,source,material,revision);
    if(!level||*level<=m.sill_upper||*level<=m.anchor[1]+1)return {};
    if(dom.owner_at(m.anchor,revision)!=source)return {};
    auto exterior=m.anchor;exterior[m.axis]+=m.direction;
    if(dom.owner_at(exterior,revision))return {};
    for(const auto& p:{m.anchor,exterior}){
        DependencyRoot root{};Box box;
        for(int i=0;i<3;++i){
            const auto q=floor_root(p[i]);
            if(q<std::numeric_limits<std::int32_t>::min()||q>std::numeric_limits<std::int32_t>::max())return {};
            root[i]=static_cast<std::int32_t>(q);
            box.lo[i]=static_cast<int>(p[i]-q*16);box.hi[i]=box.lo[i]+1;
        }
        if(classify(get(root),box,revision).state!=Geometry::Free)return {};
    }
    ScoutRequest request;request.source=source;request.mouth=static_cast<std::uint64_t>(index)+1;
    request.revision=revision;request.generation=token->generation;request.start=m.anchor;
    request.start[m.axis]=m.plane;request.outward[m.axis]=m.direction;
    request.material=material;request.speed=speed;request.params=params;
    if(!request.valid())return {};
    return request;
}
}
