#pragma once
// Binding of the scout terrain adapter to the project's real SDF authority.
// Include from the Godot side (v3_world_session.cpp already includes
// dfl3_flow.hpp). RevisionedVoxelProbe is a sandbox::fluids::SdfAuthority, so:
//   sandbox::scout::AuthorityTerrain terrain;     // lives as long as the Graph
//   sandbox::scout::Graph graph(terrain.view(), params, factory);
//   // each tick:
//   RevisionedVoxelProbe probe(world, core->revision());
//   terrain.bind(&probe, core->revision());
//   graph.step(dt);
//   terrain.unbind();                              // probe is short-lived
#include "fluids/dfl3_flow.hpp"
#include "fluids/scout_terrain_adapter.hpp"

namespace sandbox::scout {
using AuthorityTerrain =
    BasicAuthorityTerrain<sandbox::fluids::SdfAuthority, sandbox::fluids::WorldPoint>;
}
