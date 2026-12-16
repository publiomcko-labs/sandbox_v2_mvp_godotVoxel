# RF22B Native: recuperação focal de alcançabilidade

Data: 2026-12-16 · Branch `exp/v3-reservoir-parcels` · autorização `0afa6e94ec10b1608a7f3e7260d6aed5b94170b5`
Runtime qualificado: `0052631a5733fff591c834237df249f750acc4e9` · cenário Godot/Voxel Tools real

## Pré-avaliação

**`PAIRED_PHYSICAL_PARITY_PASS / SMALL_PARCELS_OBSERVED / RF22B_DEMAND_NOT_REACHED / AWAITING_INDEPENDENT_EVALUATION`.** A fixture revisada produziu parcelas reais de 1–5 L por overflow hidráulico ordinário. As timelines da DLL aprovada e diagnóstica foram exatamente iguais em cada par; o ledger permaneceu exato em todas as amostras. O processo Godot terminou com exit code real `12` em ambos os lados, com `status=FAIL` e razão `FOCAL_NOT_REACHED_OR_GATE_FAILED`, pois nenhuma demanda local RF22B entrou no serviço.

A execução não prova produtor SDF, certificado, fila B, decisão do consumidor ou retenção. O trace diagnóstico não foi criado; tentativas, amostras do produtor e eventos `queue_grant`, `producer_result` e `consumer_decision` ficaram `NOT_REACHED`. O bit `MotionState::supported` não está exposto no snapshot público e não foi inferido. A rodada para neste limite autorizado, sem overlay novo ou recompilação.

## Identidade e preservação

- HEAD sincronizado antes da execução: `0afa6e94ec10b1608a7f3e7260d6aed5b94170b5`.
- DLL aprovada: SHA-256 `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`.
- DLL diagnóstica reutilizada: SHA-256 `b8eb29e720b9e9ed22035d96e79231f15f04e3513ecab87eb17c353b6212b37c`.
- Engine Godot 4.7.2: SHA-256 `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`; renderer Compatibility/OpenGL 3.3, NVIDIA GeForce GTX 1050 Ti.
- Runtime `native/`, `godot/` e `third_party.lock` não foram alterados. Não houve build Native, compilador, parser isolado, alteração da cache R1 ou de flags globais. Fingerprint R1 reutilizado da validação independente anterior: `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`; receipt anterior permaneceu `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594` antes/depois do build então aprovado.
- As 59 regressões e oito focais foram reutilizados, sem reexecução.

## Cenários físicos e causa observada

O primeiro cenário reaproveitou 95 escavações esféricas normais do smoke RPL2, em dois roots isolados, seed `20261119`, spawn `90,22,20` e 45 s simulados após as edições. Foram 93 edições aceitas e duas sem efeito, revisão final 93. O overflow de `rpl:basin:27` criou 2.366 observações de parcelas de 1–5 L, cobrindo 61 IDs. Não houve tentativa RF22B nem trace. Uma repetição somente observacional adicionou ao relatório os campos públicos de retenção/piso sem mudar a física: 2.295 observações tinham piso central conhecido, 62 tinham amostra central desconhecida e nove tinham geometria central conhecida sem piso central. Nessas nove, `g20_candidate=false`; o snapshot público não fornece `supported`, e como o Native não emitiu demanda/trace não se atribui a elas apoio lateral.

A variante lateral acrescentou uma única escavação normal de raio 1,5 m centrada em `(105.0, 2.3, 28.7)`, ao lado da rota observada. Foram 94 edições aceitas, duas sem efeito e revisão final 94. Surgiram 7.330 observações de 1–5 L em 91 IDs. Destas, 7.248 tinham piso central conhecido e 82 tinham amostra central desconhecida; não houve observação conhecida sem piso central. O trace continuou ausente e não houve demanda. Assim, o notch não produziu testemunho de apoio lateral conhecido; o estado UNKNOWN não foi usado como prova.

Nos três pares, baseline e diagnóstico tiveram posições, velocidades, volumes, revisões, decisões/counters públicos e timelines exatamente iguais; ledger exato em todas as amostras. Os códigos `12` não foram mascarados. Os avisos Voxel Tools de destino LOD ausente foram mantidos nos logs: contagens baseline/diagnóstico `6/6`, `5/5` e `6/5` nas três rodadas. A diferença de um aviso na última execução não veio acompanhada de diferença física observável; não se declara ausência de avisos.

## Gates e limites

- `PASS`: identidade das duas DLLs, execução direta Godot com roots isolados, seed/edits/ticks pareados, exit codes capturados, paridade física exata, ledger exato, observações reais de parcelas 1–5 L, registro de stderr/avisos, 59+8 reutilizados, runtime/cache sem build.
- `NOT_REACHED`: demanda local elegível, `prove_local_floor`, attempt ID, amostras SDF correlacionadas por tentativa, residência/UNKNOWN do produtor, certificado, fila B, decisão do consumidor, retenção de 2 s, limites 32/tick e survey 1/tick, invalidação por revisão, flanco/fissura, capacidade/origem/concorrência.
- `REUSED`: 59 regressões e oito focais anteriores; nenhuma foi repetida.
- Não foram executados Actions, builds, benchmarks, campanhas, temporais ou etapas C/D/E/RF3.

O serviço exige parcela de até 5 L, apoio `MotionState::supported` e ausência de piso central conhecida. A fixture A produziu pequenas sem materializar demanda; a maioria tinha piso central, e as nove observações conhecidas sem piso não foram acompanhadas por bit público de apoio nem por evento diagnóstico. A fixture B tornou essa região central UNKNOWN. Portanto não há evidência suficiente para afirmar qual desses predicados faltou nas nove observações da fixture A. Uma investigação adicional do bit de apoio exigiria tornar esse estado observável; qualquer novo overlay compilado está fora desta autorização.

## Evidências

- [Pacote completo, comparações, logs sanitizados e manifestos](evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/).
- [Resumo causal local](evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/local-causal-summary.json), [matriz de gates](evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/final-gate-matrix.json) e [invariância da telemetria](evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/observability-invariance.json).
- [Par físico de 95 edições](evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/20261216T205422Z-native-snapshot-diagnostics/physical-comparison.json).
- [Par físico com notch lateral](evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/20261216T205920Z-native-lateral-notch/physical-comparison.json).
- [Protocolo, parâmetros e comando](evidence/RF22B_NATIVE_PRODUCER_REACHABILITY/run-protocol.md). Manifesto SHA-256 `c021932ff9bb9918a7ca5b1f536c5018d31731d7ac3661d3f4f2077f577b8080`; `SHA256SUMS` `20721817800657016f3040d476acafc968f372ef4f3413a33e039a348298bbeb`.

Pré-veredito local: **`RF22B_NATIVE_REACHABILITY_NOT_REACHED`; preservar a entrega para avaliação independente antes de qualquer nova instrumentação ou cenário.**
