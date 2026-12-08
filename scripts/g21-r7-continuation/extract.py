"""Recover rounded real path and the actual historical observation window."""
import json,zipfile,hashlib,pathlib,sys,math
z=pathlib.Path(sys.argv[1]);out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
assert hashlib.sha256(z.read_bytes()).hexdigest()=="3ded087ad34cf01235b47713b6dee5bffd55c83c160566c9ef91aef7fd2664d4"
def vec(v):return list(map(float,v.strip("()").split(","))) if isinstance(v,str) else v
with zipfile.ZipFile(z) as f:
    load=lambda n:json.loads(f.read(next(x for x in f.namelist() if x.endswith(n))))
    s=load("end-snapshot.json");assert s["revision"]==37 and s["ledger_exact"]
    rows=[json.loads(x) for x in f.read(next(x for x in f.namelist() if x.endswith("series.jsonl"))).splitlines()]
    # Historical identity resolved from spatial anchor and provenance, not ID constant.
    def nearest(x,z):
        return min(s["basins"],key=lambda b:math.hypot(vec(b["g20_cut"].get("anchor",b["center"]))[0]-x,vec(b["g20_cut"].get("anchor",b["center"]))[2]-z))
    B,C=nearest(113.9321,50.8474),nearest(104.2051,41.96795)
    assert any(k.startswith(C["id"]+":") and v>0 for k,v in B["received_from_outlet_litres"].items())
    o=next(x for x in s["openings"] if x["source"]==B["id"] and x["downstream_owner"]==C["id"])
    path=[vec(x) for x in o["certified_path"]];assert len(path)==261
    proof=next(x for x in B["r14_sill_candidates"] if x["accepted"] and x["receiving_owner"]==C["id"])
    assert len(proof["external_bed_profile_m"])==261
    series=[];prev=0
    for row in rows:
        p=row.get("pair",{});m=next((x for x in p.get("mouths",[]) if x["id"]==o["id"]),None)
        if not m:continue
        rs=row.get("survey_reasons",{});k="g21_terminal_continuation_unproved:"+o["id"]
        n=rs.get(k,0)
        series.append(dict(t=row["sim_s"],n=n,delta=n-prev,state=m.get("reason"),cls=m.get("hydraulic_class"),B_generation=p.get("B",{}).get("generation"),C_generation=p.get("C",{}).get("generation"),C_dirty=p.get("C",{}).get("dirty"),C_revision=p.get("C",{}).get("revision"),proof_pending=rs.get("g21_downstream_pending_proof:"+o["id"],0),guard=rs.get("g21_relay_guard_terminal_direction:"+o["id"],0)))
        prev=n
    assert prev==62
    last=next(x for x in reversed(series) if x["delta"]>0)
    print("HISTORICAL_LAST_INCREMENT",last,"FINAL",series[-1])
    receipt={"B":B,"C":C,"mouth":o,"proof":proof,"path":path,"series":series,"last_increment":last,"revision":37,"artifact":16198152549,"snapshot":"end-snapshot.json","missing":["exact unrounded C++ route and poses","certified slices/connected indices B,C and competing owners","per-call RevisionCache","retry epoch and stored.state before invocation","exact LOD0 residency during replay"]}
    (out/"input.json").write_text(json.dumps(receipt,indent=2))
    lo=[math.floor(min(p[i] for p in path))-2 for i in range(3)]
    hi=[math.ceil(max(p[i] for p in path))+2 for i in range(3)]
    lo[1]-=5
    # All integer corners for the route witnesses, floor, entrance, suffix.
    throat,exit=vec(o["throat"]),vec(o["exit"])
    probes={"lo":lo,"hi":hi,"focus":path[-1],"path":path,"throat":throat,"exit":exit}
    (out/"probe-input.json").write_text(json.dumps(probes))
    def v(x):return "{"+",".join(repr(float(t)) for t in x)+"}"
    header="#pragma once\n#include <array>\n#include <vector>\n"
    header+="inline const std::vector<std::array<double,3>> real_path={"+",".join("{"+v(p)+"}" for p in path)+"};\n"
    header+="inline const std::vector<double> real_bed={"+",".join(map(str,proof["external_bed_profile_m"]))+"};\n"
    for n,x in [("B_anchor",vec(B["g20_cut"]["anchor"])),("C_anchor",vec(C["g20_cut"]["anchor"])),("mouth_throat",throat),("mouth_exit",exit)]:
        header+="inline const std::array<double,3> "+n+"="+v(x)+";\n"
    for n,x in [("B_bottom",B["r14_real_bed_m"]),("C_bottom",C["r14_real_bed_m"]),("B_head",B["head_m"]),("C_head",C["head_m"]),("sill",o["sill_m"]),("flow_y",o["physical_mouth_y"])]:
        header+="inline constexpr double "+n+"="+repr(float(x))+";\n"
    (out/"real_input.hpp").write_text(header)
