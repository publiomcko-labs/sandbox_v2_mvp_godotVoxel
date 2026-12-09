# Human37 10x — alimentação prolongada (diagnóstico)

**Conclusão:** Sem saída fora do par comprovada após 600 s adicionais. Houve progresso; resultado físico inconclusivo quanto à contenção final.

Action: [48374068809](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48374068809); harness SHA: `1d51a3d11938b4b8fc49d0af8db25c1f5f42b774`; runtime: `59e819a87aa093c79aec3cf3cb10983344e1e36b`.
Artefato Native 16317297547; DLL D2029FF6652AF5D0DECA51427AC781452253F3CC4D3B68DDD78D621722F6A30E; Godot 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3.
Resultado job: success; conclusão harness: DIAGNOSTIC_NO_SILL_600S; último tempo observado: 882.749999999745 s.
Gate original: FAIL; carga 193199 / 193276 L; horizonte 282.75000000003 s. Não substitui Human37 oficial.

## Bacia-alvo: fase original → encerramento

| Métrica | Início | Fim | Variação |
|---|---:|---:|---:|
| Fonte (L) | 193199 | 664960 | 471761 |
| Recebido (L) | 87962 | 283493 | 195531 |
| Armazenado (L) | 87962 | 283730 | 195768 |
| Capacidade operativa (L) | 118966 | 303773 | 184807 |
| Capacidade investigada (L) | 118966 | 303773 | 184807 |
| Nível (m) | -1.91300935689841 | -0.819139679679359 | 1.0938696772190508 |
| Móvel global (L) | 6090 | 196573 | 190483 |
| Relay (L) | 0 | 0 | 0 |
| Balanço (L) | 0 | 0 | 0 |

IDs observados: rpl:basin:51.
Certificação final: `PENDING_G21_INDEPENDENT_GROWTH`; último motivo: `PENDING_CONNECTED_DESCENT`.
Amostras: 292; ledger em todas: True.

## Diagnóstico de alimentação e certificação
Amostras de 2 s e contadores por rota permitem localizar a primeira estagnação observável; uma janela sem expansão não prova parede ou contenção.
- Primeira janela observada de >=30 s sem aumento (fonte): não registrado.
- Primeira janela observada de >=30 s sem aumento (absorção): (379.000000000052, 410.000000000059, 'PENDING_CPU_BUDGET', 'PENDING_G20_DEMAND').
- Primeira janela observada de >=30 s sem aumento (capacidade operativa): (283.00000000003, 313.000000000037, 'PENDING_G21_INDEPENDENT_GROWTH', 'PENDING_G20_DEMAND').
Motivos finais de alimentadores: [('rpl:basin:15:overflow:0', 'PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE'), ('rpl:basin:54:overflow:0', 'HEAD_BELOW_LIP'), ('rpl:basin:54:overflow:0:g:1', 'SDF_SOLID_OR_SEALED'), ('rpl:basin:54:overflow:1', 'HEAD_BELOW_LIP'), ('rpl:lake-opening:2', 'PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE'), ('rpl:lake-opening:4', 'PARCEL_BUDGET_OR_SPATIAL_BACKPRESSURE')].

## Par B ↔ C — busca integral
Identidades resolvidas e estáveis na janela: True; histórico: {'rpl:basin:51': 'B', 'rpl:basin:54': 'C'}.
| Instante | B: nível m / massa L | C: nível m / massa L |
|---|---|---|
| 282.75000000003 | -1.91300935689841 / 87962 | -1.69034447322601 / 18994 |
| 882.749999999745 | -0.819139679679359 / 283730 | -0.640344473226012 / 104504 |

| Boca | Origem | Destino nomeado / estado | Δ emissão L | Δ relay L | Δ remap L |
|---|---|---|---:|---:|---:|
| rpl:basin:54:overflow:0 | rpl:basin:54 | rpl:basin:51 / HEAD_BELOW_LIP | 0 | 0 | 0 |
| rpl:basin:54:overflow:0:g:1 | rpl:basin:54 | rpl:basin:51 / SDF_SOLID_OR_SEALED | 0 | 355 | 0 |
| rpl:basin:54:overflow:1 | rpl:basin:54 | rpl:basin:51 / HEAD_BELOW_LIP | 0 | 0 | 0 |

Chegadas B→C: 0 L; C→B: 355 L. São recibos brutos de contato/relay, não aumento líquido de estoque.
Chegadas por boca a owners fora do par: {}.
Relay da nova boca: 0 L; chegada a owner distinto atribuída à mesma boca: 0 L.
Contadores aposentados/ausentes: mouths=[] receipts=[]. Evidência contínua: True.

**Parecer hidráulico do par: BUSCA_SEM_CERTIFICACAO_FORA_DO_PAR.**
Uma chegada em terceiro domínio comprova saída do par observada, não drenagem definitiva do mundo. Uma troca B↔C sem chegada fora do par não comprova escoamento final.

### Alimentação C → B e B → C: horizonte original e encerramento
- C→B: recibos atribuídos às bocas 63432 → 63787 L acumulados; delta 355 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [('rpl:basin:54:overflow:0', 2949, 34591), ('rpl:basin:54:overflow:1', 2642, 23250)] → [('rpl:basin:54:overflow:0', 2949, 34591), ('rpl:basin:54:overflow:0:g:1', 0, 355), ('rpl:basin:54:overflow:1', 2642, 23250)]. Contadores não provam chegada sozinhos.
- B→C: recibos atribuídos às bocas 0 → 0 L acumulados; delta 0 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [] → []. Contadores não provam chegada sozinhos.
- Interface física submersa B/C, contadores separados: {'B→C': 0, 'C→B': 0} → {'B→C': 0, 'C→B': 237} L. Ausência/aposentadoria da interface não significa zero fluxo histórico.
- Amostras com |nível B−C| ≤ 0,002 m: 0; primeira/última: None / None s. Consultar a série para fluxos nos intervalos; amostra não prova ausência de fluxo entre frames.

### Primeiros estados observados de candidatos de soleira (sem inferir que sejam a caverna)
- 282.75000000003 s C: candidato=0 estado=G21_SDF_OWNER_DIRECTIONAL_DROP cota=-1.59336145276421 destino=rpl:basin:51 aceito=True pendente=False queda=0.143904259758757 nascimento=False.
- 355.000000000046 s C: candidato=0 estado=G20_SDF_CONNECTED_EXTERNAL_DROP cota=-0.867262701031124 destino=None aceito=True pendente=False queda=0.102091290415934 nascimento=False.
Queda sem receptor ou travessia identificados não comprova ligação à caverna; conferir end-snapshot.json e F9/F10. Primeiro estado amostrado não é causalidade demonstrada.

### Classificação e níveis das bocas ao final
- rpl:basin:54:overflow:0: classe=RESERVOIR_LINK; destino=rpl:basin:51; jusante=-0.819139679679359; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:54:overflow:0:g:1: classe=DESTINATION_PROOF_PENDING; destino=rpl:basin:51; jusante=-0.819139679679359; tolerância=0.002; bloqueio nível=False; selo=CORE_BIRTH_SOLID; estado=SDF_SOLID_OR_SEALED.
- rpl:basin:54:overflow:1: classe=RESERVOIR_LINK; destino=rpl:basin:51; jusante=-0.819139679679359; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- B: capacidade operativa 118966 → 303773 L; investigada 118966 → 303773 L; investigação={}.
- C: capacidade operativa 18994 → 104504 L; investigada 18994 → 104504 L; investigação={'attempts': 7074, 'capacity_investigated_litres': 104504, 'state': 'PENDING_CPU_BUDGET', 'target_cm': 451, 'visited_nodes': 137976}.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:54:overflow:0=2.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:54:overflow:1=2.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:15:PENDING_BUDGET=25.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:15:PENDING_CPU_BUDGET=113.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:15:PENDING_G20_BRACKET=13.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:15:PENDING_G20_RELEVANT_OUTLETS=188.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:15:SPILL_CERTIFIED=1.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:54:PENDING_BUDGET=61.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:54:PENDING_CPU_BUDGET=69.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:54:PENDING_G20_BRACKET=9.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:54:PENDING_G20_RELEVANT_OUTLETS=33.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:54:PENDING_G21_INDEPENDENT_GROWTH=1.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:54:PENDING_OPEN_FRONTIER=2.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:15:overflow:0=340.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:54:overflow:0=81.
- Primeiro registro amostrado 291.000000000032 s: g21_spill_resume_pending_control:rpl:basin:54:overflow:0:g:1=9.
- Primeiro registro amostrado 311.000000000036 s: g21_independent_search_state:rpl:basin:54:PENDING_G21_FRONTIER_EXHAUSTED=1.
- Primeiro registro amostrado 315.000000000037 s: g21_destination_route_solid:rpl:basin:54:overflow:0:g:1=1.
- Primeiro registro amostrado 315.000000000037 s: g21_sealed_birth_solid:rpl:basin:54:overflow:0:g:1=1.
- Primeiro registro amostrado 371.00000000005 s: g21_independent_search_state:rpl:basin:54:PENDING_G20_PARTITION_MIGRATION=18.
- Primeiro registro amostrado 375.000000000051 s: g21_independent_search_state:rpl:basin:54:PENDING_G21_FRONTIER_PAGING=2.

### Guardas de relay por boca (Δ na janela)
- g21_destination_proof_current:rpl:basin:54:overflow:0: 6
- g21_destination_proof_current:rpl:basin:54:overflow:1: 6
- g21_destination_route_solid:rpl:basin:54:overflow:0:g:1: 573
- g21_downstream_pending_proof:rpl:basin:54:overflow:0:g:1: 573
- g21_relay_accepted:rpl:basin:54:overflow:0:g:1: 4
- g21_relay_guard_exterior_crossing:rpl:basin:54:overflow:0:g:1: 30
- g21_relay_guard_exterior_pass:rpl:basin:54:overflow:0:g:1: 420
- g21_relay_occupied:rpl:basin:54:overflow:0:g:1: 12
- g21_sealed_birth_solid:rpl:basin:54:overflow:0:g:1: 573
- g21_spill_resume_pending_control:rpl:basin:54:overflow:0:g:1: 6781

### Água ainda móvel por boca

Interfaces submersas finais (não somadas aos recibos de boca): [{'awake': True, 'generation_a': 8, 'generation_b': 19, 'head_a_m': -0.819139679679359, 'head_b_m': -0.640344473226012, 'litres_a_to_b': 0, 'litres_b_to_a': 237, 'negotiated_boundary': True, 'owner_a': 'rpl:basin:51', 'owner_b': 'rpl:basin:54', 'revision': 37, 'sdf_probes': 541144, 'section_from': '(103.4321, -1.397949, 44.0974)', 'section_high_m': -1.36044931485616, 'section_low_m': -1.39794931485616, 'section_to': '(103.4715, -1.360449, 43.46625)', 'section_width_m': 0.075, 'state': 'WET_FRACTIONAL_FLOW', 'type': 'PHYSICAL_SUBMERGED_SECTION', 'wet_area_m2': 0.000843750000000002}].

Referência imediata Action 47903532757: B 89.532 L, C 16.153 L, relay B→C 24.625 L sem chegada e integralmente móvel; C com boca selada e 86.094 tentativas inválidas na janela. Sem prova de drenagem final.

Referência Action 47898151219: cota −1,897408685 m, 289,20 s, B 89.532 L, C 16.153 L, relay B 0 L, chegada B→C 0 L, móvel global 78.173 L; ledger exato. C→B histórico 37.072 L acumulados (não delta da janela).

## Evidências
Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.
Limitação: publicação observada por frame; identidade espacial e proveniência precisam permanecer coerentes. Contadores de boca representam trânsito bruto, não água nova nem armazenamento líquido. O detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.

**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados.
