"""R9-F observational gate. Do not substitute relay or gross contact for direct retention."""
import json, os, pathlib, sys
root=pathlib.Path(sys.argv[1])
def load_one(name):
    files=list(root.rglob(name))
    if len(files)!=1:return {}
    try:return json.loads(files[0].read_text(encoding="utf-8-sig"))
    except (OSError,ValueError):return {}
def load_series(name):
    files=list(root.rglob(name))
    if len(files)!=1:return []
    try:return [json.loads(line) for line in files[0].read_text(encoding="utf-8-sig").splitlines() if line.strip()]
    except (OSError,ValueError):return []
rows=load_series("r9f-trajectory.jsonl")
series=load_series("series.jsonl")
end=load_one("end-snapshot.json")
identity=load_one("identity.json")
gate=load_one("original-gate.json")
meta=load_one("metadata.json")
p=load_one("process_exit.json")
valid=bool(rows and series and end and identity and meta and p)
valid=valid and os.environ.get("DIAG_JOB_RESULT")=="success" and os.environ.get("NATIVE_JOB_RESULT")=="success"
valid=valid and identity.get("harness_sha")==identity.get("runtime_sha")==os.environ.get("GITHUB_SHA") and identity.get("run_id")==os.environ.get("GITHUB_RUN_ID") and identity.get("job_status")=="success"
valid=valid and p.get("exit_code")==0 and p.get("metadata_present") is True and p.get("launcher_kill_reason") is None and p.get("failure_reason") is None
valid=valid and p.get("runtime")==identity.get("runtime_sha") and meta.get("final",{}).get("ledger_exact") is True
valid=valid and all(r.get("revision")==37 and r.get("ledger_exact") is True and not r.get("truncated") for r in rows)
valid=valid and all(r.get("revision")==37 and r.get("ledger_exact") is True and r.get("balance_litres")==0 for r in series)
valid=valid and end.get("revision")==37 and end.get("ledger_exact") is True and not end.get("r9f_receipts_truncated")
valid=valid and all(a.get("sim_s",-1)<=b.get("sim_s",-1) for a,b in zip(rows,rows[1:]))
valid=valid and bool(rows and rows[-1].get("sim_s",0)>=882.75-1e-4)
original_ok=gate.get("status")=="PASS_ORIGINAL_PHASE" and gate.get("revision")==37 and gate.get("sim_s",0)>=282.75-1e-4 and gate.get("source_emitted_litres",0)>=193276
roles={role:sorted({str(r.get(role,"")) for r in rows}) for role in ("B","C")}
stable=all(len(ids)==1 and ids[0] not in ("","None") for ids in roles.values()) and roles["B"]!=roles["C"]
candidates={}
for row in rows:
    bid=row.get("B")
    for oid,m in row.get("mouths",{}).items():
        if not bid or not m.get("r9f_adaptive_pose") or not m.get("r9f_upstream_proved",0):continue
        pose=m.get("r9f_pose_version")
        if not pose:continue
        key=(bid,oid,pose)
        entry=candidates.setdefault(key,{"first_s":row["sim_s"],"first":m,"last":m,"mobile_outside_peak":0,"mobile_terminal_peak":0,"mobile_confirmed_peak":0,"first_outside_position":None,"counter_decreased":False})
        if m.get("emitted_litres",0)<entry["last"].get("emitted_litres",0):entry["counter_decreased"]=True
        entry["last"]=m
        mob=row.get("mobile",{}).get(oid+"@"+str(pose),{})
        for field,k in (("outside_litres","mobile_outside_peak"),("terminal_litres","mobile_terminal_peak"),("confirmed_litres","mobile_confirmed_peak")):
            entry[k]=max(entry[k],mob.get(field,0))
        if entry["first_outside_position"] is None:
            pos=next((q for q in mob.get("positions",[]) if q.get("outside")),None)
            if pos:entry["first_outside_position"]={"sim_s":row["sim_s"],**pos}
matches=[]
endowners={b.get("id"):b for b in end.get("basins",[])}
last=rows[-1] if rows else {}
pair={last.get("B"),last.get("C")}
for receipt in end.get("r9f_direct_retention",[]):
    key=(receipt.get("source"),receipt.get("mouth"),receipt.get("pose_version"))
    c=candidates.get(key)
    if not c or key[0]!=last.get("B") or receipt.get("destination") in pair:continue
    dst=endowners.get(receipt.get("destination"),{})
    first=c["first"];final=c["last"]
    emitted=final.get("emitted_litres",0)-first.get("emitted_litres",0)
    # Native records count only real absorption/formation of direct adaptive parcels.
    # Distinct live destination and conservative current-domain disjointness
    # are separate from gross historical intake and current retained stock.
    retained=receipt.get("retained_litres",0)
    outside=receipt.get("outside_litres",0)
    terminal=max(receipt.get("terminal_crossed_litres",0),c["mobile_terminal_peak"])
    confirmed=max(receipt.get("confirmed_litres",0),c["mobile_confirmed_peak"])
    admissible=(not c["counter_decreased"] and receipt.get("revision")==37 and emitted>0
        and retained>0 and outside>0 and c["mobile_outside_peak"]>0
        and dst.get("litres",0)>0 and dst.get("revision")==37 and not dst.get("geometry_dirty",True)
        and receipt.get("current_domains_disjoint") is True and final.get("r14_uncrossed_internal_litres",0)==0)
    matches.append({"key":list(key),"emitted_delta_litres":emitted,"direct_retention":receipt,
        "destination_live_litres":dst.get("litres"),"destination_center":dst.get("center"),
        "outside_mobile_peak":c["mobile_outside_peak"],"terminal_evidence_litres":terminal,
        "confirmed_evidence_litres":confirmed,"first_outside_position":c["first_outside_position"],
        "admissible":admissible,"terminal_proven":terminal>0 or confirmed>0})
if not valid or not stable:status="INCONCLUSIVO_IDENTIDADE_OU_EVIDENCIA"
elif not candidates:status="SEM_RECUPERACAO_E3_OBSERVADA"
elif any(m["admissible"] and m["terminal_proven"] for m in matches):status="R9F_CAUSAL_PASS"
elif any(m["admissible"] for m in matches):status="RETENCAO_DIRETA_EXTERNA_SEM_TESTEMUNHA_TERMINAL"
else:status="SEM_RETENCAO_DIRETA_EXTERNA_CERTIFICADA"
receipt={"status":status,"original_ok":original_ok,"technical_evidence_valid":valid,"stable_pair":stable,"roles":roles,
    "rows":len(rows),"series_rows":len(series),"last_sim_s":last.get("sim_s"),"matches":matches,
    "recovered_poses":[{"key":list(k),**v} for k,v in candidates.items()],
    "visible_cave_identity":"UNPROVEN_REQUIRES_SPATIAL_REVIEW","human_acceptance":"PENDING",
    "reference_R9D":{"B_litres":197411,"mobile_litres":295983,"B_emitted_litres":0,"source_emitted_litres":665056},
    "final":{"B_litres":last.get("B_litres"),"mobile_litres":end.get("parcel_litres"),"source_emitted_litres":series[-1].get("source_emitted_litres") if series else None}}
pathlib.Path("r9f-verdict.json").write_text(json.dumps(receipt,indent=2,ensure_ascii=False),encoding="utf-8")
with pathlib.Path("diagnostic-report.md").open("a",encoding="utf-8") as f:
    f.write("\n## R9-F — recuperação, emissão direta e retenção\n\n")
    f.write(f"**R9-F físico: {status}.** Original preservado: {original_ok}; evidência técnica: {valid}; identidades estáveis: {stable}.\n\n")
    f.write(f"- Poses recuperadas observadas: {len(candidates)}; amostras de trajetória: {len(rows)}; horizonte: {last.get('sim_s')} s.\n")
    for m in matches:f.write(f"- Recibo: {json.dumps(m,ensure_ascii=False)}\n")
    f.write(f"- Referência R9-D: {receipt['reference_R9D']}; final R9-F: {receipt['final']}.\n")
    f.write("- O marcador confirmed_departure é separado da testemunha geométrica terminal. Ausência de ambos impede PASS causal. Não há inferência de chegada à caverna a partir de projeção superficial ou de relay.\n")
    f.write("- Identidade visual da caverna ainda requer revisão espacial dos F9/F10, caminho, posição da câmera e recibos; mesmo PASS causal não concede aceite humano nem promoção de pin.\n")
print("R9F_VERDICT",status,"original",original_ok,"poses",len(candidates),"matches",len(matches))
