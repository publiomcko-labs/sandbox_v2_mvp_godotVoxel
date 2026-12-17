# RF2.2 Native em terreno voxel — resultados locais

> **OLD — resultados históricos preservados; cenário integrado DEPRECATED.** Consulte o [índice vigente](RF22_TEST_STATUS.md). Não repetir automaticamente o percurso de 95 edições nem variantes. Focais aprovados preservados; nenhuma alteração nos pacotes autenticados.

**Data:** 17/12/2026 · **Branch:** `exp/v3-reservoir-parcels` · **HEAD de entrada:** `d6033683fa3e81d59ff3454d2fdfcf22f33a517f`

## Decisão

A comparação Native em Godot/Voxel Tools foi executada com R1 incremental e 10 pares no cenário congelado de 95 edições. O ledger permaneceu exato e o comportamento de formação/absorção geral de reservatórios foi observado. O produtor e o consumidor RF22B de baixo nível e as rotas Native RF2.2-E não foram alcançados, inclusive depois de duas variantes geométricas com cortes convencionais e preflight de SDF real. Assim, esta campanha **não aprova RF2.2-A/B/C/D/E integrada** e não autoriza avançar para RF-FIX-3. A recomendação permanece **HOLD**.

O código RF2.2-D/E e os focais/regressões Core GCC/MSVC já registrados no [fechamento D/E](G21_RF_FIX2_2_DE_CLOSURE.md) permanecem como evidência anterior. Esta campanha não os repetiu. O pacote RF2.2-C e a validação modular RF22B Native anteriores também foram preservados e não foram reexecutados.

## Artefatos, fontes e reprodução

- R: `5a617a2ce8a1b61919710be2fbbfc3e242c2bc03`; V: `bbef72c34d8aba2c4170052641287508ff8355ee`; o runtime V confere com o HEAD de evidência `7c2d1818243cc426e080de033b8878ac5ca31e7d`. A base local/branch autorizada estava em `d6033683fa3e81d59ff3454d2fdfcf22f33a517f`.
- DLL R SHA-256 `d5d67eaeaa8088f349968deff9e0558c15670e74f8bf5e5a375f299c9a106959`; DLL V SHA-256 `fc21dc854a344f5eb9652acb1a036505d0087df65178de48f0095f2f2b664a5f`. Os recibos de execução confirmam o caminho/hash do módulo carregado. O motor Voxel Tools usado foi o engine autenticado SHA-256 `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`.
- Cache R1: âncora `e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03`, fingerprint `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`, receipt antes/depois `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594`. Um TU first-party foi compilado e a DLL ligada para cada fonte; zero recompilações de godot-cpp ou bindings. Não houve build frio nem Actions. O parser GUI com Voxel Tools passou para R e V.
- O manifesto temporal congelado antes das medições é `manifest-95-frozen.json`, SHA-256 `ff32705edf82f35f9e4497bd9da4fc0e6edd9eb8ebe52dd8cf8ba01d4708ba66`. Seed `20261119`, 95 edições/93 aceitas, 1.837 ticks e 91,8 s simulados; ordens RV/VR alternadas cinco vezes cada. O harness usou geração e fluxo normais, sem injeção hidráulica ou mudanças no runtime/parâmetros.
- Evidências e saídas comprimidas, inclusive hashes verificáveis, estão em [`evidence/RF22_NATIVE_TERRAIN/20261217T_RF22_NATIVE_TERRAIN_001/published`](evidence/RF22_NATIVE_TERRAIN/20261217T_RF22_NATIVE_TERRAIN_001/published/README.md). As cópias locais brutas de mundos, relatórios e logs permanecem no diretório da execução.

## Resultado funcional integrado

| Mecanismo | Observação Native | Estado desta campanha |
|---|---|---|
| RF2.2-A — sweep tangencial | No cenário congelado, V registrou 356 trials e R zero; ambos tiveram zero aceites. No piloto geométrico focal não houve trial nem aceite. | **Ativação observada em V; movimento tangencial positivo NOT_REACHED.** Sem prova de aceite, deslocamento tangencial ou ausência de energia criada. |
| RF2.2-B — piso lateral/armazenamento | Zero tentativas e aceitações do produtor em todos os pares e pilotos. Os preflights corrigidos cruzaram uma superfície conhecida, mas as micropartículas de 1–5 L ficaram a pelo menos 6,30 m do contato planejado. O consumidor e a fila não foram chamados. | **NOT_REACHED integrado.** A validação modular Native prévia permanece válida apenas para o produtor isolado. |
| RF2.2-C — admissão | Houve intake, formação e absorção gerais no cenário anterior C/D/E; esta campanha não alcançou o caso de baixo head/coluna alternativa. Os pilotos mostraram muitas rejeições de contato, que não foram reinterpretadas como aceites. | **Parcialmente observado; baixo nível NOT_REACHED.** A correção local de colunas e o teste modular anterior não equivalem a admissão integrada rasa. |
| RF2.2-D — formação/agendamento | Cenário geral formou reservatórios e absorveu água. No piloto focal foram observadas seleção de candidatos e turnos de regiões pendentes; não há telemetria correlacionada por região suficiente para provar prazo máximo ou ausência de preterição persistente. | **Formação/absorção observadas; justiça temporal integrada incompleta.** Focais Core GCC/MSVC aprovados conforme evidência anterior. |
| RF2.2-E — controle de vazão | Transfers físicos diretos G20/G21 e relays hidráulicos foram zero; sem evidência de garganta restrita, crédito sublitro ou contrapressão no terreno. | **NOT_REACHED Native.** Focais e regressões Core GCC/MSVC aprovados conforme evidência anterior. |
| Conservação E3/E4 | Ledger exato em todos os 1.837 snapshots dos braços temporais e nos pilotos geométricos; volumes finais R/V iguais no par temporal. | **PASS para conservação medida neste cenário.** Não substitui os casos B/E ausentes. |

Todos os 10 pares foram tentados; 9 foram elegíveis (4 RV, 5 VR). O primeiro par foi preservado, mas excluído por flanco de CPU externa acima do limite de 2 núcleos. A política monitorada RF2_MONITORED_V1 foi aplicada sem parar serviços/listeners. O resultado de desempenho é descritivo porque os gates B/E e o aceite positivo A faltaram.

## Medições do cenário 95 edições

Medianas calculadas nos nove pares monitorados elegíveis, com 1.837 ticks e 91,8 s simulados por braço. A métrica primária é `rpl3_step_ms / segundo simulado`.

| Medida | R | V | Delta V−R | Delta relativo |
|---|---:|---:|---:|---:|
| `rpl3_step` por segundo simulado | 428,48 ms/s | 464,34 ms/s | +35,86 ms/s | **+8,37%** |
| `rpl3_step` total | 39,334 s | 42,627 s | +3,292 s | +8,37% |
| Consultas SDF | 32.895.408 | 35.978.038 | +3.082.630 | +9,37% |
| Tempo SDF | 24,838 s | 26,470 s | +1,632 s | +6,57% |
| Tempo Motion | 37,643 s | 40,950 s | +3,307 s | +8,79% |
| Parcela ativa média | 60,50 | 66,30 | +5,80 | +9,59% |
| Pico de parcelas ativas | 117 | 144 | +27 | +23,08% |

A razão pareada mediana V/R foi `1,08323` (MAD `0,00363`); IC95% bootstrap estratificado por ordem `[1,07618; 1,08685]`. As medianas RV e VR foram `1,08422` e `1,08323`. Isso indica piora de 8,32% na métrica primária para este controle genérico, mas **não é ganho/perda global RF2.2 qualificado**.

CPU do processo (mediana): 57,50 s em R e 61,17 s em V. CPU externa média: 0,351 e 0,364 núcleos; pico busy global mediano: 37,20% e 36,34%. Memória do host ficou em 49% de carga mediana, com mínimo disponível mediano de 34,31 e 34,39 GiB. Working set e memória privada do processo **não foram medidos**. Tempos por subsistema, distribuição e cada resultado individual estão no `analysis.json`/CSV do pacote.

### Parcelas de 1–5 L

O trace registrou 2.816 observações de 1–5 L em R e 4.837 em V (+2.021; +71,77%), mas também 71 vs 122 IDs distintos já observados. A duração média de observação por ID foi 7,67 s vs 7,79 s (+1,64%); máximo observado 54,70 s vs 70,75 s. Houve 40 observações abaixo de 0,09 m/s em R e duas em V. Esses dados não provam nascimento, morte, destino ou residência completa: não há eventos de linhagem, absorção por ID ou censura de borda suficiente no snapshot. Portanto, o aumento não é classificado como aumento de nascimentos e não se declara redução geral de residência.

Emissão total nos snapshots: 56.090 L → 56.192 L (+102 L). Absorção: 48.477 L → 49.361 L (+884 L). Coalescências: 405 → 480; subdivisões: 13 → 15. Massa final armazenada + móvel foi 26.383.346 L em ambos os braços; o ledger foi exato em toda a janela. Nenhum ganho funcional é atribuído a uma única letra A–E.

## Geometria e alcance dos pilotos

Os nove `offcentre_flank` históricos tinham piso central conhecido; isso é uma recusa física válida para B, não falso negativo do produtor. O primeiro corte comum removeu o piso, mas removeu também o apoio lateral. A tentativa de ADICIONAR apoio foi recusada pelo guard de edição física (“wet owner; conservative refuge not certified”) e não foi contornada. O preflight refinado no Voxel Tools LOD0 confirmou cruzamento SDF conhecido entre −6,56 mm e +9,80 mm, coluna central livre por 0,25 m e uma descida conhecida até leito. Mesmo assim, o piloto pareado não tentou o produtor: a menor parcela de 1–5 L ficou a 6,30 m do contato, enquanto parcelas maiores se aproximaram. O motivo observado é falta de alcance/demanda elegível do corpo pequeno, não uma recusa registrada pelo produtor. No trajeto real, a amostra de 2 L estava sobre piso conhecido. Cortes adicionais nesse local foram somente pré-inspecionados; as variantes não passaram juntas apoio/coluna/descida e não avançaram para simulação.

**Desvio de limite:** a variante no trajeto da micropartícula foi pré-inspecionada em quatro alturas do mesmo corte (`y=1,30/1,60/1,80/2,00 m`), excedendo o limite pretendido de três ajustes geométricos por família. Todos os recibos foram preservados; nenhuma dessas quatro alturas foi simulada funcionalmente. A avaliação independente deve considerar esse excesso ao revisar o método de seleção geométrica.

Nos pilotos pareados de 95 edições + corte, ambos finalizaram com ledger exato; produtor/consumidor B permaneceram `NOT_REACHED`, transfers E permaneceram zero. A instrumentação capturou `survey_reasons`, candidatos temporais, turnos e formações, mas não a correlação por parcela/região necessária para transformar esses contadores em prova de todos os gates D.

## Limitações e recomendação

- O resultado temporal vale apenas para o percurso genérico congelado de 95 edições; não representa a carga quando B, E ou o aceite de A são exercitados.
- A/B integradas, baixo nível C e E Native continuam sem caminho positivo. O teste modular B anterior não força nem representa armazenamento integrado.
- D tem cobertura Core e sinais Native de formação/turnos, mas falta uma timeline por região com vencimento, seleção, espera, survey, formação e absorção.
- Memória privada/working set não foi coletada; residência não tem linhagem por ID e métricas de nascimento/morte completas.
- Recomendação: manter **RF-FIX-3 HOLD**. A validação independente deve primeiro definir fixtures que façam micropartículas reais alcançarem B e E, instrumentar os predicados e a fila por corpo/região, e manter os controles negativos. Não promover pin nem relaxar critérios físicos com base nesta campanha.
