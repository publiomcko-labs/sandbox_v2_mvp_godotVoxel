# G2c — evitar trabalho redundante de coalescência

## G21.1-R9-G2c-1 — prova tardia da ponte de coalescência, candidato Core (2026-12-11)

Base `5d0c4437ba5a49e6e811036f4100cd4dcceb0162`. R9-F final 512 parcelas, 462 contatos bloqueados, 89 tentativas de coalescência, zero merges; mediana consolidate 4,084ms vs Motion 75,053ms em carga >=500 (G1). Primeiro incremento mantém ordem/limites do scheduler e todas as provas físicas. `MotionCore::enable_g2c_lazy_merge_bridge` OFF por padrão, sem ligação Native: só consultar ponte SDF quando a primeira forma respeitar exatamente as guardas existentes de largura/energia, sem duplicar a enumeração, sem cache persistente, sem alterar poses, pressões ou absorção. Se nenhuma forma elegível, evita a ponte inteira; se elegível exige a ponte antes de body/bystander/sweep originais. Motivo diagnóstico pode mudar de parent_bridge_sdf para no_certified_shape quando nenhuma forma era elegível; contador explícito de skips. Sem mudança nas tentativas/merges limitados nem em critérios de aceite. Teste analítico real do Core com 2/64/128/512 parcelas geradas pelo RPL0, poses/cabeça ajustadas exclusivamente na fixture, três repetições de rejeição de largura/energia, retry com cabeça alterada, UNKNOWN, SOLID e revisão alterada, igualdade de volumes/poses/IDs/ledger; R14 original também exigido GCC/MSVC hosted. Não representa ocorrência ou ganho temporal em VoxelTool real. Status G2C1_CORE_CANDIDATE_PENDING; verificar os dois focais e regressões acionadas pela mudança do header, depois decidir integração Native/medir frequência de skips em carga real. G2b e demais ainda não iniciadas. G2a/G2d OFF, pin/DFL5 intactos, R9-F integrada FAIL.
 
Próximos incrementos: avaliar rejeições caras repetidas com dados de dependência exatos; não guardar negativo SDF entre ticks sem autoridade forte de geometria/residência. Não adiar integração/gravidade nem alterar fairness. Só após foco Core positivo considerar integração Native opt-in, medir custo e frequência por classe de rejeição e comparação física; G2b separada.

## G21.1-R9-G2c-1 — fechamento do focal Core, integração Native pendente (2026-12-11)

Implementação `ac22899beba385e343732638ed810d75c768b606`, harness validado `959821bfe89fb5993a910a0e4daa6569c0b5d26d`, [Action 48887221765](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48887221765) **SUCCESS** GCC 150344100063 e MSVC 150344099701; ambos compilaram C++20 estrito, produziram marcadores G2C1 e R14 original PASS (200L). Primeiro Action 48886831504 FAIL instrumental: executável MSVC passou mas Select-String interpretou marcador como path; corrigido somente workflow com -LiteralPath/-Pattern. Artefatos do Action final: GCC 16573708745, ZIP SHA256 reportado `1bac38734bd32d591014eb0fc37c3d77015cab48b4388fa3cfe00d85ceba0070`; MSVC 16573089102, `5498359296c08d738435da1815e799a8bed9f1208ad8a444797880159000f949`. Conferidos logs e metadados, sem auditoria independente dos bytes ZIP nesta rodada.

| Parcelas sintéticas | Rejeições repetidas | SDF OFF | SDF ON |
|---|---:|---:|---:|
|2|3|9|0|
|64|96|288|0|
|128|192|576|0|
|512|768|2304|0|

Resultados idênticos GCC/MSVC. Igualdade dos campos físicos e proveniência testados, ledger exato, rejeição UNKNOWN/SOLID e revisão incompatível, nova tentativa bem-sucedida após atualização de energia/geometria/revisão, volume 200L e slot liberado. A fixture usa nascimentos reais no Core, poses e cabeças controladas para tornar largura/energia impossíveis; economia de 100% apenas nas consultas da ponte dessas rejeições, não do Motion/Step geral. Sem tempo de CPU qualificado, ocorrência real desconhecida. Flag Core OFF por padrão, sem Native; nenhuma DLL nova ou promoção. Registros auxiliares do SHA de implementação no momento da consulta: 48886831074: queued/pending; 48886830984: queued/pending; 48886830886: queued/pending; 48886830750: completed/success; 48886830864: completed/success; 48886831504: completed/failure. Regressões ainda pendentes não são consideradas PASS.

**Estado:** `G2C1_CORE_FOCAL_PASS_WITH_LIMITATIONS / NATIVE_NOT_INTEGRATED / G2C_NOT_CLOSED`. Próximo G2c-2: auditar regressões pendentes, integrar flag experimental e telemetria Native por classe de rejeição, validar frequência real do skip, custo líquido e invariantes em cenário 143 edits, com novo build apenas quando código Native mudar. Não atribuir economia de SDF a toda coalescência; investigar outras causas caras conforme perfil, sem cache de negativas entre ticks sem autoridade forte. G2b posterior. G2a/G2d OFF, pin/launcher/DFL5 intocados, R9-F 47L/5L/512 FAIL.


## G21.1-R9-G2c-2 — integração Native e perfil cumulativo (2026-12-11)

Base `7e2ebd4318ad5538168a7c3611f7394e744958fd`. G2c-1 Action 48887221765 PASS em GCC/MSVC; RPL1 48886830750, R14 48886830864, G2a 48886830886 e limites estruturais 48886831074 SUCCESS. Consolidado 48886830984 ainda queued na consulta: não qualificado. Integração experimental `R9G_G2C_LAZY_MERGE_BRIDGE=1`, perfil independente `R9G_G2C_MERGE_PROFILE=1`, ambos OFF por padrão; nenhum cache de negativos persistente. Contadores cumulativos de chamadas de coalescência, SDF lógico, ponte, skips, limite superior de leituras evitadas, merges e splits; tempo total de consolidate e ticks agendados. Lower bound = um acesso evitado por skip (a ponte antiga pode abortar no primeiro); upper bound = comprimento integral da ponte. Teste Core estendido valida contadores exatos; novo CI hosted preflight, uma compilação Native no runner interativo com engine autenticado e SCons incremental normal (sem qualificar cache histórico), parser, upload imediato da DLL candidata para reaproveitamento, par OFF/ON em uma reserva com 143 brushes, G2a/d OFF. Checker exige conservação e proveniência instrumental, flags, contador monotônico, equivalência contábil scheduler, janela densa, oportunidades reais e redução de SDF/tentativa e consolidate ms/agendamento. Amostras e um par não equivalem a speedup estatístico; sem equivalência de estados hidráulicos finais entre execuções GPU não determinísticas. Sem repetir Human37. Status G2C2_NATIVE_PENDING; G2b somente após disposição deste focal. Pin/launcher/DFL5 inalterados; R9-F integrado FAIL.


## G21.1-R9-G2c-2 — focal Native físico PASS, ganho líquido FAIL; encerrar estratégia de ponte tardia (2026-12-11)

[Action 48893449999](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48893449999) FAIL `G2C_REAL_NET_GAIN_NOT_PROVEN`, runtime/harness `9bda7cdcc10d0ae9125cc9febb42941fb3a6cf23`. Core, compilação, parser e sessões OFF/ON PASS. DLL `315FB957A29A42E800FA056A4C2C96A7E9C212147F0201E87908BD8265EC6038`; artefato build 16584742368 ZIP digest API `febd16783d44af6ed0d5b98c2442e6e705f8398d1f598a0b575d1970ab859fee` (bytes build não baixados nesta análise). Artefato par 16584738956 ZIP SHA256 `0b104630de1435f46519cf51fa9120ccf1c7d23e00d196d34195f0314278f57c`, bytes verificados independentemente, CRC PASS, 7 membros. Recalculados valores cumulativos dos metadata, não apenas resumo. 171/171 amostras ledger exato em cada modo, 140/143 edits efetivos, rev140, 4 bocas naturais, pico 159 parcelas em ambos, 23 amostras densas correspondentes. Massa inicial e final 26.383.346L; volume móvel final OFF 10.674L, ON 18.524L; 4 basins em ambos, não equivalência de trajetória.

| Métrica cumulativa até última amostra | OFF | ON |
|---|---:|---:|
| Ticks |1620|1637|
| Consolidações agendadas |793|797|
| Tentativas |948|1652|
| Merges |589|692|
| Splits |55|62|
| SDF lógico de coalescência |78087|92276|
| SDF/tentativa |82,3703|55,8571|
| Ponte leituras |5174|5610|
| Skips |0|141|
| Consolidate total ms |1143,9068|1253,5181|
| Consolidate ms/agendamento |1,4425|1,5728|
| Step mediana amostras densas ms |37,5410|37,3806|
| Step p95 ms |56,4586|53,1726|

SDF/tentativa -32,19%, mas total +18,17%, consolidate ms/agendamento +9,03%. Skips 141/1652 (8,54%); limite contrafactual 141–1509 acessos evitados no workload ON (não confundir com diferença OFF/ON). Mais tentativas (+74,26%), diferentes ticks, merges e distribuição hidráulica; não atribuir aumento temporal causalmente à flag nem alegar speedup a partir de denominadores diferentes. Rejeições volume_unrepresentable 297/948 OFF e 782/1652 ON (31,33%/47,34%); já filtradas antes de SDF dentro de coalesce_supported, ainda consomem tentativa e busca de pais. trial_energy zero nos dois, trial_width 587/1676, body_sdf 125/90, overlap 166/250; contagens de trials não são pares únicos. A próxima frente pode antecipar filtro volume/proveniência no broadphase, mas mudar consumo do orçamento/ordem exige prova de fairness e física; não fazê-lo silenciosamente. Perfil em 159, não replay saturado real 512. Um par, sem velocidade estatisticamente qualificada.

Regressões de ac22899: consolidado 48886830984 agora SUCCESS (7 jobs), RPL1/R14/G2a/estrutural SUCCESS. Para runtime 9bda7cd: Core focal 48893453156, limites 48893449701, R14 48893449904, RPL1 48893449717, G2a 48893449719 SUCCESS. Consolidado 48893449734 FAIL exclusivamente no setup MSYS2 de integrated-differential 150384692734: mirrors abaixo de 1 byte/s por 10s e pacman exit1, nenhum teste desse job executado; outros seis jobs SUCCESS. Solicitado rerun apenas desse job via API, não repetir Native nem jobs aprovados; resultado pendente. G2d obsoleta 48893449780 CANCELLED confirmado, não reativar.

**Disposição:** `G2C1_CORE_PASS / G2C2_NATIVE_PHYSICAL_PASS_PERFORMANCE_FAIL / G2C_LAZY_BRIDGE_SUSPENDED_NOT_QUALIFIED`. Manter flags G2c/profile OFF default, sem repetir o par ou promover alteração por ganho não provado. Fechar esta estratégia focal com limitações; G2c ampla não recebe PASS, outras hipóteses só com evidência nova. **Próxima frente G2b**: reduzir quantidade de pequenas parcelas e tentativas inviáveis por filtros de volume/origem/contato, sem elevar quantum de bocas estreitas indiscriminadamente, conservando massa, energia, trajetória certificada e recibos; primeiro contrato Core focal e perfis de geração/vida, reaproveitar evidências G1 e G2c. Aguardar resultado da regressão de infraestrutura antes de declarar suite completa. G2a/G2d/G2c OFF, R9-F 47L/5L/512 FAIL, pin/launcher/DFL5 intocados.

