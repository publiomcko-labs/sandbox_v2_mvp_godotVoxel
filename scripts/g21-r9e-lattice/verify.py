"""Independent qualification of the successful R9-E2 capture, despite outer PS status."""
import hashlib,json,math,pathlib,sys,zipfile
out=pathlib.Path(sys.argv[3]);out.mkdir(parents=True,exist_ok=True)
def archive(path,sha):
    p=pathlib.Path(path)
    assert hashlib.sha256(p.read_bytes()).hexdigest()==sha
    z=zipfile.ZipFile(p);assert z.testzip() is None
    return z
def raw(z,name):
    hits=[p for p in z.namelist() if p==name or p.endswith("/"+name)]
    assert len(hits)==1,(name,hits)
    return z.read(hits[0])
def get(z,name):return json.loads(raw(z,name).decode("utf-8-sig"))
def vec(q):return list(map(float,q.strip("()").split(","))) if isinstance(q,str) else q
def arr(q):return "{"+",".join(repr(float(x)) for x in q)+"}"
z=archive(sys.argv[1],"8c3ac59ce6445a021c8c01b789c504a4801632a7547c7657f7438c4dc55fbcbb")
g=archive(sys.argv[2],"2210de6308af2e3aacc80e1617952f82be3f60435a52ae3c0ae085ab4b87c955")
m=get(z,"native-build-manifest.json");o=get(z,"r9e-overlay-manifest.json")
assert m["source_sha"]==o["base"]=="1d3cd00c2d1d55a264ae44be2cefb3232cc17965"
assert m["orchestration_sha"]=="73673dee4919620285a8671493042229d096d0b0"
assert m["dll_sha256"]=="B347040B8E13F6245E53B611DE3498425BD6F59CF3BB68D816EBBBE2357D2D27"
assert m["godot_sha256"]=="4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3"
assert hashlib.sha256(raw(z,"r9e-overlay-manifest.json")).hexdigest()==m["overlay_manifest_sha256"].lower()
p=get(z,"process_exit.json");assert p["runtime"]==m["orchestration_sha"] and p["exit_code"]==0 and p["metadata_present"] and p["launcher_kill_reason"] is None and p["failure_reason"] is None
meta=get(z,"metadata.json");assert meta["diagnostic_outcome"]=="R9E_SEAL_CAPTURED" and meta["final"]["ledger_exact"] and meta["diagnostic_only"] and meta["F9"]
e=get(z,"r9e-event.json");s=get(z,"r9e-seal-snapshot.json")
assert e["revision"]==s["revision"]==37 and e["ledger_exact"] and s["ledger_exact"] and e["sim_s"]<=510.1
assert abs(e["sim_s"]-s["g20_simulated_seconds"])<1e-6
assert s["initial_litres"]+s["injected_litres"]==s["parcel_litres"]+s["reservoir_litres"]
b=next(q for q in s["basins"] if q["id"]==e["owner"]);mouth=next(q for q in s["openings"] if q["id"]==e["mouth"])
l=b["r9e_local_owner_lattice"]
assert all(q["r9e_local_owner_lattice"]["complete"] and not q["r9e_local_owner_lattice"]["dirty"] and q["r9e_local_owner_lattice"]["revision"]==37 for q in s["basins"])
assert all(not q["r9e_local_owner_lattice"]["connected_cells"] for q in s["basins"] if q["id"]!=b["id"])
assert l["generation"]==e["generation"]==b["surface_generation"] and l["admission_litres"]==e["admission_litres"]==b["litres"]
assert len(l["connected_cells"])==3216 and len(l["bands"])==31
assert mouth["source"]==b["id"] and mouth["seal_reason"]=="CORE_BIRTH_SOLID" and mouth["emitted_litres"]==0 and mouth["downstream_owner"]==""
assert s["survey_reasons"]["g21_r9_pose_attempt:"+mouth["id"]]==1
proof=next(q for q in b["r14_sill_candidates"] if q["accepted"] and abs(q["sill_m"]-mouth["sill_m"])<1e-7)
route=[vec(q) for q in mouth["certified_path"]];beds=proof["external_bed_profile_m"];assert len(route)==len(beds)==421
t=get(g,"terrain.json");assert t["revision"]==37 and t["sim_s"]==0 and t["ledger_exact"] and t["unknown"]==0 and len(t["samples"])==343
assert len(t["edits"])==37 and all(q["accepted"] and q["revision"]==q["expected"] for q in t["edits"])
(out/"grid.txt").write_text("".join(" ".join(map(str,q))+"\n" for q in t["samples"]))
head=b["head_m"];sill=mouth["sill_m"]
hdr="#pragma once\n#include <array>\n#include <vector>\n"
for k,val in dict(head=head,sill=sill,bottom=l["bottom_m"],top=l["owned_top_m"],area=mouth["certified_area_m2"],width=proof["flow_width_m"],spacing=l["spacing_m"]).items():hdr+=f"inline constexpr double {k}={float(val)!r};\n"
hdr+=f"inline constexpr long long mass={b['litres']},cap={b['capacity_litres']};\n"
for k,val in dict(anchor=vec(l["anchor"]),old_throat=vec(mouth["throat"]),old_exit=vec(mouth["exit"])).items():hdr+="inline const std::array<double,3> "+k+"="+arr(val)+";\n"
hdr+="inline const std::vector<std::array<double,3>> route={"+",".join(arr(q) for q in route)+"};\n"
hdr+="inline const std::vector<double> beds={"+",".join(map(str,beds))+"};\n"
hdr+="inline const std::vector<double> band_tops={"+",".join(str(q[1]) for q in l["bands"])+"};\n"
hdr+="inline const std::vector<std::array<int,3>> owner_cells={"+",".join("{"+",".join(map(str,q))+"}" for q in l["connected_cells"])+"};\n"
(out/"real_input.hpp").write_text(hdr)
receipt={"capture_verified":True,"candidate":"1d3cd00c2d1d55a264ae44be2cefb3232cc17965","native_overlay":m,"event":e,"process":p,"stored":b["litres"],"storage":l["storage_litres"],"crest_capacity":b["g20_physical_sill_capacity_litres"],"mouth":{k:mouth[k] for k in ("id","throat","exit","sill_m","seal_reason","emitted_litres","relay_litres")},"original_gate_status":get(z,"original-gate.json")["status"],"ownership_limit":"bounded captured lattice; no whole-domain reconstruction or proof of visible cave"}
(out/"verified-capture.json").write_text(json.dumps(receipt,indent=2))
print("R9E_CAPTURE_VERIFIED",e["owner"],e["sim_s"],b["litres"],len(l["connected_cells"]))
