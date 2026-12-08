"""Summarize measured diagnostic records, including partial/failed runs."""
import json, os, pathlib, statistics, sys
root=pathlib.Path(sys.argv[1])
def load(name):
    for f in root.rglob(name):
        try: return json.loads(f.read_text(encoding="utf-8-sig"))
        except (ValueError,OSError): pass
    return {}
identity=load("identity.json")
m=load("metadata.json")
c=load("checkpoint.json")
g=load("original-gate.json") or m.get("diagnostic_original_gate",{}) or c.get("original_gate",{})
e=load("sill-event.json")
interruption=load("interruption.json")
rows=[]
for f in root.rglob("series.jsonl"):
    for line in f.read_text(encoding="utf-8-sig").splitlines():
        try: rows.append(json.loads(line))
        except ValueError: pass
start=rows[0] if rows else c.get("start_row",{})
last=rows[-1] if rows else c.get("last_row",{})
event=e.get("receipt",{}) or m.get("diagnostic_event",{}) or c.get("event",{})
event_t=e.get("sim_s",m.get("diagnostic_event_sim_s",c.get("event_sim_s",-1)))
outcome=m.get("diagnostic_outcome","INTERRUPTED")
job=os.environ.get("DIAG_JOB_RESULT","unknown")
run=os.environ["GITHUB_RUN_ID"]
url=f"https://github.com/{os.environ['GITHUB_REPOSITORY']}/actions/runs/{run}"
def fmt(v): return "não registrado" if v is None else str(v)
def delta(key,a=start,b=last):
    x,y=a.get(key),b.get(key)
    return y-x if isinstance(x,(float,int)) and isinstance(y,(float,int)) else None
end=last.get("sim_s",m.get("diagnostic_last_sim_s",c.get("sim_s")))
valid=job=="success" and bool(last.get("ledger_exact")) and last.get("balance_litres")==0
post=[r for r in rows if isinstance(event_t,(float,int)) and event_t>=0 and r.get("sim_s",-1)>=event_t-1e-4]
event_row=next((r for r in post if r.get("phase")=="sill_detected"),post[0] if post else {})
if valid and outcome=="DIAGNOSTIC_SILL_CERTIFIED" and event and post and end is not None and end-event_t>=60-1e-4:
    conclusion="Soleira externa certificada; janela de 60 s observada. Descarga e chegada ainda devem ser demonstradas pelos recibos."
elif valid and outcome=="DIAGNOSTIC_NO_SILL_600S" and end is not None and end>=882.75-1e-4:
    conclusion="Sem saída fora do par comprovada após 600 s adicionais."
    if (delta("capacity_certified_litres") or 0)>0 or (delta("received_litres") or 0)>0:
        conclusion+=" Houve progresso; resultado físico inconclusivo quanto à contenção final."
elif valid and outcome=="DIAGNOSTIC_TARGET_UNRESOLVED":
    conclusion="Inconclusivo: identidade da bacia-alvo não pôde ser mantida com segurança."
else:
    conclusion="Execução interrompida ou evidência incompleta; preservar último checkpoint."
lines=["# Human37 10x — alimentação prolongada (diagnóstico)", "",f"**Conclusão:** {conclusion}", "",
       f"Action: [{run}]({url}); harness SHA: `{os.environ['GITHUB_SHA']}`; runtime: `{identity.get('runtime_sha',os.environ['GITHUB_SHA'])}`.",
       f"Artefato Native {identity.get('native_artifact','não registrado')}; DLL {identity.get('dll_sha256','não registrada')}; Godot {identity.get('godot_sha256','não registrado')}.",
       f"Resultado job: {job}; conclusão harness: {outcome}; último tempo observado: {fmt(end)} s.",
       f"Gate original: {g.get('status','não registrado')}; carga {fmt(g.get('source_emitted_litres'))} / 193276 L; horizonte {fmt(g.get('sim_s'))} s. Não substitui Human37 oficial.",
       "", "## Bacia-alvo: fase original → encerramento", "",
       "| Métrica | Início | Fim | Variação |","|---|---:|---:|---:|"]
for key,label in [("source_emitted_litres","Fonte (L)"),("received_litres","Recebido (L)"),("litres","Armazenado (L)"),("capacity_operational_litres","Capacidade operativa (L)"),("capacity_investigated_litres","Capacidade investigada (L)"),("head_m","Nível (m)"),("mobile_litres","Móvel global (L)"),("relay_litres","Relay (L)"),("balance_litres","Balanço (L)")]:
    lines.append(f"| {label} | {fmt(start.get(key))} | {fmt(last.get(key))} | {fmt(delta(key))} |")
lines += ["",f"IDs observados: {', '.join(sorted({str(r.get('target_id')) for r in rows})) or 'nenhum'}.",
          f"Certificação final: `{last.get('certification',{}).get('state','não registrada')}`; último motivo: `{last.get('last_survey_reason','não registrado')}`.",
          f"Amostras: {len(rows)}; ledger em todas: {bool(rows) and all(r.get('ledger_exact') and r.get('balance_litres')==0 for r in rows)}."]
if event:
    oid=event.get("mouth")
    def mouth(r):
        return next((o for o in r.get("pair",{}).get("mouths",[]) if o.get("id")==oid),{})
    def arrived(r):
        return {d["id"]:d.get("received_from_pair",{}).get(oid,0) for d in r.get("pair",{}).get("owner_arrivals",[]) if oid in d.get("received_from_pair",{})}
    lines += ["","## Soleira e 60 s seguintes",f"Owner {event.get('owner')}; boca {oid}; cota {event.get('sill_m')} m; primeira observação {event_t} s; receptor certificado {event.get('receiver') or 'queda externa sem owner nomeado'}; head jusante {fmt(event.get('receiver_head_m'))}.",
              f"Janela observada: {fmt(end-event_t if isinstance(end,(int,float)) and isinstance(event_t,(int,float)) else None)} s.",
              "| Instante | Emissão acumulada L | Relay acumulado L | Chegadas por destino (acumuladas L) | Nível m |","|---|---:|---:|---|---:|"]
    selected=[event_row]
    for k in (15,30,45,60):
        near=next((r for r in post if r.get("sim_s",0)>=event_t+k-1e-4),None)
        if near is not None and near not in selected: selected.append(near)
    if last not in selected: selected.append(last)
    for r in selected:
        o=mouth(r); lines.append(f"| {fmt(r.get('sim_s'))} | {fmt(o.get('emitted_litres'))} | {fmt(o.get('relay_litres'))} | {arrived(r)} | {fmt(r.get('head_m'))} |")
    lines.append(f"Trajeto certificado: {event.get('opening',{}).get('certified_path',[])}; prova: {event.get('proof',{})}. Cota mínima entre as bocas externas qualificadas observadas no instante, não mínimo global do terreno.")
    before,after=arrived(event_row),arrived(last)
    lines.append(f"Chegadas líquidas por ID ainda presente no encerramento: { {k:v-before.get(k,0) for k,v in after.items()} }. IDs aposentados/merge podem exigir leitura da série, não presumir perda. Emissão e relay são contadores separados; fluxo direto não é chegada atribuída à boca.")
else:
    lines += ["","## Diagnóstico de alimentação e certificação","Amostras de 2 s e contadores por rota permitem localizar a primeira estagnação observável; uma janela sem expansão não prova parede ou contenção."]
    for key,label in [("source_emitted_litres","fonte"),("received_litres","absorção"),("capacity_operational_litres","capacidade operativa")]:
        stalled=None
        for i,r in enumerate(rows):
            prior=next((x for x in reversed(rows[:i]) if x.get("sim_s",0)<=r.get("sim_s",0)-30),None)
            if prior and isinstance(r.get(key),(float,int)) and r.get(key)==prior.get(key):
                stalled=(prior.get("sim_s"),r.get("sim_s"),r.get("certification",{}).get("state"),r.get("last_survey_reason"))
                break
        lines.append(f"- Primeira janela observada de >=30 s sem aumento ({label}): {fmt(stalled)}.")
    lines.append(f"Motivos finais de alimentadores: {[(o.get('id'),o.get('reason')) for o in last.get('feeders',[])]}.")
# Account for the entire search even without an outside-pair event.
# A receipt is gross traversal, not net retained storage.
if rows:
    window=post if event else rows
    selected=selected if event else [start,last]
    lines += ["","## Par B ↔ C — janela após certificação" if event else "## Par B ↔ C — busca integral"]
    first_pair=(event_row if event else start).get("pair",{})
    final_pair=last.get("pair",{})
    roles=final_pair.get("role_history",{})
    stable=bool(window) and all(r.get("pair",{}).get("resolved") for r in window)
    for role in ("B","C"):
        ids={r.get("pair",{}).get(role,{}).get("id") for r in window}
        stable=stable and len(ids)==1 and None not in ids
    lines.append(f"Identidades resolvidas e estáveis na janela: {stable}; histórico: {roles}.")
    lines += ["| Instante | B: nível m / massa L | C: nível m / massa L |","|---|---|---|"]
    for r in selected:
        pair=r.get("pair",{})
        a,b=pair.get("B",{}),pair.get("C",{})
        lines.append(f"| {fmt(r.get('sim_s'))} | {fmt(a.get('head_m'))} / {fmt(a.get('litres'))} | {fmt(b.get('head_m'))} / {fmt(b.get('litres'))} |")
    def counters(pair):
        mouth={o["id"]:o for o in pair.get("mouths",[])}
        receipt={(b["id"],oid):v for b in pair.get("owner_arrivals",[]) for oid,v in b.get("received_from_pair",{}).items()}
        return mouth,receipt
    ms,rs=counters(first_pair)
    me,re=counters(final_pair)
    # Missing at baseline is zero only for a genuinely newly published mouth
    # or a newly observed receipt on an otherwise continuous ID. Retired
    # counters are not assumed zero and are exposed as incomplete evidence.
    retired=set(ms)-set(me)
    lost=set(rs)-set(re)
    stable=stable and not retired and not lost
    flows={}
    for oid,o in me.items():
        prior=ms.get(oid,{})
        ds={k:int(o.get(k,0))-int(prior.get(k,0)) for k in ("emitted_litres","relay_litres","topology_remap_litres")}
        flows[oid]=ds
        stable=stable and all(v>=0 for v in ds.values())
    receipts={k:v-rs.get(k,0) for k,v in re.items()}
    stable=stable and all(v>=0 for v in receipts.values())
    b_id=final_pair.get("B",{}).get("id")
    c_id=final_pair.get("C",{}).get("id")
    ids={b_id,c_id}
    routes=final_pair.get("mouth_owners",{})
    b_to_c=sum(v for (dest,oid),v in receipts.items() if dest==c_id and routes.get(oid)==b_id)
    c_to_b=sum(v for (dest,oid),v in receipts.items() if dest==b_id and routes.get(oid)==c_id)
    outside={f"{oid} → {dest}":v for (dest,oid),v in receipts.items()
             if dest not in ids and routes.get(oid) in ids and v>0}
    target_relay=flows.get(event.get("mouth"),{}).get("relay_litres",0)
    target_arrival=sum(v for (dest,oid),v in receipts.items() if oid==event.get("mouth") and dest==event.get("receiver") and dest not in ids)
    lines += ["","| Boca | Origem | Destino nomeado / estado | Δ emissão L | Δ relay L | Δ remap L |",
              "|---|---|---|---:|---:|---:|"]
    for oid,ds in flows.items():
        o=me[oid]
        lines.append(f"| {oid} | {routes.get(oid)} | {o.get('downstream_owner','')} / {o.get('reason','')} | {ds['emitted_litres']} | {ds['relay_litres']} | {ds['topology_remap_litres']} |")
    lines += ["",f"Chegadas B→C: {b_to_c} L; C→B: {c_to_b} L. São recibos brutos de contato/relay, não aumento líquido de estoque.",
        f"Chegadas por boca a owners fora do par: {outside}.",
        f"Relay da nova boca: {target_relay} L; chegada a owner distinto atribuída à mesma boca: {target_arrival} L.",
        f"Contadores aposentados/ausentes: mouths={sorted(retired)} receipts={sorted(lost)}. Evidência contínua: {stable}."]
    if not stable:
        verdict="INCONCLUSIVO_IDENTIDADE_OU_CONTADORES"
    elif not event:
        verdict="BUSCA_SEM_CERTIFICACAO_FORA_DO_PAR"
    elif target_relay<=0:
        verdict="RELAY_NAO_RESTABELECIDO"
    elif target_arrival<=0:
        verdict="RELAY_RESTABELECIDO_SEM_CHEGADA"
    elif outside:
        verdict="RELAY_E_CHEGADA_COM_SAIDA_DO_PAR_OBSERVADA"
    else:
        verdict="RELAY_E_CHEGADA_SEM_ESCOAMENTO_FINAL_COMPROVADO"
    if event and valid and outcome=="DIAGNOSTIC_SILL_CERTIFIED" and end is not None and end-event_t>=60-1e-4:
        if stable and target_arrival>0 and (target_relay>0 or flows.get(event.get("mouth"),{}).get("emitted_litres",0)>0):
            lines[2]="**Conclusão:** Descarga e chegada a terceiro reservatório observadas pela boca certificada; janela de 60 s concluída. Não prova drenagem definitiva do mundo."
        else:
            lines[2]="**Conclusão:** Inconclusivo quanto à saída efetiva do par: soleira externa certificada, porém falta recibo contínuo de emissão/relay e chegada após a certificação."
    if stable and event and target_arrival>0 and target_relay<=0 and flows.get(event.get("mouth"),{}).get("emitted_litres",0)>0:
        verdict="EMISSAO_E_CHEGADA_COM_SAIDA_DO_PAR_OBSERVADA"
    lines += ["",f"**Parecer hidráulico do par: {verdict}.**",
              "Uma chegada em terceiro domínio comprova saída do par observada, não drenagem definitiva do mundo. Uma troca B↔C sem chegada fora do par não comprova escoamento final."]
    # Full diagnostic interval, including transfers before an outside event.
    # Report mouth provenance separately from direct submerged-section counters.
    lines += ["","### Alimentação C → B e B → C: horizonte original e encerramento"]
    def gross_direction(row, src_role, dest_role):
        pair=row.get("pair",{})
        src=pair.get(src_role,{}).get("id")
        dst=pair.get(dest_role,{}).get("id")
        if not pair.get("resolved") or not src or not dst:
            return None,None
        mouth_ids={oid for oid,owner in pair.get("mouth_owners",{}).items() if owner==src}
        mouth_received=sum(v for d in pair.get("owner_arrivals",[]) if d.get("id")==dst for oid,v in d.get("received_from_pair",{}).items() if oid in mouth_ids)
        current_mouths=[o for o in pair.get("mouths",[]) if o.get("id") in mouth_ids and o.get("downstream_owner")==dst]
        return mouth_received, [(o.get("id"),o.get("emitted_litres"),o.get("relay_litres")) for o in current_mouths]
    for a,b in (("C","B"),("B","C")):
        ra,ma=gross_direction(start,a,b)
        rz,mz=gross_direction(last,a,b)
        same_ids=bool(start.get("pair",{}).get("resolved")) and bool(last.get("pair",{}).get("resolved")) and all(start["pair"][role].get("id")==last["pair"][role].get("id") for role in ("B","C"))
        lines.append(f"- {a}→{b}: recibos atribuídos às bocas {fmt(ra)} → {fmt(rz)} L acumulados; delta {fmt(rz-ra if same_ids and ra is not None and rz is not None and rz>=ra else None)} L; contadores de bocas com destino nomeado (id, emissão L, relay L) {ma} → {mz}. Contadores não provam chegada sozinhos.")
    def direct(row):
        pair=row.get("pair",{})
        b=pair.get("B",{}).get("id")
        c=pair.get("C",{}).get("id")
        if not pair.get("resolved") or not b or not c:
            return {}
        out={}
        for link in row.get("physical_interfaces",[]):
            a,z=link.get("owner_a"),link.get("owner_b")
            if {a,z}!={b,c}: continue
            out[f"{'B' if a==b else 'C'}→{'B' if z==b else 'C'}"]=link.get("litres_a_to_b")
            out[f"{'B' if z==b else 'C'}→{'B' if a==b else 'C'}"]=link.get("litres_b_to_a")
        return out
    lines.append(f"- Interface física submersa B/C, contadores separados: {direct(start)} → {direct(last)} L. Ausência/aposentadoria da interface não significa zero fluxo histórico.")
    close_samples=[]
    for row in rows:
        pair=row.get("pair",{})
        h1,h2=pair.get("B",{}).get("head_m"),pair.get("C",{}).get("head_m")
        if pair.get("resolved") and isinstance(h1,(int,float)) and isinstance(h2,(int,float)) and abs(h1-h2)<=0.002:
            close_samples.append(row.get("sim_s"))
    lines.append(f"- Amostras com |nível B−C| ≤ 0,002 m: {len(close_samples)}; primeira/última: {close_samples[0] if close_samples else None} / {close_samples[-1] if close_samples else None} s. Consultar a série para fluxos nos intervalos; amostra não prova ausência de fluxo entre frames.")
    if event:
        duration=end-event_t if isinstance(end,(int,float)) and isinstance(event_t,(int,float)) else 0
        if duration>0:
            lines.append(f"- Vazão média atribuída à chegada externa na janela: {target_arrival/duration:.6g} L/s; validade depende da continuidade dos recibos ({stable}).")
    else:
        seen_candidates=set()
        lines += ["","### Primeiros estados observados de candidatos de soleira (sem inferir que sejam a caverna)"]
        for row in rows:
            for role in ("B","C"):
                for proof in row.get("pair",{}).get(role,{}).get("sill_candidates",[]):
                    sig=(role,proof.get("candidate"),proof.get("state"),proof.get("receiving_owner"),proof.get("accepted"),proof.get("pending"))
                    if sig in seen_candidates: continue
                    seen_candidates.add(sig)
                    lines.append(f"- {row.get('sim_s')} s {role}: candidato={proof.get('candidate')} estado={proof.get('state')} cota={proof.get('sill_m')} destino={proof.get('receiving_owner')} aceito={proof.get('accepted')} pendente={proof.get('pending')} queda={proof.get('external_drop_m')} nascimento={proof.get('minimum_birth_certified')}.")
        lines.append("Queda sem receptor ou travessia identificados não comprova ligação à caverna; conferir end-snapshot.json e F9/F10. Primeiro estado amostrado não é causalidade demonstrada.")
    lines += ["","### Classificação e níveis das bocas ao final"]
    for oid,o in sorted(me.items()):
        lines.append(f"- {oid}: classe={o.get('hydraulic_class')}; destino={o.get('downstream_owner')}; jusante={o.get('downstream_live_head_m')}; tolerância={o.get('head_equalization_tolerance_m')}; bloqueio nível={o.get('downstream_level_blocked')}; selo={o.get('seal_reason')}; estado={o.get('reason')}.")
    for role in ("B","C"):
        a0,a1=first_pair.get(role,{}),final_pair.get(role,{})
        lines.append(f"- {role}: capacidade operativa {a0.get('operational_litres')} → {a1.get('operational_litres')} L; investigada {a0.get('investigated_litres')} → {a1.get('investigated_litres')} L; investigação={a1.get('independent_investigation',{})}.")
    seen=set()
    for row in window:
        for key,value in row.get("survey_reasons",{}).items():
            if key in seen or not value or not key.startswith(("g21_independent_search_state:","g21_sealed_","g21_destination_","g21_spill_resume_pending_control:")):
                continue
            seen.add(key)
            lines.append(f"- Primeiro registro amostrado {row.get('sim_s')} s: {key}={value}.")
    lines += ["","### Guardas de relay por boca (Δ na janela)"]
    guards0=first_pair.get("relay_guards",{})
    for key,value in sorted(final_pair.get("relay_guards",{}).items()):
        change=value-guards0.get(key,0)
        if change: lines.append(f"- {key}: {change}")
    lines += ["","### Água ainda móvel por boca"]
    for oid,data in final_pair.get("mobile_routes",{}).items():
        lines.append(f"- {oid}: {data.get('litres')} L / {data.get('count')} parcelas; fases {data.get('phase_litres')}; posições de amostra {data.get('positions')}.")
    lines += ["",f"Interfaces submersas finais (não somadas aos recibos de boca): {last.get('physical_interfaces',[])}."]
    lines += ["","Referência imediata Action 47903532757: B 89.532 L, C 16.153 L, relay B→C 24.625 L sem chegada e integralmente móvel; C com boca selada e 86.094 tentativas inválidas na janela. Sem prova de drenagem final."]
    lines += ["","Referência Action 47898151219: cota −1,897408685 m, 289,20 s, B 89.532 L, C 16.153 L, relay B 0 L, chegada B→C 0 L, móvel global 78.173 L; ledger exato. C→B histórico 37.072 L acumulados (não delta da janela)."]
if interruption:
    lines += ["",f"Interrupção: {interruption.get('reason','não identificada')}."]
lines += ["","## Evidências","Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.","Limitação: publicação observada por frame; identidade espacial e proveniência precisam permanecer coerentes. Contadores de boca representam trânsito bruto, não água nova nem armazenamento líquido. O detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.","","**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados."]
pathlib.Path("diagnostic-report.md").write_text("\n".join(lines)+"\n",encoding="utf-8")
