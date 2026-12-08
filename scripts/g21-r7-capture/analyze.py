"""Build conservative report from raw captured events, preserve exact receipts.
No claim of first historical veto if the replay diverges or the event is absent.
"""
import argparse, hashlib, json, pathlib, collections
p=argparse.ArgumentParser()
p.add_argument("--evidence",required=True);p.add_argument("--historical");p.add_argument("--out",required=True)
p.add_argument("--run",required=True);p.add_argument("--sha",required=True);p.add_argument("--job-status",required=True)
a=p.parse_args(); root=pathlib.Path(a.evidence); out=pathlib.Path(a.out);out.mkdir(parents=True,exist_ok=True)
def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def read_json(path):
    try: return json.loads(path.read_text(encoding="utf-8-sig"))
    except (OSError,ValueError): return None
def read_jsonl(path):
    rows=[]; malformed=[]
    if path:
        with path.open(encoding="utf-8-sig") as f:
            for i,line in enumerate(f,1):
                try: rows.append(json.loads(line))
                except ValueError: malformed.append(i)
    return rows,malformed
def first(name):
    return next(iter(root.rglob(name)),None)
trace=first("decision.jsonl"); rows,malformed=read_jsonl(trace)
groups=collections.defaultdict(list)
for row in rows: groups[row.get("event")].append(row)
matched=next((x for x in groups["publication_end"] if x.get("matched")),None)
begin=next((x for x in reversed(groups["publication_begin"]) if matched and x.get("seq",0)<matched.get("seq",0)),None)
remap=next(iter(groups["remap_turn_end"]),None)
positions=groups["position_end"]; starts=groups["position_begin"]
veto=collections.Counter(x.get("first_veto","UNKNOWN") for x in positions)
witness=groups["interior_witness"]
witness_only=[w for w in witness if w.get("geometric_match") and not w.get("retained_clipped_radius_match")]
actual_only=[w for w in witness_only if not w.get("actual_wet_clipped_radius_match")]
metadata=read_json(first("metadata.json")) if first("metadata.json") else None
gate=read_json(first("original-gate.json")) if first("original-gate.json") else (metadata or {}).get("diagnostic_original_gate")
process=read_json(first("process_exit.json")) if first("process_exit.json") else None
stop=read_json(first("capture-complete.json")) if first("capture-complete.json") else None
series,_=read_jsonl(first("series.jsonl"))
old_series=[]
if a.historical:
    h=next(iter(pathlib.Path(a.historical).rglob("series.jsonl")),None)
    old_series,_=read_jsonl(h)
# Compare samples by time, not index or equal ticks. Report first difference
# at the available matching sampled timestamps; absence of match is not divergence proof.
def target(row):
    for key in ("owner","target","B","target_owner"):
        v=row.get(key)
        if isinstance(v,dict): return v
    pair=row.get("pair",{})
    return pair.get("B",{}) if isinstance(pair,dict) else {}
def val(row, keys):
    for k in keys:
        if k in row:return row[k]
    t=target(row)
    for k in keys:
        if k in t:return t[k]
    return None
diff=None; common=0
original_boundary=None
if series and old_series and series[0].get("phase")=="original_boundary" and old_series[0].get("phase")=="original_boundary":
    x,y=series[0],old_series[0]
    keys=("sim_s","source_emitted_litres","litres","head_m","capacity_operational_litres","capacity_certified_litres","received_litres","mobile_litres","anchor")
    original_boundary={k:{"capture":x.get(k),"historical":y.get(k)} for k in keys if x.get(k)!=y.get(k)}
for x in series:
    candidates=[y for y in old_series if abs(float(y.get("sim_s",-1))-float(x.get("sim_s",-2)))<1e-5]
    if not candidates:continue
    y=candidates[0]; common+=1
    fields=[]
    for keys in (("source_emitted_litres","source_emitted"),("litres","stored_litres","stored","mass"),("capacity_operational_litres","capacity_litres","capacity","operative_capacity_litres"),("received_litres","received"),("mobile_litres","mobile")):
        xx,yy=val(x,keys),val(y,keys)
        if xx is not None and yy is not None and xx!=yy:fields.append({"field":keys[0],"capture":xx,"historical":yy})
    if fields and diff is None:diff={"sim_s":x["sim_s"],"fields":fields}
manifest=read_json(first("manifest.json")) if first("manifest.json") else None
complete=bool(matched and begin and remap and len(starts)==len(positions) and not malformed)
# Preserve machine-readable exact replay input, with all source snapshots and guard receipts,
# not a reconstructed SDF sampler. Full raw file remains in artifact.
compact={"schema":"g21.r7.live.capture.v1","run":int(a.run),"sha":a.sha,"publication":matched,"publication_begin":begin,
    "remap":remap,"first_position":positions[0] if positions else None,"veto_counts":dict(veto),
    "positions":positions,"interior_witnesses":witness,"mouth_attempts":groups["mouth_attempt"],
    "relay_guards":groups["relay_guard"],"relay_attempts":groups["relay_attempt_end"],
    "absorption":groups["tracked_parcel_absorption"],"missing_or_malformed_lines":malformed,
    "snapshot_match_count":common,"first_sampled_difference":diff,"original_boundary_difference":original_boundary,"stop":stop,"process":process,"original_gate":gate,
    "capture_complete":complete,"geometry_only_radius_matches":len(witness_only),"outside_actual_wet_radius_matches":len(actual_only)}
(out/"trace-compact.json").write_text(json.dumps(compact,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
if matched:
    selected={"B_before","C_before","B_after","C_after","B_remap","C_remap","publication_alternatives","mouth_before","mouth_after","relay_mouth","relay_terminal_projection","occupancy_snapshot","relay_sdf","remap_queue_set"}
    raw_input=[x for x in rows if x.get("event") in selected]
    # Real snapshots and receipts, not a claim that all authoritative SDF queries
    # needed for replay can be regenerated offline.
    (out/"focal-real-input.json").write_text(json.dumps({"scope":"captured state; unqueried SDF and historical cache entries unavailable","events":raw_input},indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
receipt={"checkout":a.sha,"run":int(a.run),"runner_manifest":manifest,"files":[{"path":str(f.relative_to(root)).replace("\\","/"),"sha256":digest(f)} for f in sorted(root.rglob("*")) if f.is_file()],"historical_artifact":16178756563,"historical_sha256":"c933857c0188b86e3b659ae53d1d2df6e60802c0d03de264c9cb71d36cc03be4"}
(out/"manifest.json").write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8")
lines=["# G21.1-R7 — recibo automático da captura real","",
    "Status: HOLD_ORCHESTRATOR_REVIEW. Captura diagnóstica, não gate funcional.","",
    f"Action {a.run}; checkout {a.sha}; job {a.job_status}; runtime histórico ca4da2d5e468fa543f7e1715963f5106ffaab54b.",
    f"Eventos válidos {len(rows)}; linhas inválidas {malformed}; publicação alvo {bool(matched)}; turno completo {bool(remap)}; posições {len(positions)}/{len(starts)}.",""]
if begin and matched:
    lines += [f"Primeira publicação alvo: tick {matched.get('tick')}, sim {matched.get('sim_s')} s, revisão {matched.get('revision')}, B {matched.get('B')}, C {matched.get('C')}, boca {matched.get('mouth')}.",
              f"Caminho {begin.get('path')}; limite {matched.get('old_limit')} → {matched.get('new_limit')} L; excedente {matched.get('excess')} L. Alternativas e certificado em focal-real-input.json, a serem confrontados com SDF/contato/níveis. Não presumir validade da soleira apenas pela instalação.",""]
else:lines += ["Não há recibo completo da primeira redução alvo. Conferir identidade espacial, proveniência, trajetória e process_exit.",""]
if remap:
    lines += [f"Primeiro turno: tick {remap.get('tick')}; {remap.get('attempts')} tentativas, {remap.get('positions')} posições, {remap.get('released')} L liberados, ledger {remap.get('ledger')}.",
              f"Primeira posição registrada: {json.dumps(positions[0],ensure_ascii=False) if positions else 'nenhuma (consultar relay_guards)'}",
              f"Veto por posição: {dict(veto)}. Testemunhas de interior geométrico sem match no raio recortado retido: {len(witness_only)}, também sem match no nível molhado real: {len(actual_only)}. Diagnóstico de geometria recortada não certifica caminho SDF nem autoriza remover guarda.",
              f"Absorção da parcela rastreada: {groups['tracked_parcel_absorption']}. Ausência de recibo não prova perda de água; possível coalescência/fragmentação não resolvida.",""]
else:lines+=["Primeiro turno não capturado completo; não atribuir primeira recusa ao histórico.",""]
lines += [f"Parada: {stop}; processo: {process}.",f"Gate oficial original deste replay: {gate}. Gate histórico FAIL preservado.",f"Comparação de amostra original_boundary (mesma fase, tempos podem divergir): {original_boundary}. Amostras em tempos iguais: {common}; primeiro desvio comparável: {diff}. Comparação parcial: tempos não coincidentes e amostras de fase inicial podem faltar; sem igualdade contínua presumida.","",
          "Não autorizar correção física sem revisão do recibo. Próxima ação: avaliar a primeira guarda, evidência da crista e a comparação de prismas com SDF autoritativo; se insuficiente, declarar campo ausente. Não disparar outra GPU.",""]
(out/"report.md").write_text("\n".join(lines),encoding="utf-8")
print("G21_R7_CAPTURE_REPORT",len(rows),complete,dict(veto),stop)
