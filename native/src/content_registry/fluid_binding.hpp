#pragma once
#include "loader.hpp"
#include <optional>
namespace sandbox::content {
// Numeric IDs are one-based indices in the pinned immutable snapshot.
// They are session-local, never persisted independently of content pins.
inline std::optional<clean_hydraulics::FluidProperties> fluid_properties(const Snapshot& snapshot,std::uint64_t id){
    if(!id||id>snapshot.records.size())return {};
    const auto& r=snapshot.records[static_cast<std::size_t>(id-1)];
    if(r.type!="liquid")return {};
    const auto& d=r.data;
    if(!d.is_object()||d.size()!=2||!d.contains("density")||!d.contains("viscosity")||
       !d.at("density").is_number()||!d.at("viscosity").is_number())return {};
    const clean_hydraulics::FluidProperties p{d.at("density").get<double>(),d.at("viscosity").get<double>()};
    if(!p.valid())return {};
    return p;
}
inline std::uint64_t fluid_id(const Snapshot& snapshot,const std::string& name){
    const auto it=snapshot.indices.find(name);
    if(it==snapshot.indices.end()||it->second>=snapshot.records.size()||
       snapshot.records[it->second].id!=name)return 0;
    const auto id=static_cast<std::uint64_t>(it->second)+1;
    return fluid_properties(snapshot,id)?id:0;
}
}
