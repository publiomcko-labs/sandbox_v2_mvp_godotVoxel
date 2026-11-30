# DFL3.2 — histórico e checkpoint final automatizado

## DFL3.2 encerramento automatizado — 2026-11-30

**Status automatizado PASS; revisão humana visual pendente.** Runtime e93ef6676888047e3f335bff204c455add2bf54a. Core [46340543437](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46340543437) GCC/MSVC PASS. Native + 10 cenários GPU, ledger exato e pareado ON/OFF [46408654644](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46408654644) PASS. [Evidência visual suplementar 46412777379](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46412777379) PASS sem rebuild do runtime, fotos do corredor hídrico e da piscina receptora; artefato #15375292626. As imagens de superfície exibem algumas faixas/trechos visuais angulosos e o enquadramento interno é próximo; não substituir inspeção humana da qualidade visual por esses screenshots.

**Launcher Windows PASS:** [preflight 46413095923](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46413095923), script scripts/launch-dfl32-visual.ps1, artefato native #15373908654, DLL SHA-256 004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52; Godot SHA-256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. Exemplo: powershell -NoProfile -ExecutionPolicy Bypass -File ".\scripts\launch-dfl32-visual.ps1". 12s warmup +34s ON/OFF: perda FPS 0,340%, delta p95 +0,348ms e p99 +0,751ms, solver p95 0,0084ms; 1 spike ON isolado 159,105ms permanece sem causa comprovada. No cenário vertical, 13 accepted + 1 no_effect legítimo dentre 14 tentativas; não é rejeição. Detalhes em [DFL32_RESULTS.md](V3_4_DFL_DFL32_RESULTS.md).

**DFL0–DFL3 PASS, DFL4/DFL5/DFL6 PENDING; V3.4 geral IN_PROGRESS.** Não iniciar DFL4 antes de autorização do proprietário. Reservatórios hidráulicos dinâmicos não persistem até DFL5; a aprovação não significa ausência de raros stutters ou aprovação estética humana.


## Final automated GPU checkpoint — 2026-11-30

**Automated DFL3.2 core + native + 10-case GPU + 34s paired ON/OFF: PASS.** Source e93ef6676888047e3f335bff204c455add2bf54a; see [results](V3_4_DFL_DFL32_RESULTS.md) for all ten scenarios and hashes. Build/action [46408654644](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46408654644) GPU+native PASS; core [46340543437](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46340543437) PASS. 13 accepted +1 proven idempotent no_effect out of 14 vertical strokes, no synthetic revision, drop receptor 7072L at y=-0.75m. A single isolated ON interval 159.105ms remains unexplained; do not conflate synchronous screenshot 540–748ms readback with solver cost.

The source-pinned human launcher scripts/launch-dfl32-visual.ps1 was created; Windows GPU smoke run [46413095923](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46413095923) and elevated camera-only proof [46412777379](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46412777379) were pending. Verify those runs/artifacts and then update the validated launcher/gates without altering the e93ef667 physics runtime; owner still evaluates free camera/mouse visual quality. DFL4/5/6 are excluded and remain PENDING. This latest section supersedes IN_PROGRESS diagnostics below only for **automated hydraulic validation**, not visual-human signoff.

## Recuperação de execução — 30-11-2026 08h20 BRT

```yaml
objective: finalizar DFL3.2 — queda vertical, demais geometrias e benchmark
branch: v3/fluid-layer
baseline_approved: fb2432bdef10bcafa9f9477c864a288ad87514ad
head_initial: ab3c81d6135f92d404e6f83ac09072284bbf6501
candidate: e93ef6676888047e3f335bff204c455add2bf54a
status: IN_PROGRESS
core: PASS run 46340543437 (runtime 32fbca7)
native: PASS before GPU run 46340543434 (runtime 32fbca7)
gpu: PARTIAL — short PASS, curve PASS, drop FAIL, no subsequent cases
last_failure: drop 12/14 actual accepted, next V3 edit no_effect; 8911L exactly in transit and route receiver_stabilizing, not preflight rejection
new_fixes: read exact last_edit_result from real V3EditController; distinguish accepted/no_effect/deferred/rejected, record attempted/accepted/no_effect without fabricating revision; benchmark ON/OFF uses attempted+no_effect; synchronous screenshots moved after 12-46s measured window
pending_runs: native/GPU 46408654644 for e93ef667 (old 46408609335 cancelled by concurrency)
next_action: wait for 46408654644; analyze drop and then remaining unchanged geometry scenarios, fix confirmed algorithmic faults only
remaining_gates: drop, north/south, barrier, widen, roof-open visual, drain, 12s+34s paired FPS, evidence, launcher pin/preflight, contract and reports
human_dependency: NONE
launcher: DFL3.1 pin remains, DFL3.2 NOT APPROVED
```

**Pico de frame — evidência causal:** o artefato GPU `15342422410` do run `46340543434` contém spikes maiores que 600ms exatamente em 16,6s/25,6s/26,6s no short e 16,7s/25,7s/26,8s no curve, correspondentes às três capturas PNG sincronizadas. Não alterar solver nem renderer sem provar spike fora da captura; novos casos `open_sky` e `open_sky_off` capturam somente após 46s e registram `capture_ms` isoladamente. Todas as geometrias/brushes mantidas no cenário, com raio 1,5m.

**Diagnóstico vertical:** após o stroke 12 em (93.8,-0.5,26), o stroke seguinte em (93.8,-0.5,27) tentou escavar espaço já removido; o adaptador material devolveu `no_effect`, sem novo evento/revisão. O harness antigo confundia isto com `rejected` e abortava 14 strokes prematuramente. A correção mantém a operação honesta como idempotente, e exige mesmo assim fim do cenário, geométrica do poço, volume no receptor, malha e conservação.

## Retomada prioritária — busca SDF até edições reais (2026-11-29 UTC−3)

```yaml
objective: DFL3.2 adaptive 3D shoreline flow including curved and vertical channels
branch: v3/fluid-layer
baseline_approved: fb2432bdef10bcafa9f9477c864a288ad87514ad
candidate: 32fbca728ecef94c6713c95d7dfac67547076806
status: IN_PROGRESS
implemented: bounded 3D A-star to actual accepted brush site, no direction-specific target, historical wet-link self-overlap protection, revision-pinned trilinear SDF; source-to-inlet litres conserved while awaiting disconnected air
verified: GCC/MSVC historical core PASS 46339964215; DLL/native PASS and short canal GPU PASS but curve GPU FAIL on 46339964255 (prior candidate 372551c)
pending_runs: core 46340543437, native/GPU 46340543434 for 32fbca7
last_failure: GPU curve 46339964255 admitted 12054 L but only 0.967m lateral turn, receiver 0, route terminal solid after reversing among mouth voxels; previous heuristic fixes did not solve
next_action: inspect A-star reachable-edit search core/native GPU (unchanged independent curved fixture), if still fails check voxel evidence, do not tune brush positions to solver
remaining_gates: geometry GPU all independent cases, physical pit localization, roof-open unobstructed screenshot, drain and inlet widening, 12s+34s matched ON/OFF, pinned launcher preflight
human_dependency: NONE
launcher: old DFL3.1 pin preserved; NOT DFL3.2 validated
```

A prova de `short` anterior possui observação adicional: receiver foi certificado perto da entrada da margem (x≈93m) enquanto o poço escavado fica mais abaixo (r+3m). O teste DFL3.2 agora exige que o receptor seja localizado na depressão *fisicamente escavada*, com tolerância equivalente ao raio de 1,5m do controlador +0,25m SDF, além da conservação e publicação gráfica. Isso evita falso PASS por uma pequena bacia incidental. O teste independente de canal com teto sólido é mantido; foram adicionados cenário `open_sky` com escavação da cobertura e benchmark idêntico OFF/ON, `drain` com gate real. **Não indicar aprovação por resultados parciais.**

## Recuperação atual — DFL3.2 (2026-11-29 UTC−3)

```yaml
objective: DFL3.2 adaptive geometric discovery / representative GPU gameplay
branch: v3/fluid-layer
baseline_approved: fb2432bdef10bcafa9f9477c864a288ad87514ad
candidate: e9c02ae854c4913e695cbf098d77f9447ae8b8a2
status: IN_PROGRESS
implemented: revisioned trilinear VoxelTool SDF, local 3D inlet connectivity, bounded downstream BFS lookahead, geometry-derived receiver and portal, local visual cross-sections; independent test scenes including roof-open, drain, paired OFF/ON
verified: GCC/MSVC core PASS 46338691340; native build PASS 46338908935; GPU short PASS on 46338908935, 12 normal 1.5m strokes, admitted 14622L and receiver publication
pending_runs: GCC/MSVC 46339510483 and Native/GPU 46339510450, candidate e9c02ae
last_failure: GPU 46338908935 curve scenario: 15 edits accepted, 6814L admitted, route reached an adaptive_terminal_solid dead end after backtracking; 0 receiver, lateral turn 0.967m (<1.5m gate), roof hides river in overhead screenshot
next_action: validate edit-event-guided SDF lookahead in the unchanged curved fixture, then short/drop/angles/barrier/widen/roof-open/drain/paired GPU
remaining_gates: seven diverse GPU scenarios, unobstructed visible river/pool, source closure/drain, same-edit 12+34s paired performance, launcher hash and artifacts
human_dependency: NONE
launcher: DFL3.1 approved pin unchanged; DFL3.2 NOT APPROVED
```

**Não marcar PASS:** o cenário curto GPU foi aprovado mas a curva GPU falhou. A correção de `e9c02ae` utiliza a posição real da edição local (não o caminho da fixture) na busca SDF e elimina veto radial de retrocesso, preservando a proteção contra reutilização de segmentos. `godot/tests/dfl32_geometry_driver.gd` adicionou casos `open_sky`, `open_sky_off`, `drain`; o comparador `scripts/dfl32_reduce.py` exige FPS, p95/p99, latência e 34 s ativos. Prints das versões anteriores mostram cobertura sólida do canal subterrâneo; captura sem oclusão ainda PENDENTE. Nenhum runtime DFL4 ou persistência DFL5 foi introduzido.

Estado: **IN_PROGRESS / NÃO VALIDADO**. Objetivo autorizado: corrigir descoberta geométrica e visibilidade de líquidos no ramo exclusivo `v3/fluid-layer`. Base aprovada DFL3.1 `fb2432bdef10bcafa9f9477c864a288ad87514ad`; não iniciar DFL4/DFL5; V3.4 geral continua IN_PROGRESS. Este documento é ponto de retomada durável para interrupções.

## Checkpoint de core GCC/MSVC — 2026-11-29 (UTC−3)

**PASS** [Actions 46337179285](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46337179285), SHA funcional `33ea002ff62ad4129adcf9d8b88f78186e42c505`, jobs Linux GCC e Windows MSVC concluídos. Testes independentes: quatro ângulos de margem, barreira impermeável, curva lateral 4,75 m, queda 5,75 m; regressões DFL3 original, DFL3.1, DFL2 e ledger exato. Corrigido falso receptor de entalhe transitório e introduzida estabilização de ownership de 16 ticks (0,8 s) apenas para certificação finita; link causal começa imediatamente. A execução DFL3.2 nativa/GPU **não está qualificada** por esses testes core. [Actions 46337179303](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46337179303) de native/GPU pendente de resultado.

```yaml
objective: DFL3.2 adaptive geometric discovery
branch: v3/fluid-layer
baseline_approved: fb2432bdef10bcafa9f9477c864a288ad87514ad
candidate: 33ea002ff62ad4129adcf9d8b88f78186e42c505
status: IN_PROGRESS
verified: GCC/MSVC core PASS run 46337179285
pending_runs: native-headless/GPU 46337179303
last_failure: Earlier GPU 46336725338 blocked fifth brush after premature 4022L receiver; fixed by measured inlet expansion and delayed finite ownership
next_action: analyze native/GPU 46337179303 and correct only failing real scenarios
remaining_gates: native DLL, GPU 7 independent geometries, visual unoccluded, paired FPS/latency, launcher artifact/hash
human_dependency: NONE
launcher: OLD DFL3.1 pin, not approved DFL3.2
```

## Diagnóstico reproduzível por leitura do código

- A certificação DFL3.1 usava stencil radial 8x6 rígido; a extensão usava deslocamento radial fixo de 1,5m/-0,45m e distância arbitrária 24m; piscina usava 58.000L e fita de largura derivada exclusivamente da garganta, sem SDF lateral. Por isso escavação válida podia não ativar ou não publicar geometrias coerentes. Resultado manual do proprietário é autoridade superior à aprovação da fixture anterior.
- `RevisionedVoxelProbe` fazia `floor()` de coordenadas sem interpolação; foram substituídas por amostragem trilinear de 8 cantos com cache local limitado (24 tiles 10^3 por chamada/frame), fallback 2x2x2 e UNKNOWN em regiões indisponíveis. Nenhum segundo streamer.

## Alterações ainda em validação

- `native/src/fluids/dfl3_flow.hpp`: abertura por busca A* 3D em vizinhança local com SDF autoritativo no nó e na aresta, seis vizinhos conexos, limite explícito de trabalho; extensão vertical/lateral/tridimensional, seções e soleira do portal por componente conectado e raio/capacidade de receptor por cortes SDF amostrados (não 58k fixos). Parcelas/livro contábil continuam no `transport_core.hpp` original.
- `native/src/v3_world_session.cpp`: publica vértices de visualização certificados, larguras locais e raio físico do receptor.
- `godot/scripts/dfl_dynamic_layer.gd`: malha por larguras locais e tangentes compartilhadas, raio de receptor derivado da geometria. Visual ainda exige prova por screenshot sem oclusão e medição real.

## Riscos conhecidos e próximos passos obrigatórios

1. Rodar GCC/MSVC e corrigir erros de compilação; não interpretar a passagem de testes históricos presos a geometria fixa como prova de generalidade.
2. Adicionar testes geométricos independentes (curto, curva, queda, ângulos, ampliação, barreira parcialmente aberta), confirmar zero fluxo antes de SDF conectado, conservação e receptor real. Ajustar o algoritmo se falharem — **não** adaptar fixtures às expectativas do solver.
3. GPU 1080p GL Compatibility com controlador normal 1,5m; capturas desobstruídas da fita/queda/piscina, telemetria por fase, benchmark ON/OFF, investigar stutter se recorrente. Repetir somente gate afetado.
4. Se passar tudo, atualizar contrato, relatório, continuidade, handoff e launcher com SHA/DLL/Godot/artefatos aprovados e preflight Windows; submeter à revisão humana. Se não, registrar HOLD factual, jamais PASS antecipado.

```yaml
objective: DFL3.2 adaptive geometric discovery
branch: v3/fluid-layer
baseline_approved: fb2432bdef10bcafa9f9477c864a288ad87514ad
status: IN_PROGRESS
verified: DFL3.1 historical run 46333339518 only; DFL3.2 NONE
pending_runs: NONE at time of this record
last_failure: Human reported visually static water after arbitrary shoreline digging
next_action: Compile new adaptive implementation and run independent 3D geometry tests
remaining_gates: GCC/MSVC, diverse GPU gameplay, mass, latency, FPS, unobstructed images, launcher
human_dependency: NONE
launcher: existing DFL3.1 pin; NOT approved for DFL3.2
```
