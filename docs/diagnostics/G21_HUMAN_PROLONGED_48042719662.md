# Human37 10x — alimentação prolongada (diagnóstico)

**Conclusão:** Sem saída fora do par comprovada após 600 s adicionais. Houve progresso; resultado físico inconclusivo quanto à contenção final.

Action: [48042719662](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48042719662); harness SHA: `89603b8f4553f4b3387cff0002f27740a557eb03`; runtime: `89603b8f4553f4b3387cff0002f27740a557eb03`.
Artefato Native 16160263319; DLL D6F5769687F36106ECA670319C615B32874A204E6D64AFD084515C564D11AE38; Godot 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3.
Resultado job: success; conclusão harness: DIAGNOSTIC_NO_SILL_600S; último tempo observado: 882.799999999745 s.
Gate original: FAIL; carga 193216 / 193276 L; horizonte 282.75000000003 s. Não substitui Human37 oficial.

## Bacia-alvo: fase original → encerramento

| Métrica | Início | Fim | Variação |
|---|---:|---:|---:|
| Fonte (L) | 193216 | 665065 | 471849 |
| Recebido (L) | 87557 | 120810 | 33253 |
| Armazenado (L) | 87557 | 120810 | 33253 |
| Capacidade operativa (L) | 118012 | 120810 | 2798 |
| Capacidade investigada (L) | 118012 | 146113 | 28101 |
| Nível (m) | -1.91557018292535 | -1.6793954932493 | 0.23617468967604993 |
| Móvel global (L) | 27673 | 466269 | 438596 |
| Relay (L) | 0 | 0 | 0 |
| Balanço (L) | 0 | 0 | 0 |

IDs observados: rpl:basin:112.
Certificação final: `PENDING_G20_RETAINED_OVERLAP`; último motivo: `PENDING_BUDGET`.
Amostras: 293; ledger em todas: True.

## Diagnóstico de alimentação e certificação
Amostras de 2 s e contadores por rota permitem localizar a primeira estagnação observável; uma janela sem expansão não prova parede ou contenção.
- Primeira janela observada de >=30 s sem aumento (fonte): não registrado.
- Primeira janela observada de >=30 s sem aumento (absorção): (377.150000000051, 407.300000000058, 'PENDING_G20_RETAINED_OVERLAP', 'PENDING_G20_DEMAND').
- Primeira janela observada de >=30 s sem aumento (capacidade operativa): (283.00000000003, 313.000000000037, 'PENDING_G21_INDEPENDENT_GROWTH', 'PENDING_G20_DEMAND').
Motivos finais de alimentadores: [('rpl:basin:113:overflow:0', 'SDF_SOLID_OR_SEALED'), ('rpl:basin:54:overflow:0', 'PHYSICAL_MOUTH_ABOVE_WATER'), ('rpl:lake-opening:2', 'PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE'), ('rpl:lake-opening:4', 'PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE')].

## Par B ↔ C — busca integral
Identidades resolvidas e estáveis na janela: True; histórico: {'rpl:basin:112': 'B', 'rpl:basin:113': 'C'}.
| Instante | B: nível m / massa L | C: nível m / massa L |
|---|---|---|
| 282.75000000003 | -1.91557018292535 / 87557 | -1.9376765972211 / 16153 |
| 882.799999999745 | -1.6793954932493 / 120810 | -1.9376765972211 / 16153 |

| Boca | Origem | Destino nomeado / estado | Δ emissão L | Δ relay L | Δ remap L |
|---|---|---|---:|---:|---:|
| rpl:basin:113:overflow:0 | rpl:basin:113 |  / SDF_SOLID_OR_SEALED | 0 | 0 | 0 |
| rpl:basin:113:overflow:0:g:1 | rpl:basin:113 | rpl:basin:112 / SDF_SOLID_OR_SEALED | 0 | 0 | 0 |
| rpl:basin:113:overflow:0:g:2 | rpl:basin:113 | rpl:basin:112 / SDF_SOLID_OR_SEALED | 0 | 0 | 0 |
| rpl:basin:113:overflow:0:g:3 | rpl:basin:113 |  / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:113:overflow:1 | rpl:basin:113 | rpl:basin:112 / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:113:overflow:2 | rpl:basin:113 | rpl:basin:112 / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:113:overflow:3 | rpl:basin:113 | rpl:basin:112 / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:113:overflow:4 | rpl:basin:113 | rpl:basin:112 / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |

Chegadas B→C: 0 L; C→B: 0 L. São recibos brutos de contato/relay, não aumento líquido de estoque.
Chegadas por boca a owners fora do par: {}.
Relay da nova boca: 0 L; chegada a owner distinto atribuída à mesma boca: 0 L.
Contadores aposentados/ausentes: mouths=[] receipts=[]. Evidência contínua: True.

**Parecer hidráulico do par: BUSCA_SEM_CERTIFICACAO_FORA_DO_PAR.**
Uma chegada em terceiro domínio comprova saída do par observada, não drenagem definitiva do mundo. Uma troca B↔C sem chegada fora do par não comprova escoamento final.

### Alimentação C → B e B → C: horizonte original e encerramento
- C→B: recibos atribuídos às bocas 37072 → 37072 L acumulados; delta 0 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [('rpl:basin:113:overflow:0:g:1', 0, 0), ('rpl:basin:113:overflow:0:g:2', 0, 0), ('rpl:basin:113:overflow:1', 0, 0), ('rpl:basin:113:overflow:2', 0, 0), ('rpl:basin:113:overflow:3', 0, 0), ('rpl:basin:113:overflow:4', 0, 0)] → [('rpl:basin:113:overflow:0:g:1', 0, 0), ('rpl:basin:113:overflow:0:g:2', 0, 0), ('rpl:basin:113:overflow:1', 0, 0), ('rpl:basin:113:overflow:2', 0, 0), ('rpl:basin:113:overflow:3', 0, 0), ('rpl:basin:113:overflow:4', 0, 0)]. Contadores não provam chegada sozinhos.
- B→C: recibos atribuídos às bocas 0 → 0 L acumulados; delta 0 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [] → []. Contadores não provam chegada sozinhos.
- Interface física submersa B/C, contadores separados: {'B→C': 0, 'C→B': 0} → {'B→C': 0, 'C→B': 0} L. Ausência/aposentadoria da interface não significa zero fluxo histórico.
- Amostras com |nível B−C| ≤ 0,002 m: 0; primeira/última: None / None s. Consultar a série para fluxos nos intervalos; amostra não prova ausência de fluxo entre frames.

### Primeiros estados observados de candidatos de soleira (sem inferir que sejam a caverna)
- 282.75000000003 s C: candidato=0 estado=G20_SDF_CONNECTED_EXTERNAL_DROP cota=-1.47923419526031 destino=None aceito=True pendente=False queda=0.183162618835477 nascimento=True.
- 373.100000000051 s B: candidato=0 estado=G21_SDF_OWNER_DIRECTIONAL_DROP cota=-1.73629510414279 destino=rpl:basin:113 aceito=True pendente=False queda=0.051016867009515 nascimento=False.
Queda sem receptor ou travessia identificados não comprova ligação à caverna; conferir end-snapshot.json e F9/F10. Primeiro estado amostrado não é causalidade demonstrada.

### Classificação e níveis das bocas ao final
- rpl:basin:113:overflow:0: classe=DESTINATION_PROOF_PENDING; destino=; jusante=-1000000.0; tolerância=0.002; bloqueio nível=False; selo=REFRESH_SPILL_PATH_SOLID; estado=SDF_SOLID_OR_SEALED.
- rpl:basin:113:overflow:0:g:1: classe=DESTINATION_PROOF_PENDING; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=REFRESH_ENTRANCE_SOLID; estado=SDF_SOLID_OR_SEALED.
- rpl:basin:113:overflow:0:g:2: classe=DESTINATION_PROOF_PENDING; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=REFRESH_ENTRANCE_SOLID; estado=SDF_SOLID_OR_SEALED.
- rpl:basin:113:overflow:0:g:3: classe=DROP_WITHOUT_NAMED_RECEIVER; destino=; jusante=-1000000.0; tolerância=0.002; bloqueio nível=False; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:1: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:2: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:3: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:4: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- B: capacidade operativa 118012 → 120810 L; investigada 118012 → 146113 L; investigação={}.
- C: capacidade operativa 16147 → 16147 L; investigada 34817 → 34817 L; investigação={'attempts': 754, 'capacity_investigated_litres': 25660, 'state': 'SPILL_CERTIFIED', 'target_cm': 417, 'visited_nodes': 3429}.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:1=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:2=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:3=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:4=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_route_solid:rpl:basin:113:overflow:0=883.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_route_solid:rpl:basin:113:overflow:0:g:1=868.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_route_solid:rpl:basin:113:overflow:0:g:2=753.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_BUDGET=109.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_CPU_BUDGET=559.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G20_BRACKET=20.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G20_RELEVANT_OUTLETS=313.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G20_SPILL_HEAD=1.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G21_INDEPENDENT_GROWTH=6.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_OPEN_FRONTIER=17.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:SPILL_CERTIFIED=3.
- Primeiro registro amostrado 282.75000000003 s: g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:1=856.
- Primeiro registro amostrado 282.75000000003 s: g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:2=736.
- Primeiro registro amostrado 282.75000000003 s: g21_sealed_route_solid:rpl:basin:113:overflow:0=882.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:113:overflow:0=884.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:113:overflow:0:g:1=143.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:113:overflow:0:g:2=1.

### Guardas de relay por boca (Δ na janela)
- g21_destination_proof_current:rpl:basin:113:overflow:1: 2
- g21_destination_proof_current:rpl:basin:113:overflow:2: 2
- g21_destination_proof_current:rpl:basin:113:overflow:3: 2
- g21_destination_proof_current:rpl:basin:113:overflow:4: 2
- g21_destination_route_solid:rpl:basin:113:overflow:0: 602
- g21_destination_route_solid:rpl:basin:113:overflow:0:g:1: 602
- g21_destination_route_solid:rpl:basin:113:overflow:0:g:2: 602
- g21_downstream_pending_proof:rpl:basin:113:overflow:0: 602
- g21_downstream_pending_proof:rpl:basin:113:overflow:0:g:1: 602
- g21_downstream_pending_proof:rpl:basin:113:overflow:0:g:2: 602
- g21_relay_guard_sealed:rpl:basin:113:overflow:0: 1296145
- g21_relay_invalid:rpl:basin:113:overflow:0: 1296145
- g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:1: 602
- g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:2: 602
- g21_sealed_route_solid:rpl:basin:113:overflow:0: 602

### Água ainda móvel por boca

Interfaces submersas finais (não somadas aos recibos de boca): [{'awake': False, 'generation_a': 10, 'generation_b': 866, 'head_a_m': -1.6793954932493, 'head_b_m': -1.9376765972211, 'litres_a_to_b': 0, 'litres_b_to_a': 0, 'owner_a': 'rpl:basin:112', 'owner_b': 'rpl:basin:113', 'revision': 37, 'sdf_probes': 0, 'state': 'FREE_FALL_OR_DRY', 'type': 'PHYSICAL_SUBMERGED_SECTION', 'wet_area_m2': 0.0}].

Referência imediata Action 47903532757: B 89.532 L, C 16.153 L, relay B→C 24.625 L sem chegada e integralmente móvel; C com boca selada e 86.094 tentativas inválidas na janela. Sem prova de drenagem final.

Referência Action 47898151219: cota −1,897408685 m, 289,20 s, B 89.532 L, C 16.153 L, relay B 0 L, chegada B→C 0 L, móvel global 78.173 L; ledger exato. C→B histórico 37.072 L acumulados (não delta da janela).

## Evidências
Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.
Limitação: publicação observada por frame; identidade espacial e proveniência precisam permanecer coerentes. Contadores de boca representam trânsito bruto, não água nova nem armazenamento líquido. O detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.

**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados.

Orchestration SHA: 8c596829cc88f12aba2e28a036cdc19924dda8af. Source/harness: 89603b8f4553f4b3387cff0002f27740a557eb03. CPU receipt: Action 48035326675 attempt 1 (7/7 + 2/2 from previous run; recheck: success).

