"""Summarize measured diagnostic records, including partial/failed runs."""
import json, os, pathlib, statistics, sys
root=pathlib.Path(sys.argv[1])
def load(name):
    for f in root.rglob(name):
        try: return json.loads(f.read_text(encoding="utf-8-sig"))
        except (ValueError,OSError): pass
    return {}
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
    conclusion="Soleira externa certificada; janela de 60 s observada."
elif valid and outcome=="DIAGNOSTIC_NO_SILL_600S" and end is not None and end>=882.75-1e-4:
    conclusion="Sem soleira externa comprovada após 600 s adicionais."
    if (delta("capacity_certified_litres") or 0)>0 or (delta("received_litres") or 0)>0:
        conclusion+=" Houve progresso; resultado físico inconclusivo quanto à contenção final."
elif valid and outcome=="DIAGNOSTIC_TARGET_UNRESOLVED":
    conclusion="Inconclusivo: identidade da bacia-alvo não pôde ser mantida com segurança."
else:
    conclusion="Execução interrompida ou evidência incompleta; preservar último checkpoint."
lines=["# Human37 10x — alimentação prolongada (diagnóstico)", "",f"**Conclusão:** {conclusion}", "",
       f"Action: [{run}]({url}); harness SHA: `{os.environ['GITHUB_SHA']}`; runtime: `c42a7699d49b3a1237de63ae7881b467056e672e`.",
       "Artefato Native 16092032441; DLL 1472DFDCB456C8A2C7F0ED1D0376AA4A4A461CAF4A86AFFF158263588338DF84.",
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
        return next((o for o in r.get("outgoing",[]) if o.get("id")==oid),{})
    def arrived(r):
        return {d["id"]:d.get("received_from_target",{}).get(oid,0) for d in r.get("destinations",[]) if oid in d.get("received_from_target",{})}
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
if interruption:
    lines += ["",f"Interrupção: {interruption.get('reason','não identificada')}."]
lines += ["","## Evidências","Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.","Limitação: publicação observada por frame; o runtime fixado não exporta downstream_owner da boca diretamente, por isso o detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.","","**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados."]
pathlib.Path("diagnostic-report.md").write_text("\n".join(lines)+"\n",encoding="utf-8")
