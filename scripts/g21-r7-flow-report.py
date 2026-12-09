"""Report ordinary emission and attributed arrivals, not forced remap."""
import json,pathlib,hashlib,sys
root=pathlib.Path(sys.argv[1])
def load(name):
    for p in root.rglob(name):
        try:return json.loads(p.read_text(encoding="utf-8-sig"))
        except (OSError,ValueError):pass
    return {}
rows=[]
bad=0
for p in root.rglob("series.jsonl"):
    for l in p.read_text(encoding="utf-8-sig").splitlines():
        try:rows.append(json.loads(l))
        except ValueError:bad+=1
identity=load("identity.json")
event=load("first-flow-event.json")
gate=load("original-gate.json")
meta=load("metadata.json")
proc=load("process_exit.json")
tracks={}
for row in rows:
    pair=row.get("pair",{})
    if not pair.get("resolved"):continue
    B,C=pair.get("B",{}),pair.get("C",{})
    b,c=B.get("id"),C.get("id")
    if not b or not c or b==c:continue
    for o in pair.get("mouths",[]):
        if o.get("source")!=b:continue
        oid=o["id"]
        arrived=sum(x.get("received_from_pair",{}).get(oid,0) for x in pair.get("owner_arrivals",[]) if x.get("id")==c)
        tracks.setdefault((b,c,oid),[]).append(dict(t=row.get("sim_s"),rev=row.get("revision"),emitted=o.get("emitted_litres"),relay=o.get("relay_litres"),remap=o.get("topology_remap_litres"),arrived=arrived,receiver=o.get("downstream_owner"),state=o.get("reason"),B=B,C=C,ledger=row.get("ledger_exact") and row.get("balance_litres")==0))
lines=["","## R7 — fluxo autônomo e armazenamento exclusivo",f"Primeira emissão B observada: {event}; gate original {gate.get('status')}; processo {proc.get('exit_code')}; amostras {len(rows)}, inválidas {bad}.","Recibos de chegada são brutos, não armazenamento líquido; emissão anônima pode ser atribuída a C apenas por proveniência observada. Fluxo direto submerso separado no relatório geral."]
results=[]
for (b,c,oid),rs in sorted(tracks.items()):
    a,z=rs[0],rs[-1]
    def delta(key):
        x,y=a.get(key),z.get(key)
        return y-x if isinstance(x,(int,float)) and isinstance(y,(int,float)) and y>=x else None
    def bd(key):
        x,y=a["B"].get(key),z["B"].get(key)
        return y-x if isinstance(x,(int,float)) and isinstance(y,(int,float)) and y>=x else None
    flow_intervals=[]
    above_intake=0
    for p,q in zip(rs,rs[1:]):
        if p["rev"]!=q["rev"]:continue
        if (q.get("emitted") or 0)>(p.get("emitted") or 0):flow_intervals.append([p["t"],q["t"]])
        if (p["B"].get("above_crest_litres") or 0)>0 and p["B"].get("full_storage_reserved"):
            above_intake+=max(0,(q["B"].get("received_litres") or 0)-(p["B"].get("received_litres") or 0))
    continuous=all(x["ledger"] and x["rev"]==37 for x in rs) and all(q["t"]-p["t"]<=2.25 for p,q in zip(rs,rs[1:]))
    span=flow_intervals[-1][1]-flow_intervals[0][0] if flow_intervals else 0
    result=dict(B=b,C=c,mouth=oid,first=a["t"],last=z["t"],emitted=delta("emitted"),arrived_C=delta("arrived"),relay=delta("relay"),remap=delta("remap"),B_received=bd("received_litres"),B_capacity_growth=bd("capacity_litres"),above_crest_intake_sampled=above_intake,positive_emission_intervals=len(flow_intervals),emission_span_s=span,continuous_sampled=continuous)
    results.append(result)
    lines.append(f"- {result}")
lines.append("Amostras de ~2 s: não demonstram continuidade tick a tick, causalidade da mesma parcela nem exclusividade completa. Não exigir remap para descarga normal. Sem chegada atribuída ou identidade contínua, não declarar B→C comprovado.")
lines.append("HOLD_ORCHESTRATOR_REVIEW; sem promoção automática.")
manifest=[]
for p in sorted(root.rglob("*")):
    if p.is_file():
        h=hashlib.sha256()
        with p.open("rb") as stream:
            for chunk in iter(lambda:stream.read(1024*1024),b""):h.update(chunk)
        manifest.append(dict(path=str(p.relative_to(root)),sha256=h.hexdigest(),bytes=p.stat().st_size))
pathlib.Path("flow-manifest.json").write_text(json.dumps(dict(identity=identity,process_exit=proc,files=manifest),indent=2),encoding="utf-8")
pathlib.Path("flow-compact.json").write_text(json.dumps(dict(event=event,gate=gate,results=results,rows={str(k):v for k,v in tracks.items()}),indent=2),encoding="utf-8")
with pathlib.Path("diagnostic-report.md").open("a",encoding="utf-8") as f:f.write("\n".join(lines)+"\n")
