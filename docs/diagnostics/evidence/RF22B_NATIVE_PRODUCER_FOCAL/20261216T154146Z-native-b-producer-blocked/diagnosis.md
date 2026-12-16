# RF22B Native producer focal — diagnóstico de instrumentação

Task: `RF22B_NATIVE_PRODUCER_FOCAL/20261216T154146Z-native-b-producer-blocked`  
Autorização: mandato da seção 4 do handoff do orquestrador, HEAD autorizado `f086d8097ecd3c34166c73e77ad1f297e99fa192`.  
Resultado: **BLOCKED_DIAGNOSTIC_INSTRUMENTATION**.  

## Identidade e gates prévios

- Branch local/remota: `exp/v3-reservoir-parcels`, ambas em `f086d8097ecd3c34166c73e77ad1f297e99fa192`.
- Runtime B: `0052631a5733fff591c834237df249f750acc4e9`; diff em `native`, `godot` e `third_party.lock` contra HEAD: vazio.
- DLL aprovada: SHA-256 `804ae253da9efb7084b3df49502d7394e046069969385bb79a460a4b3001cfaa`; bytes em `LOCALAPPDATA/SandboxV3CI/native-v1/production-e71fb312e9f32011275dfb5c/godot/bin/sandbox_native.windows.template_debug.x86_64.dll`.
- Validador R1: `native.validate_cache(...) = true`; receipt aponta o mesmo SHA e produtor `e6d6b17a9f9370ccf92c58c2cd7b2b77b614e6d0`. Âncora `e71fb312e9f32011275dfb5cf0f553b16115aca91387e2e34f9bd4c8db728c03`.
- Pin de engine aprovado declarado pelo validador: `4aa32de020ef9aea9fd9bf5a3a22fa72bb55db3dac6bd1cf8ac45b775d7749c3`. Nenhum engine foi iniciado nesta rodada.
- 59 regressões e 8 focais: **REUSED**, sem execução, a partir dos recibos/aceites históricos citados no handoff; não reautenticados nem alterados nesta rodada.

## Causa do bloqueio

A superfície pública de `V3WorldSession` contém `rpl2_step`, `rpl2_snapshot(detailed)`, `rpl3_batch_probe`, `dfl4_sdf_probe` e estatísticas agregadas de `relay_*`, `relay_remap_*`, `unknown` e ledger. O snapshot detalhado oferece estado revisionado de bacias, provas de saída e parcelas. Isso permite observação agregada do runtime real, mas não fornece uma trilha correlacionada por tentativa que demonstre, no mesmo evento:

1. chamada do produtor em geometria real com a revisão e o epoch de edição efetivamente pinados;
2. amostras SDF (incluindo UNKNOWN), piso/caminho e certificado que justificam a decisão;
3. aceitação/recusa e identidade da prova encaminhada à fila B;
4. primeira decisão do consumidor, retenção/posição/energia e mudanças de ledger;
5. invalidação quando a revisão/epoch muda durante a retenção.

`dfl4_sdf_probe` expõe `known`, `sdf` e `revision`, mas não o epoch nem o vínculo com uma tentativa do produtor. `rpl3_batch_probe` devolve valores pontuais sem testemunho do consumidor. Counters/snapshots não distinguem esses eventos nem atribuem uma decisão individual. Um teste somente GDScript com essa interface poderia ver contagens e estados finais, mas não satisfaria o contrato de produtor→certificado→fila→consumidor nem o controle causal revision/epoch.

## Gates individuais

| Gate | Estado | Evidência |
|---|---|---|
| HEAD/runtime autorizado | PASS | HEAD remoto/local igual; diff do runtime vazio |
| DLL R1 e cache | PASS | SHA igual; `validate_cache=true`; receipt preservado |
| 59 regressões + 8 focais | REUSED | Aceites históricos referenciados no handoff; não repetidos |
| Produtor real em caso novo | NOT_RUN | Gate diagnóstico encerrou antes da execução |
| Prova SDF/fila B correlacionada | NOT_RUN | API pública não expõe receipt por tentativa |
| Retenção e decisão do consumidor | NOT_RUN | Snapshot agregado não identifica primeira decisão correlata |
| Epoch/revisão e invalidação | NOT_RUN | Epoch não exposto pelo wrapper; somente revisão de alto nível |
| Geometria desconhecida/UNKNOWN | NOT_RUN | Sem trace causal do produtor ao consumidor |
| Conservação no fluxo alvo | NOT_RUN | Ledger público existe, mas sem fluxo produtor→consumidor materialmente observado |
| Flanco, fissura, capacidade com/sem espaço, origem/concorrência | NOT_REACHED | Sem observabilidade causal e fixture mínima aprovada |
| Parser/build/Actions/campanhas | NOT_RUN | Fora da execução após o bloqueio; nenhuma Action iniciada |

## Proposta para avaliação antes de recompilar

Criar um focal diagnóstico isolado e observacional, usando o produtor real e o mesmo backend Voxel Tools/SDF, sem alterar regras hidráulicas, quantum, limites, flags ou seleção. Manter a DLL aprovada intacta e publicar qualquer binário diagnóstico em caminho/cache separado. Instrumentar apenas receipts append-only com: `attempt_id`, `tick`, revisão e epoch capturados antes/depois, coordenadas de amostra, resultado conhecido/UNKNOWN e SDF, margem/piso/caminho, certificado aceito/recusado com motivo, identidade/custo/volume do item de fila, decisão de primeira recusa do consumidor, retenção/posição/energia, e ledger antes/depois. A amostragem diagnóstica não pode decidir geometria nem forçar estados.

Contrato de testes mínimos após aprovação: (a) piso conhecido com conexão armazenável percorre produtor→certificado→fila→consumidor; (b) flanco sem piso e fissura estreita são recusados com testemunho geométrico; (c) UNKNOWN falha fechado; (d) edição durante retenção altera revisão/epoch e invalida prova velha; (e) transição a domínio com capacidade e sem capacidade, com controles de origem/concorrência somente conforme cenário B autorizado; (f) continuidade de 2 s, limites 32 tentativas/tick e 1 survey/tick, posição/energia e ledger exato. Registrar resultados materiais separados de controles `NOT_REACHED`. Executar só os novos focais; reutilizar 59+8.

**Pré-avaliação:** bloqueio válido pela cláusula 4.3 do orquestrador. Identidade e cache estão íntegros. Não há resultado físico positivo ou negativo nesta rodada; não se infere sucesso de B, nem se fecha C/D. Recomenda-se revisão independente desta proposta e autorização explícita do focal diagnóstico antes de compilar qualquer instrumentação. Nenhuma alteração de runtime, build, parser, teste, campanha ou Action ocorreu.
