#include "content_registry/dfl_static.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>
int main(int argc,char **argv) {
    assert(argc==2);
    const std::filesystem::path root(argv[1]);
    const auto snapshot=sandbox::content::load({
        root/"godot/mods/first-party",
        root/"examples/v3/mods",
        root/"godot/mods/geology",
        root/"godot/mods/caves",
        root/"godot/mods/dfl"},sandbox::content::initial_registry());
    const auto profile=sandbox::content::compile_static_fluid(*snapshot,"hydro:static_water",20261119);
    assert(profile.at("recipe_version")=="dfl_static_1");
    assert(profile.at("liquid")=="hydro:water");
    assert(profile.at("initial_volume_litres").get<std::int64_t>()>100000);
    assert(profile.at("seed").get<std::uint64_t>()==20261119);
    assert(profile.at("lake_center_x_m").get<double>()==46.0);
    assert(profile.at("lake_center_z_m").get<double>()==27.0);
    const auto second=sandbox::content::compile_static_fluid(*snapshot,"hydro:static_water",20261120);
    assert(second.at("seed")!=profile.at("seed"));
    assert(sandbox::content::compile_static_fluid(*snapshot,"hydro:static_water",20261119)==profile);
    bool missing=false;
    try {sandbox::content::compile_static_fluid(*snapshot,"hydro:absent",20261119);}
    catch(const std::invalid_argument &) {missing=true;}
    assert(missing);
    std::cout<<"DFL_STATIC_REGISTRY_PASS volume_l="<<profile.at("initial_volume_litres")<<"\n";
}
