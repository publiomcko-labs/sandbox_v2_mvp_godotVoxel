import pathlib,json,sys
p=pathlib.Path(sys.argv[1]);f=p/"terrain.json";rows=[]
if f.exists():
    j=json.loads(f.read_text(encoding="utf-8-sig"))
    if j.get("revision")==37 and len(j.get("edits",[]))==37 and all(x.get("accepted") for x in j["edits"]) and j.get("sim_s")==0:
        rows=[r for r in j["samples"] if r[3] is not None]
(p/"grid.txt").write_text("".join(" ".join(map(str,r))+"\n" for r in rows))
print("GRID_VALID_CORNER_COUNT",len(rows))
