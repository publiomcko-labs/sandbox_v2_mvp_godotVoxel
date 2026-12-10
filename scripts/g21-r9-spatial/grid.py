"""Never replace UNKNOWN with solid/free. Validate revision and zero-tick edits."""
import pathlib,json,sys
p=pathlib.Path(sys.argv[1]);j=json.loads((p/"terrain.json").read_text(encoding="utf-8-sig"))
assert j["revision"]==37 and len(j["edits"])==37 and all(x["accepted"] and x["revision"]==x["expected"] for x in j["edits"]) and j["sim_s"]==0 and j["ledger_exact"]
rows=[r for r in j["samples"] if r[3] is not None]
assert rows
(p/"grid.txt").write_text("".join(" ".join(map(str,r))+"\n" for r in rows))
print("R9_TERRAIN_CORNERS",len(rows),"UNKNOWN",j["unknown"])
