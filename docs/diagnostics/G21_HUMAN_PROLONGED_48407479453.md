# Human37 10x — alimentação prolongada (diagnóstico)

**Conclusão:** Sem saída fora do par comprovada após 600 s adicionais. Houve progresso; resultado físico inconclusivo quanto à contenção final.

Action: [48407479453](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48407479453); harness SHA: `0dcebc9a96887aaab9d8e9ef98ed71d42c3649e5`; runtime: `0dcebc9a96887aaab9d8e9ef98ed71d42c3649e5`.
Artefato Native 16342473138; DLL 3912EBBFD368D72D253826C27AA0598306EC9EA3FCDFA6B8F5F169B2A93EFF49; Godot 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3.
Resultado job: success; conclusão harness: DIAGNOSTIC_NO_SILL_600S; último tempo observado: 882.749999999745 s.
Gate original: PASS_ORIGINAL_PHASE; carga 193309 / 193276 L; horizonte 282.75000000003 s. Não substitui Human37 oficial.

## Bacia-alvo: fase original → encerramento

| Métrica | Início | Fim | Variação |
|---|---:|---:|---:|
| Fonte (L) | 193309 | 665076 | 471767 |
| Recebido (L) | 91185 | 407877 | 316692 |
| Armazenado (L) | 91185 | 430256 | 339071 |
| Capacidade operativa (L) | 119018 | 477820 | 358802 |
| Capacidade investigada (L) | 119018 | 477820 | 358802 |
| Nível (m) | -1.88874616721666 | -0.506036832990848 | 1.382709334225812 |
| Móvel global (L) | 2368 | 54010 | 51642 |
| Relay (L) | 0 | 0 | 0 |
| Balanço (L) | 0 | 0 | 0 |

IDs observados: rpl:basin:75.
Certificação final: `SPILL_CERTIFIED`; último motivo: `PENDING_G20_DEMAND`.
Amostras: 295; ledger em todas: True.

## Diagnóstico de alimentação e certificação
Amostras de 2 s e contadores por rota permitem localizar a primeira estagnação observável; uma janela sem expansão não prova parede ou contenção.
- Primeira janela observada de >=30 s sem aumento (fonte): não registrado.
- Primeira janela observada de >=30 s sem aumento (absorção): (331.000000000041, 362.050000000048, 'PENDING_BUDGET', 'PENDING_G20_DEMAND').
- Primeira janela observada de >=30 s sem aumento (capacidade operativa): (283.00000000003, 313.000000000037, 'PENDING_G21_INDEPENDENT_GROWTH', 'PENDING_G20_DEMAND').
Motivos finais de alimentadores: [('rpl:basin:20:overflow:0', 'READY'), ('rpl:basin:76:overflow:0', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:1', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:10', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:11', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:2', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:3', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:4', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:5', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:6', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:7', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:8', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:0:g:9', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:1', 'HEAD_BELOW_LIP'), ('rpl:basin:76:overflow:1:g:12', 'HEAD_BELOW_LIP'), ('rpl:lake-opening:2', 'READY'), ('rpl:lake-opening:4', 'READY')].

## Par B ↔ C — busca integral
Identidades resolvidas e estáveis na janela: True; histórico: {'rpl:basin:75': 'B', 'rpl:basin:76': 'C'}.
| Instante | B: nível m / massa L | C: nível m / massa L |
|---|---|---|
| 282.75000000003 | -1.88874616721666 / 91185 | -1.64542149371975 / 19603 |
| 882.749999999745 | -0.506036832990848 / 430256 | 0.32457850628025 / 100657 |

| Boca | Origem | Destino nomeado / estado | Δ emissão L | Δ relay L | Δ remap L |
|---|---|---|---:|---:|---:|
| rpl:basin:75:overflow:0 | rpl:basin:75 |  / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:75:overflow:1 | rpl:basin:75 |  / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 0 | 0 |
| rpl:basin:76:overflow:0 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 0 | 0 | 0 |
| rpl:basin:76:overflow:0:g:1 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 0 | 0 | 0 |
| rpl:basin:76:overflow:0:g:10 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 3004 | 40055 | 0 |
| rpl:basin:76:overflow:0:g:11 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 9 | 1043 | 0 |
| rpl:basin:76:overflow:0:g:2 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 8 | 5139 | 0 |
| rpl:basin:76:overflow:0:g:3 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 5 | 2695 | 0 |
| rpl:basin:76:overflow:0:g:4 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 30 | 4451 | 0 |
| rpl:basin:76:overflow:0:g:5 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 1825 | 21799 | 0 |
| rpl:basin:76:overflow:0:g:6 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 2187 | 32945 | 0 |
| rpl:basin:76:overflow:0:g:7 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 13 | 2812 | 0 |
| rpl:basin:76:overflow:0:g:8 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 510 | 10844 | 0 |
| rpl:basin:76:overflow:0:g:9 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 888 | 9098 | 0 |
| rpl:basin:76:overflow:1 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 0 | 0 | 0 |
| rpl:basin:76:overflow:1:g:12 | rpl:basin:76 | rpl:basin:75 / HEAD_BELOW_LIP | 104 | 4993 | 0 |

Chegadas B→C: 0 L; C→B: 144431 L. São recibos brutos de contato/relay, não aumento líquido de estoque.
Chegadas por boca a owners fora do par: {}.
Relay da nova boca: 0 L; chegada a owner distinto atribuída à mesma boca: 0 L.
Contadores aposentados/ausentes: mouths=[] receipts=[]. Evidência contínua: True.

**Parecer hidráulico do par: BUSCA_SEM_CERTIFICACAO_FORA_DO_PAR.**
Uma chegada em terceiro domínio comprova saída do par observada, não drenagem definitiva do mundo. Uma troca B↔C sem chegada fora do par não comprova escoamento final.

### Alimentação C → B e B → C: horizonte original e encerramento
- C→B: recibos atribuídos às bocas 66524 → 210955 L acumulados; delta 144431 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [('rpl:basin:76:overflow:0', 2512, 35529), ('rpl:basin:76:overflow:0:g:1', 11, 2713), ('rpl:basin:76:overflow:1', 2671, 23088)] → [('rpl:basin:76:overflow:0', 2512, 35529), ('rpl:basin:76:overflow:0:g:1', 11, 2713), ('rpl:basin:76:overflow:0:g:10', 3004, 40055), ('rpl:basin:76:overflow:0:g:11', 9, 1043), ('rpl:basin:76:overflow:0:g:2', 8, 5139), ('rpl:basin:76:overflow:0:g:3', 5, 2695), ('rpl:basin:76:overflow:0:g:4', 30, 4451), ('rpl:basin:76:overflow:0:g:5', 1825, 21799), ('rpl:basin:76:overflow:0:g:6', 2187, 32945), ('rpl:basin:76:overflow:0:g:7', 13, 2812), ('rpl:basin:76:overflow:0:g:8', 510, 10844), ('rpl:basin:76:overflow:0:g:9', 888, 9098), ('rpl:basin:76:overflow:1', 2671, 23088), ('rpl:basin:76:overflow:1:g:12', 104, 4993)]. Contadores não provam chegada sozinhos.
- B→C: recibos atribuídos às bocas 0 → 0 L acumulados; delta 0 L; contadores de bocas com destino nomeado (id, emissão L, relay L) [] → []. Contadores não provam chegada sozinhos.
- Interface física submersa B/C, contadores separados: {'B→C': 0, 'C→B': 0} → {'B→C': 0, 'C→B': 22379} L. Ausência/aposentadoria da interface não significa zero fluxo histórico.
- Amostras com |nível B−C| ≤ 0,002 m: 0; primeira/última: None / None s. Consultar a série para fluxos nos intervalos; amostra não prova ausência de fluxo entre frames.

### Primeiros estados observados de candidatos de soleira (sem inferir que sejam a caverna)
- 282.75000000003 s C: candidato=0 estado=G21_SDF_OWNER_DIRECTIONAL_DROP cota=-1.89048399371975 destino=rpl:basin:75 aceito=True pendente=False queda=0.0879613001372292 nascimento=True.
- 443.900000000067 s B: candidato=0 estado=G20_SDF_CONNECTED_EXTERNAL_DROP cota=-0.553210352609923 destino=None aceito=True pendente=False queda=0.610183126262001 nascimento=False.
- 654.849999999952 s C: candidato=1 estado=G21_SDF_OWNER_DIRECTIONAL_DROP cota=-0.72048399371975 destino=rpl:basin:75 aceito=True pendente=False queda=0.316967568164527 nascimento=True.
- 851.449999999773 s B: candidato=1 estado=G20_SDF_CONNECTED_EXTERNAL_DROP cota=-0.616335352609924 destino=None aceito=True pendente=False queda=0.498057481621585 nascimento=True.
Queda sem receptor ou travessia identificados não comprova ligação à caverna; conferir end-snapshot.json e F9/F10. Primeiro estado amostrado não é causalidade demonstrada.

### Classificação e níveis das bocas ao final
- rpl:basin:75:overflow:0: classe=DROP_WITHOUT_NAMED_RECEIVER; destino=; jusante=-1000000.0; tolerância=0.002; bloqueio nível=False; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:75:overflow:1: classe=DROP_WITHOUT_NAMED_RECEIVER; destino=; jusante=-1000000.0; tolerância=0.002; bloqueio nível=False; selo=None; estado=PHYSICAL_MOUTH_ABOVE_WATER.
- rpl:basin:76:overflow:0: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:1: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:10: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:11: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:2: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:3: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:4: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:5: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:6: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:7: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:8: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:0:g:9: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:1: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- rpl:basin:76:overflow:1:g:12: classe=RESERVOIR_LINK; destino=rpl:basin:75; jusante=-0.506036832990848; tolerância=0.002; bloqueio nível=False; selo=None; estado=HEAD_BELOW_LIP.
- B: capacidade operativa 119018 → 477820 L; investigada 119018 → 477820 L; investigação={'attempts': 3050, 'capacity_investigated_litres': 391051, 'state': 'SPILL_CERTIFIED', 'target_cm': 408, 'visited_nodes': 43254}.
- C: capacidade operativa 19603 → 100657 L; investigada 19603 → 100657 L; investigação={}.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:76:overflow:0=2.
- Primeiro registro amostrado 282.75000000003 s: g21_destination_proof_current:rpl:basin:76:overflow:1=2.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:20:PENDING_BUDGET=25.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:20:PENDING_CPU_BUDGET=109.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:20:PENDING_G20_BRACKET=12.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:20:PENDING_G20_RELEVANT_OUTLETS=188.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:20:SPILL_CERTIFIED=1.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:PENDING_BUDGET=54.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:PENDING_CPU_BUDGET=70.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:PENDING_G20_BRACKET=12.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:PENDING_G20_RELEVANT_OUTLETS=17.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:PENDING_G20_SPILL_HEAD=1.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:PENDING_G21_INDEPENDENT_GROWTH=3.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:PENDING_OPEN_FRONTIER=3.
- Primeiro registro amostrado 282.75000000003 s: g21_independent_search_state:rpl:basin:76:SPILL_CERTIFIED=1.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:20:overflow:0=335.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0=74.
- Primeiro registro amostrado 282.75000000003 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:1=11.
- Primeiro registro amostrado 295.000000000033 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:1=1.
- Primeiro registro amostrado 295.000000000033 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:2=5.
- Primeiro registro amostrado 307.000000000036 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:2=1.
- Primeiro registro amostrado 307.000000000036 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:3=9.
- Primeiro registro amostrado 317.000000000038 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:3=1.
- Primeiro registro amostrado 319.000000000038 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:4=19.
- Primeiro registro amostrado 335.000000000042 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:4=1.
- Primeiro registro amostrado 335.000000000042 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:5=3.
- Primeiro registro amostrado 364.050000000048 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:5=1.
- Primeiro registro amostrado 445.900000000067 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:6=1.
- Primeiro registro amostrado 463.900000000071 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:7=2.
- Primeiro registro amostrado 485.900000000076 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:7=1.
- Primeiro registro amostrado 501.90000000008 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:8=21.
- Primeiro registro amostrado 511.900000000082 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:8=1.
- Primeiro registro amostrado 534.450000000062 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:9=16.
- Primeiro registro amostrado 557.100000000041 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:9=1.
- Primeiro registro amostrado 619.999999999984 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:10=1.
- Primeiro registro amostrado 654.849999999952 s: g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:11=4.
- Primeiro registro amostrado 669.199999999939 s: g21_destination_proof_current:rpl:basin:76:overflow:0:g:11=1.
- Primeiro registro amostrado 669.199999999939 s: g21_destination_proof_current:rpl:basin:76:overflow:1:g:12=1.

### Guardas de relay por boca (Δ na janela)
- g21_adaptive_pose_blocked:rpl:basin:75:overflow:0: 1
- g21_adaptive_pose_blocked:rpl:basin:75:overflow:1: 1
- g21_destination_proof_current:rpl:basin:76:overflow:0: 7
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:1: 19
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:10: 7
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:11: 5
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:2: 18
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:3: 17
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:4: 16
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:5: 15
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:6: 12
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:7: 10
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:8: 9
- g21_destination_proof_current:rpl:basin:76:overflow:0:g:9: 8
- g21_destination_proof_current:rpl:basin:76:overflow:1: 7
- g21_destination_proof_current:rpl:basin:76:overflow:1:g:12: 5
- g21_relay_accepted:rpl:basin:76:overflow:0:g:10: 423
- g21_relay_accepted:rpl:basin:76:overflow:0:g:11: 16
- g21_relay_accepted:rpl:basin:76:overflow:0:g:2: 26
- g21_relay_accepted:rpl:basin:76:overflow:0:g:3: 13
- g21_relay_accepted:rpl:basin:76:overflow:0:g:4: 23
- g21_relay_accepted:rpl:basin:76:overflow:0:g:5: 255
- g21_relay_accepted:rpl:basin:76:overflow:0:g:6: 281
- g21_relay_accepted:rpl:basin:76:overflow:0:g:7: 18
- g21_relay_accepted:rpl:basin:76:overflow:0:g:8: 81
- g21_relay_accepted:rpl:basin:76:overflow:0:g:9: 192
- g21_relay_accepted:rpl:basin:76:overflow:1:g:12: 30
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:10: 8
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:11: 78
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:2: 4
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:4: 2
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:5: 28
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:6: 14
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:7: 10
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:8: 7
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:0:g:9: 323
- g21_relay_guard_exterior_crossing:rpl:basin:76:overflow:1:g:12: 11
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:10: 1016
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:11: 1443
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:2: 758
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:3: 289
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:4: 792
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:5: 1322
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:6: 3392
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:7: 213
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:8: 780
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:0:g:9: 6549
- g21_relay_guard_exterior_pass:rpl:basin:76:overflow:1:g:12: 322
- g21_relay_occupied:rpl:basin:76:overflow:0:g:10: 81
- g21_relay_occupied:rpl:basin:76:overflow:0:g:11: 28
- g21_relay_occupied:rpl:basin:76:overflow:0:g:2: 45
- g21_relay_occupied:rpl:basin:76:overflow:0:g:3: 30
- g21_relay_occupied:rpl:basin:76:overflow:0:g:4: 51
- g21_relay_occupied:rpl:basin:76:overflow:0:g:5: 846
- g21_relay_occupied:rpl:basin:76:overflow:0:g:6: 1373
- g21_relay_occupied:rpl:basin:76:overflow:0:g:7: 30
- g21_relay_occupied:rpl:basin:76:overflow:0:g:8: 59
- g21_relay_occupied:rpl:basin:76:overflow:0:g:9: 24
- g21_relay_occupied:rpl:basin:76:overflow:1:g:12: 29
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:1: 25
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:11: 17
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:2: 14
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:3: 29
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:4: 20
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:5: 8
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:7: 15
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:8: 21
- g21_spill_resume_pending_control:rpl:basin:76:overflow:0:g:9: 16

### Água ainda móvel por boca

Interfaces submersas finais (não somadas aos recibos de boca): [{'awake': True, 'generation_a': 14, 'generation_b': 22, 'head_a_m': -0.506056881680523, 'head_b_m': 0.32457850628025, 'litres_a_to_b': 0, 'litres_b_to_a': 22379, 'negotiated_boundary': True, 'owner_a': 'rpl:basin:75', 'owner_b': 'rpl:basin:76', 'prism_sections': [{'credited_area_m2': 0.00616389844895371, 'from': '(101.28, -1.376741, 44.13715)', 'high_m': -1.27538430070691, 'low_m': -1.37674091904824, 'to': '(101.28, -1.275384, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00616389844895371, 'from': '(101.28, -0.83007, 44.13715)', 'high_m': -0.72871381524221, 'low_m': -0.830070433583537, 'to': '(101.28, -0.728714, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00616389844895371, 'from': '(103.53, -1.630915, 44.13715)', 'high_m': -1.52955828153928, 'low_m': -1.63091489988061, 'to': '(103.53, -1.529558, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00616389844895371, 'from': '(103.53, -0.914795, 44.13715)', 'high_m': -0.813438475519666, 'low_m': -0.914795093860994, 'to': '(103.53, -0.813438, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00616389844895371, 'from': '(105.78, -1.516259, 44.13715)', 'high_m': -1.41490203153928, 'low_m': -1.51625864988061, 'to': '(105.78, -1.414902, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00616389844895371, 'from': '(105.78, -0.876576, 44.13715)', 'high_m': -0.775219725519666, 'low_m': -0.876576343860994, 'to': '(105.78, -0.77522, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00616389844895371, 'from': '(108.03, -1.231259, 44.13715)', 'high_m': -1.12990203153928, 'low_m': -1.23125864988061, 'to': '(108.03, -1.129902, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00616389844895371, 'from': '(108.03, -0.781576, 44.13715)', 'high_m': -0.680219725519666, 'low_m': -0.781576343860994, 'to': '(108.03, -0.68022, 43.46794)', 'width_m': 0.202713236682655}, {'credited_area_m2': 0.00154097461223843, 'from': '(110.28, -0.646078, 44.13715)', 'high_m': -0.595400033114805, 'low_m': -0.646078342285469, 'to': '(110.28, -0.5954, 43.46794)', 'width_m': 0.101356618341327}], 'revision': 37, 'sdf_probes': 6415416, 'section_from': '(101.28, -1.376741, 44.13715)', 'section_high_m': -1.27538430070691, 'section_low_m': -1.37674091904824, 'section_to': '(101.28, -1.275384, 43.46794)', 'section_width_m': 0.202713236682655, 'state': 'DIRECT_WET_TRANSFER', 'type': 'PHYSICAL_SUBMERGED_SECTION', 'wet_area_m2': 0.0508521622038681, 'wet_section_count': 9}].

Referência imediata Action 47903532757: B 89.532 L, C 16.153 L, relay B→C 24.625 L sem chegada e integralmente móvel; C com boca selada e 86.094 tentativas inválidas na janela. Sem prova de drenagem final.

Referência Action 47898151219: cota −1,897408685 m, 289,20 s, B 89.532 L, C 16.153 L, relay B 0 L, chegada B→C 0 L, móvel global 78.173 L; ledger exato. C→B histórico 37.072 L acumulados (não delta da janela).

## Evidências
Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.
Limitação: publicação observada por frame; identidade espacial e proveniência precisam permanecer coerentes. Contadores de boca representam trânsito bruto, não água nova nem armazenamento líquido. O detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.

**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados.
