#pragma once
// DFL2 adapter: mod-first content registry -> pure C++20 hydraulic properties.
#include "loader.hpp"
#include "../fluids/transport_core.hpp"
namespace sandbox::content {
inline sandbox::fluids::Material compile_fluid_material(const Snapshot& s,
                                                         const std::string& id) {
    auto it=s.indices.find(id);
    require(it!=s.indices.end(),"unknown fluid material");
    const auto& record=s.records.at(it->second);
    require(record.type=="liquid","fluid material must be liquid");
    const auto& data=record.data;
    return {id,data.at("density").get<double>(),data.at("viscosity").get<double>()};
}
}
