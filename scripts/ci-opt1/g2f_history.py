"""G2f diagnostic: re-evaluate existing G2e5 final basin counters, no replay."""
import json
from pathlib import Path
import evidence as e
import native as n
identity=(16675044612,49112498310,"26cc8e25c0d26d9b9cb9cf8afac1923345aebd99","f39a40a6d2b6581fd064d66003793e1c67427cf728660c0a2b38d509de65e31b","failure")
z=e.archive(*identity)
x=json.loads(e.read_one(z,"OFF/metadata.json"))
screen=json.loads(e.read_one(z,"baseline_screen.json"))
n.require(screen["status"]=="INSUFFICIENT_BASELINE_OPPORTUNITY" and x["status"]=="PASS" and x["final"]["ledger_exact"],"historical disposition")
names=("height","footprint","solid","unknown","invalid","accepted")
out=[]
for b in x["final"]["basins"]:
    a=b["g20_intake_attempts"]
    n.require(set(a)==set(names) and all(isinstance(v,int) and v>=0 for v in a.values()),"contact counter schema")
    out.append({"id":b["id"],"attempts":a,"queries":b["g20_intake_sdf_queries"],
                "head_m":b.get("head_m"),"litres":b.get("litres"),"operational_capacity_litres":b.get("g20_capacity_operational_litres"),
                "capacity_state":b.get("g20_capacity_limit_state")})
total={k:sum(b["attempts"][k] for b in out) for k in names}
total["queries"]=sum(b["queries"] for b in out)
result={"schema":"g2f-phase1-historical-intake-v1","source_run":identity[1],"artifact":identity[0],"digest":identity[3],
        "historical_result":screen["status"],"surviving_basin_counters":out,"total":total,
        "limitations":["Surviving basin cumulative counters; merged/remapped counters may be inherited; not necessarily complete session.",
                       "G2e5 profile was enabled with G2e2, not the G2f baseline. Rejected contact counts are attempts, not unique parcels.",
                       "No actual repeat opportunity counters or per-owner intake time in historical source."],
        "build":"NOT_RUN","simulation":"NOT_RUN"}
p=Path("reports/generated/g2f-history");p.mkdir(parents=True,exist_ok=True)
n.write_json(p/"historical-intake.json",result)
print("G2F_HISTORICAL_INTAKE",json.dumps(result),flush=True)
