#pragma once
#include "loader.hpp"
#include "../fluids/static_recipe.hpp"
namespace sandbox::content {
inline Json compile_static_fluid(const Snapshot &s,const std::string &id,std::uint64_t seed) {
    const auto found=s.indices.find(id);
    require(found!=s.indices.end(),"static fluid profile absent");
    const auto &p=s.records.at(found->second);
    require(p.type=="static_fluid_profile","wrong static fluid type");
    const auto &liquid=s.records.at(s.indices.at(str(p.data.at("liquid"))));
    require(liquid.type=="liquid","static fluid requires liquid record");
    sandbox::fluids::StaticRecipe r;
    r.seed=seed;
    r.period=p.data.at("period_m").get<double>();
    r.center_x=p.data.at("lake_center_x_m").get<double>();
    r.center_z=p.data.at("lake_center_z_m").get<double>();
    r.radius=p.data.at("lake_radius_m").get<double>();
    r.depth=p.data.at("lake_depth_m").get<double>();
    r.head=p.data.at("lake_head_m").get<double>();
    r.island_radius=p.data.at("island_radius_m").get<double>();
    r.rim=p.data.at("rim_width_m").get<double>();
    r.coast_z=p.data.at("coast_z_m").get<double>();
    r.ocean_head=p.data.at("ocean_head_m").get<double>();
    r.ocean_depth=p.data.at("ocean_depth_m").get<double>();
    Json result=p.data;
    result["seed"]=seed;
    result["recipe_version"]="dfl_static_1";
    result["profile_id"]=id;
    result["lake_center_x_m"]=r.center_x+r.center_shift_x();
    result["lake_center_z_m"]=r.center_z+r.center_shift_z();
    result["initial_volume_litres"]=r.capacity_litres(r.head);
    result["liquid_data"]=liquid.data;
    return result;
}
}