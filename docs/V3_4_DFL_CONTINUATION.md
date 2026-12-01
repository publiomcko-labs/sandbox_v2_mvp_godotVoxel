## T5.b — campanha real GPU de longo alcance, UNKNOWN e caverna (2026-12-01)

objective: executar apenas T5.b (T5.a PASS preservada)
branch: v3/fluid-layer
base: 9dc24369aa755fa4c1e7978d57b63be6b9f36c8f
candidate: 88463d013dd98ee8e968f5f0e56d1100f1b0ac18
status: WAITING_GPU_CI (não PASS)
runtime_source: bc0fc100a88150616ec262acd3be6b5bde97d8d5
native_action: 46691280048
native_artifact: 15513830645
native_sha256: F0553228242FE0C445048E9604B44AD0207D0C08DF252B678CB9C1F11F02202C
verified: T5.a Core GCC/MSVC, Native, GPU basin/flat (histórico preservado)
last_failure: NONE_NEW (campanha não concluída no checkpoint)
next_action: acompanhar Action novo `DFL4-R T5b real GPU long reach UNKNOWN dry karst`; verificar jobs e ZIP JSON; corrigir apenas defeitos demonstrados
remaining_gates: alcance wet real >47m se apoiado e água disponível; UNKNOWN real por LOD streaming e retomada sem editar; SDF cave isolada seca, razões de parada, ledger exato
human_dependency: NONE

Implementados apenas teste e runner/CI `godot/tests/dfl4r_t5b_gpu_harness.gd`, `scripts/dfl4r-t5b-gpu-windows.ps1`, `.github/workflows/dfl4r-t5b-gpu.yml`. Teste em uma sessão Godot/GPU real, 35 brushes 1,5m normais exterior→margem para escoamento descendente longo, mede `wet_spans` realmente ocupados; simula indisponibilidade legítima de dados por deslocamento de player que altera residência do Voxel Tools (não falsifica SDF), reaproxima sem nova edição e mede continuação; amostra cavidades profundas periódicas naturais do perfil karst e barreira de rocha com SDF, verifica ausência de água na cavidade. Instrumenta certificado, head, sill, massa e F9. Nenhuma alteração em Native/Godot produtivo, pin binário invariável. Não declarar PASS caso a geometria impeça trajetória/retomada; evidenciar motivo de bloqueio real. T6/DFL5/main não iniciados.

## Decisão do proprietário — teste humano hidráulico antes de T6 (2026-12-01)

Ordem obrigatória vigente: concluir T5.b → preparar candidato de avaliação hidráulica e executar preflight local → **HOLD_HUMAN_FLOW_REVIEW** → proprietário testa e decide continuar, corrigir fluxo ou interromper/reavaliar arquitetura → T6 somente após aceite explícito do fluxo → T7 → T8. Substitui instruções anteriores de deixar T6 imediatamente pronta após T5. T5.a permanece PASS, T5.b READY; não alterar o escopo da T5.b. A avaliação preliminar não substitui gates R6/R7, nem constitui homologação final da DFL4. Sem DFL5/main.

Na conclusão de T5.b, entregar a versão mais recente fisicamente validada pelo runtime nativo imutável, pin de fonte/run/artefato/hash DLL/engine e comando PowerShell de lançamento local; reaproveitar o launcher existente e validar o preflight técnico, sem campanha ampla ou melhoria cosmética. O pin histórico ca874bf3 em V3_4_DFL_DFL4R_EVALUATION_PIN.json está desatualizado: não usar para este teste. Atualizar pin somente com evidência do runtime efetivamente aprovado ao final de T5.b, nunca antecipar aceite humano ou declarar candidato final. Se o preflight permanecer em andamento, publicar checkpoint para readback.

Teste proprietário: escavar margem para anexo, abrir passagem com desnível, observar escoamento e preenchimento autônomo de poças/reservatórios, nova saída do lago e continuidade após edições molhadas, conferir se edições válidas não ficam bloqueadas e se água não fica fisicamente suspensa. Defeitos apenas cosméticos conhecidos não reprovam esta avaliação; porém representação que impossibilite verificar comportamento físico deve ser registrada como limitação, usando F9/snapshots para distinguir solver de renderer. Solicitar somente evidências úteis (F9 e capturas quando houver falha). Se FAIL humano, não iniciar T6–T8; registrar defeito, corrigir foco hidráulico ou aguardar decisão de interrupção do proprietário. Se PASS, autorizar T6 em interação própria. Nenhuma mudança de código, nenhum Action iniciado nesta decisão documental.

## T5.a CONCLUÍDA — Core + Native + GPU física basin/flat PASS (2026-12-01)

**Status canônico:** T5.a = **PASS / COMPLETE**; T5.b = **READY** (NÃO iniciada); T5 global = **IN_PROGRESS**; T6, DFL5 e main intocados. Último checkpoint físico publicado no workflow `2c6576c325fbe6342c7a427b0f75543bb5f1e00b`; fonte compilada `bc0fc100a88150616ec262acd3be6b5bde97d8d5`, teste de UNKNOWN `f84757892112a339b898eb355745ec853d0c76b7`.

**Defeito encerrado:** `opening_ready()` admitia A* horizontal pela conectividade de ar, sem certificar o apoio ao longo do trecho real; tentativa anterior de corrigir apenas o primeiro canto falhou. A implementação definitiva troca a admissão inicial por arestas horizontais com cinco sondagens de apoio por SDF revisionado (apoio hídrico somente dentro do domínio-fonte) ou quedas diagonais descendentes verificadas em sete pontos internos. Compactação apenas colinear após certificação, nenhum waypoint/receptor artificial ou água criada. O teste inicial com cavidade em margem exige vazão positiva, descida e ausência de ponte horizontal sem apoio; UNKNOWN na própria abertura faz HOLD/retry automático sem nova edição.

**Provas remotas verificadas:**

- Core focal Action [46691979877](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691979877) **success** GCC `142801565271` e MSVC `142801565118`; marcas `T5A_POCKET_CAUSAL_GRAVITY_PASS`, `T5A_UNKNOWN_APERTURE_AUTO_RESUME_PASS`, `LONG_GRAVITY_REACH_PASS metres=56.25`, `UNKNOWN_NO_EDIT_RESUME_PASS`, `NATURAL_SPILL_NO_SECOND_EDIT_PASS`, `B_TO_C_FILL_SPILL_PASS`. Core suíte completa Action [46691280018](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691280018) **success** GCC `142799065255`, MSVC `142799066010` no código fonte idêntico `bc0fc100`.
- Native Action [46691280048](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691280048) **success**; native-headless `142799164404`, GPU de regressão DFL4 G1/anexo `142807756698`, ambos success. Artefato binário `15513830645`: `godot/bin/sandbox_native.windows.template_debug.x86_64.dll`, 1.538.560 bytes, SHA256 verificado `F0553228242FE0C445048E9604B44AD0207D0C08DF252B678CB9C1F11F02202C`; engine Godot SHA256 pinado `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`.
- GPU real específica Action [46693928614](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46693928614) **success**, job `142808578478`, artefato `15513341331` inspecionado (ambos metadata JSON e F9). GPU NVIDIA GTX 1050 Ti, Godot `gl_compatibility`. **basin:** 19/19 edições normais aceitas, zero admissão prematura, 5.793 L admitidos, 1.270 L entregues à bacia, 85 verificações de descida, 126 amostras SDF efetivamente auditadas, zero seções horizontais molhadas suspensas, ledger exato e 0 UNKNOWN; `t5_pool=1270`, F9 presente. **flat:** 14/14 aceitas, zero admissão prematura, 42.393 L admitidos, 37.418 L no receptor, 264 verificações de descida e 1.677 de fluxo plano apoiado, 1.941 amostras SDF auditadas, zero suspensão, ledger exato e 0 UNKNOWN; F9 presente. Ambas as rotas começaram `(89.25,4.5,27)→(90.75,4.5,27)→(92.25,3.0,27)`: transição de seção apoiada para queda diagonal SDF certificada, sem ponte molhada sobre o buraco antes detectado. Nenhum caminho/receptor injetado pelo teste.

**Limite de escopo:** a prova UNKNOWN da abertura e do alcance já está no Core; o teste específico GPU UNKNOWN/retomada, potencial percurso GPU >47m, caverna isolada seca, continuidade longa e demais gates pertencem a **T5.b**, ainda não iniciada. T5.a prova somente a correção estrutural pedida e regressões diretamente afetadas; não declarar T5 geral PASS. Próxima ação, após autorização, é executar T5.b a partir dos resultados aqui publicados. Nenhuma intervenção humana necessária para encerrar T5.a.

## T5.a — Native compilado PASS, campanha GPU real T5.a lançada (2026-12-01)

Fonte Native `bc0fc100a88150616ec262acd3be6b5bde97d8d5`. Native Action [46691280048](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691280048), job `142799164404` **success**, inclusive build custom Godot, A5, V3 mods e SQLite. Artefato `15513830645` `v3-native-integration-evidence` **baixado**, DLL 1.538.560 bytes, SHA256 REAL `F0553228242FE0C445048E9604B44AD0207D0C08DF252B678CB9C1F11F02202C`. O job GPU regressivo Native `142807756698` ainda não estava concluído ao registrar este checkpoint; não usar success do job headless como conclusão da Action inteira.

Core integral [46691280018](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691280018) **success em GCC e MSVC**, jobs `142799065255`, `142799066010`; Core focal [46691979877](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691979877) success GCC/MSVC com `UNKNOWN_APERTURE_AUTO_RESUME`, regressão long reach, B→C e spill. Commit posterior ao Native só acrescenta teste e documentos, sem drift de fonte, mod ou engine. Workflow `dfl4r-t5-gpu.yml` repinado para novo Action Native, hash DLL e fonte, mantendo o pin Godot. **Próximo passo obrigatório:** acompanhar o novo GPU Action disparado por este commit para basin+flat, exigir caminho wet SDF válido, fluxo positivo, descida/apoio real, ledger exato. Se FAIL, baixar JSON e corrigir; não considerar T5.a PASS até ambos validarem. T5.b BLOCKED; T6/DFL5/main intactos.

## T5.a — Core GCC/MSVC e UNKNOWN PASS; Native compilando (2026-12-01)

objective: T5.a exclusivamente; corrigir suporte real→queda livre antes de admitir água
branch: v3/fluid-layer
baseline_approved: c4f64641db08ff43e5655fdad65a46959d29051c
runtime_candidate: bc0fc100a88150616ec262acd3be6b5bde97d8d5
core_test_checkpoint: f84757892112a339b898eb355745ec853d0c76b7
status: WAITING_NATIVE_GPU_NOT_PASS
verified: [GCC_PASS, MSVC_PASS]
pending_native: 46691280048, fonte bc0fc100, observado in_progress compilação nativa
pending_gpu: NONE (requer DLL nativa nova e repin antes do teste)
human_dependency: NONE

Causa: grafo `opening_ready()` admitia aresta horizontal livre mesmo sem apoio SDF e patch de um canto não detectava buracos no meio do trecho. Substituído por certificação de apoio em cinco amostras por aresta horizontal (incluindo suporte por coluna líquida **somente dentro da fronteira do lago**) e por queda diagonal descendente certificada em sete pontos. Compactação continua apenas colinear depois da certificação, UNKNOWN não vira ar e candidate requeue automático. Sem novos receptores ou trilhas impostas.

Focal Action [46691979877](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691979877) **success**: GCC job `142801565271` e MSVC job `142801565118` emitiram de fato `DFL4R_T5A_POCKET_CAUSAL_GRAVITY_PASS`, `DFL4R_T5A_UNKNOWN_APERTURE_AUTO_RESUME_PASS`, `DFL4R_LONG_GRAVITY_REACH_PASS metres=56.25 relays=1 transferred=15965`, `DFL4R_UNKNOWN_NO_EDIT_RESUME_PASS frontier_before=99.75 frontier_after=108.75 mass=26383346`, `DFL4R_NATURAL_SPILL_NO_SECOND_EDIT_PASS`, `DFL4R_B_TO_C_FILL_SPILL_PASS c_litres=1013 ticks=4263`, mais `DFL4R_T5A_[GCC/MSVC]_FOCAL_PASS`. Falha histórica da candidata `7ff5d334` (sem suportar faixa 44.5–45 do lago no LongReach) corrigida em `bc0fc100` e revalidada, não imputar PASS à primeira tentativa.

**Próximo passo:** aguardar conclusão real de Native [46691280048](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46691280048); se PASS, baixar artefato `v3-native-integration-evidence`, computar SHA256 e repinar run+fonte+DLL em `dfl4r-t5-gpu.yml`. Executar basin/flat no GPU Windows físico, validar água positiva, SDF sem cruzar rocha, nenhuma seção horizontal molhada sem apoio e ledger exato. Se FAIL analisar JSON e corrigir sem alterar critérios. Somente após ambos aprovados marcar T5.a PASS e T5.b READY. Sem T5.b, T6, DFL5 ou main.

## T5.a — candidato estrutural para certificação física inicial (2026-12-01)

O A* inicial não admite mais livremente arestas horizontais apenas por conectividade em ar. Requer cinco sondagens de apoio rochoso SDF por aresta horizontal fora da coluna hídrica da fonte. Diagonais descendentes exigem SDF livre em sete pontos adicionais. Removido o patch de um canto específico que falhou no teste GPU. Compactação apenas após certificação física de cada aresta. UNKNOWN não é ar; resta revalidar GCC/MSVC, Native e GPU basin/flat. **T5.a=CANDIDATE_WAITING_CI; T5.b bloqueada, sem autorização para T6/DFL5/main.**

## T5 — divisão operacional autorizada (2026-12-01)

HEAD de referência 18a4291d4890c4481173d959fdeb807ce86c1cb9, runtime d87cd163001e014fca2f72f0f89fb611ca4de93f, Native 46684282186 PASS/artifact 15510060651. Último GPU 46687986053 FAIL basin/flat, artefato 15508568362; nenhuma campanha pendente. T5 IN_PROGRESS, T6 bloqueada.

| Subtarefa | Estado | Escopo e saída |
|---|---|---|
| T5.a | READY_CORRECTION | Corrigir a abertura gravitacional inicial (horizontal_wet_suspended). Diagnosticar o percurso certificado/compactado, predicados de opening_ready, revisão e suporte ao longo da seção ocupável. Separar apoio físico e queda causal antes de admitir FIFO, sem atravessar sólidos, sem bloquear permanentemente saída viável; UNKNOWN conserva massa e reavalia. Reproduzir falha em teste Core focal, validar GCC/MSVC, Native pinado e os dois cenários GPU basin/flat com SDF e wet_spans. PASS exige fluxo positivo, transição fisicamente válida, ledger exato e nenhum trecho molhado horizontal suspenso; não basta esconder água, rejeitar abertura válida ou mudar fixture. Revalidar regressões diretamente afetadas. |
| T5.b | BLOCKED_BY_T5A | Completar R2/R3 GPU: percurso longo quando geometria/água permitem (potencial >47m), descida até fundo real, espalhamento e poça autônoma, motivos físicos de parada, UNKNOWN/resume sem edição, caverna isolada seca. Reutilizar provas equivalentes de T5.a e anteriores; não repetir campanhas já válidas. Consolidar T5 somente após cobertura normativa e deixar T6 READY. |

Próxima interação exclusivamente T5.a. Uma unidade de correção focal; Core focal/Native necessários para o binário corrigido e campanha GPU dedicada, sem suíte ampla redundante. Antes de campanhas demoradas registrar SHA/IDs/pins e checkpoint; acompanhar resultados dentro do limite da interação e, se necessário, persistir WAITING_CI para readback. Não iniciar T5.b/T6/DFL5/main. Se nova hipótese focal falhar, registrar diagnóstico e checkpoint, não repetir ajustes de coordenadas/timeout. Nenhum gate reduzido. Provas anteriores de T1–T4 mantidas como histórico válido para respectivas árvores, conferir impacto do novo código. Nenhuma alteração funcional nesta organização.

## T5 — READBACK DA GPU REPINADA: FAIL FUNCIONAL FOCAL, DFL4 AINDA IN_PROGRESS (2026-12-01)

**T5.a=FAIL_GPU_PHYSICAL_UNSUPPORTED_INITIAL_EXIT**, T5 global = IN_PROGRESS, T6 não autorizada. Action [46687986053](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46687986053) completed/failure, job `142787169250`, tested HEAD `fd71c2726b57b6cd4dc63e92e0d98dd306e4c955`, artifact `15508568362` **baixado e lido** (JSON basin/flat, stdout/stderr). Nova DLL fonte `d87cd163001e014fca2f72f0f89fb611ca4de93f`, Native PASS `46684282186`, artefato `15510060651`, SHA256 `8A8502056887DF33DFA718C11E7D8DDCC9E12CA069B6C9FE70EEFB4BE1234AC4`; verificação de fonte/binário/engine no workflow PASS.

**Falha não é apenas harness nem binário obsoleto.** Os dois testes fizeram CSG normal via EditController (basin 19 edições aceitas; flat 14), ledger exato e admissão causal (>2.000L). A auditoria usa `wet_spans` verdadeiros. Basin: rota inicial `(89.25,4.5,27)→(92.25,4.5,27)`, faixa molhada `[0,1]`; ponto molhado `(90.75,4.5,27)`, SDF de apoio 0,75m abaixo `+1.077684761` (ar, NÃO suporte); `gravity_fall` só depois desse trecho. Flat: mesma seção de saída `wet_span=[0.653333,1]`; ponto `(91.73,4.5,27)`, apoio `+1.013366606` (ar). Ergo água realmente horizontal suspensa. Both FAIL `SDF_SOLID_OR_HORIZONTAL_SUSPENSION`; nenhuma poça/cave seca aprovada nesta Action. 

O patch anterior checa unicamente um ponto de apoio a 75% do primeiro canto horizontal→vertical e tenta diagonal direta quando não apoiado. O caso físico refutou suficiência dessa detecção. **Próxima unidade T5.a**: diagnosticar SDF de *múltiplos pontos* ao longo do primeiro segmento e a primeira descida (estado revisionado), identificar ponto da soleira/transição apoiada→queda livre, compor frente inicial local sem trecho horizontal molhado suspenso e sem diagonal cruzando rocha; quando não existe diagonal livre, HOLD explícito e retomar ao conhecer geometria, não crédito de água. Não ampliar artificialmente o brush/canal nem abandonar o critério SDF. Recompilar Native, rodar Core focal GCC/MSVC e GPU R2/R3 novamente; revalidar regressões impactadas.

Core `46684282411` **cancelled** após cinco minutos, mas `DFL4R_LONG_GRAVITY_REACH_PASS metres=56.25` e `DFL4R_UNKNOWN_NO_EDIT_RESUME_PASS` aparecem em **ambos** jobs antes do cancelamento; não classificar o workflow inteiro como success. R2/R3 GPU, prova GPU de 47m sob disponibilidade, UNKNOWN GPU e caverna isolada seca continuam pendentes. Ação Native de G1/annex `46684282186` permanece sucesso, independentemente do FAIL focal de T5. **Sem T6, DFL5 ou main.**

## T5 — Native PASS, Core cancelado após subprovas válidas, campanha GPU repinada (2026-12-01)

Native Action [46684282186](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46684282186) **success**, fonte `d87cd163001e014fca2f72f0f89fb611ca4de93f`. Jobs native-headless `142773823081` e GPU `142782378215` success; A5, V3 mods, SQLite, DFL1 e DFL4 G1/annex GPU positivos. Artefato nativo `15510060651`, DLL `godot/bin/sandbox_native.windows.template_debug.x86_64.dll` 1538560 bytes, SHA256 de bytes extraídos `8A8502056887DF33DFA718C11E7D8DDCC9E12CA069B6C9FE70EEFB4BE1234AC4`. Godot pin mantido `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`.

Core [46684282411](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46684282411) **cancelled por limite de cinco minutos**, jobs MSVC `142773824883` e GCC `142773825606`, NÃO PASS globais. Logs de ambos contêm `DFL4R_LONG_GRAVITY_REACH_PASS metres=56.25 relays=1`, `DFL4R_UNKNOWN_NO_EDIT_RESUME_PASS frontier_before=99.75 frontier_after=108.75`, B→C, split/rejoin, FIFO e ledger antes do cancelamento. Esses subcasos passaram; a suíte não terminou.

Workflow físico GPU T5 republicado com novo pin Native fonte/run/hash e engine travada. GPU específica de saída plana/descida continua pendente até Action concluir; UNKNOWN GPU, caverna isolada seca e >47m quando cenário permite não declarados. T5=WAITING_CI_GPU_REPINNED, DFL4 IN_PROGRESS, T6/DFL5/main intactos.

## T5 — checkpoint durável WAITING_CI: compilação da correção física (2026-12-01)

**Estado atual: T5.a = WAITING_CI_NATIVE_AND_CORE, T5 global = IN_PROGRESS; NÃO PASS.** Commit fonte da correção [d87cd163001e014fca2f72f0f89fb611ca4de93f](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/commit/d87cd163001e014fca2f72f0f89fb611ca4de93f), branch exclusiva `v3/fluid-layer`. Action Native [46684282186](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46684282186), job `142773823081`: **in_progress**, etapa 'Build new native DLL with locked custom Godot'. Core [46684282411](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46684282411): Linux `142773825606` e Windows `142773824883` **in_progress** executando GCC/MSVC. **Não há novo artefato binário ou aprovação do patch neste checkpoint.** Não duplicar builds.

Falha GPU real comprovada na árvore anterior: Action [46683623005](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46683623005), artefato `15507781232`; SDF por `wet_spans` mostrou água horizontal sem apoio na primeira saída da margem: `basin: (90.75,4.5,27), support_sdf=+1.077684761`; `flat: (91.73,4.5,27), support_sdf=+1.013366606`. Ledger exato, mas gate R2 horizontal suspenso FAIL. O patch em `opening_ready()` evita o primeiro canto horizontal aberto substituindo-o por diagonal descendente **somente se SDF conhecido/livre em sete amostras**; se desconhecido ou cruzando rocha, não admite. Não injeta trajetórias/receptores e não altera main.

**Próximo procedimento:** (1) conferir ambos Actions até `completed`, logs e marcadores; diagnosticar FAIL antes de reexecutar; (2) caso Native PASS, baixar artefato `v3-native-integration-evidence` da Action 46684282186, computar SHA256 real da DLL e atualizar fonte+run+hash no workflow `.github/workflows/dfl4r-t5-gpu.yml`, validando fonte e Godot pinado; (3) reexecutar a campanha GPU focal, ler metadata do R2 plano e R3 poça, sem permitir links suspensos, quantidade mínima causal e ledger, ajustar somente causas comprovadas; (4) completar T5.b UNKNOWN sem novo edit e caverna isolada seca, validar avanço >47m quando geometria/água permitirem. Não declarar T1–T4 revalidados pelo binário novo apenas pelos passes históricos; verificar regressões relevantes. Somente após T5 completo e aprovado preparar T6. DFL4 IN_PROGRESS; **T6, DFL5 e main intocados**.

## T5.a — defeito funcional de abertura gravitacional confirmado; correção nativa focada (2026-12-01)

Reteste [46683623005](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46683623005) FAIL, job `142771445222`, artefato `15507781232` baixado e duas metadata inspecionadas. Após corrigir o harness para usar o `wet_span` real, **persistiu violação física** na primeira seção molhada da margem: no caso basin x90.75 y4.5 z27, `wet_span=[0,1]`, `support_sdf=+1.0777`; caso flat x91.73 y4.5 z27, `wet_span=[0.6533,1]`, `support_sdf=+1.0134`. Ambos segmentos horizontalmente fora do pristine submerso, sem apoio rochoso 0.75m abaixo, apesar de 2099–2126L causalmente ocupados e ledger exato. Por isso R2 e R3 NÃO PASSARAM; não mascarar pelo ledger.

Causa no Core: `opening_ready()` comprime trecho inicial de ar horizontal seguido de queda vertical do SDF A* e `create_route()` admite esse trecho como FIFO horizontal inteiro. A certificação original prova SDF livre, mas não apoio; `discover_one()` prioriza gravidade somente depois. Correção isolada em `native/src/fluids/dfl3_flow.hpp`: quando o primeiro canto horizontal→vertical cruza o limite do lago e o SDF abaixo da margem certifica vazio, substituir o canto por um único segmento descendente **somente se todos os pontos intermediários da diagonal forem SDF conhecidos/livres**. Caso UNKNOWN ou rocha, não admitir; sem waypoint, receptor ou água artificial. Não muda fluxo distante nem score A*. Requer recompilação Native, Core GCC/MSVC, novo pin e revalidação GPU no runtime resultante; as provas T1–T4 anteriores não são automaticamente transferidas ao novo binário. T5=IN_PROGRESS/WAITING_NATIVE_CI; T6/DFL5/main proibidos.

## T5.a — primeira campanha GPU e correção da auditoria de segmento molhado (2026-12-01)

Ação [46683017256](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46683017256) **FAIL**, job `142769271194`; identidade native/DLL/Godot **PASS**. Artifact `15507710711` inspecionado (basin/flat JSON/stdout/stderr). Ambos os cenários realizaram edições normais aceitas (basin 19, flat 14), ledger exato, admissão causal 2099 L e rota fonte com 61 pontos, mas o harness acusou `SDF_SOLID_OR_HORIZONTAL_SUSPENSION` imediatamente. Não é prova suficiente de bug nativo: no caso flat a seção sob teste (`t=0.5`) estava **fora do wet_span real 0.053333–0.48**; basin `wet_span=0.12–0.546667`. O detector usava midpoint de todo o segmento geométrico, não o centro do trecho molhado, apesar da existência de `dfl3_snapshot.routes[].wet_spans` derivado do FIFO `visible_span()`.

Correção só no harness T5: auditar ponto no meio do `wet_span` efetivamente ocupado, logar identidade, fração, revisão, SDF, motivo e seção caso haja sólido ou suspensão. **Nenhum gate relaxado**: qualquer intersecção/suspensão realmente molhada ainda falha. Source `67afe132` e hash DLL inalterados. Segundo Action do mesmo workflow disparado pelo novo commit, resultado ainda não conhecido no momento deste checkpoint. Próxima ação: consultar run/job/log e ZIP de T5; se causa persistir, investigar ponto molhado e SDF físico, só então modificar runtime quando comprovado. UNKNOWN sem edição, cave isolada e >47m em GPU ainda pendentes. T5 IN_PROGRESS, T6/DFL5/main não iniciados.

## T5 R2/R3 — CHECKPOINT WAITING_CI (2026-12-01)

**T5=WAITING_CI, não PASS.** Action GPU [46683017256](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46683017256), job **142769271194**, commit testado **03675577b11b04ea7ed20fc4707c9b0d55eb8c78**; última observação: job in_progress, checkout/download de artefato PASS, validação de hash de DLL/engine em curso, cenários R3 B e R2 plano ainda pendentes. Runtime imutável `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce`, Native [46659028471](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659028471), artefato `15495140279`, DLL `0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`, engine `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Arquivos novos somente harness Godot, runner PowerShell, workflow dedicado e [T5_RESULTS](V3_4_DFL_DFL4R_T5_RESULTS.md). Sem solver/nativo alterado.

A campanha valida apenas subtarefas focalizadas e não dispensa: UNKNOWN sem novo edit em GPU, cavidade isolada seca, extensão >47m em mundo com geometria e água disponíveis, razão física de eventual parada, conservação e ausência de suspensão. Reutilizar Core `test_dfl4r_long_reach.cpp` e `test_dfl4r_unknown_resume.cpp`, e cadeia R4 GPU já aprovada, sem inferir equivalência de GPU. Próxima ação: ler Action/job e ZIP metadata de ambos cenários; se falhar, corrigir primeira causa factual sem afrouxar gate, depois completar demais provas T5. **T6 ainda não iniciada; DFL4 IN_PROGRESS; DFL5/main proibidos.**

## T4/R5 — ENCERRAMENTO FUNCIONAL POSITIVO GPU, T5 READY (2026-12-01)

**T4.a = PASS_GPU_REAL**, **T4.b = PASS_GPU_REAL**, **T4 = PASS_FUNCTIONAL_R5_SCOPED**, **R5 = PASS_FUNCTIONAL_AUTOMATED_SCOPED**. DFL4 global permanece **IN_PROGRESS**; a próxima tarefa autorizável é **T5 READY**, **não executada** aqui. Sem modificação do solver, sem repetir R4/split/rejoin/UNKNOWN, sem T5/DFL5/main.

Campanha focal positiva [46665817101](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46665817101) **success**, job `142707326685` **success**, commit `a0339c347ca23905f8a1204d81abbe967976b826`, artefato [15496752261](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46665817101/artifacts/15496752261). Reutilizou a fonte Native `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce`, run `46659028471`, artefato `15495140279`, DLL SHA-256 `0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`, Godot SHA-256 `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`; identidade fonte, DLL e engine verificada pelo workflow. GTX 1050 Ti interativa. Nenhuma compilação nativa adicional.

Cenário: 19 escavações B aprovadas, route 18 segmentos e FIFO molhado, sondagem read-only de seções transversais SDF e post-CSG virtual para selecionar **uma única** construção normal de 1,5m em `(99.375,-2.625,25.16)`. Célula de link index14 tinha `wet_ratio=1.0`, faixa pós-CSG prevista `0.5`, refúgio B finito e SDF conhecido. **Edit accepted** revisão `19→20`, link **não selado** `portal_open=true`, 18 segmentos preservados. FIFO `4269→4205L` (64L deslocados); reservatório B `4191→4255L` (+64L), origem `26374886→26374886L` (0), logo **ΔFIFO+ΔB+Δorigem=−64+64+0=0L** em transação sem tick. Capacidade B `52209→49145L` após sólido, sem excedente de posse. 15 sondagens da continuidade física a jusante deram SDF >0.16 e revisão conhecida. Após retomar o caller hidráulico, **+169L admitidos e +217L entregues**, sem link selado, ledger exato. Metadata marker `DFL4R_GPU_T4B_POSITIVE_PARTIAL_FIFO_SDF_PASS`; wrapper marker `DFL4R_GPU_T4B_PASS`.

A campanha preliminar [46664746933](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46664746933) FAIL por filtro **exclusivo do harness** `half_width≥0.5m` que descartava os segmentos molhados de `0.175m`. Antes de qualquer construção, foi substituído pela sondagem da seção real; essa correção trivial explica a segunda campanha, não alterou solver/testes homologados. Não classificar Action preliminar como sucesso.

**Consolidação R5 sem extrapolar cobertura:** T4.a Action GPU [46661765572](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46661765572) PASS: old-wet ambos os lados do muro original rev26, split child 1745L, rejoin e corte integral FIFO 4349→0 com ledger; T4.b agora corte parcial positivo 64L e continuidade SDF/solver em GPU. GCC core `46659780649` job Linux PASS, MSVC focal `46660909530` PASS: duas saídas, ampliação molhada, FIFO integral/parcial, fechamento/drenagem, split/rejoin e UNKNOWN; full suite MSVC `46659780649` cancelado por timeout, **não converter em PASS**. R5 funcional automatizado fica provado no escopo dos casos com evidência, não implica T6 visual, T7 desempenho/regressões gerais, aceite humano ou DFL4/DFL5 encerrados.

**Próxima ação exclusiva, em interação posterior:** T5 — R2/R3 provas faltantes em GPU real (terreno plano/declive/queda, avanço causal apoiado, poça/caverna seca, retomada UNKNOWN sem edição), reaproveitando evidências compatíveis; T4 não deve ser reaberta sem regressão nova e comprovada. Preservar R4 e runtime pinado. **Não iniciar T5 nesta execução**, nem DFL5 nem main.

## T4.b — WAITING_CI reteste de filtro SDF 46665817101 (2026-12-01)

Ação [46665817101](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46665817101) `in_progress`, commit `a0339c347ca23905f8a1204d81abbe967976b826`, workflow T4.b GPU focal. Corrige somente exclusão indevida de largura `half_width < 0.5m` do harness; não muda native/solver. Action anterior `46664746933` FAIL com `NO_CERTIFIED_POSITIVE_PARTIAL_BRUSH`, sem tentar sólido; dados rev19, FIFO4349L, B52209L e 18 segmentos wet=1. Próxima ação: inspecionar status/log + ZIP metadata da ação 46665817101; PASS só se edit positivo, água deslocada contabilizada, link contínuo e flow resumido em GPU. Se falhar, guardar razão física e não declarar T4/R5 concluído. DFL4 continua IN_PROGRESS, T5 proibido.

## T4.b — falha focal 46664746933: filtro de teste incorreto; correção sem alteração do solver (2026-12-01)

Action [46664746933](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46664746933) encerrou **FAIL**, artefato [15497130271](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46664746933/artifacts/15497130271), marker `NO_CERTIFIED_POSITIVE_PARTIAL_BRUSH`, 19 carves B executados e **nenhum sólido de T4.b aplicado**. JSON prova rev19, B **52209L/52209L**, FIFO **4349L**, 18 segmentos todos com wet_ratio=1.0, mas as 5 seções de saída possuíam `half_width=0.175m` (< `0.5m` imposto arbitrariamente pelo harness). Assim o laço de seleção ignorou **todas as seções elegíveis** antes de ler as seções SDF; isso é defeito de fixture, não prova de bug do préflight/partição. Ajuste: remover somente esse gate artificial, preservar validação SDF real e ampliar amostragem transversal read-only de 1.72–2.26m para escoamento físico com brush normal de 1.5m. Não modificar solver, não criar líquido, não afirmar R5 PASS. Reexecutar campanha focal exclusivamente por correção trivial de harness; obter novo run ID e manter checkpoint. T4.b ainda IN_PROGRESS, T5 não iniciar, DFL5/main proibidos.

## T4.b — campanha GPU focal de estreitamento positivo (2026-12-01; WAITING_CI)

HEAD anterior `347084b39dc30cd2fee4852d0316c99fe59c183d`, T4.a GPU `46661765572` PASS, Core/MSVC focal `46660909530` PASS, Native `46659028471` PASS, artefato `15495140279`, DLL `0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`, Godot `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Única campanha adicional T4.b destinada a GPU real, workflow `.github/workflows/dfl4r-r5-t4b-partial-gpu.yml` publicado por push; [Action **46664746933**](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46664746933), job **142703496445**, commit `dc8db8258db2aa1a856fe2ec0a7857009a5a81bb`, **in_progress**, sem resultado técnico/artefato ainda. Próxima ação: inspecionar log + metadata.json e fechar T4 apenas se construção parcial positiva em GPU, litros remapeados, link restante hidráulico e conservação passarem; em FAIL preservar T4.b pendente e investigar a causa comprovada. Sem duplicar Action. Novo harness/launcher sem mudança de `native` ou solver: cenário B aprovado 19 carves, seleciona **uma só** construção por leitura SDF 3D da seção transversal de segmento realmente ocupado, simula apenas CSG virtual em leitura para provar redução sem corte completo, verifica corredor conhecido até B e capacidade disponível. Congela somente caller hidráulico durante pré/pós-edição; exige alteração aceita rev+1, link portal aberto e FIFO ainda >0, delta inteiro do FIFO igual soma dos ganhos dos owners adjacentes, ledger exato, SDF do corredor conhecido e fluxo retomado. Se falhar, não considerar PASS; salvar razão/metadata e diagnosticar somente T4.b, sem duplicar R4/split/rejoin. Se o Action ficar em execução, publicar `WAITING_CI` com ID, T4 ainda IN_PROGRESS, T5 não iniciar. DFL5/main proibidos.

## Resultado T4 — GPU real passou split/rejoin e corte integral; parcial GPU ainda pendente (2026-12-01)

Action [46661765572](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46661765572) PASS, job `142692948711`, artefato `15494252751`, source pinned `67afe132` / DLL `0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`. SDF autoritativo provou **old-wet pré-muro** 51 células, left33/right6, conexão seis faces 46 células com 15 midpoints conhecidos; B 13362L e C(h) 83476L em rev26. Mesmo muro original primeiro sólido (101,−3,30.7) rev27 causou split real: parent11670L, child1745L, ledger exato. Rejoin com remoção e duas alargadoras rev28–30, detached0; construção link rev31 **accepted**, FIFO 4349→0 selado com conservação, ledger exato. PNGs reais inspecionados, oclusão e faces angulares → T6 visual pendente.

Core GCC `46659780649` PASS, MSVC completo cancelado por timeout de 5 min após subprovas R5; MSVC focal [46660909530](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46660909530) PASS: split/rejoin, full 2394L, partial 400L, fechamento/drenagem, dois spills e UNKNOWN. `DFL4_A_TWO_SHORES_PASS outlets=2` no GCC. **Não equivale a proof end-to-end GPU de partial-cut SDF positivo**, ainda não realizado; por isso `T4.a=PASS_GPU_REAL`, `T4.b=PARTIAL_CORE_PASS_GPU_PARTIAL_PENDING`, **`T4=IN_PROGRESS`**, não avançar T5. Diagnóstico e próxima ação em [T4_RESULTS](V3_4_DFL_DFL4R_T4_RESULTS.md). Não repetir split/R4 e não tocar DFL5/main.

## T4 — execução principal GPU real publicada (2026-12-01)

`T4=WAITING_CI`, Action T4-R5 [**46661765572**](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46661765572), commit **`3e9328b9ace33acd05ed13e92415b736f13ba600`**, está **in_progress** na GPU real, sem artefato ainda. Uma única campanha principal R5-T4, sem duplicata. Native `46659028471` fonte `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce`, artefato `15495140279`, DLL SHA-256 por extração de bytes `0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`; Godot `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Protocolo: 19 brushes B + 7 laterais; não iniciar muro até `domain_slices` provar duas regiões molhadas conectadas sob o head e SDF-midpoint conhecida; construir mesma barreira em x101,z30.7, y-3/-1.8/-0.6; aguardar recert de revisão; exigir criança owner real >0, rejoin, ledger e link-remap. Core GCC PASS `46659780649`, Core MSVC focal PASS `46660909530`. **Aguardar leitura remota do Action e artefato, não declarar R5 PASS antes disso**. Se FAIL, registrar causa concreta e próxima subtask T4; preservar T1/T2/T3 e não iniciar T5/DFL5/main.

## T4 — Core R5 e DLL instrumentada confirmados (2026-12-01)

Fonte native `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce` — Native Action [46659028471](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659028471), job `142683205961` **PASS** (compilação de DLL, A5, V3 mods/SQLite, DFL1 headless). Artefato imutável `15495140279` extraído e DLL `godot/bin/sandbox_native.windows.template_debug.x86_64.dll` de 1537024 bytes teve SHA-256 real **`0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2`**; engine pinado `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Job GPU genérico `142690774417` ainda em progresso; **workflow Native geral ainda não considerado concluído**.

Core amplo [46659780649](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659780649): GCC/Linux PASS; Windows cancelado por timeout geral de 5 min após comprovados FIFO full cut 2394L, parcial 400L, fechamento/drenagem e split child 16945L / merge e múltiplos spills. Campanha focal [46660909530](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46660909530) **MSVC Windows PASS**, com markers `DFL4R_FIFO_FULL_CUT_ATOMIC_AND_REOPEN_PASS`, `DFL4R_FIFO_PARTIAL_SDF_REFUGE_ATOMIC_PASS`, `DFL4R_FIFO_CLOSED_SOURCE_DRAINS_PASS`, `DFL4R_SDF_SPLIT_CONSERVATIVE_PASS`, `DFL4R_SDF_REJOIN_SAME_OWNER_PASS`, `DFL4R_MULTI_SPILL_DISJOINT_B_C_PASS`, `DFL4R_UNKNOWN_NO_EDIT_RESUME_PASS`. Base core `61c6c81e...`, não houve alteração em `native/src/fluids` desde runtime 94de4c86. Essas provas NÃO fecham split GPU real.

**Próxima ação**: após o job GPU genérico do Native não ocupar mais a mesma máquina, publicar pin do workflow R5-T4 para run `46659028471`, artefato `15495140279` e hash DLL acima; executar GPU real com 3 construções originais, prova de footprint molhado pré-CSG, split/rejoin e FIFO. Se CI permanecer ativo, documentar WAITING_CI. Não T5/DFL5/main. Estado T4 `WAITING_GPU_CAMPAIGN`; R5 não PASS.

## T4 — checkpoint durável Native CI / preparação GPU (2026-12-01)

`T4=WAITING_NATIVE_CI` (não R5 PASS). Native Action [46659028471](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46659028471), commit fonte `67afe13242d7ef242b3da7f5eb48ba6a9d0647ce`, job `142683205961`, em execução no build DLL; nenhum artefato novo lido ainda. Instrumentação native estritamente opt-in `DFL4R_R5_TRACE=1`: extrai o footprint antigo das `domain_slices` revisionadas abaixo do head, sem mutação. Teste GPU `godot/tests/r5_t4_harness.gd` e runner `scripts/r5-t4-windows.ps1` no commit `150b4064052d99a1574d2f800eaeb2b035631394`, ainda **NÃO disparados**; incluem prova de old-wet e BFS 6-face SDF antes do muro de 3 construções originais, espera certificação e split/rejoin/FIFO. Proximidade física da barreira preservada, nenhuma água criada. **Próxima ação**: verificar fim do Native `46659028471`, extrair DLL SHA-256 real do artefato, configurar pin workflow GPU de R5-T4, publicar e observar a campanha. Se old-wet não demonstrado, investigar volume/head sem alterar posições; se dois lados molhados e nenhum child, diagnosticar/corrigir partição. Sem T5/DFL5/main.

## T4 — footprint pré-barreira, instrumentação fonte (2026-12-01)

Estado `T4=IN_PROGRESS` — primeiro passo de implementação, ainda **sem gate GPU R5**. HEAD verificado `e262442b998b352513afab1cc9282c9c2ef96ebf` (1 commit documental após 215dc332); Actions remotos sem execução T4 pendente. A lacuna T3 é inequívoca: expansão da capacidade certificada 52209→83476 L não demonstra ocupação molhada do braço lateral; T3 pós-CSG identificou 2 células possíveis na direita, mas não provou sua presença no footprint pré-CSG. Instrumentação nativa opcional `DFL4R_R5_TRACE` em `dfl3_snapshot()` expõe exatamente `route.domain_slices` abaixo de `receiver.head()`, revisão e passo, sem alterar solver/terrain/ownership, para leitura read-only na GPU real. Ao concluir Native CI, atualizar pin por hash REAL da DLL e instrumento R5 para **esperar old-wet em ambos os lados e SDF conectado sob o head** antes de construir no MESMO lugar; recertificar pós-brush antes de assert de split. Se mesmo assim dois volumes comprovadamente molhados não gerarem child, corrigir algoritmo por evidência concreta. Após split/rejoin validar demais R5 com testes Core/GPU relevantes. Não declarar PASS antecipadamente, não iniciar T5/DFL5/main.

## Checkpoint final T3 — diagnóstico causal delimitado / R5 não aprovado (2026-12-01)

Action GPU T3 [46645713188](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46645713188) executou no commit `7dfbb0c2`; Action `failure` por **erro do pós-validador PowerShell `.Contains`**, após Godot com marker diagnóstico e artifact [15486339307](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46645713188/artifacts/15486339307) íntegro (JSON). Correção do wrapper publicada sem repetir CI. Fonte/DLL `94de4c86`/`A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8` PASS. Original R5 foi finalmente repinado à mesma DLL/artefato 15484976172. 29=29 SDF/domain e `capacity_dirty=false` após 801ms; 5313 probes autoritativos SDF, 0 UNKNOWN; parede sólida na seção y−6…1.5; principal 24 células abaixo do head, lobo lateral separado com 2 células, mas footprint molhado anterior/ownership lateral **não demonstrados**. B 6731/55676L, FIFO 4269L, detached 0. A ausência de child não se explica apenas pelo assert prematuro; requer conferir old-wet vs partição para distinguir ilhota seca de defeito algorítmico. `T3=DIAGNOSIS_COMPLETE_WITH_LIMITS`; `T4=READY` somente em outra interação, sem aprovação R5 nem DFL5. Diagnóstico detalhado: [T3_DIAGNOSIS](V3_4_DFL_DFL4R_T3_DIAGNOSIS.md). Nenhuma segunda campanha CI.

## T3 — campanha única de diagnóstico SDF GPU (2026-12-01; CHECKPOINT WAITING_CI)

HEAD anterior `21f2e85038fbffd753d37980619a4fc5548830f6`; instrumentação independente, somente teste/harness/launcher e workflow `dfl4r-r5-t3-diagnostic.yml`. Runtime e DLL inalterados: fonte `94de4c86e1278c2b9ebd8bb2955c398801ebdcea`, Native PASS `46639021857`, artefato `15484976172`, hash DLL `A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8`; Godot `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. R5 original `46638941270` apresentou rev29 com receptor rev28, `capacity_dirty=true`, `capacity_shrink_pending=true`, 5996L em B, 4269L no FIFO, zero child: assert prematuro, insuficiente para alegar falha algorítmica. Instrumentação reproduz exatamente as 19 escavações, 7 laterais e 3 construções originais, espera convergência de revisão, congela somente o caller hidráulico, mede SDF via `dfl4_sdf_probe` autoritativo com grade 0,75m/arestas entre células e seção transversal da parede; coleta capacidade/volumes e ownership. Não executa rejoin nem link cut/T4; nenhum R5 PASS é atribuído à campanha diagnóstica. 

**Estado WAITING_CI**: instrumentação publicada no commit `7dfbb0c2a2f360c7ffc51e3add6380d0e6355e27`; Action T3 **`46645713188`**, job **`142636272393`**, GPU Windows in_progress (após checkout/download, verificando fonte/DLL), **sem artefato/resultado ainda**. A execução em andamento usa imutavelmente esse commit. Não disparar outra campanha. Se relatório capturado, classificar causa por `recertification_synced`, `wet_components`, `air_components`, clearance e limites UNKNOWN; registrar T3 PASS_DIAGNOSIS/FAIL_DIAGNOSIS e encaminhar T4 somente em interação posterior. DFL4 IN_PROGRESS, main/DFL5 proibidos.

## Checkpoint vigente — T1 PASS funcional; T3 READY (2026-12-01)

Avaliador confirmou HEAD 57d5e4533d6cfe0cb07bc5b3d9e637774e9e7f68, Action R4 46643051723/job 142626936546 PASS, executado e73e2c3d, identidade runtime 94de4c86/Native 46639021857/artifact 15484976172/DLL A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8 validada no log. Artefato R4 15485548353 baixado, JSON e ambas PNGs efetivamente inspecionados. 65 brushes planejados, 61 aceitos, 4 no_effect; última abertura rev61, nenhuma admissão prematura e nenhum edit subsequente. B certificado 72258/72282L, centro (101.25,-5.25,27), head 2.24913, soleira 1.225; C certificado separado 1036/46120L, centro (128.25,-9.375,27), head -9.2009, 1036L entregues pelo spill autônomo de B. Ledger exato. T1 PASS no escopo hidráulico, T2 SKIP; não repetir R4 para investigar falha já resolvida. R4 visual/ramificação e demais critérios aplicáveis permanecem sujeitos a validação final, não PASS global.

Limitações concretas para T6: as duas PNGs da cadeia estão totalmente oclusas por rocha, sem prova visual de água. F9 contém 65 comandos, hashes internos runtime/native/engine vazios (identidade externa provada pelo workflow); primeira admissão/publicação da rota A 21.738ms em métricas por rota (entrega B 3250.124ms, distinta), mas spill autônomo foi indevidamente associado ao brush 45 preparatório com 66535.57ms/66586.202ms de admissão/publicação desde aquele brush. Não tratar esses valores como latência de abertura humana; corrigir origem causal de evento autônomo e preencher hashes no harness/F9. Renderer reporta 1 pool visível para 2 receptores certificados; verificar visibilidade/residência/oclusão, não inferir bug de geometria apenas disso. Incorporar em T6 sem reabrir T1.

Próxima tarefa T3 exclusivamente: diagnóstico R5 com SDF pós-CSG, runtime 94de4c86 pinado pelo hash acima; manter barreira original, verificar dois componentes molhados e causa do não split. T4 somente após diagnóstico. DFL4 IN_PROGRESS, sem DFL5/main, sem alteração funcional pelo avaliador. Nenhuma campanha nova nesta interação.

## Checkpoint T1 — WAITING_CI (2026-12-01)

Única tarefa executada: revalidar R4 GPU. Workflow R4 repinado a runtime `94de4c86e1278c2b9ebd8bb2955c398801ebdcea`, artefato nativo `15484976172`, DLL SHA-256 real `A85770CA6DEFEEC31701D889EB7ECA4D524F50416AA18CD8B254D57F344C53F8`. Fonte de produção equivalente no HEAD documental `d6c9761e`. Publicação de execução `e73e2c3d`. Action exclusivo R4 `46643051723`, job `142626936546`, observado em progresso (verificação de identidade), nenhum artefato R4 ainda. Próxima interação: ler resultado/evidências e atualizar T1; não iniciar T2 antes de T1 decisivo. DFL4 IN_PROGRESS; DFL5/main/humano proibidos.

## Checkpoint vigente — DFL4-R execução fracionada (2026-12-01)

Baseline `9dbbdb4396d4fb19152bc393772bc4aeb083bfe6`; runtime 94de4c86; Core 46639226936 PASS, Native/GPU 46639021857 PASS (artifact 15484976172). R4 GPU ainda não repetido após nova soleira; R5 GPU 46638941270 três sólidos aceitos, sem split. DFL4 IN_PROGRESS. Nenhuma run pendente observada. Plano normativo operacional [DFL4-R TASKS](V3_4_DFL_DFL4R_TASKS.md): T1 READY, T2 condicional, T3–T8 subsequentes. Uma tarefa por interação; checkpoint se CI ainda estiver em andamento, sem tratar isso como PASS. Próxima ação somente T1 (pin/execução R4 GPU). Preservar gates e não iniciar DFL5/main. Nenhuma alteração funcional pelo avaliador.

## Checkpoint mais recente — DFL4-R (2026-12-01)

HEAD analisado `6029a0a26a765008a6c19936a79b8ffdab5085d8` (antes desta documentação). Branch somente `v3/fluid-layer`, native imutável ca874bf3 (Action 46620982873, artefato 15473636191, sha256 DLL 9F2B02AEF...). PASS Core GCC/MSVC 46621905667, R7 6 matrizes GPU 46627042830, launcher técnico 46627336095, **F9 real por ID de abertura 46629019592** (19/19 edits, 1 rota causal, admissão/mesh 51.718ms, artifact 15477098225). R4 GPU tentativa 46628014024 FAIL físico: 34/34 escavações, B 88.616L/88.616L, um único owner, C ausente, sem admissão pré-abertura; segundo layout com C remota após limite survey Action 46629778105 em andamento. R5 wet SDF side+split/merge FIFO Action 46630291035 em fila. R2 GPU longo não provado; R6 visual PNG bacia oclusa com volumes azul angulares, pendente inspeção corrigida. Contrato DFL4 IN_PROGRESS, sem release/DFL5/main/humano. **Não alterar fixtures para PASS nem considerar gate GPU R4/R5 por Core isolado.**

# ED-DFL — retomada DFL4-R (2026-12-01)

```yaml
objective: DFL4-R R1-R7; concluir GPU R2/R4/R5 e visual/F9 R6 sem iniciar DFL5
branch: v3/fluid-layer
baseline_approved: ca874bf322a36aa599f4fbc84151e89737c99bdf
candidate: d41f97c1b8c9ce0f91fcfeaf574dba17a6b11eee
status: IN_PROGRESS
implemented: R7 pareado DFL-off/DFL3/DFL4 e launcher técnico pinados, R4 GPU físico independente lançado
verified: Core GCC/MSVC 46621905667 PASS; Native/GPU 46620982873 PASS; R7 GPU 46627042830 PASS; launcher 46627336095 PASS
pending_runs: R4 GPU real 46628014024; Native CI redundante 46627042858 (checar fim)
last_failure: R6 capturas B #15472739953 oclusas e geometria de queda abrupta, não visualmente certificadas
next_action: consultar workflow GPU R4, inspecionar logs e corrigir sua primeira falha, depois R2/R5 e F9 R6
remaining_gates: R2/R4/R5 real GPU, R6 continuidade/screenshot/F9/latências, consolidação contratual
human_dependency: aceite visual proprietário APÓS automatizáveis e launcher
launcher: TECHNICAL_CANDIDATE_PREFLIGHT_PASS 46627336095, ca874bf3 DLL 9F2B02AE, engine 4AA32DE0, artifact 15473636191; release blocked
```

# ED-DFL — encerramento automatizado DFL4 com comparador normal 1,5 m (2026-11-30)

## DFL4-R — reabertura autorizada, implementação pendente

```yaml
objective: DFL4-R G1-G5 e R1-R7 completos; DFL5 proibida
branch: v3/fluid-layer
status: IN_PROGRESS
human_acceptance: FAIL
historical_runtime: d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3
historical_automated: PASS (não vigente)
baseline_doc: 2db3cd51537fb83767ebded639d9712c6cd293fb
candidate: NONE (projeto apenas)
verified: diagnóstico humano F9 revisão 32, ledger exato mas 50838L presos em links, route0 47.25m horizontal cap 62 pontos, receptores cheios abaixo da soleira registrada
pending_runs: NONE
next_action: novo executor ler especificação revisada e redesenhar descoberta/propagação/domínios/render; escolher implementação pelos invariantes, não preservar arquitetura defeituosa
remaining_gates: R1-R7 + gates contratuais originais compatíveis + novo launcher preflight e aceite humano
human_dependency: NONE para implementação e validação automatizada; aceite final proprietário
launcher: BLOCKED enquanto DFL4 IN_PROGRESS
```

[Especificação normativa DFL4-R](V3_4_DFL_DFL4_GRAVITY_REDESIGN.md); [evidência humana](V3_4_DFL_DFL4_HUMAN_EVIDENCE.md). Contrato atualizado atomicamente; histórico abaixo não representa status vigente. Reaproveitar Core/ledger quando adequado, substituir inclusive representação de links se incompatível. Não repetir tuning da busca em ar ou aumentar cap de pontos. Nenhum código funcional foi alterado pelo avaliador.

**DFL4 A–D PASS automatizado; gameplay visual humano PENDENTE.** C++ runtime pinado `d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3`. Core GCC/MSVC `46498531916` e recheck documental `46514197199` PASS; Native/GPU inicial `46498744199` PASS; cadeia física com 88 pinceladas aceitas + quatro no_effect, 4 receptores, 6 saídas, 2 spills finitos sucessivos, split/rejoin, proteção FIFO de 1313 L e 91 sondagens de superfície: `46513359543` PASS. Ledger exato. Relatório detalhado: [DFL4_RESULTS](V3_4_DFL_DFL4_RESULTS.md). Após inclusão do benchmark 1,5m, regressão Native/headless + DFL4 GPU original `46514873438` PASS, runtime de produção inalterado.

**Benchmark principal pareado com pincel de 1,5 m:** `46514869191` PASS: 13 operações idênticas OFF/ON (12 aceitas + 1 no_effect legítimo em cada), 12s+34s GL1080p, perda FPS −0,000009%, Δp95 −0,053ms, Δp99 +0,165ms, publicação ON p95 0,218ms. Benchmark anterior de 6 m `46512686917` permanece apenas comparador histórico. Medição por início de frame, não DXGI.

**Launcher Windows:** [preflight final 46514604092](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46514604092) PASS. Com checkout limpo e branch `v3/fluid-layer`: `powershell -NoProfile -ExecutionPolicy Bypass -File ".\\scripts\\launch-dfl4-visual.ps1"`. GitHub CLI autenticado ou `-ArtifactZip`; artefato nativo `15415651598`, DLL SHA `6CD48BC959DC65BD090A62FBDEC2C50AFC384529C0EED9D78F5276D699802759`, Godot SHA `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. F9 exporta diagnóstico, G alterna alimentação. Encerramento com água móvel **não salva** até DFL5; o launcher agora distingue explicitamente esse término esperado dos erros reais.

**Próxima decisão:** proprietário avalia visualmente preenchimento, bordas angulosas, cortes, anexação e estabilidade no jogo livre. Se reprovar, reabrir DFL4 com evidência; não iniciar DFL5 nem modificar main. O ponteiro `next_stage=DFL5` é documental, não autorização.

---

# ED-DFL — fechamento DFL3.2 (2026-11-30)

## Avaliação humana DFL3.2 — 2026-11-30: correção estrutural prevista na DFL4

O proprietário confirmou escoamento na primeira abertura, mas a escavação não se incorporou/preencheu integralmente; edições seguintes junto ao receptor foram deferidas com `DFL4_REQUIRED: receiving basin capacity would change`; outra abertura no mesmo lago não escoou. As imagens apresentam segmentos azuis angulosos e cavidade parcialmente seca. O código confirma uma única rota por lago, receptor com curva fixa após certificação e máscara estática pristine; a causa específica da parada do enchimento manual não foi confirmada por telemetria. O PASS automatizado DFL3.2 (runtime `e93ef667`) permanece histórico, não aprovação irrestrita de gameplay. **DFL4 PENDING, planejada para resolver esses sintomas, sem execução autorizada neste checkpoint.** Leia [plano detalhado e critérios DFL4](V3_4_DFL_DFL4_PLAN.md) antes de implementar; A→B→C→D na mesma etapa. Não iniciar DFL5. Não liberar edição removendo preflight sem remap conservativo. 

## DFL3.2 encerramento automatizado — 2026-11-30

**Status automatizado PASS; revisão humana visual pendente.** Runtime e93ef6676888047e3f335bff204c455add2bf54a. Core [46340543437](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46340543437) GCC/MSVC PASS. Native + 10 cenários GPU, ledger exato e pareado ON/OFF [46408654644](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46408654644) PASS. [Evidência visual suplementar 46412777379](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46412777379) PASS sem rebuild do runtime, fotos do corredor hídrico e da piscina receptora; artefato #15375292626. As imagens de superfície exibem algumas faixas/trechos visuais angulosos e o enquadramento interno é próximo; não substituir inspeção humana da qualidade visual por esses screenshots.

**Launcher Windows PASS:** [preflight 46413095923](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46413095923), script scripts/launch-dfl32-visual.ps1, artefato native #15373908654, DLL SHA-256 004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52; Godot SHA-256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. Exemplo: powershell -NoProfile -ExecutionPolicy Bypass -File ".\scripts\launch-dfl32-visual.ps1". 12s warmup +34s ON/OFF: perda FPS 0,340%, delta p95 +0,348ms e p99 +0,751ms, solver p95 0,0084ms; 1 spike ON isolado 159,105ms permanece sem causa comprovada. No cenário vertical, 13 accepted + 1 no_effect legítimo dentre 14 tentativas; não é rejeição. Detalhes em [DFL32_RESULTS.md](V3_4_DFL_DFL32_RESULTS.md).

**DFL0–DFL3 PASS, DFL4/DFL5/DFL6 PENDING; V3.4 geral IN_PROGRESS.** Não iniciar DFL4 antes de autorização do proprietário. Reservatórios hidráulicos dinâmicos não persistem até DFL5; a aprovação não significa ausência de raros stutters ou aprovação estética humana.


---

# ED-DFL — DFL3.2 automated hydraulic PASS (2026-11-30)

Runtime approved e93ef6676888047e3f335bff204c455add2bf54a, exclusive v3/fluid-layer. Core GCC/MSVC 46340543437 PASS; Native and GPU 46408654644 PASS (10 independent normal 1.5m geometry cases, exact ledger, short/curve/drop, angles, widened portal, impermeable barrier, filled receptor, closing/drain, paired 34s ON/OFF). See [DFL3.2 report](V3_4_DFL_DFL32_RESULTS.md) and [progress log](V3_4_DFL_DFL32_PROGRESS.md).

DFL3.2 GPU artifact #15374586210 and native #15373908654. DLL SHA-256 004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52; engine SHA-256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. Runtime sources are pin-checked by scripts/launch-dfl32-visual.ps1. [Launcher preflight workflow 46413095923](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46413095923) was queued at documentation checkpoint; verify final result before marking launcher PASS. Human visible-fluid evaluation remains required; camera evidence campaign [46412777379](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46412777379) was in progress.

DFL0–DFL3 remain PASS with historical DFL3.1 preserved. V3.4 status IN_PROGRESS; DFL4, DFL5 and DFL6 PENDING, not started or authorized here. One isolated ON interval of 159.105ms remains unexplained while paired p95/p99 gates pass; screenshot readback cost was separately measured at ~540-748ms and moved outside timed window. Never infer save/reopen of moving water or universal visual polish. If resumed: inspect latest branch HEAD, launcher/camera Actions and artifacts first; do not repeat already approved ten-case GPU survey without a source change or concrete defect.

---

# ED-DFL — DFL3.1 PASS (29-11-2026)

**DFL0/DFL1/DFL2/DFL2.1/DFL3/DFL3.1 PASS (escopo controlado); DFL4–DFL6 PENDING.** V3.4 geral IN_PROGRESS, branch exclusiva `v3/fluid-layer`; runtime `a0448fd9b07958f894bf31796b367506a11185e2`. Não iniciar DFL4 até avaliação humana. O registro anterior de DFL3 está preservado abaixo como histórico.

A DFL3.1 corrige o preflight que bloqueava o gameplay normal da margem. Voxel Tools permanece autoridade SDF; edição remove-only é autorizada sem exigir abertura imediata, enquanto um corredor 8×6 de células SDF positivas e conectadas é certificado incrementalmente. A vazão só inicia quando houver conectividade física; novas escavações atualizam portal/rota sem perda de volume. Alterações de capacidade/split/merge/overflow exigem DFL4 e operações mid-flow de save/reopen exigem DFL5.

**Actions PASS:** Core GCC/MSVC `46332520041`; Native, A5/V3 e GPU `46333339518` (GPU `15338882361`, DLL `15338898190`). 34 pinceladas reais de 1,5m aceitas, 0 bloqueadas. Primeira transferência 34,205ms, publicação 83,321ms, área do portal 0,70→0,84m², soleira 2,9→2,5m, origem -19.582L, receptor +7.121L, 12.461L em trânsito após fechar inlet, montante seco. Solver p95 0,0172ms, publicação p95 0,167ms; perda FPS 0,4899%, delta frame p95 +0,252ms, p99 +0,374ms, comparador ativo 2.029 frames e 74.061L admitidos. Limite receptor 58.000L, 25.282L conservados no link sob contrapressão no survey.

**Limites para avaliador:** três intervals de frame-start ON >20ms entre 38,715s e 40,136s (30,464/194,561/33,989ms), nenhum OFF; causa não demonstrada; screenshots não deixam visualizar toda a fita do canal escavado e exigem inspeção manual. O E2E chamou o controlador real por método, sem simular raycast de mouse. A linha DFL3 foi mantida separada dos experimentos hidráulicos encerrados. Launcher `scripts/launch-dfl3-visual.ps1` deve obter run `46333339518`, DLL SHA `F036C350444F7997AAD92A4A490B42B20C909C17EC99C1EA40A01A6265B65334`; `gh` autenticado. Launcher **preflight PASS** em `46334263275` com hashes e código idêntico; consolidação GCC/MSVC `46334263232` PASS. Para avaliação humana no Windows: `powershell -NoProfile -ExecutionPolicy Bypass -File ".\\scripts\\launch-dfl3-visual.ps1"`. Não esperar save/reopen da água antes da DFL5.

Consultar `docs/V3_4_DFL_DFL3_RESULTS.md` e o contrato JSON para toda a evidência. **Ponto de parada: DFL3.1 automatizada e launcher VALIDADOS; avaliação humana PENDENTE; DFL4 não iniciada.**

---

# ED-DFL — Continuidade após checkpoint DFL3 (2026-11-29)

**Status canônico: DFL0 PASS · DFL1 PASS · DFL2 PASS · DFL2.1 PASS · DFL3 PASS (cenário controlado) · DFL4/DFL5/DFL6 PENDING.** V3.4 inteira ainda não concluída. Branch `v3/fluid-layer` a partir da V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. HEAD DFL3 de runtime e GPU `d21be9aaedae5d50ac11601c731358851c8278f9`; checkpoint documental posterior sem alterar `native/` ou `godot/`.

## DFL3 aprovado, por onde verificar

- Core GCC/MSVC `46318099092` PASS (p95 0,005366/0,0128ms com 8 links e 6000 bacias estáticas), inclusive FIFO adjacente saturada. Native e GPU `46319033942` PASS; artefatos GPU `15332744738`, DLL `15332774300`. GL 1920×1080 GTX 1050 Ti. Todos os dados e ressalvas em `docs/V3_4_DFL_DFL3_RESULTS.md` e `docs/V3_4_DFL_CONTRACT.json`.
- Escavação real da margem, primeira transferência 129,189ms, publicação 25,358ms; detecção SDF revisionada de corredor e fundo, enchimento finito 3.296→27.010 L, redução de nível da fonte e drenagem de cima para baixo após corte. Ledger exato, inclusive 3.782 L em trânsito no survey ativo. Sem segundo streamer/varredura global.
- Mesma seed e quatro brushes OFF/ON, 12s warmup +34s medidos, 2.039 frames ON com alimentação contínua e +24.025L admitidos. FPS perda 0,00123%, delta p95 +0,279ms, p99 +0,448ms; solver p95 0,0239ms, publicação 0,184ms; aquisição 0,042ms, descoberta CPU 0,0023ms e packing 0,087ms, separadamente.
- Capturas `dfl3_active.png`/`dfl3_draining.png` mostram o canal e secagem superior; fotos aproximadas `dfl3_receiver.png`/`dfl3_receiver_filled.png` estão visualmente obstruídas pela encosta. As evidências de enchimento são volumétricas e de publicação de mesh; **a confirmação visual humana da piscina ainda é necessária**.

## Uso e limites

Executar no Windows com checkout em `v3/fluid-layer`: `powershell -NoProfile -ExecutionPolicy Bypass -File .\\scripts\\launch-dfl3-visual.ps1`. Requer GitHub CLI `gh` autorizado, runner interativo, GPU GL Compatibility, bootloader Godot pinado; usa artifact run `46319033942` e DLL SHA-256 `043B8B8A103B932637CCE78BDF050A322FF1508918EA5DC4F1705182C72A720B`. Estado hydraulic volatile: não fechar/salvar esperando reabertura; usar mundo descartável, até DFL5. A tecla G fecha/reabre o inlet após abrir um canal. O cenário controlado materializa até um receptor local por lago, não tem topologia arbitrária (DFL4).

**Launcher preflight PASS em [46324442931](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46324442931)**, build pinado e hashes conferidos no Windows; GCC/MSVC de consolidação [46324363058](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46324363058) PASS. A execução humana de mouse/tecla G continua decisão do usuário, não foi simulada no preflight.

**Não iniciar DFL4 automaticamente.** Próxima ação: proprietário avaliar visualmente no launcher e deliberar sobre DFL4. Correções funcionais pontuais DFL3 só diante de falha concreta, sem importar experimento hidráulico híbrido ou celular. DFL5 será journal e persistência; DFL6 avaliação integrada. Preservar `main`, os marcos DFL1/DFL2/DFL2.1 e branches históricas; não reivindicar first-presented-pixel, 360° VIEW-130, universal PERF-60 ou reabertura em meio ao fluxo.

Referências: `docs/V3_4_DFL_BLUEPRINT.md`, `docs/V3_4_DFL_STAGES.md`, `docs/V3_4_DFL_ADAPTERS.md`, `docs/V3_4_DFL_DFL3_RESULTS.md`, `docs/V3_PROJETO.md`, `docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`.
