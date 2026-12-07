# Human37 10x — alimentação prolongada (diagnóstico)

**Conclusão:** Soleira externa certificada; janela de 60 s observada.

Action: [47898151219](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/47898151219); harness SHA: `401011cbeb40765d306df0e22736efb474247ff2`; runtime: `c42a7699d49b3a1237de63ae7881b467056e672e`.
Artefato Native 16092032441; DLL 1472DFDCB456C8A2C7F0ED1D0376AA4A4A461CAF4A86AFFF158263588338DF84.
Resultado job: success; conclusão harness: DIAGNOSTIC_SILL_CERTIFIED; último tempo observado: 349.250000000045 s.
Gate original: FAIL; carga 193216 / 193276 L; horizonte 282.75000000003 s. Não substitui Human37 oficial.

## Bacia-alvo: fase original → encerramento

| Métrica | Início | Fim | Variação |
|---|---:|---:|---:|
| Fonte (L) | 193216 | 245691 | 52475 |
| Recebido (L) | 87557 | 89532 | 1975 |
| Armazenado (L) | 87557 | 89532 | 1975 |
| Capacidade operativa (L) | 88048 | 89532 | 1484 |
| Capacidade investigada (L) | 88048 | 124030 | 35982 |
| Nível (m) | -1.91350427986018 | -1.89740854618621 | 0.016095733673969992 |
| Móvel global (L) | 27673 | 78173 | 50500 |
| Relay (L) | 0 | 0 | 0 |
| Balanço (L) | 0 | 0 | 0 |

IDs observados: rpl:basin:112.
Certificação final: `SPILL_CERTIFIED`; último motivo: `PENDING_G20_DEMAND`.
Amostras: 37; ledger em todas: True.

## Soleira e 60 s seguintes
Owner rpl:basin:112; boca rpl:basin:112:overflow:0; cota -1.89740868499943 m; primeira observação 289.200000000031 s; receptor certificado rpl:basin:113; head jusante -1.93827237399334.
Janela observada: 60.050000000013995 s.
| Instante | Emissão acumulada L | Relay acumulado L | Chegadas por destino (acumuladas L) | Nível m |
|---|---:|---:|---|---:|
| 289.200000000031 | 0 | 0 | {} | -1.8993954932493 |
| 305.000000000035 | 0 | 0 | {} | -1.89740854618621 |
| 321.000000000039 | 0 | 0 | {} | -1.89740854618621 |
| 335.000000000042 | 0 | 0 | {} | -1.89740854618621 |
| 349.250000000045 | 0 | 0 | {} | -1.89740854618621 |
Chegadas líquidas por ID ainda presente no encerramento: {}. IDs aposentados/merge podem exigir leitura da série, não presumir perda. Emissão e relay são contadores separados; fluxo direto não é chegada atribuída à boca.

## Evidências
Série temporal JSONL, metadata, checkpoints e capturas F9/F10 disponíveis no artefato `g21-human-prolonged-evidence`.
Limitação: publicação observada por frame; o runtime fixado não exporta downstream_owner da boca diretamente, por isso o detector exige recibo efetivo, prova de queda, caminho detalhado e rejeita pares afogados conhecidos.

**HOLD_ORCHESTRATOR_REVIEW** — diagnóstico separado; física, vazão, teste oficial e pin inalterados.
