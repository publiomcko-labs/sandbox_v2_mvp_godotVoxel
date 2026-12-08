"""Validate actual native trace schema and smoke trigger; not a physical gate."""
import json, pathlib, sys
p=pathlib.Path(sys.argv[1])
rows=[json.loads(line) for line in (p/"decision.jsonl").read_text().splitlines() if line.strip()]
assert rows and all(set(("event","seq","tick","sim_s","revision","generation","B","C","mouth"))<=r.keys() for r in rows)
assert [r["seq"] for r in rows]==list(range(1,len(rows)+1))
def get(name): return [r for r in rows if r["event"]==name]
assert len(get("publication_begin"))==len(get("publication_end"))==len(get("remap_turn_begin"))==len(get("remap_turn_end"))==1
assert get("publication_end")[0]["matched"]==1 and get("publication_end")[0]["new_limit"]==109027
assert len(get("position_begin"))==len(get("position_end"))>0
assert get("position_end")[0]["first_veto"]=="OWNED_INTERIOR" and get("position_end")[0]["actual_sdf_queries"]==0
assert get("position_end")[0]["entrance_sdf"]=="NOT_EVALUATED" and get("interior_witness")
assert get("remap_turn_end")[0]["released"]==0 and get("remap_turn_end")[0]["ledger"]==1
assert json.loads((p/"capture-complete.json").read_text())["reason"]=="PUBLICATION_AND_FIRST_REMAP_CAPTURED_NO_RELEASE"
print("G21_R7_TRACE_SCHEMA_TRIGGER_PASS",len(rows))
