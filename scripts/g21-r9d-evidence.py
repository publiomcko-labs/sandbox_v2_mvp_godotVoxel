"""R9-D observational evidence; never infer a full 3-D owner from surface cells."""
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
report = pathlib.Path("diagnostic-report.md")
files = list(root.rglob("series.jsonl"))
rows = []
errors = []
if len(files) != 1:
    errors.append(f"expected one series, found {len(files)}")
else:
    for i, line in enumerate(files[0].read_text(encoding="utf-8-sig").splitlines(), 1):
        try:
            row = json.loads(line)
            if not isinstance(row, dict):
                raise ValueError("not an object")
            rows.append(row)
        except ValueError:
            errors.append(f"invalid series row {i}")

def positive(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and v > 0

def load_one(name):
    paths = list(root.rglob(name))
    if len(paths) != 1:
        return {}
    try:
        return json.loads(paths[0].read_text(encoding="utf-8-sig"))
    except (ValueError, OSError):
        return {}

gate = load_one("original-gate.json")
end = load_one("end-snapshot.json")
lines = ["", "## R9-D — recibos causais específicos de B", "",
         "R8 de referência: Action 48407479453; B final 430256 L, capacidade 477820 L, "
         "C(sill) 390459 L, móvel global 54010 L, emissão B=0 L, chegada externa=0 L.",
         "Esta avaliação não usa AABB ou área de superfície como prova de domínio tridimensional."]
stable = bool(rows) and all(r.get("revision") == 37 and r.get("ledger_exact") is True
                           and r.get("balance_litres") == 0 for r in rows)
roles = {role: {r.get("pair", {}).get(role, {}).get("id") for r in rows}
         for role in ("B", "C")}
stable = stable and all(len(ids) == 1 and None not in ids and "" not in ids for ids in roles.values())
stable = stable and all(r.get("pair", {}).get("resolved") for r in rows)
stable = stable and all(a.get("sim_s", -1) <= b.get("sim_s", -1) for a,b in zip(rows, rows[1:]))
lines.append(f"Identidades por papel: {roles}; sequência/ledger/revisão/identidade coerentes: {stable}.")
lines.append(f"Gate original reproduzido: {gate.get('status', 'ausente')}; erros da série: {errors}.")
mouths, arrivals, footprints, changes = {}, {}, {}, []
previous = None
for row in rows:
    t = row.get("sim_s")
    pair = row.get("pair", {})
    b, c = pair.get("B", {}), pair.get("C", {})
    bid, cid = b.get("id"), c.get("id")
    if previous is not None and bid and bid == previous.get("id"):
        before, after = previous.get("operational_litres"), b.get("operational_litres")
        if isinstance(before, (int,float)) and isinstance(after,(int,float)) and before != after:
            changes.append((t,b.get("generation"),before,after,b.get("physical_sill_capacity_litres"),
                            b.get("above_crest_litres"),b.get("litres"),b.get("sill_m")))
    previous = b
    for o in pair.get("mouths", []):
        oid = o.get("id")
        if not bid or not oid or pair.get("mouth_owners", {}).get(oid) != bid:
            continue
        entry = mouths.setdefault((bid,oid), {"first_seen_s":t,"first_emit":None,"first_mobile":None,
                                              "last":None,"counter_decreased":False})
        last = entry["last"]
        if last and any(isinstance(last.get(k),(int,float)) and isinstance(o.get(k),(int,float))
                        and o[k]<last[k] for k in ("emitted_litres","relay_litres","topology_remap_litres")):
            entry["counter_decreased"] = True
        entry["last"] = {k:o.get(k) for k in ("sill_m","throat","exit","reason","emitted_litres",
                         "relay_litres","topology_remap_litres","source_head_m","live_particle_block_reason",
                         "downstream_owner","hydraulic_class","revision")}
        if entry["first_emit"] is None and positive(o.get("emitted_litres")):
            entry["first_emit"] = {"sim_s":t,"litres":o["emitted_litres"],"sill_m":o.get("sill_m"),
                                   "throat":o.get("throat"),"exit":o.get("exit"),"head":b.get("head_m")}
        mobile=pair.get("mobile_routes",{}).get(oid,{})
        if entry["first_mobile"] is None and positive(mobile.get("litres")):
            entry["first_mobile"]={"sim_s":t,"litres":mobile["litres"],"positions":mobile.get("positions")}
    if bid and cid:
        for owner in pair.get("owner_arrivals", []):
            dst=owner.get("id")
            if not dst or dst in (bid,cid):
                continue
            for oid,value in owner.get("received_from_pair",{}).items():
                if pair.get("mouth_owners",{}).get(oid)!=bid or not positive(value):
                    continue
                key=(bid,oid,dst)
                receipt={"sim_s":t,"received_litres":value,"stored_litres":owner.get("litres"),
                         "center":owner.get("center"),"floor_m":owner.get("floor_m"),
                         "formation_sim_s":owner.get("formation_sim_s"),"revision":owner.get("revision"),
                         "dirty":owner.get("dirty")}
                entry=arrivals.setdefault(key,{"first":receipt,"last":receipt,"counter_decreased":False})
                if value < entry["last"]["received_litres"]:
                    entry["counter_decreased"]=True
                entry["last"]=receipt
    for rec in row.get("r9d_surface_receipts",[]):
        f=rec.get("footprint",{})
        owner=rec.get("owner")
        entry=footprints.setdefault(owner,{"samples":0,"known":0,"truncated":0,"first":None,"last":None})
        entry["samples"]+=1
        entry["known"]+=int(f.get("known") is True)
        entry["truncated"]+=int(f.get("truncated") is True)
        info={"sim_s":t,"role":rec.get("role"),"head_m":f.get("head_m"),
              "generation":f.get("surface_generation"),"cell_count":len(f.get("cells",[])),
              "known":f.get("known"),"truncated":f.get("truncated")}
        if entry["first"] is None:
            entry["first"]=info
        entry["last"]=info
lines += ["", "### Mudanças amostradas do limite operacional de B",
          "| s | geração | limite anterior L | novo L | C(sill) L | acima da crista L | massa L | crista m |",
          "|---:|---:|---:|---:|---:|---:|---:|---:|"]
for change in changes:
    lines.append("| " + " | ".join(map(str,change)) + " |")
if not changes:
    lines.append("Nenhuma mudança observada ou série insuficiente.")
lines += ["", "### Emissão, água móvel e chegada (mesma origem/boca)"]
for key,value in mouths.items():
    lines.append(f"- {key}: {value}")
for key,value in arrivals.items():
    lines.append(f"- Chegada externa {key}: {value}")
lines += ["", "### Superfícies amostradas (células XZ, não volume 3-D)"]
for owner,value in footprints.items():
    lines.append(f"- {owner}: {value}")
if rows:
    last=rows[-1]
    b=last.get("pair",{}).get("B",{})
    lines += ["",f"R9 final: B {b.get('litres')} L, capacidade certificada {b.get('capacity_litres')} L, "
              f"operativa {b.get('operational_litres')} L, C(sill) {b.get('physical_sill_capacity_litres')} L, "
              f"móvel global {last.get('mobile_litres')} L."]
    end_b=next((x for x in end.get("basins",[]) if x.get("id")==b.get("id")),{})
    lines.append(f"Snapshot final de B: centro={end_b.get('center')}; revisão={end_b.get('revision')}; "
                 f"massa={end_b.get('litres')}; retenção acima da crista={end_b.get('g21_above_crest_litres')}.")
    for o in end.get("openings",[]):
        if o.get("source")==b.get("id"):
            lines.append(f"- Trajeto final de {o.get('id')}: {o.get('certified_path',[])}")
matched=[]
for (bid,oid,dst), receipt in arrivals.items():
    mouth=mouths.get((bid,oid),{})
    emission=mouth.get("first_emit")
    first=receipt["first"]
    if (emission and emission["sim_s"] <= first["sim_s"] and not mouth.get("counter_decreased")
        and not receipt["counter_decreased"] and positive(first.get("stored_litres"))
        and first.get("revision")==37 and first.get("dirty") is False):
        matched.append((bid,oid,dst))
verdict="INCONCLUSIVO_EVIDENCIA_OU_IDENTIDADE"
if stable and not errors and gate.get("status")=="PASS_ORIGINAL_PHASE":
    verdict="INCONCLUSIVO_SEM_EMISSAO_B_OBSERVADA"
    if any(m["first_emit"] for m in mouths.values()):
        verdict="INCONCLUSIVO_EMISSAO_SEM_CHEGADA_CAUSAL"
    if matched:
        verdict="PROGRESSO_EMISSAO_CHEGADA_RETENCAO_OBSERVADAS_REVISAO_ESPACIAL_PENDENTE"
lines += ["",f"**R9-D físico: {verdict}.** Correspondências amostradas: {matched}.",
          "O primeiro registro positivo é um limite de observação, não o instante exato de nascimento; "
          "contadores acumulados antes da primeira amostra não demonstram ordem temporal anterior. "
          "A formação autônoma e a não anexação da caverna exigem confronto espacial de crista, "
          "trajetória, F9/F10 e domínio; nenhuma aprovação física automática ou promoção de pin.",
          "HOLD_ORCHESTRATOR_REVIEW."]
with report.open("a",encoding="utf-8") as f:
    f.write("\n".join(lines)+"\n")
print("G21_R9D_EVIDENCE",verdict,"rows",len(rows),"matched",matched)
