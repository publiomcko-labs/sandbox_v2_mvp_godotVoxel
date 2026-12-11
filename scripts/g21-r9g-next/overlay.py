#!/usr/bin/env python3
"""Build disposable, pinned diagnostic overlay. Never edit tracked runtime."""
from pathlib import Path
import hashlib, shutil
ROOT=Path.cwd()
OUT=ROOT/"r9g-overlay"
E=ROOT/"r9g-next-evidence"
E.mkdir(exist_ok=True)
if OUT.exists():
    raise SystemExit("overlay must be fresh checkout")
def blob(p):
    b=p.read_bytes()
    return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
def edit(s,old,new):
    if s.count(old)!=1: raise RuntimeError("nonunique patch anchor: "+old[:130])
    return s.replace(old,new,1)
def read(p): return p.read_text(encoding="utf-8")
def write(p,s): p.write_text(s,encoding="utf-8",newline="\n")
pins={"rpl1_motion.hpp":"10673be68970c01f50b11a7663e353ddfe81bb2a","rpl2_basins.hpp":"652a68e62c61250725a5d78c5cf91ff05b887da3"}
for name,digest in pins.items():
    p=ROOT/"native/src/fluids"/name
    # Git on Windows may have checked out CRLF. Compare normalized Git blob if needed.
    raw=p.read_bytes().replace(b"\r\n",b"\n")
    assert hashlib.sha1(b"blob "+str(len(raw)).encode()+b"\0"+raw).hexdigest()==digest,name
shutil.copytree(ROOT/"native/src",OUT)
shutil.copyfile(ROOT/"scripts/g21-r9g-next/phase_profile.hpp",OUT/"fluids/r9g_phase_profile.hpp")
p=OUT/"fluids/rpl1_motion.hpp"
s=read(p)
def ins(old,new):
    global s
    s=edit(s,old,new)
ins('#include "rpl0_core.hpp"','#include "r9g_phase_profile.hpp"\n#include "rpl0_core.hpp"')
ins("        MotionReport report;\n        // RPL0 tick","        MotionReport report;\n        r9g_profile::Scope phase(r9g_profile::Grid);\n        // RPL0 tick")
ins("        for(auto& p:core_.parcels_){\n            auto& state=states_.at(p.id);","        for(auto& p:core_.parcels_){\n            phase.change(r9g_profile::Support);\n            auto& state=states_.at(p.id);\n            r9g_profile::ParcelScope parcel_profile(p,state,report);")
ins("            const auto& material=core_.materials_.at(p.material);\n            Vec3 acceleration","            phase.change(r9g_profile::Pressure);\n            const auto& material=core_.materials_.at(p.material);\n            Vec3 acceleration")
ins("            Vec3 velocity=old_velocity+acceleration*dt;","            phase.change(r9g_profile::Integrate);\n            Vec3 velocity=old_velocity+acceleration*dt;")
ins("            const Vec3 movement=velocity*dt;","            phase.change(r9g_profile::Sweep);\n            const Vec3 movement=velocity*dt;")
ins("                if(verdict==GeometryState::Solid && margin>0.006){","                if(verdict==GeometryState::Solid && margin>0.006){\n                    r9g_profile::Scope refinement(r9g_profile::Refine);")
ins("                if(verdict==GeometryState::Solid && supported){","                if(verdict==GeometryState::Solid && supported){\n                    r9g_profile::Scope reseat(r9g_profile::Reseat);")
ins("                    tried_packed_reshape=true;","                    r9g_profile::Scope narrow(r9g_profile::Narrow);\n                    tried_packed_reshape=true;")
ins("            if(unknown){\n                p.position_m=start;p.velocity_mps=old_velocity;","            phase.change(r9g_profile::Impact);\n            if(unknown){\n                p.position_m=start;p.velocity_mps=old_velocity;")
ins("            const auto new_axes=state.channel_shape_locked && supported?","            phase.change(r9g_profile::Morph);\n            const auto new_axes=state.channel_shape_locked && supported?")
ins("        // Clean metadata after RPL0 accounting-only absorption.","        phase.change(r9g_profile::Cleanup);\n        // Clean metadata after RPL0 accounting-only absorption.")
ins("        SpatialIndex births;\n        std::map<std::uint64_t,std::size_t> locations;","        phase.change(r9g_profile::Birth);\n        SpatialIndex births;\n        std::map<std::uint64_t,std::size_t> locations;")
ins("        report.reservoir_ticks=0;\n        return report;","        report.reservoir_ticks=0;\n        r9g_profile::motion(report);\n        return report;")
ins("        auto at=retention_observe(p,revision,query);","        r9g_profile::Scope retention(r9g_profile::Retention);\n        auto at=retention_observe(p,revision,query);")
ins("                ++report.sdf_cache_hits;return it->second;","                r9g_profile::cache(true);\n                ++report.sdf_cache_hits;return it->second;")
ins("            ++report.sdf_queries;\n            auto value=sampler(p,revision);","            r9g_profile::cache(false);\n            ++report.sdf_queries;\n            auto value=sampler(p,revision);")
ins("                                    double* flank_clearance=nullptr){\n        const Vec3 axes","                                    double* flank_clearance=nullptr){\n        r9g_profile::body();\n        const Vec3 axes")
ins("                                          Sampler&& query){\n        constexpr double e=0.04;","                                          Sampler&& query){\n        r9g_profile::normal();\n        constexpr double e=0.04;")
ins("                            std::uint64_t revision,Sampler&& sdf){\n        // Stable cumulative counters","                            std::uint64_t revision,Sampler&& sdf){\n        r9g_profile::Scope merge(r9g_profile::Coalesce);\n        // Stable cumulative counters")
ins("            G21RelayGeometryCache* geometry_cache=nullptr){\n        if(receipt)*receipt={};","            G21RelayGeometryCache* geometry_cache=nullptr){\n        r9g_profile::Scope relay(r9g_profile::Relay);\n        if(receipt)*receipt={};")
ins("            bool* geometric_obstruction=nullptr,G21RelayGeometryCache* geometry_cache=nullptr){\n        if(geometric_obstruction)","            bool* geometric_obstruction=nullptr,G21RelayGeometryCache* geometry_cache=nullptr){\n        r9g_profile::Scope relay(r9g_profile::Relay);\n        if(geometric_obstruction)")
write(p,s)
p=OUT/"fluids/rpl2_basins.hpp"
s=read(p)
ins("        const auto started=Clock::now();\n        revision_=revision;","        const auto started=Clock::now();\n        r9g_profile::Scope world_phase(r9g_profile::WorldPrepare);\n        revision_=revision;")
ins("        const auto motion_done=Clock::now();\n        auto absorber_phase_started","        const auto motion_done=Clock::now();\n        world_phase.change(r9g_profile::WorldAbsorber);\n        auto absorber_phase_started")
ins("        const auto absorbed_at=Clock::now();\n        mark_absorber_phase","        const auto absorbed_at=Clock::now();\n        world_phase.change(r9g_profile::Coalesce);\n        mark_absorber_phase")
ins("        return result;\n    }\nprivate:\n    template<class Sampler>\n    static double certified_source_aperture","        r9g_profile::world(result);\n        return result;\n    }\nprivate:\n    template<class Sampler>\n    static double certified_source_aperture")
write(p,s)
# Reuse the R2 deterministic harness, with measurement covering the impact.
s=read(ROOT/"scripts/g21-r9g/motion_profile.cpp")
s=edit(s,"    Core core(512,count);","    r9g_profile::enabled=profile;\n    r9g_profile::reset();\n    Core core(512,count);")
s=edit(s,"    const int warm=floor||horizontal?20:4,measured=12;","    const int warm=scenario==\"thin_wall\"?0:(floor||horizontal?20:4),measured=12;")
s=edit(s,"        raw_samples=0;\n        const auto start=Clock::now();","        if(tick==warm)r9g_profile::reset();\n        raw_samples=0;\n        const auto start=Clock::now();")
s=edit(s,"    result.state=state.str();result.logical_calls=result.queries+result.hits;","    if(scenario==\"thin_wall\")check(result.collisions>0,\"impact not observed\");\n    if(profile){check(r9g_profile::queries(false)==result.queries&&r9g_profile::queries(true)==result.hits,\"phase cache accounting mismatch\");r9g_profile::dump(scenario.c_str());}\n    r9g_profile::enabled=false;\n    result.state=state.str();result.logical_calls=result.queries+result.hits;")
s=edit(s,'{"free_fall","wide_cave","contact","slope","tunnel","thin_wall","unknown_edit"}','{"free_fall","thin_wall","tunnel","contact"}')
s=edit(s,"{1u,64u,128u,512u}","{512u}")
write(OUT/"phase_motion.cpp",s)
with (E/"overlay-manifest.txt").open("w",encoding="utf-8") as f:
    for name in pins:
        q=OUT/"fluids"/name
        f.write(f"{name} git_base={pins[name]} overlay_sha256={hashlib.sha256(q.read_bytes()).hexdigest()}\n")
    for q in [OUT/"phase_motion.cpp",OUT/"fluids/r9g_phase_profile.hpp"]:
        f.write(f"{q.name} sha256={hashlib.sha256(q.read_bytes()).hexdigest()}\n")
print("R9G_OVERLAY_PINNED")
