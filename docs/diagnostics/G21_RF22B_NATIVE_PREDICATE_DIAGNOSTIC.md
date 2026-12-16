# RF22B Native — diagnóstico dos predicados de entrada

Data: 2026-12-16 · Branch `exp/v3-reservoir-parcels` · autorização `3bd268fe4f99acf99e946985d98dc522f55b2516`

## Resultado

**`DIAGNOSTIC_BUILD_PASS / PAIRED_PHYSICAL_PARITY_PASS / RF22B_DEMAND_NOT_REACHED`.** A causa de não entrada é identificada: no ponto exato de decisão de `update_retention`, todas as 2.367 observações de parcelas de 1–5 L retornaram observação central conhecida com piso (`central_floor=true`). As nove amostras históricas que mostravam `g20_floor_contact=false` também tinham apoio real, callback presente e vetor de demanda disponível na decisão pareada; no mesmo ID e tick, porém, a observação central direta era conhecida com piso. O predicado de ausência de piso central falhou, por isso nenhuma demanda foi adicionada. **Não houve ajuste de geometria.**

## Identidade e preservação

- Runtime B: `0052631a5733fff591c834237df249f750acc4e9`; sem diff em `native/`, `godot/` ou `third_party.lock`.
- DLL aprovada reutilizada: SHA-256 `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`.
- DLL diagnóstica: SHA-256 `831fa5a14ec65c1820b8a9483da30cd09b23d1c7a663af354d26d7ec8e1ef7fa`.
- Fingerprint R1 `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`; receipt antes/depois `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594`; cache válida após o build.
- Dry graph: uma TU first-party (`src/v3_world_session.cpp`) e um link; zero compilações de dependência e bindings. Build incremental diagnóstico MSVC: 1 TU, 0 `godot-cpp`, 0 bindings, 1 link em 101,222 s. Nenhum build frio.
- A extensão só adicionou eventos de trace para resultados já observados e não adicionou chamadas de `query`/SDF. A DLL de produção e seu cache não foram alterados.

## Execução pareada

O cenário de 95 edições foi repetido com seed `20261119`, `world_id=rf22b_producer_reachability` e roots isolados. Foram 93 edições aceitas, duas sem efeito, revisão 93, 1.837 linhas de timeline e 91,8 s simulados. As timelines baseline/diagnóstico foram idênticas entre si e à execução de 95 edições anteriormente publicada; o ledger permaneceu exato em todas as amostras.

Ambos os processos terminaram com exit code real `12`, `status=FAIL` e razão `FOCAL_NOT_REACHED_OR_GATE_FAILED`. O FAIL significa que o produtor não foi atingido; não é um PASS físico. A DLL diagnóstica registrou 2.367 decisões de entrada, trace completo sem truncamento, zero retorno antecipado de movimento para essas amostras e zero tentativa, callback de prova, fila, produtor ou consumidor. `UNKNOWN` central: zero. Apoio: true em 2.364 registros e false em três; todos os registros ainda falharam pelo piso central presente.

## Correlação das nove observações anteriores

| Parcela | Tick diagnóstico | Snapshot anterior | Observação na decisão | Apoio |
|---:|---:|---|---|---|
| 474 | 1431 | conhecida, sem piso | conhecida, piso presente | sim |
| 448 | 1447 | conhecida, sem piso | conhecida, piso presente | sim |
| 519 | 1507 | conhecida, sem piso | conhecida, piso presente | sim |
| 531 | 1527 | conhecida, sem piso | conhecida, piso presente | sim |
| 588 | 1627 | conhecida, sem piso | conhecida, piso presente | sim |
| 598 | 1639 | conhecida, sem piso | conhecida, piso presente | sim |
| 618 | 1675 | conhecida, sem piso | conhecida, piso presente | sim |
| 628 | 1691 | conhecida, sem piso | conhecida, piso presente | sim |
| 666 | 1755 | conhecida, sem piso | conhecida, piso presente | sim |

Em todos os nove casos, fase `Active`, callback presente, vetor de demanda presente e tamanho zero antes da decisão. O dado histórico `g20_floor_contact` não coincidiu com a observação central direta usada pelo predicado de entrada no mesmo tick. A causa hidráulica imediata fica, portanto, no piso central detectado por `retention_observe`; não se inferiu ausência de apoio nem se mudou a cena para encobrir a divergência entre observáveis.

## Limites e arquivos

- Observado: entrada do produtor não alcançada; nenhuma tentativa `prove_local_floor`, trace SDF do produtor, certificado, fila B, decisão de consumidor, retenção ou controle de revisão.
- Não executados: Actions, build frio, regressões 59+8, benchmarks, testes integrados e etapas C/D/E/RF3.
- Relatório causal, correlação por ID/tick, trace, saídas pareadas, patch, receipt e manifesto: [pacote de evidências](evidence/RF22B_NATIVE_PREDICATE_DIAGNOSTIC/20261216T214000Z-rf22b-predicates/).

Pré-veredito local: **causa de não entrada identificada; parar antes de alterar geometria e aguardar validação técnica independente.**
