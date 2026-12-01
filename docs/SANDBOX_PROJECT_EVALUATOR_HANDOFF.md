# Sandbox — avaliador geral (linha canônica ED-DFL)

## Estado verificado 2026-12-01 — DFL4-R em execução

HEAD de trabalho observado d41f97c1b8c9ce0f91fcfeaf574dba17a6b11eee. Core 46621905667 GCC/MSVC PASS; Native+GPU 46620982873 PASS. R7 benchmark GPU seis braços estático/ativo 46627042830 PASS (DFL-off e incremental DFL3; B 16.791L, solver p95 0.0233ms, publicação 0.185ms; 12s+34s GL1080p; limites contratuais preservados); launcher técnico 46627336095 PASS, pin ca874bf3/DLL 9F2B02AE SHA256/artefato15473636191; release/humano não aprovado. Inspeção PNG artefato15472739953: bacia B ocluída por paredes e seção azul abrupta, R6 visual NÃO PASS. R4 GPU autônomo novo Action 46628014024 em acompanhamento; R2/R5 GPU, F9 por abertura e R6 visual pendentes. Contrato DFL4 permanece IN_PROGRESS; DFL5/main proibidos. Próxima ação: diagnosticar Action 46628014024, depois concluir demais gates sem repetir Core aprovado.


## Parecer independente — DFL4-R terceira execução (2026-12-01)

### Decisão de orquestração — continuação para encerramento DFL4-R

Prompt emitido a partir de 3994903e: preservar Core 46621905667 e Native/GPU 46620982873, reutilizar artefato 15473636191 se identidade preservada; fechar gates GPU R2/R4/R5, inspeção visual e F9/latências R6, benchmark estático/ativo R7 com baseline integral DFL-off além do incremental, pins e preflight final do launcher, relatório/contrato/PROGRESS/CONTINUATION/handoff. Evitar redesenho ou testes redundantes; loop autônomo até conclusão automatizável ou bloqueio real; avaliação humana posterior; DFL5/main proibidos. Nenhuma nova evidência funcional nesta interação de formulação de prompt.

HEAD observado 4adf582cfeec0b4500e4c33f630928a05cc52711; 22 commits desde 1288f8cf. Último Native/GPU ca874bf322a36aa599f4fbc84151e89737c99bdf, run 46620982873 PASS, artefato nativo 15473636191, anexo 15472459777, GPU 15472739953 (disponíveis). Core 46621905667 GCC/MSVC PASS em 4adf582c, logs confirmam corte integral FIFO atômico/reabertura 2394L, seis brushes sólidos aceitos, split filho 16945L, rejoin, A→B→C 1014L, dois spills simultâneos e overlap=0. Teste rejoin distingue fenda CSG insuficiente da passagem realmente alargada; não exige inversão perfeita de CSG. Contrato DFL4 IN_PROGRESS, next_stage DFL4; nenhuma run pendente observada. R5 avanço estrutural comprovado Core, não gate GPU completo.

Native/GPU 46620982873 aprovou três cenários independentes: anexo original, legacy_annex negativo 13 brushes (27 amostras de rocha distal, sem B fictícia), B independente positivo 19 brushes aceitos/1350L/52209L. A antiga regressão de certificação foi resolvida por classificação física e substituição da expectativa impossível; não confundir PASS deste job com chain/split/merge GPU, que continuam pendentes. F9 registra histórico e métricas causais por rota, mas cobertura de latency por abertura e screenshots ainda não avaliadas independentemente.

Benchmark incremental 46618147135 FAIL no static/OFF por harness exigir receptor inexistente em repouso, não por limite FPS; ajustes posteriores no driver/reducer não tiveram campanha final aprovada. R7 exige pares estático/ativo, latência por abertura (250ms/500ms), comparação integral DFL-off além de incremental DFL4-vs-DFL3; não trocar baseline. Launcher de avaliação técnica -EvaluationCandidate teve preflight PASS 46618393030 em c9922d19; pin JSON ainda c9922d19/46617634330 e não corresponde ao runtime atual. Atualizar pin e validar antes de oferecer comando; release permanece bloqueado.

Próxima ação: preservar o Core aprovado e Native/GPU atual, fechar R2/R4/R5 em GPU real (incluindo cadeia autônoma sem novos edits, corte/remap, split/rejoin, escoamento plano/queda/UNKNOWN), R6 capturas inspecionadas/F9/latência, R7 benchmark completo, relatório/contrato e launcher. Evitar novas campanhas Core redundantes quando árvore relevante inalterada. Não iniciar DFL5 ou alterar main; nenhum bloqueio humano para trabalho automatizável. Avaliador verificou logs e metadados de artefatos, não bytes DLL nem PNGs nesta interação; não alterou runtime/disparou Actions.

## Parecer e decisão de continuação DFL4-R — 2026-12-01

Checkpoint funcional observado cc6e41df9d42b8fd7891ace815ebb1cff26e6d63; runtime c6246a5b. Core 46551043952 GCC/MSVC: UNKNOWN retomada sem edit, escassez sem spill, wet-add conservativo e A→B→C PASS parciais; split FAIL, somente dois brushes aceitos, restantes bloqueados por corte FIFO/refúgio, auditoria SDF ainda um componente. GPU 46550888721: identidade PASS, anexo e B independente PASS (1360L/52209L), regressão histórica INITIAL_RECEIVER_NOT_CERTIFIED FAIL. Native 46550386959 headless PASS, GPU regressão FAIL. Visual refinado e quedas volumétricas implementados, PNGs não inspecionados independentemente. R1/R3 parciais comprovados, R2/R4 Core parcial, R5 bloqueado, R6/R7 pendentes. Prompt emitido: priorizar transação de corte integral/remap com refúgio certificado em vez de ajustar posição de muro; split/rejoin, regressão GPU física, restantes R1–R7, F9, latência, benchmark, launcher. Não redesenhar componentes adequados, não flexibilizar gates, não iniciar DFL5/main. Loop até conclusão automatizada ou bloqueio real. Avaliador sem alterações funcionais. Recuperação do registro cuja publicação anterior falhou por desconexão GitHub.

## Parecer independente — DFL4-R após primeira execução (2026-11-30)

### Decisão de orquestração — continuação DFL4-R emitida

Prompt emitido para retomar em b86e42e4, confirmar HEAD vivo e corrigir primeiro a certificação de receptores (Core 46536967949, GPU 46537184649), separar falha física de fixture, corrigir pin do GPU isolado 46537184678, preservar anexação/reach longo/spill autônomo/A→B→C e completar R1–R7 normativos, incluindo GPU, edição conservativa, visual, diagnóstico, latência, benchmark e launcher. Loop autônomo até encerramento automatizado ou bloqueio real; sem DFL5, sem main, sem retorno à busca por waypoint ou flexibilização de gates. Nenhuma nova evidência funcional nesta interação.

HEAD observado 97ee8866d3ac095f3395f0023bb09d754c878375; 42 commits desde planejamento 8156f557; implementação parcial, contrato IN_PROGRESS, launcher BLOCKED, DFL5 proibida. Ler também novo [DFL4R_PROGRESS](V3_4_DFL_DFL4R_PROGRESS.md), que antecede últimos resultados.

Evidências efetivas: GCC/MSVC 46536967949 em 1a3b9381 executou e aprovou subtestes G1 annex, recorte SDF, soleira física, spill autônomo sem segunda edição, A→B→C com 1014L em C (4265 ticks), reach longo 56.25m com 15965L e um relé, ledger exato; suíte global FAIL ambos compiladores em test_dfl4_wet_add.cpp:57 (receiver não certificado). Native/headless PASS e GPU R1 PASS em 46537184649/97ee8866, artefato R1 15434452733, owner 26383346L, Cmax 26429384L, head 4.9924m, 17 amostras e 2 capturas. Mesmo job FAIL na suíte histórica GPU INITIAL_RECEIVER_NOT_CERTIFIED. GPU isolado 46537184678 FAIL antes de gameplay por pin de código antigo. Nenhum run pendente observado.

Causa imediata de regressão é ausência de certificação do receptor, causa estrutural específica ainda não determinada. Fixture wet_add modela interior procedural cilíndrico sem fundo (ver código); não presumir que isso explica também falha em Voxel Tools real. Inspecionar estado/timestamps/probes/footprint/soleira e evolução do reach no GPU antes de corrigir. Não flexibilizar gate de edição molhada ou simplesmente ampliar timeout/cap. Novos mecanismos usam apoio/queda/head real e relés; G3 survey ainda tem horizontes 11→17→24 e 8192 células, levantamento segmentado necessário para caso maior; G5 ainda não unifica integralmente lago/reach. Teste B→C levou 4265 ticks, não prova latência de resposta ao input. R1 automatizado parcial comprovado (PNG não inspecionado independentemente); R2/R3/R4 Core parcial, GPU necessário; R5 regressão; R6/R7 incompletos. R4 precisa caso água insuficiente, R2 plano/UNKNOWN, R5 corte total válido, R6 auditoria de reaches/quedas e F9 completo; benchmark e latências finais e launcher não aprovados.

Próxima ação: executor diagnosticar falha comum de certificação no wet_add e GPU real, preservar testes novos aprovados, migrar fixtures apenas quando incompatibilidade física demonstrada, concluir R1–R7 conforme revisão normativa, sem retornar a busca por waypoint. Nenhuma intervenção humana necessária para continuar. Avaliador não alterou runtime nem disparou Actions; não inspecionou PNGs nesta interação.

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

## Avaliação humana DFL4 — REPROVADA funcionalmente (2026-11-30)

Runtime d1403e73, HEAD observado acacb7134978c08a7df5050434d7b881e61174ae. Proprietário relatou três escavações: anexo que vira link de cor distinta; abertura ampla gera linha azul longa e para; descida com desnível não continua escoando. Duas imagens e ZIP dfl4-human-20261130-214203-956.zip inspecionados pelo avaliador (F9 revisão 32, metadata confirma DLL pinada). Ledger exato: 84686L admitidos, 33848L entregues, 50838L em trânsito; três saídas. Route0: 33014L inteiramente retidos, 0 entregues, 61 segmentos horizontais em y=4.5, bounded_path_limit, vazão zero; route6: 11684/11684L receptor, head4.75, spill4.92, 10485L trânsito; route34: 22164/22164L receptor, head4.25, spill4.92, 7339L trânsito. Lago head4.986m. spill_last_state=no_local_geometric_pair, probes=0. F9 edits_last_128 vazio e hashes internos vazios, metadata externo confirma identidade; não mapear com certeza ordem manual a IDs. Shutdown volátil esperado, não causa da falha.

Causa estrutural confirmada por leitura d1403e73: dfl3_flow.hpp discover_one busca ar 3D em grade 0.75m abaixo head procedural, pontua deslocamento/radial/edição e queda, não exige apoio de fundo para avanço horizontal, pode subir, apende segmentos 0.70m² e para em 62 pontos; placeholder recebe head da ponta, FIFO admite antes de destino. certify_local_receiver exige fora raio procedural+0.8m e ponta abaixo head procedural-0.8m; survey limitado a 11 células de raio, espaçamento 0.5/0.75m e upper=recipe.head-0.08; capacidade e spill_head podem divergir (observado). discover_local_spills somente pares de receptores existentes, distância 1.5–16m, midpoint até 8m da última edição, delta head >=0.18, disparo por edição; não cria receptor novo autonomamente ao encher. dfl_dynamic_layer.gd material azul unshaded distinto; ribbon sobre visual_points, largura/volume aproximados. Core transport conserva e calcula vazão por head/soleira/destino, não é causa exclusiva.

Direção proposta para decisão do proprietário: reabrir DFL4, não DFL5; manter Core/ledger, Voxel Tools autoridade, ED-DFL local; substituir descoberta de rota por frente gravitacional apoiada no terreno, classificar anexo submerso vs queda/soleira, explorar múltiplas frentes com volume e conectividade, calcular depressão e menor soleira real, criar receptor e spill autonomamente por eventos de nível, não por edição futura ou par preexistente; limites de trabalho devem suspender/reagendar ou reclassificar sem congelar água em fita fictícia; mesma superfície/material no anexo. Teste regressivo reproduz três escavações manuais, incluir terreno aberto natural, poço sem saída e cascata espontânea. Não apenas ampliar caps/tunar pesos. PASS automatizado anterior histórico, aceite humano FAIL, contrato executor ainda PASS/AUTOMATED_ONLY até revisão autorizada. Avaliador não alterou runtime nem contrato; nenhuma execução corretiva autorizada ainda.

## Parecer independente do avaliador — DFL4, 2026-11-30

HEAD inspecionado 9ca71e739cd2efa9acdfd58a7dd588328c520d11; contrato DFL4 PASS / AUTOMATED_ONLY, next_stage DFL5 sem autorização, V3.4 IN_PROGRESS. Confirmados jobs e logs: Core GCC/MSVC 46514197199 PASS; GPU 46513359543 PASS (88 aceitas +4 no_effect, 6 saídas, 2 spills 1638L+16L, ledger exato, 91 amostras SDF conhecidas; interrupção total de link com 1313L foi DEFERRED sem mutação, não remapeamento integral aceito); benchmark normal 1,5m 46514869191 PASS (59,93852 FPS ambos modos, delta p95 -0,053ms, p99 +0,165ms, publicação ON p95 0,218ms); regressão Native/GPU 46514873438 PASS; launcher 46514604092 PASS com runtime d1403e73 e hashes pinados. Nenhuma run final pendente observada.

Parecer: aprovação dos testes automatizados publicados, apto para avaliação humana, não aprovação irrestrita. Ressalva adicional do avaliador: log do benchmark registra first_transfer_ms=3654,992 OFF e 3654,302 ON; não confundir tempo agregado de edição/abertura com latência após abertura disponível (gate <=250ms); este último não foi comprovado isoladamente por esse benchmark. Se atraso perceptível após abertura real, coletar F9 e verificar timestamps antes de avançar. A rejeição total do link prova segurança fail-closed, não edição integral com remap. Bordas angulares e ausência de inspeção independente dos PNGs nesta interação permanecem explícitas. Próxima ação: proprietário testar launcher scripts/launch-dfl4-visual.ps1 em checkout limpo da branch, reproduzir sintomas DFL3.2, avaliar fluidez e reportar F9/screenshots; DFL5 somente após decisão explícita. Avaliador não alterou runtime nem disparou Actions.

## Estado vivo do avaliador — DFL4 AUTOMATED PASS FINAL (2026-11-30)

**Decisão definitiva do escopo solicitado:** gates DFL4-A–D automatizáveis e comparador normal de 1,5 m **PASS**; aprovação visual do proprietário **PENDING**. Runtime imutável `d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3`, DLL pinada `6CD48BC959DC65BD090A62FBDEC2C50AFC384529C0EED9D78F5276D699802759`, engine `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`.

Evidências: Core GCC/MSVC `46498531916` e `46514197199` PASS; Native/GPU `46498744199` PASS; cadeia GPU `46513359543` PASS (88 aceitas, 4 no_effect, 4 receptores, 6 saídas, dois spills, ledger exato); preflight de barreira sobre link ocupado com 1313L e 91 amostras SDF de malha PASS; benchmark 1,5 m pareado `46514869191` PASS (12 aceitas +1 no_effect legítimo em cada modo, perda FPS −0,000009%, Δp95 −0,053ms, Δp99 +0,165ms). Benchmark 6m `46512686917` arquivado. Regressão Native/headless + GPU original após driver benchmark opcional `46514873438` PASS (37 edições aceitas, 2 no_effect), sem alteração do runtime. Launcher preflight pinado `46514604092` PASS. Relatório [DFL4_RESULTS](V3_4_DFL_DFL4_RESULTS.md), contrato JSON e PROGRESS atualizados.

Próxima ação: proprietário executa `powershell -NoProfile -ExecutionPolicy Bypass -File ".\\scripts\\launch-dfl4-visual.ps1"` em checkout limpo `v3/fluid-layer`, avalia borda/volume/margem/duas saídas/split e fluidez; F9 diagnóstico. Não declarar aprovação humana; reportar possíveis defeitos com logs e screenshots e reabrir DFL4 somente se fundamentado. DFL5 não implementada; main não alterada; fins de sessão não salvam fluido. Nenhuma execução automática pendente neste escopo.

## Estado vivo do avaliador — DFL4 após segunda execução (2026-11-30)

### Decisão de orquestração — prompt de continuação emitido

Novo executor deve retomar DFL4 no HEAD documental `adb2af77`, confirmar HEAD vivo, corrigir primeiro o parser do driver (run `46499661148`), reutilizar artefato `15415651598` se identidade preservada, revalidar cadeia GPU e continuidade wet-wet/wet-dry, inspecionar screenshots, completar interceptação de links ocupados e gates A–D restantes, benchmark final, documentação e launcher pinado/preflight. Loop autônomo até encerramento automatizado ou bloqueio real; sem DFL5, sem main, sem repetição de provas válidas. Nenhuma nova evidência funcional nesta interação de formulação do prompt.

DFL4 IN_PROGRESS; executor encerrou interação, não etapa. HEAD observado 9c1cf6675781d6d3143eb7b46578214a6496cb47; runtime mais recente d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3. Core 46498531916 PASS em 675a25cc; Native e GPU original 37 accepted +2 no_effect PASS 46498744199 em d1403e73, artefato nativo 15415651598, DLL SHA256 6CD48BC959DC65BD090A62FBDEC2C50AFC384529C0EED9D78F5276D699802759. Cadeia GPU 46497459047 PASS em runtime 69def1d5: 88 accepted +4 no_effect, seis saídas, quatro receptores finitos, dois spills SDF, 1810L+16L no gate, ledger exato; preservar evidência histórica. Correções posteriores suavizam caminho SDF e unem spans FIFO molhados adjacentes; não comprovadas na cadeia final.

Último Action 46499661148 FAIL (job 142133879988): identidade do runtime/DLL/engine PASS; Godot iniciou em GTX1050Ti, mas harness não compilou: Parse Error: Could not preload/resolve res://tests/dfl4_gameplay_driver.gd, Cannot infer type of DRIVER constant. Falha anterior 46498787600 era identidade de artefato antigo e foi superada. A última falha ocorre antes de qualquer edição/fluxo; não atribuir regressão hidráulica. Suspeita focal: novo teste de continuidade 12fead34; obter erro primário do parser diretamente no driver e corrigir sem afrouxar gate. Reusar artefato 15415651598 se identidade preservada.

Próxima ação: corrigir parser do driver, validar cadeia e gate wet-wet/wet-dry no GPU com runtime final; inspecionar PNGs efetivamente, resolver apenas defeitos concretos, completar interceptação conservativa de link ocupado e demais gates não provados do plano, benchmark final pareado, pins/preflight launcher, relatório/contrato/CONTINUATION/PROGRESS/handoff. Contrato ainda DFL4 PENDING, V3.4 IN_PROGRESS; nenhuma run final aprovada da cadeia após ajustes visuais. Não iniciar DFL5. Nenhuma dependência humana para encerramento automatizado identificada. Avaliador verificou logs, não baixou PNGs nesta interação. Sem alterações funcionais ou disparo de Actions pelo avaliador.

## Estado vivo do avaliador — DFL4 retomada após interrupção (2026-11-30)

Proprietário autorizou finalizar DFL4 A–D por executor e determinou atualização durável do handoff após cada interação relevante do avaliador, inclusive avaliações, decisões, prompts e limites. Avaliador permanece read-only quanto ao runtime; atualizações administrativas isoladas autorizadas. Não iniciar DFL5. O registro abaixo substitui a fotografia DFL4 PENDING anterior, preservada como história.

```yaml
objective: finalizar DFL4 A-D, sem DFL5
branch: v3/fluid-layer
candidate_runtime: 0d5ddc43c59394505051f6d6db55396beaf1422d
head_before_evaluator_docs: ed756c2644af63b65571ef6cc59601ab9ef0c610
status: IN_PROGRESS
verified: Core GCC/MSVC 46466887717 PASS; MSVC log confirms successive physical SDF spills owners=3 links=2 delivered=16569L third_capacity=55946L ledger=1; Native/headless + integrated real GPU 46466887866 PASS, 37 accepted + 2 no_effect, two outlets, capacity 33133->40554L, wet add and exact ledger; native artifact 15400753290, GPU artifact 15401497109
last_failure: isolated GPU 46466887691 failed BEFORE gameplay at source identity guard (old native artifact); no hydraulic failure inferred; integrated GPU of same candidate passed
historical_benchmark: 46462368070 PASS with runtime c35efb45, 6m matched brushes, FPS loss 0.0009283%, delta p95 0.003999ms, p99 0.031ms; not final candidate or complete 1.5m workload
pending_runs: NONE observed in latest runs
next_action: inspect existing GPU artifact and actual driver coverage first; close only missing A-D gates using latest approved native artifact, including GPU successive spill/new cavity if absent, full link interception/remap, continuous visual proof, final relevant paired benchmark and launcher preflight
remaining_gates: reconcile plan/contract against actual evidence; inspect PNGs directly; verify same-world chained spill/new receiver and physical classification, visual continuity and solid exclusion, relevant remap edge cases; final performance and pinned launcher; consolidate report/contract/CONTINUATION/handoff
human_dependency: NONE for automated closure; human gameplay acceptance remains distinct
launcher: script added at ed756c26; fail-closed until final approved immutable pins and preflight
```

Do not rerun full Native merely because isolated GPU was red: latest Native already built and passed integrated GPU at 0d5ddc43. Reuse exact artifact only after verifying identity. Existing GPU PASS summary does not independently prove chained spill in GPU or every visual criterion. Evaluator has read job logs, not latest PNGs. Preserve all earlier evidence; do not loosen gates. New executor must recheck live HEAD/Actions, continue loop until DFL4 automated closure or genuine blocker, prepare pinned launcher for owner review, and stop before DFL5.

## Avaliação humana DFL3.2 — 2026-11-30: correção estrutural prevista na DFL4

O proprietário confirmou escoamento na primeira abertura, mas a escavação não se incorporou/preencheu integralmente; edições seguintes junto ao receptor foram deferidas com `DFL4_REQUIRED: receiving basin capacity would change`; outra abertura no mesmo lago não escoou. As imagens apresentam segmentos azuis angulosos e cavidade parcialmente seca. O código confirma uma única rota por lago, receptor com curva fixa após certificação e máscara estática pristine; a causa específica da parada do enchimento manual não foi confirmada por telemetria. O PASS automatizado DFL3.2 (runtime `e93ef667`) permanece histórico, não aprovação irrestrita de gameplay. **DFL4 PENDING, planejada para resolver esses sintomas, sem execução autorizada neste checkpoint.** Leia [plano detalhado e critérios DFL4](V3_4_DFL_DFL4_PLAN.md) antes de implementar; A→B→C→D na mesma etapa. Não iniciar DFL5. Não liberar edição removendo preflight sem remap conservativo. 

## Protocolo de orquestração e retomada — obrigatório

Leia primeiro [SANDBOX_PROJECT_ORCHESTRATOR.md](SANDBOX_PROJECT_ORCHESTRATOR.md). Define o comportamento permanente de novos avaliadores/orquestradores e executores, inclusive recuperação sem aviso de limite de contexto, verificação de HEAD/Actions, papéis, critérios de parada, prompts e checkpoints incrementais. Não dependa do histórico do chat.

## DFL3.2 — automated geometric discovery PASS (2026-11-30)

After the user's visual report of stationary shore water, DFL3.2 replaced rigid radial discovery with bounded, revisioned, trilinearly sampled Voxel Tools SDF connectivity and 3D adaptive pathways. Functional runtime e93ef6676888047e3f335bff204c455add2bf54a is confirmed by [Native + GPU 46408654644](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46408654644), all ten normal 1.5m brush scenarios PASS, all exact-mass ledgers; core GCC/MSVC [46340543437](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46340543437) PASS. See [DFL3.2 report](V3_4_DFL_DFL32_RESULTS.md) for scenario-level litres, 34s paired FPS, latency, artifact hashes, and truthful remaining limitations.

The vertical-game GPU failure was a real Voxel Tools no_effect for already-carved rock, mislabelled by the old harness as rejected; corrected controller instrumentation recorded 13 accepted + 1 idempotent of 14 attempts without inventing a revision. Screenshot readback caused previous 600–730ms spikes; timed survey excludes synchronous capture; one separate ON frame 159.105ms remains unexplained. Curved path 4.584m lateral /7966L receiver, vertical fall -0.75m /7072L receiver, short and north/south PASS, widening 4.5→8.25m², barrier 0L and drain PASS.

Windows pinned launcher scripts/launch-dfl32-visual.ps1 uses runtime e93ef667, native artifact run 46408654644, DLL 004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52 and engine 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3; launcher preflight [46413095923](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46413095923) pending at this checkpoint. Further camera photos [46412777379](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46412777379) likewise require inspection. DFL3.1 PASS is historical and preserved; DFL4/DFL5/DFL6 PENDING, V3.4 IN_PROGRESS; human visual review remains distinct from automated PASS.

## DFL3.2 encerramento automatizado — 2026-11-30

**Status automatizado PASS; revisão humana visual pendente.** Runtime e93ef6676888047e3f335bff204c455add2bf54a. Core [46340543437](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46340543437) GCC/MSVC PASS. Native + 10 cenários GPU, ledger exato e pareado ON/OFF [46408654644](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46408654644) PASS. [Evidência visual suplementar 46412777379](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46412777379) PASS sem rebuild do runtime, fotos do corredor hídrico e da piscina receptora; artefato #15375292626. As imagens de superfície exibem algumas faixas/trechos visuais angulosos e o enquadramento interno é próximo; não substituir inspeção humana da qualidade visual por esses screenshots.

**Launcher Windows PASS:** [preflight 46413095923](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46413095923), script scripts/launch-dfl32-visual.ps1, artefato native #15373908654, DLL SHA-256 004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52; Godot SHA-256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. Exemplo: powershell -NoProfile -ExecutionPolicy Bypass -File ".\scripts\launch-dfl32-visual.ps1". 12s warmup +34s ON/OFF: perda FPS 0,340%, delta p95 +0,348ms e p99 +0,751ms, solver p95 0,0084ms; 1 spike ON isolado 159,105ms permanece sem causa comprovada. No cenário vertical, 13 accepted + 1 no_effect legítimo dentre 14 tentativas; não é rejeição. Detalhes em [DFL32_RESULTS.md](V3_4_DFL_DFL32_RESULTS.md).

**DFL0–DFL3 PASS, DFL4/DFL5/DFL6 PENDING; V3.4 geral IN_PROGRESS.** Não iniciar DFL4 antes de autorização do proprietário. Reservatórios hidráulicos dinâmicos não persistem até DFL5; a aprovação não significa ausência de raros stutters ou aprovação estética humana.


## DFL3.1 — status atual PASS (29-11-2026)

**Escavações normais e hidráulica integrada aprovadas no cenário controlado.** Runtime `a0448fd9b07958f894bf31796b367506a11185e2`, Core GCC/MSVC [46332520041](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332520041), Native/GPU [46333339518](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46333339518), evidências GPU `15338882361` e DLL `15338898190`. 34 cortes de raio1,5m pelo controlador real sem bloqueio, abertura após SDF 8×6 conectado, transferência 34,205ms, publicação 83,321ms, área portal 0,70→0,84m², soleira 2,9→2,5m. Fechamento e drenagem: 19.582L debitados = 7.121L receptor +12.461L no link, ledger exato. FPS ON perda0,49%, deltas p95 +0,252ms e p99 +0,374ms; solver p95 0,0172ms, publicação 0,167ms. Três frames ON >20ms concentrados em 1,4s (pico 194,561ms; causa desconhecida) e visibilidade incompleta da fita nas fotos permanecem ressalvas. Sem DFL4/DFL5 e sem merge em main. Launcher pinado via contrato à DLL SHA `F036C350444F7997AAD92A4A490B42B20C909C17EC99C1EA40A01A6265B65334` da run `46333339518`; launcher preflight PASS `46334263275`, GCC/MSVC consolidação PASS `46334263232`; avaliação manual pendente. Veja `docs/V3_4_DFL_DFL3_RESULTS.md` e `docs/V3_4_DFL_CONTINUATION.md`.

## Fotografia histórica de coordenação — DFL3.1 ainda IN_PROGRESS naquele momento

**DFL3.1 IN_PROGRESS, DFL4 NÃO AUTORIZADA.** A DFL3 original permanece aprovada somente no cenário controlado do runtime `d21be9aa`. Após teste humano, escavações normais próximas à margem ficaram bloqueadas. Correção autorizada: permitir escavações sucessivas e ativar o fluxo só após abertura SDF certificada; validar ampliação/aprofundamento durante fluxo, enchimento, drenagem, conservação e gates DFL3. Não avançar para topologia DFL4.

- Base documental aprovada `285fc7ad4f362764bd1754920e9a5fc4aa6888c4`. HEAD observado ao preparar este registro: `a0448fd9b07958f894bf31796b367506a11185e2`. **Outro executor pode ter publicado novos commits; confirmar HEAD e Actions na retomada.**
- Core [46332520041](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332520041) PASS no candidato `d6e5c37f`. Native PASS, GPU FAIL [46332520095](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332520095): 33 brushes reais 1,5 m aceitos, zero deferimentos, abertura na revisão 28, transferência 50,893 ms, publicação 83,093 ms, receptor 58.000 L e ledger exato. Falha restante: gate de ampliação de portal e drenagem não concluído.
- [46332972408](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46332972408) no candidato `90fe091`: native PASS/GPU FAIL; novamente 33 aceitos, zero deferimentos, receptor 58.000 L, transferência 35,074 ms, publicação 83,328 ms, ledger exato, gate_closed=false. O timeout ocorreu sem comprovação da mudança de portal exigida para fechar a alimentação; não atribuir falha de drenagem física sem verificar o gatilho. O candidato `a0448fd9` modifica a fixture para aprofundar duas células adjacentes da garganta; [46333339518](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46333339518) estava em execução na inspeção inicial.
- Próxima ação: consultar runs mais recentes, analisar valores antes/depois de área e soleira e a certificação local; corrigir runtime ou metodologia conforme evidência, validar escoamento real e benchmark pareado. Evitar repetir provas já aprovadas. Consolidar documentação/contrato e atualizar launcher somente após aprovação integral da correção.
- O JSON e o documento de continuidade ainda registram o checkpoint DFL3 anterior. Não interpretar `next_stage=DFL4` como autorização. O launcher antigo está pinado ao runtime DFL3; não o usar como prova do candidato DFL3.1. A atualização desses arquivos fica a cargo do executor no encerramento para evitar concorrência.

As seções seguintes registram checkpoints históricos, não o estado vivo da correção. Consultar o protocolo acima e o Git remoto antes de agir.

## Estado canônico atual — DFL3 aprovada (2026-11-29)

**DFL0, DFL1, DFL2/DFL2.1 e DFL3 PASS; DFL4–DFL6 PENDING, V3.4 global IN_PROGRESS.** Branch exclusiva `v3/fluid-layer`. Runtime validado `d21be9aaedae5d50ac11601c731358851c8278f9`, Core GCC/MSVC [46318099092](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46318099092), Native/A5/V3.1–V3.3/GPU GL 1080p [46319033942](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46319033942), artefato GPU `15332744738`, nativo `15332774300`. Testes quatro escavações reais, primeira admissão 129,189ms, primeira malha 25,358ms, receptor 3.296→27.010L e drenagem ascendente→descendente conservativa; benchmark 2.039 frames ON com +24.025L na janela, FPS -0,00123%, deltas p95 +0,279ms e p99 +0,448ms. Solver p95 0,0239ms, publicação p95 0,184ms. Ledger exato, FIFO segura, SDF autoritativo Voxel Tools, sem segundo streamer. **A piscina não está visível nas fotos focadas (oclusão por relevo); confirmação humana pendente.** Sem topologia ampla até DFL4, sem salvamento hidráulico até DFL5; launcher `scripts/launch-dfl3-visual.ps1` pinado ao hash da DLL e ao commit. Launcher preflight físico PASS Actions `46324442931`; Core de consolidação GCC/MSVC PASS `46324363058`. Nenhum teste novo de hidráulica ou ajuste de runtime após o commit `d21be9aa`. Veja `docs/V3_4_DFL_DFL3_RESULTS.md` e `docs/V3_4_DFL_CONTINUATION.md`. **Não iniciar DFL4 sem avaliação do usuário.**

*As seções abaixo são snapshots históricos e suas frases antigas de “DFL3 PENDING” não representam o status atual.*

Base canônica: V3.3 commit `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`, branch exclusiva `v3/fluid-layer`. O handoff histórico completo está em `5d2990e20c5247b2c296354b91d4105dc67a75cf:docs/SANDBOX_PROJECT_EVALUATOR_HANDOFF.md`. Não importar implementações celulares, H14 ou híbridas.

## Estado verificado da DFL0

**DFL0 PASS, não pendente.** Checkpoint documental `bb35f9cdbf7a3a2de537cb787dd49dabbc17ed01`; implementação funcional `9798eb5efda2331163441bef2ed967bea72eecf8`. Core Linux/Windows PASS Actions `46281418618`; Native/A5/V3.1–V3.3 PASS `46281151045`; GPU interativa GTX 1050 Ti GL 1080p PASS `46281151075`, artefato `15318391199`. Referência V3.3 sem água: 2036 frames após warmup 12s, FPS por intervalos ~59.878, frame p95 17.568 ms, p99 18.203 ms; não é baseline DFL ON/OFF. Consultar `docs/V3_4_DFL_DFL0_RESULTS.md`.

## V3.4 ED-DFL — checkpoint DFL1

**DFL0 PASS, DFL1 PASS, DFL2–DFL6 PENDING.** Linha canônica `v3/fluid-layer`, base `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. DFL0 documentado em `bb35f9c`; DFL1 runtime validado em `5c52b951e767013975a839cbf51ae68721e59aea`, Core GCC/MSVC `46300683683`, Native + GPU real GL Compatibility `46303182407`, artefato `15326781917`.

DFL1: registro de mod e receita compartilhada do VoxelGeneratorGraph, lago selado com anel contínuo e ilha seca, oceano com head fixo e representação esparsa. C++20 core para IDs determinísticos e C(h) em litros; A5 water/natação desligados somente no opt-in DFL. 6 cold startups: 5,438–11,895ms entre terreno e superfície; publicação p95 0,174ms; 5/5 amostras oceânicas cobertas em 130m fora de LOD0; zero ticks. Benchmark estático pareado 59,96618 FPS OFF vs 59,96712 FPS ON, deltas p95 +0,050ms, p99 +0,185ms. Capturas visuais incluem lago com ilha seca e oceano; não alegar primeiro pixel apresentado nem aprovação estrita PERF-60/VIEW-130. Faixa escura estreita de contato em encosta íngreme e preparação por tile ~6ms p95 ficam como limites documentados.

Leitura obrigatória: `docs/V3_4_DFL_BLUEPRINT.md`, `docs/V3_4_DFL_STAGES.md`, `docs/V3_4_DFL_CONTRACT.json`, `docs/V3_4_DFL_CONTINUATION.md`, `docs/V3_4_DFL_DFL0_RESULTS.md`, `docs/V3_4_DFL_DFL1_RESULTS.md`, `docs/V3_4_DFL_ADAPTERS.md`, `docs/V3_PROJETO.md`. Launcher Windows pinado: `scripts/dfl1-visual-windows.ps1`. Main e histórico não foram modificados.

DFL2 é a próxima etapa de uma nova interação: reservatórios, portais, links conservativos e ledger, com dinâmica C++20 independente. Não existe implementação de DFL2 neste checkpoint. Até DFL6, não marcar a V3.4 global concluída; V3.5–V3.9 permanecem planejadas.

## DFL2 — core hidráulico puro, checkpoint 6c0b1c29

**DFL2 PASS após GCC/MSVC e regressão Native/GPU**, não implica DFL3. Runtime puro C++20 `6021506a5bf1ac87c549e9d01890c483de69f24c`; HEAD com suíte e auditoria `6c0b1c29a8cd3c056828781a6d2ec22cc7b3aae3`; Core [`46306746195`](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306746195) PASS, Native/DFL1 GPU [`46306231386`](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46306231386) PASS, artefato `15328710200`. 8 links ativos, 6000 reservatórios estáticos, 4096 ticks medidos, solver p95 GCC 0,008465 ms e MSVC 0,0102 ms, meta 2 ms. Ledger exato por material, múltiplos portais, contrapressão e dormência, água/lava mod-first sem mistura, FIFO com máximo 4096 parcelas por segmento, 20 Hz e dívida explícita. DFL1 unchanged e revalidada: GPU 1080p PASS, primeiro patch após terreno ≤10,513 ms, publicação p95 0,225 ms, aumento frame p95 +0,073ms e p99 +0,811ms, cobertura molhada 5/5 a 130m fora de LOD0.

**Distinção de escopo:** no runtime Godot o líquido permanece estático. A dinâmica DFL2 só existe como módulo C++20 validado em testes determinísticos, sem portal/canal 3D conectado às escavações. DFL3 precisa adaptar o SDF revisionado do Voxel Tools e publicar visualização dinâmica; DFL4 topologia split/merge/overflow; DFL5 persistência/journal. Expor dívida e limite FIFO, nunca descartar massa. Ver `docs/V3_4_DFL_DFL2_RESULTS.md`, `docs/V3_4_DFL_CONTINUATION.md` e o contrato JSON. DFL3–DFL6 PENDING; sem alterações em main ou ramas históricas.

## DFL2.1 — descarga conservativa por soleira, duas fases e validação Windows

**PASS.** Implementação de core C++20 `214efdbf05c5b19ff351c4106af43720681787b4`; checkpoint de CI validado `5ac383b6c8f4ab4e975accbadf9d21782133461e`; [Core GCC/MSVC run 46309850835](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46309850835) PASS. Defeito reproduzido no [run 46309396280](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46309396280): fonte 501 L, 500 L abaixo da soleira, antigo débito excessivo. Agora somente 1 L admite-se e drena causalmente em trânsito após fechar a porta. Demandas de saídas por fotografia única, bandas de C(h), cotas inteiras proporcionais e desempate rotativo por tick; teste de saídas iguais distribuiu 120 L em 60/60 L independentemente de ID e ordem de inserção. Água/lava, pressão de retorno, resíduos sublitro e ledger exato mantidos.

Benchmark oito links ativos com 6000 estáticos: GCC p95 0,005451 ms, MSVC p95 0,0127 ms, limite 2ms; 4096 amostras. O gate MSVC agora identifica erros com `%ERRORLEVEL%` negativo, após caso anterior em que `Assertion failed` foi impresso porém o workflow ficou verde. **Nenhum runtime Godot/DFL1 ou GPU foi alterado**, sem nova campanha gráfica requerida.

Fontes: `docs/V3_4_DFL_DFL2_RESULTS.md`, `docs/V3_4_DFL_CONTRACT.json`, `docs/V3_4_DFL_CONTINUATION.md`. DFL0/DFL1/DFL2 PASS, **DFL3 PENDING e não iniciada**, sem merge em main.
