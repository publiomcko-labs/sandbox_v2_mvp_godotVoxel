# RF2.2-D/E — fechamento local e validação integrada

> **OLD — resultados históricos preservados; cenário integrado DEPRECATED.** Consulte o [índice vigente](RF22_TEST_STATUS.md). Não repetir automaticamente o percurso de 95 edições nem variantes. Focais aprovados preservados; nenhuma alteração nos pacotes autenticados.

Data: 2026-12-17 · branch `exp/v3-reservoir-parcels` · base `1b17feec08e30769dd3ca0af303dd6c70dd0481e`.

## Veredito

D e E foram implementados e os focais/regressões Core passaram em GCC e MSVC. A validação Native integrada foi executada em Godot com Voxel Tools, mas **não completou todos os gates físicos pedidos**: o produtor/consumidor RF22B de baixo nível e os caminhos Native de vazão E não foram alcançados. O par terminou com ledger exato, porém `FOCAL_NOT_REACHED_OR_GATE_FAILED` nos dois braços. Portanto não declaro a validação integrada RF2.2-A/B/C/D/E aprovada.

## Causa e correções

- **RF2.2-C, controle adicional de colunas:** a busca de contato encerrava em `Solid/Unknown` ao falhar uma coluna candidata e não examinava as demais. Agora ela continua para a próxima coluna; o novo controle reprova na versão anterior e passa após a correção em GCC/MSVC.
- **RF2.2-D, consultas regionais:** a rotação fixa por `tick % 4` priorizava regiões pendentes e aliasava as seis janelas elegíveis do alvo 33 (ticks 41, 83, 125, 167, 209 e 251). Nenhuma das 249 provas elegíveis virava survey; no tick 41, outro owner consumia o survey. O escalonador agora escolhe, com desempate determinístico por chave, a região elegível com menor tick de vencimento: primeira consulta no tick corrente, continuação pendente no próximo tick e nova consulta ordinária após 200 ticks. Provas atuais e limites seguem obrigatórios; budgets não foram aumentados.
- **RF2.2-E, vazão:** os links G20/G21 usam seção molhada comprovada na revisão atual, carga hidráulica líquida (inclui contrapressão), material/viscosidade e perdas Darcy-Weisbach em passagem lisa, preservando o coeficiente de descarga 0,62 e a área creditada existente. Crédito `q·dt` fracionário só libera litros inteiros; falta de headroom, geometria inválida/UNKNOWN e receptor cheio limpam o crédito. Não foram alterados dt, quantum, capacidade ou limites globais.

## Focais e regressões

Todos os resultados abaixo são `PASS` nos dois compiladores, exceto onde indicado:

- `test_g20_contact`, `test_g20_virtual_flow`, `test_g20_flow_control` e `rf22b_frontier_diagnostic` — GCC/MSVC.
- `test_rpl2_basins`, `test_g20_capacity_runtime` e `test_g21_r7_flow_refactor` — GCC/MSVC; `/bigobj` foi necessário para o focal RPL2 no MSVC.
- RF22-D concorrente: GCC e MSVC selecionaram o alvo na primeira oportunidade elegível (tick 41), fizeram a segunda survey no tick 241 e formaram/absorveram; ledger exato. Controle isolado formou/absorveu no tick 240. Tentativas/extensões permaneceram dentro dos limites existentes.
- RF22-E focal: passagem curta `2,55026 L/s`, longa/estreita `2,34224 L/s`, material mais viscoso `2,203 L/s`; 0,0925529 L/s liberou o primeiro litro em 217 ticks e 0,0108376 L/s em 1.846 ticks. Sem head, com gradiente invertido, obstrução/UNKNOWN ou receptor cheio não houve transferência e o crédito correspondente foi limpo; auditoria Core exata.

## Native R1 e par em terreno voxel real

R1 reutilizou o clone/cache autenticado: uma compilação first-party e um link incremental (100,395 s), zero compilações de `godot-cpp`; receipt/cache antes e depois `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594`, fingerprint estável `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`, DLL de produção preservada (`804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`). A cena carregou no Godot 4.7.2, renderer GL Compatibility, Voxel Tools ativo, GPU GTX 1050 Ti. Não houve build frio nem Actions.

O pareamento usou seed `20261119`, 95 edições iguais (93 aceitas), revisão 93, 1.837 ticks e 91,8 s simulados por braço. DLL baseline SHA-256 `3efc9a35f13f403ad97e0cb52d3fd6eef88dde54c6d2869a72ddfe3e736a3d13`; candidata `2167cd29391289b2499d2a257e55a4f1035bdeea3afb2ed6a587c97b7b8b9886`.

| Observação | Baseline | Candidata | Resultado |
|---|---:|---:|---|
| Reservatórios no fim | 5 | 7 | +2 observados |
| Volume armazenado no fim | 26.375.753 L | 26.376.535 L | +782 L |
| Parcela móvel no fim | 7.593 L | 6.811 L | −782 L |
| Total armazenado + móvel | 26.383.346 L | 26.383.346 L | igual; ledger exato em todas as amostras |
| Emissão acumulada | 56.090 L | 56.192 L | +102 L |
| Absorção acumulada | 48.477 L | 49.361 L | +884 L |
| Aceites gerais de intake G20 | 3.164 | 5.310 | +2.146 |
| Tentativas de contato RF22A | 112 | 356 | 0 aceites nos dois braços |
| Tentativas/aceites de piso RF22B | 0/0 | 0/0 | `NOT_REACHED` |
| Transferência direta G20/G21 e relay | 0 L | 0 L | E Native `NOT_REACHED` |

A pré-checagem SDF confirmou piso central conhecido no cenário histórico, portanto a ausência de tentativas RF22B é uma recusa física legítima, não evidência de falha do produtor. C teve absorções gerais reais; o caminho RF22B de baixo nível permanece fora do alcance deste cenário. D teve mais reservatórios/armazenamento na candidata, mas o primeiro reservatório foi observado aos 70,05 s contra 65,05 s no baseline; não atribuo a diferença total do par exclusivamente ao scheduler. E foi exercitado somente nos focais Core, pois nenhum link real iniciou transferência.

## Métricas comparativas e qualificação

As métricas por subsistema são somas dos mesmos 1.837 snapshots; tempo de residência é uma aproximação por primeira/última observação de cada ID. Distribuição de partículas abaixo conta observações de parcela ao longo do trace, não nascimentos únicos.

| Métrica | Baseline | Candidata | Variação bruta |
|---|---:|---:|---:|
| Partículas ativas no fim / média / pico | 92 / 60,79 / 117 | 88 / 66,30 / 144 | fim −4; média +9,06%; pico +23,08% |
| Observações de parcelas 1–5 L | 2.816 | 4.837 | +71,77% |
| Residência observada média / p95 / máx. | 7,780 / 21,750 / 54,750 s | 8,155 / 23,450 / 70,800 s | piora bruta; sem redução de residência |
| `rpl3_step_ms` soma / média por tick | 40.887,406 / 22,25771 ms | 44.541,627 / 24,24694 ms | +8,94% no custo bruto |
| Movimento | 39.170,201 ms | 42.861,770 ms | +9,42% |
| Survey do absorvedor | 998,629 ms | 845,175 ms | −15,37% |
| Contato intake | 49,047 ms | 88,008 ms | +79,44% |
| Interface | 15,258 ms | 3,889 ms | −74,51% |
| SDF: tempo / consultas | 25.487,824 ms / 32.927.080 | 26.913,704 ms / 35.978.038 | +5,59% / +9,27% |
| Working set / memória privada de pico | 1.105 / 1.351,2 MiB | 1.234,7 / 1.568,4 MiB | +11,74% / +16,07% |
| CPU do processo amostrada / wall do PID final | 56,734 / 68,099 s | 59,359 / 74,263 s | +4,63% CPU; wall +9,05% |
| Carga CPU do sistema média / pico | 5,52% / 46% | 5,03% / 46% | host compartilhado |

O monitor encontrou zero `Runner.Worker`, mas não comprovou exclusividade física do host; os traces também contêm amostras de processos de tentativas anteriores, e os números acima filtram pelo PID final do recibo. Assim, **não há ganho de desempenho qualificado**. A redução de 782 L móveis é contrabalançada exatamente por +782 L armazenados e vem com mais observações de micropartículas e custos brutos maiores; é resultado hidráulico observado, não ganho de throughput.

## Estado A–E e recomendação

- **A:** validação Native anterior preservada; neste par houve 112/356 tentativas de sweep e zero aceites.
- **B:** validação modular Native anterior preservada. Integrado neste par `NOT_REACHED` por piso central físico conhecido; não é aprovado neste cenário.
- **C:** focais funcionais e modular Native anteriores preservados; intake/absorção gerais observados no terreno real. Baixo nível RF22B integrado segue `NOT_REACHED`.
- **D:** correção funcional aprovada nos focais GCC/MSVC e caso concorrente formado/absorvido; par Native mostrou dois reservatórios e +782 L líquidos a mais, sem prova causal isolada.
- **E:** controle de vazão aprovado apenas nos focais Core GCC/MSVC. Nenhuma transferência Native direta foi exercitada.

**Recomendação RF-FIX-3: HOLD.** Não avançar até validação técnica independente e um cenário Native controlado, pré-validado geometricamente, que alcance o produtor/consumidor de baixo nível RF22B e uma conexão E real com seção estreita, head/contrapressão, receptor e pelo menos um commit de transferência. A campanha atual não demonstra E3/E4 integrado para esses caminhos. Nenhuma mudança de pin ou execução RF-FIX-3 foi feita.

## Evidências

Pacote de 54 arquivos com relatórios completos gzip, logs GCC/MSVC, recibo/cache R1, harness, traces Native e checksums: [evidências publicadas](evidence/RF22DE_INTEGRATED/20261217T_C_CONTROL/published/README.md), [resumo JSON](evidence/RF22DE_INTEGRATED/20261217T_C_CONTROL/published/pair-summary.json), [SHA256SUMS](evidence/RF22DE_INTEGRATED/20261217T_C_CONTROL/published/SHA256SUMS).
