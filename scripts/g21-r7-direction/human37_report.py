"""Supplement unmodified Human37 prolonged evidence, without invented SDF."""
import json, pathlib, sys, hashlib
root=pathlib.Path(sys.argv[1])
def load(name):
    for f in sorted(root.rglob(name)):
        try: return json.loads(f.read_text(encoding="utf-8-sig"))
        except (OSError,ValueError): pass
    return {}
rows=[]
bad=0
for f in sorted(root.rglob("series.jsonl")):
    for line in f.read_text(encoding="utf-8-sig").splitlines():
        try: rows.append(json.loads(line))
        except ValueError: bad+=1
proc=load("process_exit.json")
identity=load("identity.json")
gate=load("original-gate.json")
lines=["","## G21.1-R7 — direção e retomada",
       f"Recibo do processo: {proc}; gate original: {gate.get('status','não registrado')}.",
       f"Amostras: {len(rows)}; JSON inválido: {bad}; ledger exato: {bool(rows) and all(x.get('ledger_exact') and x.get('balance_litres')==0 for x in rows)}.",
       "Amostragem de 2 s após horizonte oficial, não identifica o primeiro tick; counters acumulados não provam causalidade isoladamente."]
prefixes=("g21_particle_route_pending_terminal_direction:", "g21_static_route_pending_terminal_direction:",
          "g21_relay_guard_terminal_direction:", "g21_terminal_continuation_proved:",
          "g21_terminal_continuation_unknown:", "g21_terminal_continuation_unproved:")
routes={}
for row in rows:
    pair=row.get("pair",{})
    B,C=pair.get("B",{}),pair.get("C",{})
    if not pair.get("resolved"): continue
    bid,cid=B.get("id"),C.get("id")
    if not bid or not cid or bid==cid: continue
    for o in pair.get("mouths",[]):
        if o.get("source")!=bid or o.get("downstream_owner")!=cid: continue
        if not o.get("wet_connection_certified") or not o.get("certified_area_m2",0)>0: continue
        oid=o["id"]
        receipt=sum(d.get("received_from_pair",{}).get(oid,0) for d in pair.get("owner_arrivals",[]) if d.get("id")==cid)
        reasons=row.get("survey_reasons",{})
        rec={"t":row.get("sim_s"),"revision":row.get("revision"),"B":bid,"C":cid,
             "generation_B":B.get("generation"),"generation_C":C.get("generation"),
             "mass_B":B.get("litres"),"limit_B":B.get("operational_litres"),"capacity_B":B.get("capacity_litres"),
             "head_B":B.get("head_m"),"head_C":C.get("head_m"),"received_B":B.get("received_litres"),
             "sill":o.get("sill_m"),"area":o.get("certified_area_m2"),"mouth_state":o.get("reason"),
             "particle_blocked":o.get("downstream_particle_blocked"),"drowned":o.get("downstream_drowned"),
             "level_blocked":o.get("downstream_level_blocked"),"wet":o.get("wet_connection_certified"),
             "remap":o.get("topology_remap_litres"),"relay":o.get("relay_litres"),"emission":o.get("emitted_litres"),
             "arrival_C":receipt,"mobile":pair.get("mobile_routes",{}).get(oid,{}).get("litres",0),
             "reasons":{p[:-1]:reasons.get(p+oid,0) for p in prefixes}}
        routes.setdefault(oid,[]).append(rec)
def delta(a,b,k):
    v,w=a.get(k),b.get(k)
    return w-v if isinstance(v,(int,float)) and isinstance(w,(int,float)) and w>=v else None
proved=[];recovered=[];pending=[]
for oid,rs in sorted(routes.items()):
    first,last=rs[0],rs[-1]
    lines += ["",f"### B→C: {oid}",f"- Primeira observação: {first}",f"- Última observação: {last}"]
    stable=all((x["B"],x["C"],x["revision"])==(first["B"],first["C"],first["revision"]) for x in rs)
    positive=next((x for x in rs if x["reasons"]["g21_terminal_continuation_proved"]>0),None)
    negative=next((x for x in rs if x["reasons"]["g21_particle_route_pending_terminal_direction"]>0 or x["reasons"]["g21_static_route_pending_terminal_direction"]>0),None)
    if negative: lines.append(f"- Primeiro bloqueio direcional amostrado: {negative}")
    if positive:
        lines.append(f"- Primeira prova de continuação amostrada: {positive}")
        proved.append(oid)
    if negative and not positive: pending.append(oid)
    if positive and stable:
        k=rs.index(positive)
        base=rs[k-1] if k>0 else positive
        post=rs[k:]
        remap=next((x for x in post if (delta(base,x,"remap") or 0)>0),None)
        arrival=next((x for x in post if (delta(base,x,"arrival_C") or 0)>0 and remap and x["t"]>=remap["t"]),None)
        resumed=next((x for x in post if arrival and x["t"]>=arrival["t"] and (delta(arrival,x,"received_B") or 0)>0),None)
        lines.append(f"- Deltas desde {base['t']} s: remap={delta(base,last,'remap')}, relay={delta(base,last,'relay')}, emissão={delta(base,last,'emission')}, chegada C={delta(base,last,'arrival_C')}, recebido B={delta(base,last,'received_B')} L.")
        if remap: lines.append(f"- Primeiro remap observado após prova: {remap}")
        if arrival: lines.append(f"- Primeiro aumento de recibo C após remap: {arrival}")
        if resumed: lines.append(f"- Novo aumento de recebimento B após chegada C: {resumed}")
        if remap and arrival and resumed: recovered.append(oid)
    elif positive: lines.append("- Identidade/revisão não contínua: não atribuir deltas.")
if not routes: lines.append("Nenhuma boca B→C com identidade e seção resolvidas na série; inconclusivo.")
lines+=["",f"Continuações comprovadas pelo contador de produção: {proved}; bloqueios sem prova posterior amostrada: {pending}.",
        f"Sequência amostrada prova → remap → chegada C → nova absorção B: {recovered}.",
        "Fluxo direto submerso separado. Chegada B→C não prova saída do par. Sequência amostrada não rastreia identidade de parcela.",
        "Se não houver recusa observada, o caminho negativo histórico pode não ter sido exercitado. PASS diagnóstico não significa PASS oficial.",
        "HOLD_ORCHESTRATOR_REVIEW; sem promoção automática."]
manifest=[]
for f in sorted(root.rglob("*")):
    if f.is_file():
        h=hashlib.sha256()
        with f.open("rb") as stream:
            for chunk in iter(lambda:stream.read(1024*1024),b""):h.update(chunk)
        manifest.append({"path":str(f.relative_to(root)),"sha256":h.hexdigest(),"bytes":f.stat().st_size})
pathlib.Path("direction-manifest.json").write_text(json.dumps({"identity":identity,"process_exit":proc,"files":manifest},indent=2),encoding="utf-8")
pathlib.Path("direction-compact.json").write_text(json.dumps({"routes":routes,"proved":proved,"pending":pending,"recovered_sampled":recovered},indent=2),encoding="utf-8")
with pathlib.Path("diagnostic-report.md").open("a",encoding="utf-8") as f: f.write("\n".join(lines)+"\n")
