# Human37 10x — alimentação prolongada (diagnóstico)

**Conclusão:** Execução interrompida ou evidência incompleta; preservar último checkpoint.

Action: [48078416320](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48078416320); harness SHA: `ca4da2d5e468fa543f7e1715963f5106ffaab54b`; runtime: `ca4da2d5e468fa543f7e1715963f5106ffaab54b`.
Artefato Native 16176044431; DLL 7475468CB7AB47641D5793A10F8EFE02259B4F6EBD48EA311038D0209EC2FC65; Godot 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3.
Resultado job: failure; conclusão harness: INTERRUPTED; último tempo observado: 826.399999999796 s.
Gate original: FAIL; carga 193229 / 193276 L; horizonte 282.75000000003 s. Não substitui Human37 oficial.

## Bacia-alvo: fase original → encerramento

| Métrica | Início | Fim | Variação |
|---|---:|---:|---:|
| Fonte (L) | 193229 | 620859 | 427630 |
| Recebido (L) | 87692 | 120810 | 33118 |
| Armazenado (L) | 87692 | 120810 | 33118 |
| Capacidade operativa (L) | 118012 | 109027 | -8985 |
| Capacidade investigada (L) | 118012 | 460155 | 342143 |
| Nível (m) | -1.91454838456023 | -1.6793954932493 | 0.23515289131092998 |
| Móvel global (L) | 27551 | 422063 | 394512 |
| Relay (L) | 0 | 0 | 0 |
| Balanço (L) | 0 | 0 | 0 |

IDs observados: rpl:basin:112.
Certificação final: `SPILL_CERTIFIED`; último motivo: `PENDING_G20_DEMAND`.
Amostras: 263; ledger em todas: True.

## Diagnóstico de alimentação e certificação
Amostras de 2 s e contadores por rota permitem localizar a primeira estagnação observável; uma janela sem expansão não prova parede ou contenção.
- Primeira janela observada de >=30 s sem aumento (fonte): não registrado.
- Primeira janela observada de >=30 s sem aumento (absorção): (377.100000000051, 408.500000000059, 'PENDING_CPU_BUDGET', 'PENDING_G20_DEMAND').
- Primeira janela observada de >=30 s sem aumento (capacidade operativa): (283.00000000003, 313.000000000037, 'PENDING_G21_INDEPENDENT_GROWTH', 'PENDING_BUDGET').
Motivos finais de alimentadores: [('rpl:basin:113:overflow:0', 'SDF_SOLID_OR_SEALED'), ('rpl:basin:54:overflow:0', 'PHYSICAL_MOUTH_ABOVE_WATER'), ('rpl:lake-opening:2', 'READY'), ('rpl:lake-opening:4', 'READY')].

## Par B ↔ C — busca integral
Identidades resolvidas e estáveis na janela: True; histórico: {'rpl:basin:112': 'B', 'rpl:basin:113': 'C'}.
| Instante | B: nível m / massa L | C: nível m / massa L |
|---|---|---|
| 282.75000000003 | -1.91454838456023 / 87692 | -1.9376765972211 / 16153 |
| 826.399999999796 | -1.6793954932493 / 120810 | -1.9376765972211 / 16153 |

| Boca | Origem | Destino nomeado / estado | Δ emissão L | Δ relay L | Δ remap L |
|---|---|---|---:|---:|---:|
| rpl:basin:112:overflow:0 | rpl:basin:112 | rpl:basin:113 / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:112:overflow:0:g:4 | rpl:basin:112 |  / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:112:overflow:1 | rpl:basin:112 |  / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:113:overflow:0 | rpl:basin:113 |  / SDF_SOLID_OR_SEALED | 0 | 0 | 0 |
| rpl:basin:113:overflow:0:g:1 | rpl:basin:113 | rpl:basin:112 / SDF_SOLID_OR_SEALED | 0 | 0 | 0 |
| rpl:basin:113:overflow:0:g:2 | rpl:basin:113 | rpl:basin:112 / SDF_SOLID_OR_SEALED | 0 | 0 | 0 |
| rpl:basin:113:overflow:0:g:3 | rpl:basin:113 | rpl:basin:112 / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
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
- C→B: recibos atribuídos às bocas 37627 → 37627 L acumulados; delta 0 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [('rpl:basin:113:overflow:0:g:1', 0, 0), ('rpl:basin:113:overflow:0:g:2', 0, 0), ('rpl:basin:113:overflow:1', 0, 0), ('rpl:basin:113:overflow:2', 0, 0), ('rpl:basin:113:overflow:3', 0, 0), ('rpl:basin:113:overflow:4', 0, 0)] → [('rpl:basin:113:overflow:0:g:1', 0, 0), ('rpl:basin:113:overflow:0:g:2', 0, 0), ('rpl:basin:113:overflow:0:g:3', 0, 0), ('rpl:basin:113:overflow:1', 0, 0), ('rpl:basin:113:overflow:2', 0, 0), ('rpl:basin:113:overflow:3', 0, 0), ('rpl:basin:113:overflow:4', 0, 0)]. Contadores não provam chegada sozinhos.
- B→C: recibos atribuídos às bocas 0 → 0 L acumulados; delta 0 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [] → [('rpl:basin:112:overflow:0', 0, 0)]. Contadores não provam chegada sozinhos.
- Interface física submersa B/C, contadores separados: {'B→C': 0, 'C→B': 0} → {'B→C': 0, 'C→B': 0} L. Ausência/aposentadoria da interface não significa zero fluxo histórico.
- Amostras com |nível B−C| ≤ 0,002 m: 0; primeira/última: None / None s. Consultar a série para fluxos nos intervalos; amostra não prova ausência de fluxo entre frames.

### Primeiros estados observados de candidatos de soleira (sem inferir que sejam a caverna)
- 282.75000000003 s C: candidato=0 estado=G20_SDF_CONNECTED_EXTERNAL_DROP cota=-1.47923419526031 destino=None aceito=True pendente=False queda=0.183162618835477 nascimento=True.
- 373.050000000051 s B: candidato=0 estado=G21_SDF_OWNER_DIRECTIONAL_DROP cota=-1.73629510414279 destino=rpl:basin:113 aceito=True pendente=False queda=0.051016867009515 nascimento=False.
- 393.800000000055 s B: candidato=0 estado=G20_SDF_CONNECTED_EXTERNAL_DROP cota=-0.782270493249297 destino=None aceito=True pendente=False queda=0.090925692215542 nascimento=False.
- 580.70000000002 s B: candidato=1 estado=G20_SDF_CONNECTED_EXTERNAL_DROP cota=-0.616332993249297 destino=None aceito=True pendente=False queda=0.498057465058715 nascimento=True.
Queda sem receptor ou travessia identificados não comprova ligação à caverna; conferir end-snapshot.json e F9/F10. Primeiro estado amostrado não é causalidade demonstrada.

### Classificação e níveis das bocas ao final
- rpl:basin:112:overflow:0: classe=RESERVOIR_LINK; destino=rpl:basin:113; jusante=-1.9376765972211; tolerância=0.002; bloqueio nível=False; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:112:overflow:0:g:4: classe=DROP_WITHOUT_NAMED_RECEIVER; destino=; jusante=-1000000.0; tolerância=0.002; bloqueio nível=False; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:112:overflow:1: classe=DROP_WITHOUT_NAMED_RECEIVER; destino=; jusante=-1000000.0; tolerância=0.002; bloqueio nível=False; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:0: classe=DESTINATION_PROOF_PENDING; destino=; jusante=-1000000.0; tolerância=0.002; bloqueio nível=False; selo=REFRESH_SPILL_PATH_SOLID; estado=SDF_SOLID_OR_SEALED.
- rpl:basin:113:overflow:0:g:1: classe=DESTINATION_PROOF_PENDING; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=REFRESH_ENTRANCE_SOLID; estado=SDF_SOLID_OR_SEALED.
- rpl:basin:113:overflow:0:g:2: classe=DESTINATION_PROOF_PENDING; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=REFRESH_ENTRANCE_SOLID; estado=SDF_SOLID_OR_SEALED.
- rpl:basin:113:overflow:0:g:3: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:1: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:2: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:3: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:113:overflow:4: classe=RESERVOIR_LINK; destino=rpl:basin:112; jusante=-1.6793954932493; tolerância=0.002; bloqueio nível=True; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- B: capacidade operativa 118012 → 109027 L; investigada 118012 → 460155 L; investigação={'attempts': 2544, 'capacity_investigated_litres': 374409, 'state': 'SPILL_CERTIFIED', 'target_cm': 408, 'visited_nodes': 38819}.
- C: capacidade operativa 16147 → 16147 L; investigada 34817 → 107750 L; investigação={'attempts': 7420, 'capacity_investigated_litres': 107750, 'state': 'PENDING_OPEN_FRONTIER', 'target_cm': 617, 'visited_nodes': 18439}.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:1=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:2=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:3=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:113:overflow:4=738.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_route_solid:rpl:basin:113:overflow:0=882.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_route_solid:rpl:basin:113:overflow:0:g:1=867.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_route_solid:rpl:basin:113:overflow:0:g:2=752.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_BUDGET=109.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_CPU_BUDGET=559.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G20_BRACKET=20.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G20_RELEVANT_OUTLETS=313.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G20_SPILL_HEAD=1.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_G21_INDEPENDENT_GROWTH=6.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:PENDING_OPEN_FRONTIER=17.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:113:SPILL_CERTIFIED=3.
- Primeiro registro amostrado 282.75000000003 s: g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:1=859.
- Primeiro registro amostrado 282.75000000003 s: g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:2=739.
- Primeiro registro amostrado 282.75000000003 s: g21_sealed_route_solid:rpl:basin:113:overflow:0=881.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:113:overflow:0=884.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:113:overflow:0:g:1=143.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:113:overflow:0:g:2=1.
- Primeiro registro amostrado 381.200000000052 s: g21_destination_proof_current:rpl:basin:112:overflow:0=37.
- Primeiro registro amostrado 381.200000000052 s: g21_independent_search_state:rpl:basin:112:PENDING_BUDGET=9.
- Primeiro registro amostrado 381.200000000052 s: g21_independent_search_state:rpl:basin:112:PENDING_CPU_BUDGET=29.
- Primeiro registro amostrado 381.200000000052 s: g21_spill_resume_pending_control:rpl:basin:112:overflow:0=38.
- Primeiro registro amostrado 383.300000000053 s: g21_independent_search_state:rpl:basin:112:PENDING_G20_PARTITION_MIGRATION=4.
- Primeiro registro amostrado 393.800000000055 s: g21_independent_search_state:rpl:basin:112:PENDING_G20_BRACKET=1.
- Primeiro registro amostrado 398.000000000056 s: g21_independent_search_state:rpl:basin:112:PENDING_OPEN_FRONTIER=1.
- Primeiro registro amostrado 408.500000000059 s: g21_destination_proof_current:rpl:basin:113:overflow:0:g:3=15.
- Primeiro registro amostrado 408.500000000059 s: g21_independent_search_state:rpl:basin:112:PENDING_G21_INDEPENDENT_GROWTH=1.
- Primeiro registro amostrado 408.500000000059 s: g21_spill_resume_pending_control:rpl:basin:113:overflow:0:g:3=15.
- Primeiro registro amostrado 540.800000000056 s: g21_independent_search_state:rpl:basin:112:PENDING_G20_RELEVANT_OUTLETS=8.
- Primeiro registro amostrado 580.70000000002 s: g21_independent_search_state:rpl:basin:112:SPILL_CERTIFIED=1.

### Guardas de relay por boca (Δ na janela)
- g21_destination_proof_current:rpl:basin:112:overflow:0: 6520
- g21_destination_proof_current:rpl:basin:113:overflow:0:g:3: 1723
- g21_destination_proof_current:rpl:basin:113:overflow:1: 6523
- g21_destination_proof_current:rpl:basin:113:overflow:2: 6523
- g21_destination_proof_current:rpl:basin:113:overflow:3: 6523
- g21_destination_proof_current:rpl:basin:113:overflow:4: 6523
- g21_destination_route_solid:rpl:basin:113:overflow:0: 6655
- g21_destination_route_solid:rpl:basin:113:overflow:0:g:1: 6655
- g21_destination_route_solid:rpl:basin:113:overflow:0:g:2: 6655
- g21_downstream_pending_proof:rpl:basin:113:overflow:0: 6655
- g21_downstream_pending_proof:rpl:basin:113:overflow:0:g:1: 6655
- g21_downstream_pending_proof:rpl:basin:113:overflow:0:g:2: 6655
- g21_relay_guard_exterior_crossing:rpl:basin:112:overflow:0: 127127
- g21_relay_guard_owned_interior:rpl:basin:112:overflow:0: 1165314
- g21_relay_guard_sealed:rpl:basin:113:overflow:0: 1098213
- g21_relay_internal_position:rpl:basin:112:overflow:0: 62043
- g21_relay_invalid:rpl:basin:113:overflow:0: 1098213
- g21_relay_occupied:rpl:basin:112:overflow:0: 676477
- g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:1: 6655
- g21_sealed_birth_solid:rpl:basin:113:overflow:0:g:2: 6655
- g21_sealed_route_solid:rpl:basin:113:overflow:0: 6655
- g21_spill_resume_pending_control:rpl:basin:112:overflow:0: 2276
- g21_spill_resume_pending_control:rpl:basin:113:overflow:0: 4244
- g21_spill_resume_pending_control:rpl:basin:113:overflow:0:g:3: 2422

### Água ainda móvel por boca

Interfaces submersas finais (não somadas aos recibos de boca): [{'awake': False, 'generation_a': 2287, 'generation_b': 5110, 'head_a_m': -1.6793954932493, 'head_b_m': -1.9376765972211, 'litres_a_to_b': 0, 'litres_b_to_a': 0, 'negotiated_boundary': True, 'owner_a': 'rpl:basin:112', 'owner_b': 'rpl:basin:113', 'revision': 37, 'sdf_probes': 0, 'state': 'FREE_FALL_OR_DRY', 'type': 'PHYSICAL_SUBMERGED_SECTION', 'wet_area_m2': 0.0}].

Referência imediata Action 47903532757: B 89.532 L, C 16.153 L, relay B→C 24.625 L sem chegada e integralmente móvel; C com boca selada e 86.094 tentativas inválidas na janela. Sem prova de drenagem final.

Referência Action 47898151219: cota −1,897408685 m, 289,20 s, B 89.532 L, C 16.153 L, relay B 0 L, chegada B→C 0 L, móvel global 78.173 L; ledger exato. C→B histórico 37.072 L acumulados (não delta da janela).

Interrupção: RPL2_GPU_METADATA_MISSING dir=C:\actios-runner-org1\_work\sandbox_v2_mvp_godotVoxel\sandbox_v2_mvp_godotVoxel\g21-human-prolonged-48078416320\reports\generated\g21-human-prolonged\candidate-10x\20261208-142303-747.

## Evidências
Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.
Limitação: publicação observada por frame; identidade espacial e proveniência precisam permanecer coerentes. Contadores de boca representam trânsito bruto, não água nova nem armazenamento líquido. O detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.

**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados.

Orchestration SHA: 69646d2815026185a06421b23eea46e471b56da3. Source/harness: ca4da2d5e468fa543f7e1715963f5106ffaab54b. CPU receipt: Action 48060392342 attempt 1 (8/8 composed R7 qualification, including historical receipt 16167511509; recheck: success).

