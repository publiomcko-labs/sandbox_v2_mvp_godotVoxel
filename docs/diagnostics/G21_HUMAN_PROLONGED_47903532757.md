# Human37 10x — alimentação prolongada (diagnóstico)

**Conclusão:** Soleira externa certificada; janela de 60 s observada.

Action: [47903532757](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/47903532757); harness SHA: `a8ede8671fa5eefe5e6a2780ead4c4bcbc3eec0f`; runtime: `a8ede8671fa5eefe5e6a2780ead4c4bcbc3eec0f`.
Artefato Native 16098294000; DLL 666330AD26E808F4052285908E74A84058C7EBB07D01176C01489FBE65E9DF1E; Godot 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3.
Resultado job: success; conclusão harness: DIAGNOSTIC_SILL_CERTIFIED; último tempo observado: 349.200000000045 s.
Gate original: FAIL; carga 193216 / 193276 L; horizonte 282.75000000003 s. Não substitui Human37 oficial.

## Bacia-alvo: fase original → encerramento

| Métrica | Início | Fim | Variação |
|---|---:|---:|---:|
| Fonte (L) | 193216 | 245671 | 52455 |
| Recebido (L) | 87557 | 114157 | 26600 |
| Armazenado (L) | 87557 | 89532 | 1975 |
| Capacidade operativa (L) | 88048 | 89532 | 1484 |
| Capacidade investigada (L) | 88048 | 124030 | 35982 |
| Nível (m) | -1.91350427986018 | -1.89740854618621 | 0.016095733673969992 |
| Móvel global (L) | 27673 | 78153 | 50480 |
| Relay (L) | 0 | 24625 | 24625 |
| Balanço (L) | 0 | 0 | 0 |

IDs observados: rpl:basin:112.
Certificação final: `SPILL_CERTIFIED`; último motivo: `PENDING_G20_DEMAND`.
Amostras: 37; ledger em todas: True.

## Soleira e 60 s seguintes
Owner rpl:basin:112; boca rpl:basin:112:overflow:0; cota -1.89740868499943 m; primeira observação 289.200000000031 s; receptor certificado rpl:basin:113; head jusante -1.93827237399334.
Janela observada: 60.00000000001398 s.
| Instante | Emissão acumulada L | Relay acumulado L | Chegadas por destino (acumuladas L) | Nível m |
|---|---:|---:|---|---:|
| 289.200000000031 | 0 | 0 | {} | -1.8993954932493 |
| 305.000000000035 | 0 | 6925 | {} | -1.89740854618621 |
| 321.000000000039 | 0 | 13225 | {} | -1.89740854618621 |
| 335.000000000042 | 0 | 18825 | {} | -1.89740854618621 |
| 349.200000000045 | 0 | 24625 | {} | -1.89740854618621 |
Chegadas líquidas por ID ainda presente no encerramento: {}. IDs aposentados/merge podem exigir leitura da série, não presumir perda. Emissão e relay são contadores separados; fluxo direto não é chegada atribuída à boca.

## Par B ↔ C — janela após certificação
Identidades resolvidas e estáveis na janela: True; histórico: {'rpl:basin:112': 'B', 'rpl:basin:113': 'C'}.
| Instante | B: nível m / massa L | C: nível m / massa L |
|---|---|---|
| 289.200000000031 | -1.8993954932493 / 89258 | -1.93827237399334 / 16153 |
| 305.000000000035 | -1.89740854618621 / 89532 | -1.93827237399334 / 16153 |
| 321.000000000039 | -1.89740854618621 / 89532 | -1.93827237399334 / 16153 |
| 335.000000000042 | -1.89740854618621 / 89532 | -1.93827237399334 / 16153 |
| 349.200000000045 | -1.89740854618621 / 89532 | -1.93827237399334 / 16153 |

| Boca | Origem | Destino nomeado / estado | Δ emissão L | Δ relay L | Δ remap L |
|---|---|---|---:|---:|---:|
| rpl:basin:112:overflow:0 | rpl:basin:112 | rpl:basin:113 / PHYSICAL_MOUTH_ABOVE_WATER | 0 | 24625 | 0 |
| rpl:basin:113:overflow:0 | rpl:basin:113 |  / SDF_SOLID_OR_SEALED | 0 | 0 | 0 |

Chegadas B→C: 0 L; C→B: 0 L. São recibos brutos de contato/relay, não aumento líquido de estoque.
Chegadas por boca a owners fora do par: {}.
Relay da nova boca: 24625 L; chegada a owner distinto atribuída à mesma boca: 0 L.
Contadores aposentados/ausentes: mouths=[] receipts=[]. Evidência contínua: True.

**Parecer hidráulico do par: RELAY_RESTABELECIDO_SEM_CHEGADA.**
Uma chegada em terceiro domínio comprova saída do par observada, não drenagem definitiva do mundo. Uma troca B↔C sem chegada fora do par não comprova escoamento final.

### Guardas de relay por boca (Δ na janela)
- g21_relay_accepted:rpl:basin:112:overflow:0: 265
- g21_relay_guard_exterior_crossing:rpl:basin:112:overflow:0: 20
- g21_relay_guard_exterior_pass:rpl:basin:112:overflow:0: 13
- g21_relay_invalid:rpl:basin:113:overflow:0: 86094
- g21_relay_occupied:rpl:basin:112:overflow:0: 12

### Água ainda móvel por boca
- rpl:basin:112:overflow:0: 24625 L / 34 parcelas; fases {'ACTIVE': 4960, 'SETTLING_UNCERTIFIED': 19665}; posições de amostra [{'id': 2545, 'litres': 499, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(103.2216, -3.529425, 42.2375)', 'relay_origin_opening': 'rpl:lake-opening:4'}, {'id': 2543, 'litres': 2086, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(104.0027, -3.524106, 42.40981)', 'relay_origin_opening': 'rpl:lake-opening:4'}, {'id': 2562, 'litres': 1260, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(104.8222, -3.582646, 41.67347)', 'relay_origin_opening': 'rpl:lake-opening:4'}, {'id': 2577, 'litres': 2100, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(104.1007, -3.689677, 42.31923)', 'relay_origin_opening': 'rpl:lake-opening:4'}, {'id': 2607, 'litres': 2120, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(104.6401, -3.51026, 41.61945)', 'relay_origin_opening': 'rpl:lake-opening:4'}, {'id': 2651, 'litres': 1440, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(103.1793, -3.50641, 41.94121)', 'relay_origin_opening': 'rpl:lake-opening:4'}, {'id': 2691, 'litres': 1540, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(104.0774, -3.658151, 42.47765)', 'relay_origin_opening': 'rpl:lake-opening:4'}, {'id': 2710, 'litres': 680, 'phase': 'SETTLING_UNCERTIFIED', 'position': '(104.7314, -3.526339, 42.3424)', 'relay_origin_opening': 'rpl:lake-opening:4'}].

Interfaces submersas finais (não somadas aos recibos de boca): [{'awake': False, 'generation_a': 11, 'generation_b': 9, 'head_a_m': -1.89740854618621, 'head_b_m': -1.93827237399334, 'litres_a_to_b': 0, 'litres_b_to_a': 0, 'owner_a': 'rpl:basin:112', 'owner_b': 'rpl:basin:113', 'revision': 37, 'sdf_probes': 0, 'state': 'FREE_FALL_OR_DRY', 'type': 'PHYSICAL_SUBMERGED_SECTION', 'wet_area_m2': 0.0}].

Referência Action 47898151219: cota −1,897408685 m, 289,20 s, B 89.532 L, C 16.153 L, relay B 0 L, chegada B→C 0 L, móvel global 78.173 L; ledger exato. C→B histórico 37.072 L acumulados (não delta da janela).

## Evidências
Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.
Limitação: publicação observada por frame; identidade espacial e proveniência precisam permanecer coerentes. Contadores de boca representam trânsito bruto, não água nova nem armazenamento líquido. O detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.

**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados.
