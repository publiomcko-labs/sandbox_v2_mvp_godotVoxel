"""Extract R9-D real corner, observed surface and sealed mouth; no reconstructed owner."""
import hashlib,json,math,pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1]);out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
assert hashlib.sha256(p.read_bytes()).hexdigest()=="25d3742ca17e26200c394ad1fb71121e3d90afedf437ada00dcd7b5d7cc9fdcb"
def vec(v):return list(map(float,v.strip("()").split(","))) if isinstance(v,str) else v
with zipfile.ZipFile(p) as f:
    assert f.testzip() is None
    def read(name):
        hits=[n for n in f.namelist() if n.endswith("/"+name) or n==name]
        assert len(hits)==1,(name,hits)
        return f.read(hits[0])
    identity=json.loads(read("identity.json"))
    assert identity["runtime_sha"]=="1d3cd00c2d1d55a264ae44be2cefb3232cc17965"
    assert str(identity["native_artifact"])=="16408366535"
    s=json.loads(read("end-snapshot.json"))
    rows=[json.loads(x) for x in read("series.jsonl").splitlines()]
    assert s["revision"]==37 and s["ledger_exact"] and len(rows)==293
    assert all(r["revision"]==37 and r["ledger_exact"] and r["balance_litres"]==0 for r in rows)
    bid=rows[-1]["pair"]["B"]["id"];cid=rows[-1]["pair"]["C"]["id"]
    assert all(r["pair"]["B"]["id"]==bid and r["pair"]["C"]["id"]==cid for r in rows)
    b=next(q for q in s["basins"] if q["id"]==bid)
    mouths=[o for o in s["openings"] if o["source"]==bid]
    assert len(mouths)==1
    o=mouths[0];assert o["seal_reason"]=="CORE_BIRTH_SOLID" and o["emitted_litres"]==0
    proof=next(q for q in b["r14_sill_candidates"] if abs(q["sill_m"]-o["sill_m"])<1e-7 and q["accepted"])
    route=[vec(x) for x in o["certified_path"]];beds=proof["external_bed_profile_m"]
    assert len(route)==len(beds)==421
    throat,exit=vec(o["throat"]),vec(o["exit"])
    throat[1]=exit[1]=o["physical_mouth_y"]
    corner=min(range(len(route)),key=lambda j:math.hypot(route[j][0]-exit[0],route[j][2]-exit[2]))
    assert corner==390
    surfaces={}
    for r in rows:
        for receipt in r.get("r9d_surface_receipts",[]):
            if receipt["role"] in ("B","C"):
                surfaces[receipt["role"]]=receipt["footprint"]
    surface=surfaces["B"];peer=surfaces["C"]
    assert surface["known"] and not surface["truncated"] and surface["revision"]==37
    assert surface["surface_generation"]==b["surface_generation"] and abs(surface["head_m"]-b["head_m"])<1e-7
    assert peer["known"] and not peer["truncated"] and peer["revision"]==37
    # Local SDF rectangle includes 0.75 m on either side of the turn and lower exit.
    points=route[max(0,corner-40):]+[throat,exit]
    lo=[math.floor(min(q[i] for q in points))-2 for i in range(3)]
    hi=[math.ceil(max(q[i] for q in points))+2 for i in range(3)]
    lo[1]=math.floor(min(beds[max(0,corner-40):]))-3;hi[1]=math.ceil(b["head_m"])+2
    (out/"probe-input.json").write_text(json.dumps(dict(lo=lo,hi=hi,focus=exit)))
    (out/"input.json").write_text(json.dumps(dict(identity=identity,B=b,mouth=o,proof=proof,corner=corner,surface=surface,peer_surface=peer),indent=2))
    def v(q):return "{"+",".join(repr(float(t)) for t in q)+"}"
    hdr="#pragma once\n#include <array>\n#include <vector>\n"
    for k,val in dict(head=b["head_m"],sill=o["sill_m"],bottom=b["r14_real_bed_m"],top=b["maximum_head_m"],area=o["certified_area_m2"],width=proof["flow_width_m"],spacing=surface["spacing_m"],peer_spacing=peer["spacing_m"]).items():
        hdr+=f"inline constexpr double {k}={float(val)!r};\n"
    hdr+=f"inline constexpr long long mass={int(b['litres'])}, cap={int(b['capacity_litres'])};\n"
    hdr+=f"inline constexpr int corner={corner};\n"
    for k,val in dict(old_throat=throat,old_exit=exit).items():hdr+="inline const std::array<double,3> "+k+"="+v(val)+";\n"
    hdr+="inline const std::vector<std::array<double,3>> route={"+",".join(v(q) for q in route)+"};\n"
    hdr+="inline const std::vector<double> beds={"+",".join(map(str,beds))+"};\n"
    for k,receipt in [("surface",surface),("peer_surface",peer)]:
        hdr+="inline const std::vector<std::array<double,2>> "+k+"={"+",".join(v(vec(q)) for q in receipt["cells"])+"};\n"
    (out/"real_input.hpp").write_text(hdr)
    print("R9E_INPUT",bid,cid,"corner",corner,"grid",lo,hi,"surface",len(surface["cells"]),"peer",len(peer["cells"]))
