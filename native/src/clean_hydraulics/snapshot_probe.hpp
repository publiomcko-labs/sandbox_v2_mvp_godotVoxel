#pragma once
#include "field_adapter.hpp"
#include "demand.hpp"
#include "capacity.hpp"
namespace sandbox::clean_hydraulics {
struct ProbeResult { DemandState state=DemandState::Unknown; std::size_t leaves=0, reads=0; std::int64_t capacity_ml=0; bool boundary=false,mixed=false,boundary_at_level=false,solid_shell_proven=false; };
inline ProbeResult probe_snapshot(const Sdf16Capture& capture, TickPoint seed, Envelope envelope, std::uint64_t revision, std::int64_t ceiling, std::size_t budget) {
    if(!budget||budget>4096) throw std::invalid_argument("probe budget");
    RecordingField recorder(revision);
    DemandDiscovery discovery(seed,envelope,revision);
    auto provider=[&](const Root& root){return recorder.read(root,[&](const Root& r){return capture.read(r,revision);});};
    ProbeResult out;
    out.state=discovery.advance(provider,revision,ceiling,budget);
    const auto* reads=recorder.reads();
    if(!reads){out.state=DemandState::ResourceLimit;return out;}
    out.reads=reads->size();out.boundary=discovery.touches_envelope();out.boundary_at_level=discovery.touches_envelope_at_level();out.mixed=discovery.unresolved_mixed();
    if(out.state!=DemandState::LevelReached)return out;
    std::vector<CellKey> cells;
    for(const auto& item:discovery.admitted())cells.push_back(item.second);
    out.leaves=cells.size();out.capacity_ml=CapacityCurve(std::move(cells),revision).millilitres(ceiling);
    return out;
}
}
