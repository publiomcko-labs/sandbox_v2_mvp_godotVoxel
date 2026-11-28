## Final validated rollback checkpoint — 2026-11-28 (I24/I25/I26 remain open)

The complete rollback of unqualified async cold prefetch was independently revalidated at code identity `2b1ff0aa0c5212be17c5894fbff9eb48c5849ef6` (the latest test-only rollback commit; native runtime code `e07be31a4bf9b418af7272ffdf7e5cb4a73a0bf2`) with **Core `46196660437` SUCCESS, Native `46196657363` SUCCESS, GPU `46196657377` SUCCESS**. GPU confirmed `V3_HYBRID_OCEAN_REVISIT_RENDER_PASS meshes=99`, `V3_HYBRID_LAUNCHER_E2E_PASS`, and `V3_HYBRID_LAUNCHER_DEFAULT_PIN_PASS` for the exact stable pinned runtime. 900 frames: 57.4112 FPS, frame p95/p99/max **25.668/33.341/64.097 ms**, 1% low 29.993 FPS, 0.1% low 15.601 FPS; solver p95 0.592ms, publish p95 1.003ms, total voxel-copy p95 24.883ms. Against rejected async restore (`f7f8a6f3`), max improved 150.683→64.097ms, and launcher recovered; this confirms rollback, not I24 budget compliance. Core, Native, GPU and pinned launcher are now all green on source restored to stable `2d102808` hydraulics.

**Hard gates still open:** I24 GPU frame p95 25.668ms exceeds 16.7ms target; cold writes and authoritative terrain acquisition continue to spike; I25 excavated bank visible stepped/physically dry wedge and visual approval absent; I26 cannot close without I24/I25 qualification and final owner approval. No cosmetic painting of dry columns, no automatic merge, and no V3.5. Previous incomplete/action records remain historical for audit. Canonical next task: physical wet-front + SDF triangulation cross-correlation and bounded transactional async cold WRITE or dedicated revision-safe acquisition profiling, not retrying rejected async visual prefetch nor `dc3196e6` scaling. Preserve this tested checkpoint.

---

## 2026-11-28 — I24 final candidate decision (async experiment rejected; I24 still OPEN)

The bounded async archive trial `6164c082`+`d9d3235c` passed Core `46194679649` but FAILED integrated cold visual coverage twice: Native `46194663848` (revisit 80 meshes) and Native `46195244149` (82), with the required threshold >96. A pending-visual queue `77c0268c` did not remedy this. Last trial `f7f8a6f3` restored the certified synchronous visual path while keeping only async physical restore: Native `46195642960` SUCCESS (99/109 ocean revisit meshes), GPU `46195642961` **FAILURE** on launcher smoke/clean-close after graphical ocean and benchmark; 900-frame benchmark 56.756 FPS, p95/p99 24.566/33.374ms, max 150.683ms (frame 617: synchronous cold write 134.341ms), 0.1% low 6.636 FPS. This is no I24 performance qualification; the async experiment was fully reverted to exactly `2d102808` source for store/runtime/test in commits `b299b0a2`, `e07be31a`, `2b1ff0aa`. It does NOT remove the proven SHA-validated `erase_verified` cold double-read elimination or source root residency fix. A fresh Core/Native/GPU replay of the code-identical stable runtime is launched automatically by these commits, and must be followed to actual completion; do not cite it as PASS prematurely.

The last stable **fully integrated GPU/NATIVE runtime** remains `2d10280884d4def8ffc3563fbc9f9ec50d564f40`, Core prior baseline `46188104843` (plus 2d includes core-equivalent changes), Native `46192456226`, GPU `46192456212`. Its default launcher pin `f79b92a8` and GPU exact-default replay `46193581475` **PASS** with marker `V3_HYBRID_LAUNCHER_DEFAULT_PIN_PASS`, ZIP `511701e277d96da88a2b11bec31e84445a3f4bc0c675dde0e3a1a17d4ea07406`, DLL `2061a0287d7781a9af9e45519f2e00ead5abbe0f6d1e81a425123d892916cf4b`. Two controlled GPU 900-frame samples: 57.764 FPS p95/p99/max 24.769/33.325/66.076ms, and 57.066 FPS 26.344/33.434/65.178ms; p95 >16.7 target, I24 remains **PARTIAL**. Voxel Tools acquisition and synchronous cold writes require new evidence-based architecture; no unsafe cap increase, second streamer or `dc3196e6` scaling.

I25 remains **GEOMETRY_PARTIAL**: 03/04/05 real screenshots show stair-stepped inlet bank and dry triangular wedge, and `05-surface-evidence.log` establishes nearby 0L columns. The per-vertex SDF apron `18ba52e0` passed Core/Native/GPU but provided no visible benefit and was reverted `256a9670`+`ec436c16`. Avoid repeating that or painting dry recipient space; diagnose physics edge plus SDF triangle intersection and only modify certified defects. I26 **NOT CLOSED**: no final geometric qualification, full performance p95 gate, or final human visual approval, although default launcher for stable candidate passed. No merge, no V3.5, no false closeout.

---

## 2026-11-28 — Geometria: distinção entre margem física e renderer

As capturas GPU do candidato SDF-adaptive `18ba52e0` (GPU `46193648463`, Native `46193648468`, Core corrigido `46193680492`) passaram os testes, mas a comparação lado a lado de 03/04/05 com `2d102808` não mostrou melhoria perceptível na área escavada: o triângulo seco continua. A alteração foi revertida em `256a9670` (renderer) e `ec436c16` (testes), mantendo o runtime físico prévio.

A evidência geométrica efetiva está no `05-surface-evidence.log` dos artefatos GPU 15282493714 e 15282564721. O registro preserva os vértices originais da malha, suas projeções na câmera e massa por coluna no raio de 32 m da escavação. Colunas de coordenadas inteiras x=7..10, z=8..10 próximas do recorte exibem 0 L em múltiplas células, ao lado de células molhadas. Logo, o recorte que revela terreno não é automaticamente um buraco de malha acima de água **fisicamente presente**. É incorreto ocultá-lo simplesmente estendendo um apron sobre células secas. Ainda existe contorno em degraus devido à ocupação de 1 m e à interseção com o Voxel Tools SDF: I25 segue não qualificado. A próxima investigação deve correlacionar pixel->malha->coluna física->SDF original ao longo da aresta e só então decidir uma solução estrutural de transição de superfície; sem relaxar ocupação, cavernas e conservação.

A fase I24 agora contém candidato experimental de prefetch cold JSON em `6164c082`+`d9d3235c`, com teste de prontidão em `8ecb653a`. O worker assíncrono só lê bytes/JSON; validação SHA+identidade, ledger, certificação de revisão e publicação continuam no thread principal. Core/Native/GPU finais estão em execução; nenhuma melhoria de FPS/latência foi reivindicada, e o p99 aceito ainda não foi atingido. O launcher padrão anteriormente PASS está fixado a `2d102808` até haver novo runtime comprovado. I26 permanece aberto para nova validação final e aprovação visual humana.

---
## Audit addendum — 2026-11-28: 91390033 (do not treat as accepted)

The six requested canonical documents were revisited. GitHub branch ref verified at `9139003339b61714da9bf19fff84ba7a5b395b01` before current administrative changes. Core `46188104843`, Native `46188104737`, GPU `46188104728` successful. Actual native/GPU artifact ZIPs downloaded (IDs 15280029918, 15280457555) and all 12 images independently reviewed. Inlet zoom reveals persistent right-angled water edge and small open triangles around the newly carved shore despite the subcell certified reconstruction. 03-open-no-tick / 04-transient / 05-filled show actual defect; broad ocean and lava render. No I25 visual qualification, and absence of visible ocean hole does not imply complete geometry correctness.

Interactive 900-frame benchmark: FPS 56.6346, frame p95/p99/max 26.533/31.964/71.676 ms, solver p95 0.609 ms, publication p95 1.077 ms, voxel copy p95 27.211 ms. Top spike 450 includes 9.9 ms cold read; next heavy edit spike 487 includes 10.048 ms read + 5.212 ms write; synchronous archive and terrain copy remain I24 risks. Exact launcher pinned to `91390033` with native ZIP/DLL hashes; GPU replay is separately required before declaring tested default. Final I26 and human visual gate remain OPEN. Historic sections are not superseded; this addendum records the new evidence and preserves previous I22/I23 proofs.

---

# Passagem de contexto — avaliador independente do Sandbox V3.4

Data da auditoria: 2026-11-27 (America/Sao_Paulo).
Este documento é para um **novo agente avaliador**, não para o executor. É uma fotografia da avaliação no commit `7102d5180af65754c55305d6f55c988993bf461c`, não uma declaração de conclusão. Sempre consultar HEAD remoto antes de avaliar outra execução. Não presumir que este checkpoint ainda seja o mais recente.

## 1. Papel, escopo e preferências do usuário

- Repositório: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel
- Branch exclusivo do experimento: `exp/v3-hydraulic-hybrid`.
- O usuário solicita avaliações sucessivas do trabalho de agentes implementadores, seguidas, quando solicitadas, de prompts de continuidade. Avaliar é atividade de leitura e auditoria; não alterar código, workflows, launcher, branches, checkpoints ou critérios de aceitação sem pedido expresso. Este arquivo documental foi autorizado pelo pedido de passagem de contexto.
- Priorizar resultados objetivos, critérios de aceitação e próxima implementação essencial. Evitar campanhas redundantes de testes e solicitações de trabalho manual que os runners conseguem executar.
- Distinguir progresso, aprovação de regressão, aprovação funcional, limitação, falha e conclusão integral. Não confundir Action verde com qualidade visual, teste sintético com prova de runtime, headless com GPU, nem checkpoint com encerramento.
- Preferir respostas diretas em português. Ao produzir prompt para executor, ser conciso e inequívoco. Pontuação qualitativa, se usada, não representa percentual de conclusão.

## 2. Origem e decisões arquiteturais

H14, branch `v3/hydraulic` (base `ab3500f6d61bca0e71eb1d90a5de48485fd7892f`), apresentava cortes, degraus, falhas de cobertura e redistribuição instantânea dentro de compartimentos. O modelo celular volumétrico anterior é histórico, não arquitetura a restaurar. Blueprint inicial do experimento: `3daaec2f8c5881c9afc7b5bb50b618746de54bd8`.
Arquitetura escolhida: reservatórios/compartimentos agregados para equilíbrio, Virtual Pipes multicamada C++ nas regiões ativas, renderização independente de ownership e residência física, Voxel Tools como autoridade exclusiva do terreno; mod-first e GL Compatibility. Sem máscara global, sem solver volumétrico global, sem nova autoridade de terreno. Cada litro possui um único proprietário; fontes/drenos explicitamente contabilizados; terreno e líquidos respeitam revisão e persistência. Não mesclar nem promover automaticamente o branch.

Documentos de referência obrigatórios:
- `docs/V3_4_HYBRID_BLUEPRINT.md` — contrato e gates R1–R5.
- `docs/V3_4_HYBRID_EXPERIMENT.json` — estados estruturados e evidências; alguns campos históricos permanecem antigos, usar a entrada específica do checkpoint e os logs.
- `docs/V3_4_HYBRID_RESULTS.md` — resultados por intervenção, limitações e artefatos.
- `docs/V3_4_HYBRID_CONTINUATION.md` — handoff atualizado pelo executor.
- `docs/V3_4_HYDRAULIC.md` — baseline H14.
- `scripts/v3-hydraulic-hybrid-local-windows.ps1` — launcher pinado, verificar versão e artefato reais.

## 3. Histórico resumido e evidências a preservar

| Checkpoint documental | Entrega / limites |
|---|---|
| R1–R3 core, 64ab2c9 | B2 mantém geometria H14 com 315→43 meshes no retorno; VP microbenchmark conserva 56.000 L, R3 ownership conserva 48.000 L, protótipo ainda não integrado naquele ponto. |
| I6, 5adc966 | Godot integrado: zero litros nas colunas recém-abertas antes dos ticks, chegada >=20 L em 16/34 ticks GPU, 11.314.442 L exatos e reopen. Geometria parcial; 0 settles residentes. |
| I9a, 2ad6495 | Survey fora LOD0 apenas mundo pristine/bootstrap; GPU 27 tiles, refresh p95 6,805 ms. |
| I11b, 385542d | I10a buffer reuse, I10b cache por mutações, I11b fecha fissura focal de 7 cm com face vertical. Refresh p95 5,687 ms; p99 10,122 ms. Margens escalonadas persistem. |
| I15, 74ddf19 | I12b corrige serrilhamento, I13 ativa receptor antes do fluxo agregado, I14 cache de fronteira no worker, I15 procedência de edições persistida; 3 surveys pós-edição GPU. Refresh p95/p99 6,589/10,557 ms. |
| I21, a86475f | I16 recuperação exata de proprietário suspenso (71.472 bytes); I17b lava 64.000 L, fonte fixa; I18 barreira dentro de tile; I19 SDF stream autoritativo, I20 leitura incremental um bloco/frame, I21 fontes visíveis a 192 m independentes LOD0. Ainda não oceano extenso. |
| I22f, 7102d51 | Cold owners persistidos, visualização cold sem ownership físico, conectividade oceânica e aquisição. Regressões corrigidas, mas falha de bootstrap remoto explicitamente aberta. I22 parcial; I23–I26 pendentes. |

As metas propostas no blueprint são 20 Hz solver, passo inicial 1 m, solver p95 <=5 ms, publicação isolada main-thread p95 <=1 ms, cobertura visual >=130 m. A configuração de terreno do fixture I21/I22 é 192 m; descoberta de âncoras a 192 m não prova cobertura integral. Não inferir PERF-60 de fixture instrumentado/capado. O usuário prefere reduzir testes ao mínimo decisivo.

## 4. Auditoria I22f (última avaliação desta conversa)

HEAD avaliado: `7102d5180af65754c55305d6f55c988993bf461c` (documentação); runtime/fixture efetivamente testado `8c0bee64c635228fcd8c823a0364eb4a4301d1f5`.
Core run [46080772250](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46080772250) passou GCC/MSVC no commit `5b9a4b4c4dd6379ae9e38439168e16393f6ae33b`; arquivos core/testes C++ inalterados até o candidato final, runtime integrado modificado e validado pelos runs abaixo.
Native [46082956119](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46082956119) e GPU [46082956189](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46082956189) passaram no SHA 8c0bee64; job interativo efetivamente executado. Nenhum run pendente entre os consultados no momento da auditoria. Artefatos: native 15238041249, ZIP SHA256 ab8ca1e2aa12591146d81e6dca2ad716031c43b11c3d824895acd66283008fa0, DLL 3b37b84a2dadf466a335dfdd1f58085f7f9c3a0f2b681120e75b25833fe6bfeb; GPU 15237966549, ZIP SHA256 4906e1d39a79b598a0acc49824221ada4e2760b86f8cf1bd67da2445343b54da. Hashes e inspeção das sete imagens registrados pelo executor; nesta auditoria independente foram lidos código, docs, jobs e logs efetivos, não baixadas/inspecionadas novamente as imagens ou executado o launcher.

**Provas:**
- Core: 120 proprietários frios, 1.920.000 L conservados; 120 registros disco, reopen, ledger incompatível rejeitado; oceano sintético 121 regiões, 3.872.000 L injetados, caverna coberta e proof obsoleto excluídos. Não equivale a gameplay ou cobertura de 121 regiões simultaneamente visíveis.
- Native: streaming arquiva 34 regiões/9.896.672 L, depois 22 restores físicos e 12 cold visual-only restantes. Ciclo write/reopen preserva 5.159 L em coluna e 11.378.442 L globais; 71.472 bytes liberados em suspensão exata, 10 cold regiões/1.893.734 L no fechamento. Contador settles=1 neste fixture de suspensão com ticks=0 **não comprova** equilíbrio molhado residente por 20 ticks; GPU breach settles=0.
- Native: integrated write/reopen 13.226.759 L = 11.378.442 L iniciais (pond 11.314.442 + lava 64.000) + 1.848.317 L de aquisição oceânica. Fixture isolado de fontes tardias: 2 âncoras não residentes, 3 IDs, 12 aquisições oceânicas, +9 L físicos write e +9 L reopen, drained=0. Barreiras intra-tile e stream SDF mantidos; digest aed03023105e9816 e capacidade 8.874.232 L.
- GPU: 11.378.442 L, injected=0, 16/34 ticks, 120 ticks, 42 wet tiles, 44 meshes, 96 hot tiles, 5 locais, 2.418 intervalos, 0 settles. Não há neste GPU prova de expansão oceânica, >96 regiões molhadas visíveis, drenagem real nem shader de lava.
- Regressão de bootstrap remoto: native [46082537465](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46082537465) falhou, código `37097d1c65ae6db14230f2bac607df4c39994c48`. Duas fontes remotas foram descobertas, mas pond finito excedeu orçamento de busca de 35 tiles. Inicial 64.000 L lava, oceano 1.848.317 L; pond não inicializado. Teste posterior primeiro inicializa o pond perto da origem, depois muda spawn para (16,12,112) antes das fontes tardias. É regressão isolada válida, não correção da falha remota. Reabrir o caso original como requisito independente; não relaxar o gate.
- Revisão de código: armazenamento `native/src/persistence/hydraulic_region_store.hpp` usa JSON por região, ledger resumido e session intent crash gate; leitura/escrita síncrona, validação de registro sob demanda, não auditoria integral de todos os arquivos na abertura. Não reivindicar recovery de crash transacional completo ou latência comprovada. `native/src/hydraulic_integrated_runtime.hpp` tem conjuntos de interesse físico/survey separados, fronteira ocean limitada, visual cold sob demanda. Bulk acquisition ocean restrita à revisão global zero, após edições somente fluxo. Esses limites não são solução final.
- Launcher atual ainda pinado em I21 `75b342b3019fc128c4c553613334f31a20cf1513`, run 46074463346. Guardas de igualdade rejeitam HEAD com runtime novo. Não fornecer instrução de execução do HEAD como se launcher estivesse atualizado; não promover candidato parcial.

### Comparação GPU (ms, cenário instrumentado)

| Métrica | I21 | I22b | I22c | I22f |
|---|---:|---:|---:|---:|
| Solver p95 | 4,782 | 4,972 | 4,866 | 4,937 |
| Refresh combinado p95 | 6,259 | 6,525 | 6,692 | 6,944 |
| Refresh combinado p99 | 9,088 | 8,827 | 8,496 | 9,625 |
| Frame p95 fixture | 48,390 | 48,429 | 48,249 | 52,252 |
| Snapshot máximo | 39,293 | 29,334 | 29,898 | 40,814 |

I22f vs I21: refresh p95 +10,9%, p99 +5,9%, frame p95 +8,0%, solver p95 +3,2%. Sem aprovação global de desempenho. Refresh combinado não é publicação main-thread isolada; frame fixture não é benchmark de gameplay. A leitura incremental I20 reduziu o pico de trabalho por etapa, não necessariamente a latência total. Cold I/O precisa perfil próprio.

## 5. Matriz de aceitação e ordem de retomada

**I22, continuar antes de encerrar:** corrigir inicialização distante de bacia finita por busca incremental certificada, persistência/limite de fronteira e propriedade única; não trocar silenciosamente o lago por fonte volumétrica nem assumir terreno desconhecido. Validar oceano extenso real, >96 wet tiles visíveis com hot <=96 (ou limite justificado), drenagem, spawn remoto, movimento/revisit/reopen, expansão segura após edição sem inundação de cavernas isoladas. Demonstrar custo e integridade de cold I/O, recuperação sob falhas conforme contrato. Lava visual em GPU.
**I23:** settle molhado residente por 20 ticks estáveis, propriedade/reagregação conservativa sem enfraquecer critérios, suspensão de fronts não equivalentes via cold store. Construção cross-tile e abertura de multicavidades, rejeição atômica deixa terreno e massa intactos. Não repetir I16/I18 já provados.
**I24:** instrumentação seletiva, separar custo de aquisição, solver, worker, packing e publicação. Manter ganhos medidos e separar topologia estática de atributos dinâmicos; comparar p95/p99, picos e frame real. Não usar campanhas repetitivas ou apenas elevar caps.
**I25:** corrigir margens escalonadas, cortes e patches desconectados com provas geométricas e físicas; preservar I11b e I13. R4 shaders, profundidade, espuma/fluxo/lava somente após gate geométrico.
**I26:** integração final R5, benchmark representativo, launcher com ZIP/DLL exatos e execução standalone real, documentos e checkpoint. Aprovação visual humana antes da promoção segundo blueprint; sem merge automático.

Status desta auditoria: I22 PARTIAL, I23–I26 OPEN, R4 BLOCKED_GEOMETRY, R5 PARTIAL. Não foi identificado bloqueio humano. Limite de contexto é uma razão de handoff, não bloqueio do projeto. Regressões corrigidas não transformam uma tarefa parcial em concluída.

## 6. Protocolo de avaliação futura

1. Consultar ref remoto e comparar com o último SHA avaliado (este documento é apenas referência histórica). Buscar commits e diff, confirmar se o novo checkpoint é docs-only e identificar runtime SHA.
2. Ler apenas trechos novos/pertinentes dos quatro documentos do experimento. Ler arquivos implementados e testes relevantes quando houver divergências ou mudança de critério. Consultar logs reais dos jobs finais e dos testes falhos pertinentes; conferir conclusão e SHA de artefatos, job interativo e métricas. Se imagens não puderem ser verificadas diretamente, atribuir observações visuais ao executor e explicitar limitação.
3. Conferir invariantes: ledger initial + injected - drained == hot + cold, sem dupla posse; ticks zero e sequência de chegada; dry cave; revisão certificada e rejeição de staleness; cap residente, cold restores, cobertura e reabertura. Distinguir volume cumulativo transferido de massa única. Conferir critérios alterados e casos removidos/isolados.
4. Comparar métricas com cenários equivalentes; atribuir mudança de custo a mudança de workload apenas como hipótese quando não controlada. Reportar p95/p99 separadamente. Não inventar FPS, porcentagem de conclusão ou aprovação.
5. Relatar o que passou, falhou, ficou parcial e qual o risco mais importante; incluir links diretos para runs e docs, avaliação qualitativa se útil, próxima prioridade e se parada foi justificada. Se pedido, elaborar prompt de execução que parte do HEAD confirmado. Não publicar novo código por conta própria.
6. Atualizar este handoff quando solicitado; manter histórico do SHA avaliado. Não repetir investigações concluídas. Se o executor declara conclusão, confrontar cada requisito antes de aceitar.

### Instruções ao executor a preservar em novos prompts
Loop obrigatório: selecionar tarefa → implementar → commit/push → acompanhar Actions até conclusão → ler logs/artefatos/screenshots → corrigir e revalidar só o necessário → atualizar checkpoint → próxima tarefa. Usar runners Windows locais interativos GPU e Actions nativos/core; não transferir tarefas automatizáveis ao usuário. Não parar em commit, sucesso de workflow, dificuldade rotineira ou relatório intermediário. Se uma frente bloqueia, avançar nas independentes. Só encerrar por aceitação integral ou bloqueio humano comprovado que impede qualquer avanço. Se limite de contexto/executivo real, registrar checkpoint preciso, sem declarar aceitação. Preservar evidências anteriores e não diminuir critérios para fazer testes passarem.

## 7. Referências operacionais

GitHub Actions: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions
HEAD avaliado: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/commit/7102d5180af65754c55305d6f55c988993bf461c
Continuação do executor: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/blob/7102d5180af65754c55305d6f55c988993bf461c/docs/V3_4_HYBRID_CONTINUATION.md
Resultados: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/blob/7102d5180af65754c55305d6f55c988993bf461c/docs/V3_4_HYBRID_RESULTS.md
Se usar ferramentas GitHub, consultar ref, commits, compare, workflow runs/jobs/logs, artifacts. Acesso ao desktop físico não é presumido; usar runners existentes. Não inventar disponibilidade de ferramenta. Não copiar credenciais ou segredos. Esta auditoria não lançou novos testes nem modificou runtime.


## V3.4 current experiment checkpoint — 2026-11-28 (supersedes historical I22f status)

**Branch only:** \`exp/v3-hydraulic-hybrid\`. **Qualified runtime SHA:** \`210fec66033f473c2c6318964e92c0c0865713e4\`; **launcher pin/checkpoint SHA:** \`a1442ce9a3ac2cb2753b66400e7fda5bc169dfc6\`. Later \`c24d7b149a3e8becb613461d78fede4519de2baf\` modifies only the graphical benchmark test and workflow, not native/terrain/runtime source: its performance-attribution GPU Action is pending and must be checked independently before asserting outcomes.

**Completed and proven I22/I23:**
- A real finite reservoir is discovered and initialized **at a remote initial player spawn**, without an earlier initialized pond, by an incremental, revision-certified 49-tile survey (48 wet tiles, initial pond 15,712,451 L), plus 64,000 L lava. On revisit/reopen, the original initial amount does not duplicate.
- A distinct mod-defined fixed-head ocean source/sink discovers anchors beyond live LOD0; on live native/GPU fixtures **97 or more wet visible tiles** were rendered with **15–20 or fewer hot** at representative checkpoints, below the 96-hot limit. Positive sink drain of **15,954 L** (write) and **16,954 L** (reopen), explicit fixed-head injection ledger, mass equality and cold visual coverage all demonstrated; nonresident source reads use canonical Voxel Tools stream + revision proofs. No global water mask, CA volume or second terrain streamer.
- Disk cold archive: 120 synthetic cold-region records, per-record SHA256 and identity validation, clean reopen ledger, corruption rejection. Live cold suspension/recovery/visual use and read/write/erase bytes, counts, latency histograms measured. No claim of uniform worst-case sub-millisecond I/O; observed read/write p95 upper ~8,192 microseconds on GPU.
- 20 stable physics ticks settle a local region back to an aggregate without mass change. Cross-tile barrier edits and conservative rejection contracts run. A real four-brush VoxelTool cave shaft remains dry immediately after editing and first wets at physics tick 39; separate dry control cavity remains dry. Multi-layer/falling state survives serialize/reopen. No arbitrary instantaneous fill.
- C++20 GCC + MSVC contracts run \`46182208140\`: **SUCCESS**. Native Windows integration/reopen \`46182208095\`: **SUCCESS**, artifact SHA256 \`7cd491c64ecfc16bfbf21aa6c3f384f44eab9cb0c7a7f4c661c92ea883bc8e23\` and DLL SHA256 \`c96e8a466737b3b738298ba77c45b8879fe0e871df1a3f03bf4e7cd0470a10dd\`. Interactive GPU \`46182208175\`: **SUCCESS**, capture ZIP SHA256 \`f25c00829a2e6eefe28c461b47d303d5ed33e1a68a3b1b727f83ac7736d5dff1\`. Exact one-shot vs 8-slab SDF comparison passed in native fixture (\`live_snapshot_verified=1\`).
- \`a1442ce9\` tests both explicit and new **default pinned** launcher via actual Windows runner / remote basin E2E; GPU \`46183239994\`: **SUCCESS**, \`V3_HYBRID_LAUNCHER_DEFAULT_PIN_PASS\`, ZIP SHA256 \`a28ad9299e8174f851f245ac17fbc6a9dddc73a5d548b49d3c70838b251fcf7c\`. Default launcher pinned to 210fec runtime and native artifact: no production or main branch promotion.

**I24 measurement (900 frames, real Windows GPU, GL Compatibility, 1280×720, capped 60 FPS; native library matching control):**

| Runtime / harness | FPS | frame p95 | frame p99 | frame max | Notes |
| --- | ---: | ---: | ---: | ---: | --- |
| \`636a0a73\`, GPU \`46167515938\` | 53.738 | 33.403 ms | 53.698 ms | 103.010 ms | Unbatched VoxelTool SDF, p95 acquisition 27.605 ms |
| \`48fff0ed\`, GPU \`46181866515\` | 56.283 | 26.950 ms | 33.412 ms | 72.046 ms | Eight vertical SDF-copy slabs, per-frame copy step roughly 5 ms |
| \`210fec66\`, GPU \`46182208175\` | 56.776 | 26.231 ms | 32.534 ms | 70.359 ms | Exact SDF cross-check native; certified 0.35m mixed dry-bank contact |
| Runtime \`210fec66\`, launcher harness \`a1442ce9\` GPU \`46183239994\` | 56.872 | 25.853 ms | 31.757 ms | 71.658 ms | Default pinned launcher E2E PASS |

Solver p95 ~0.6 ms, Godot publish p95 ~1.07 ms, cold I/O read and write p95 upper ~8.192 ms. The reported \`voxel_copy_p95_us\` is *total per tile*, not per frame after slicing; use \`live_snapshot_max_step_us\`/frame timing to judge spikes. The 60 FPS tail (p95 <=16.7 ms) remains unmet and unexplained spikes warrant attribution, not blanket cap increases.

**I25 remains NOT VISUALLY QUALIFIED.** All 12 GPU viewport captures were inspected in each candidate. The old square ocean-coverage hole is corrected, and C++ mixed SDF bank/contour contracts pass, but the excavated inlet still displays physically stair-stepped margins and small discontinuities, including in the 210fec capture. No shader polish or arbitrary visually wet dry-space should mask that. A prior independent water-center/triangle geometric audit found 1,096 water-occupied column centers covered by render triangles. This does not prove smooth contours or absence of T-junctions; shoreline defect is genuine. Pixel/color aesthetics alone are not a geometry qualification.

**I26 remains PARTIAL.** Actual isolated launcher smoke, both access modes, 900-frame benchmark, real gameplay/edit/reopen/lava tests are operational. Final acceptance requires geometry repair or explicitly accepted visual limitation, stronger tail latency, and human manual visual confirmation per the V3.4 blueprint. *Do not declare experiment complete, merge, promote or start V3.5.* The user requires autonomous continuation until all criteria or verified human-only blocker, and historical sections remain frozen.

**Next actionable work:** poll GPU run triggered by \`c24d7b14\` (benchmark-only instrumentation) and inspect the top 12 worst real frame intervals, correlated with main-thread step and cold archive I/O. Fix only demonstrated bottlenecks and compare. Continue physically correct shoreline reconstruction from certified SDF/topology with explicit dry-cave and seam contracts. Re-run targeted native/GPU validation against a single candidate and inspect actual screenshot 02–07 and ocean/lava (08–12). Keep launcher and documentation pins aligned with exact certified runtime SHA; do not overwrite historical checkpoint files.


### Newest validated implementation sequence (supersedes "pending" above, 2026-11-28)
- Benchmark instrumentation \`c24d7b14\` first failed GPU run \`46185675092\` because its independent **GPU-stage** runtime-SHA guard (not compilation or game) did not exclude the benchmark-only script despite validate-candidate doing so. Exact same pathspec applied to both guards in \`639a0b8a\`. Resulting GPU \`46185796244\`: **SUCCESS**, same native runtime SHA \`210fec66\`, 900 real frames FPS **56.632**, p95 **26.043 ms**, p99 **31.271 ms**, max **72.674 ms**. Native runtime unchanged. Attribution found worst edit frame 450 at 72.674 ms (step 16.298 ms, cold read 10.175 ms); frequent 31–33ms slow frames combined cold reads ~9–10ms with writes ~5–6ms. The renderer/solver alone are not the entire tail cause.
- I25 certified cross-tile local flow curtain \`1f729ff5a6b1ce0c31dc2f47161ac0506cd90b64\`: presentation-only two-triangle vertical faces from **actual resident, wet same-material local-local portal interfaces**, bounded 48 faces, portal sill/soffit clipped. Dry/unloaded/incompatible recipients produce none; no volume transfer or terrain mutation. GCC/MSVC core \`46186042765\`: **SUCCESS**, marker \`V3_HYBRID_I25_CERTIFIED_FLOW_CURTAIN_PASS two_wet_tiles=4_faces no_dry_paint=1\`. Windows native E2E \`46186042781\`: **SUCCESS**. GPU \`46186042724\`: **in progress** at this documentary checkpoint; not yet certified visually. This repair does not by itself qualify irregular shorelines.
- I24 cold archive scheduling \`11680cd4d858a0b3708cd66bd0dbb0b07ed6e8ab\`: prioritize exact cold owner restore/one visible decode ahead of elective distant archival; defer elective I/O during pending edit cohorts and when a cold operation already used the frame. Emergency pressure reclaim remains intact. Adds \`cold_io_deferrals\` telemetry. Native run \`46186500744\` and GPU \`46186500753\` are **in progress/pending** at checkpoint; no performance improvement may yet be claimed. This is a bounded work scheduling change, not higher limits or a second stream.
- Latest code HEAD at this checkpoint \`11680cd4\`; eventual docs-only commit will move HEAD without changing validated runtime. Every further change requires exact-SHA verification. Neither \`1f729ff5\` nor \`11680cd4\` inherits GPU acceptance from \`210fec66\` until its own successful GPU run and screenshot/benchmark review.

**Current gates:** I22 acquisition/scale/integrity largely proven, I23 resident cycle/edit/layers real-game proven, I24 improvement relative to old unbatched runtime proven but frame p95 16.7ms target still unmet, I25 stair-step shoreline geometrically unapproved (despite new certified waterfall transition), I26 launcher default pin tested but overall experimental pass/promotion not authorized. No human-only blocker has been proven; continue implementation and inspect real runner artifacts. No merge or V3.5.
