# RF22B Native: focal produtor real → consumidor B

Contexto técnico: Sandbox V3 é um simulador de terreno voxel e dinâmica de água em Godot/C++. As operações descritas tratam de geometria SDF, parcelas de fluido, filas computacionais, compilação e validação de software.


Data: 2026-12-16 · Branch `exp/v3-reservoir-parcels` · autorização `3c11354e5e80875c4ad338e020355566790d1c34`
Runtime B preservado: `0052631a5733fff591c834237df249f750acc4e9`

## Pré-avaliação

**`DIAGNOSTIC_BUILD_PASS / PHYSICAL_PARITY_PASS / PRODUCER_NOT_REACHED / AWAITING_INDEPENDENT_EVALUATION`.** O overlay compilou em clone descartável da cache R1, com uma TU e um link. A cache de produção e seu receipt permaneceram iguais. O teste pareado no Godot real mostrou paridade física exata, conservação e 37 edições reais aceitas. A geometria do cenário não criou demanda local que satisfaz os predicados físicos para `RF22B`; o traço produtor→SDF→fila B→consumidor ficou `NOT_REACHED`. Isso não qualifica os gates físicos Native B.

## Identidade e build

- DLL aprovada: SHA-256 `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`.
- DLL instrumentada, identidade `DIAGNOSTIC_INSTRUMENTED`: SHA-256 `b8eb29e720b9e9ed22035d96e79231f15f04e3513ecab87eb17c353b6212b37c`.
- Engine Godot 4.7.2, hash `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`; renderer Compatibility/OpenGL 3.3 em NVIDIA GeForce GTX 1050 Ti.
- Fingerprint estável R1 preservado: `f6128ec0f0dfe331a9264b05b99ea5b6384e04e8ba5a84e5fd09da61a539aac7`. O source map coincide com os 49 inputs autenticados quando somente o subprocesso de `git archive` recebe `core.autocrlf=true` e `core.eol=crlf`; no ambiente padrão os 49 arquivos divergem apenas em EOL, e os Git blobs permanecem LF.
- Dry-run SCons: uma compilação de `src/v3_world_session.cpp`, zero `godot-cpp`, zero bindings e um link. Build incremental: 99,926 s, 1 TU, 0 dependências, 0 bindings, 1 link.
- Cache R1 validada antes/depois. Receipt SHA antes/depois `10e8d038766081ae4953b842fa340bb7d892b09c7abcf7e214818edc8742b594`; DLL e slot aprovados preservados. O clone instrumentado foi isolado fora do slot de produção.
- O contrato estático manteve as chamadas existentes de cópia SDF, editabilidade, readiness, epoch e interpolação. O overlay lê resultados dessas operações; não adiciona consulta SDF, alteração, limiar ou decisão hidráulica. O diff auditável está no pacote de evidências.

## Focal físico pareado

O harness abriu `res://scenes/v3_rpl2_main.tscn` com seed `20261119`, spawn `90,22,20`, runtime aprovado e o mesmo conjunto das 37 escavações ordinárias iniciais de `rpl2_gpu_smoke.gd`. As duas execuções usaram raízes de mundo separadas e duração fixa de 50 ms por passo Native.

| Observação | DLL aprovada | DLL diagnóstica |
|---|---:|---:|
| Edições aceitas | 37/37 | 37/37 |
| Amostras físicas | 1.081 | 1.081 |
| Tempo hidráulico | 54,05 s | 54,05 s |
| Parcelas observadas | 10.303 | 10.303 |
| Menor parcela observada | 34 L | 34 L |
| Tentativas do produtor RF22B | 0 | 0 |
| Ledger exato em todas as amostras | sim | sim |

As timelines físicas serializadas são idênticas, inclusive revisões, decisões, posições/velocidades das parcelas, aberturas, bacias, volumes e ledger. O corredor emitiu 16.980 L; a bacia recebeu 16.940 L e a parcela móvel final continha 40 L. Nenhum registro teve `litres <= 5`, que é a condição de tamanho da demanda local B quando a parcela já está suportada e sem piso central. Assim, o vetor de demanda RF22B ficou vazio. O produtor privado não foi chamado; não houve amostra/certificação SDF do focal, enfileiramento B, decisão de retenção ou evento UNKNOWN correlacionado. O caminho de trace foi configurado no processo diagnóstico, mas não foi criado arquivo por ausência de eventos.

As 37 revisões foram observadas entre edições e passos. Invalidação de retenção por revisão, geometria conhecida positiva, flanco, fissura, UNKNOWN/não residente, capacidade com/sem espaço, origem e continuidade de 2 s são `NOT_REACHED`. Os cinco avisos Voxel Tools de blocos LOD ausentes ocorreram em cada execução com stderr normalizado idêntico; o teste preserva esses avisos. Não há evidência de divergência física introduzida pelo overlay nesta fixture.

## Gates e limites

- `PASS`: identidade de HEAD/runtime, DLL aprovada, cache/receipt, fingerprint estável, dry-run, build incremental diagnóstico, parser na execução do cenário, ledger, 37 edições, paridade pareada e regressões de infraestrutura do overlay sem chamadas extras de prova.
- `NOT_REACHED`: produtor geométrico local, samples/certificação SDF do produtor, fila B, retenção, UNKNOWN correlacionado, variação de revisão durante retenção, flanco, fissura, capacidade, origem e limite de 32 tentativas em tick com demanda. A regra de 1 survey/tick não é observável neste overlay autorizado.
- `REUSED`: 59 regressões e oito focais anteriores; nenhum foi reexecutado.
- Nenhuma Action, build frio, benchmark, bateria de testes ou etapa C/D/E foi executada.

A próxima avaliação precisa decidir se o cenário físico que gere uma parcela que satisfaz os predicados físicos pertence à recuperação B autorizada. Esta entrega não cria uma fixture artificial nem força parcel, piso, capacidade ou estado hidráulico.

## Evidências

Veja o [recibo e os logs pareados](evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z/), o [comparativo físico](evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z/physical-comparison.json), o [resumo do traço](evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z/diagnostic-trace-summary.json), os [abortos e correções de preflight](evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z/preflight-aborts.json), o [patch observacional](evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z/instrumentation.patch), o [harness GDScript](evidence/RF22B_NATIVE_PRODUCER_FOCAL/20261216T162323Z/test/rf22b_native_producer_focal.gd) e o manifesto `SHA256SUMS` no mesmo diretório.
