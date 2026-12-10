"""Immutable R8 spatial witnesses, no historical footprint fabrication."""
import hashlib,json,math,pathlib,sys,zipfile
z=pathlib.Path(sys.argv[1]);out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
assert hashlib.sha256(z.read_bytes()).hexdigest()=="04a95ad6e6e0da6f639a8043eed1b97ed0929e4901d7e0b829e95914059a78d3"
def vec(v):return list(map(float,v.strip("()").split(","))) if isinstance(v,str) else v
with zipfile.ZipFile(z) as f:
    assert f.testzip() is None
    load=lambda n:json.loads(f.read(next(x for x in f.namelist() if x.endswith(n))))
    identity=load("identity.json")
    assert identity["runtime_sha"]=="0dcebc9a96887aaab9d8e9ef98ed71d42c3649e5"
    s=load("end-snapshot.json");assert s["revision"]==37 and s["ledger_exact"]
    rows=[json.loads(x) for x in f.read(next(x for x in f.namelist() if x.endswith("series.jsonl"))).splitlines()]
    assert len(rows)==295 and all(x["revision"]==37 and x["ledger_exact"] for x in rows)
    B=min(s["basins"],key=lambda q:math.hypot(vec(q["center"])[0]-114,vec(q["center"])[2]-51))
    C=min(s["basins"],key=lambda q:math.hypot(vec(q["center"])[0]-104,vec(q["center"])[2]-42))
    assert B["id"]!=C["id"] and any(k.startswith(C["id"]+":") and v>0 for k,v in B["received_from_outlet_litres"].items())
    mouths=sorted([x for x in s["openings"] if x["source"]==B["id"]],key=lambda x:x["id"])
    assert len(mouths)==2 and all(x["emitted_litres"]==0 and x["relay_litres"]==0 for x in mouths)
    routes=[]
    for o in mouths:
        p=min(B["r14_sill_candidates"],key=lambda q:abs(q["sill_m"]-o["sill_m"]))
        assert abs(p["sill_m"]-o["sill_m"])<1e-7 and p["accepted"]
        path=[vec(x) for x in o["certified_path"]];beds=p["external_bed_profile_m"]
        assert len(path)==len(beds)
        throat,exit=vec(o["throat"]),vec(o["exit"])
        throat[1]=exit[1]=o["physical_mouth_y"]
        routes.append(dict(path=path,beds=beds,throat=throat,exit=exit,mouth=o,proof=p))
    anchor=vec(B["g20_cut"]["anchor"]);boundary=B["g20_cut"]["owner_boundary"]
    changes=[];last=None
    for row in rows:
        q=row["pair"]["B"];assert q["id"]==B["id"]
        stamp=(q["generation"],q["capacity_litres"])
        if stamp!=last:
            cut=q["cut"]
            changes.append(dict(t=row["sim_s"],generation=q["generation"],capacity=q["capacity_litres"],litres=q["litres"],head=q["head_m"],status=cut["state"],top=cut["certified_top_m"],front=cut["horizontal_frontier"],candidates=q["sill_candidates"]))
            last=stamp
    # Include the source, two downstream endpoints and the historical peer contact.
    points=[anchor,vec(boundary["target"])]+[p for route in routes for p in route["path"]]
    lo=[math.floor(min(p[i] for p in points))-2 for i in range(3)]
    hi=[math.ceil(max(p[i] for p in points))+2 for i in range(3)]
    lo[1]=math.floor(min(min(route["beds"]) for route in routes))-5
    hi[1]=max(1,hi[1])
    focus=[(lo[0]+hi[0])/2,0,(lo[2]+hi[2])/2]
    (out/"probe-input.json").write_text(json.dumps(dict(lo=lo,hi=hi,focus=focus)))
    (out/"input.json").write_text(json.dumps(dict(identity=identity,B=B,C=C,routes=routes,changes=changes,boundary=boundary,missing=["historical certified footprints and exact unrounded routes","historical owner indices, retry stamps and cache residency","historical renderer triangle ownership"]),indent=2))
    def v(x):return "{"+",".join(repr(float(t)) for t in x)+"}"
    hdr="#pragma once\n#include <array>\n#include <vector>\n"
    hdr+="inline const std::array<double,3> B_anchor="+v(anchor)+";\n"
    for key,val in [("B_head",B["head_m"]),("B_sill",B["g21_effective_external_sill_m"]),("B_bottom",B["r14_real_bed_m"]),("B_top",B["maximum_head_m"])]:
        hdr+="inline constexpr double "+key+"="+repr(float(val))+";\n"
    hdr+="inline constexpr long long B_mass="+str(int(B["litres"]))+", B_cap="+str(int(B["capacity_litres"]))+";\n"
    hdr+="struct RouteInput {std::vector<std::array<double,3>> path;std::vector<double> beds;std::array<double,3> throat,exit;double sill,area,width;};\n"
    hdr+="inline const std::vector<RouteInput> routes={\n"
    for route in routes:
        p=route["proof"]
        hdr+="  {{"+",".join(v(q) for q in route["path"])+"},{"+",".join(map(str,route["beds"]))+"},"+v(route["throat"])+","+v(route["exit"])+","+repr(float(p["sill_m"]))+","+repr(float(p["flow_area_m2"]))+","+repr(float(p["flow_width_m2"] if "flow_width_m2" in p else p["flow_width_m"]))+"},\n"
    hdr+="};\n";(out/"real_input.hpp").write_text(hdr)
    print("R9_INPUT",B["id"],C["id"],len(changes),"grid",lo,hi,"routes",[len(q["path"]) for q in routes])
