#!/usr/bin/env python3
"""Instrument direct accepted hydraulic relay in a disposable pinned overlay."""
from pathlib import Path
import hashlib
root=Path.cwd()
overlay=root/"r9g-overlay/fluids"
evidence=root/"r9g-r5-evidence"
evidence.mkdir(exist_ok=True)
def edit(path,old,new):
    content=path.read_text(encoding="utf-8")
    if content.count(old)!=1:
        raise RuntimeError("non-unique overlay anchor: "+old[:80])
    path.write_text(content.replace(old,new,1),encoding="utf-8",newline="\n")
profile=overlay/"r9g_phase_profile.hpp"
code="""
inline std::uint64_t direct_accepts=0,direct_litres=0,remap_accepts=0;
inline void relay_direct_accepted(std::int64_t litres,bool topology_remap){
    if(!enabled)return;
    if(litres<=0)std::abort();
    ++direct_accepts;
    direct_litres+=static_cast<std::uint64_t>(litres);
    if(topology_remap)++remap_accepts;
}
"""
edit(profile,"inline void reset(){",code+"inline void reset(){")
edit(profile,"inline void reset(){data={};","inline void reset(){direct_accepts=direct_litres=remap_accepts=0;data={};")
edit(profile,"}\ninline void finish(){",'''    std::fprintf(out,"R9G_DIRECT_RELAY accepted=%llu litres=%llu remap=%llu\\n",
        (unsigned long long)direct_accepts,(unsigned long long)direct_litres,
        (unsigned long long)remap_accepts);
}
inline void finish(){''')
motion=overlay/"rpl1_motion.hpp"
edit(motion,
     "else{runtime.relay_litres=total;++runtime.relayed_parcels;}\n        return RelayState::Accepted;",
     "else{runtime.relay_litres=total;++runtime.relayed_parcels;}\n"
     "        r9g_profile::relay_direct_accepted(candidate.litres,topology_remap);\n"
     "        return RelayState::Accepted;")
with (evidence/"overlay.sha256").open("w",encoding="utf-8") as f:
    for p in [profile,motion]:
        f.write(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p}\n")
print("R9G_R5_RELAY_OVERLAY_PINNED")
