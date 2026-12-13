"""R1 independent archival graph inventory. No build, parser or simulation."""
import json, re
from pathlib import Path
import native as n
import evidence as e
import native_r1 as r

z=e.archive(*r.RESTORED)
prior=e.archive(*r.FAILED,authenticated_container_bytes=e.read_one(z,"previous-focal.zip"))
out=Path("reports/generated/ci-opt1-r1-graph-audit")
out.mkdir(parents=True,exist_ok=True)
results={}
for label in ("warm-dry-graph","incremental-dry-graph"):
    data=e.read_one(prior,label+".txt")
    raw=data.decode("utf-8")
    analysis=r.analyze_graph(raw,label.startswith("incremental"))
    nodes=set()
    for line in raw.splitlines():
        if "+-" in line and re.match(r"^[\s|+\-]*\+-",line):
            node=line.split("+-",1)[1].strip().replace("\\","/").lower().strip("[]")
            if node:nodes.add(node)
    n.require(nodes,"no SCons dependency nodes parsed")
    groups={
        "msvc_headers": [v for v in nodes if "/vc/tools/msvc/" in v and "/include/" in v],
        "windows_sdk_headers": [v for v in nodes if "/windows kits/" in v and "/include/" in v],
        "msvc_libraries": [v for v in nodes if "/vc/tools/msvc/" in v and v.endswith(".lib")],
        "windows_sdk_libraries": [v for v in nodes if "/windows kits/" in v and v.endswith(".lib")],
        "godot_cpp_generated": [v for v in nodes if "godot-cpp/" in v and "/gen/" in v],
        "godot_cpp_other": [v for v in nodes if "godot-cpp/" in v and "/gen/" not in v],
        "nlohmann_json": [v for v in nodes if "nlohmann-json/" in v],
        "first_party": [v for v in nodes if v.startswith("src/") or "/native/src/" in v],
        "framework64": [v for v in nodes if "microsoft.net/framework64/" in v],
        "ngen_logs": [v for v in nodes if re.search(r"(?:^|/)ngen(?:\.old)?\.log$",v)],
    }
    n.require(not groups["ngen_logs"] and not re.search(r"(?i)ngen(?:\.old)?\.log",raw),"diagnostic log in actual graph")
    n.require(groups["godot_cpp_generated"] and groups["first_party"],"graph scope missing")
    summary={k:{"unique_nodes":len(v),"examples":[x.rsplit("/",1)[-1] for x in sorted(v)[:5]]} for k,v in groups.items()}
    results[label]={"sha256":__import__("hashlib").sha256(data).hexdigest(),"unique_nodes":len(nodes),"analysis":analysis,"groups":summary}
n.write_json(out/"graph-audit.json",{"status":"PASS_EXECUTED","original_graphs_reused":True,
    "scope":"SCons dependency graph nodes; not exhaustive historical OS file accesses", "results":results})
print("R1_GRAPH_AUDIT_PASS",json.dumps(results),flush=True)
