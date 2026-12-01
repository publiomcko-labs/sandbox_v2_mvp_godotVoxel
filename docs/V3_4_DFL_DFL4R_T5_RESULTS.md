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

# T5 — R2/R3 campanha GPU física (2026-12-01)

status: IN_PROGRESS
branch: v3/fluid-layer
baseline_approved: c18fe3e8f112a118b3187b60c718caa859c5cf25
runtime_source: 67afe13242d7ef242b3da7f5eb48ba6a9d0647ce
native_action: 46659028471
native_artifact: 15495140279
dll_sha256: 0EA1B5764A7758C0E5D468D15FD96B3FDEE9724F93B3E6DD56AAE46EBB0358E2

T1–T4 preservadas. Duas provas novas com GPU interativa, VoxelTool SDF revisional, EditController 1.5m, água efetivamente molhada e ledger por amostra, sem registrar destino/trajetória/água artificiais. O teste de 115m Core e o de UNKNOWN no Core são evidência independente, mas ainda não de GPU. O antigo R4 GPU já comprova A→B→C no runtime compatível, mas não todos os gates R2/R3.

PENDENTE: resultados Actions/JSON dos dois cenários, confirmação de recuperação de UNKNOWN sem nova edição em GPU, caverna isolada seca em GPU, causa física de interrupção e extensão >47m quando o cenário permite. Não promover campanha focal a T5 global PASS. Não iniciar T6, DFL5 nem alterar main.
