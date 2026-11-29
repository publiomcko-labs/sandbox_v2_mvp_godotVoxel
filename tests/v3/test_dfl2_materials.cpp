#include "content_registry/dfl_materials.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>
using namespace sandbox;
int main(int argc,char**argv) {
    assert(argc==2);
    const std::filesystem::path root(argv[1]);
    const auto snapshot=content::load({
        root/"godot/mods/first-party",
        root/"examples/v3/mods",
        root/"godot/mods/geology",
        root/"godot/mods/caves",
        root/"godot/mods/dfl"}, content::initial_registry());
    auto water=content::compile_fluid_material(*snapshot,"hydro:water");
    auto lava=content::compile_fluid_material(*snapshot,"hydro:lava");
    assert(water.density_kg_m3==1000 && water.viscosity_ratio==1);
    assert(lava.density_kg_m3==3100 && lava.viscosity_ratio==400);
    fluids::Core core;
    core.register_material(water);
    core.register_material(lava);
    assert(core.material_count()==2);
    core.audit();
    assert(core.ledger("hydro:water").exact());
    assert(core.ledger("hydro:lava").exact());
    std::cout<<"DFL2_MATERIAL_REGISTRY_PASS water="<<water.viscosity_ratio
             <<" lava="<<lava.viscosity_ratio<<"\n";
}
