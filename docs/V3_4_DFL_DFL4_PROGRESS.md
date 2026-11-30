# DFL4 — checkpoint de execução (2026-11-30)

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

## Fechamento final de todos os gates automatizáveis — 2026-11-30

```yaml
stage: DFL4
automated_status: PASS
human_visual_status: PENDING_OWNER
runtime_immutable: d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3
native_artifact: 15415651598
native_run: 46498744199 PASS
core_run: 46498531916 PASS GCC/MSVC
core_repeat_after_contract: 46514197199 PASS GCC/MSVC
native_optional_benchmark_driver_regression: 46514873438 PASS native-headless + original DFL4 37-edit GPU
gpu_chain_final: 46513359543 PASS
gpu_artifact: 15423873206
benchmark_normal_1_5m: 46514869191 PASS
benchmark_artifact: 15425585465
benchmark_off_on_edits: 13 per mode; 12 accepted + 1 legitimate no_effect each
benchmark_fps_loss_pct: -0.000008876
benchmark_p95_delta_ms: -0.052999
benchmark_p99_delta_ms: +0.165001
benchmark_publication_on_p95_ms: 0.218
benchmark_historical_6m: 46512686917 PASS retained separately
launcher_final_preflight: 46514604092 PASS
launcher_runtime: scripts/launch-dfl4-visual.ps1
remaining_automated_gates: NONE
remaining_external: owner human visual/free-gameplay approval, nonpersisted fluids until DFL5
next_action: STOP; provide launcher command for owner review; await explicit authorization for future stage
```


## Complemento de aceite — comparador 1,5 m (2026-11-30)

```yaml
stage: DFL4
status: AUTOMATED_A_D_PASS_WITH_NORMAL_BRUSH_PERFORMANCE_RECHECK
runtime: d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3 (unchanged)
launcher_preflight: 46514604092 PASS updated controlled-volatile-shutdown launcher
core_readback: 46514197199 PASS GCC/MSVC after contract consolidation
paired_historical: 46512686917 PASS 4x6m
normal_paired_commit: 65a6172965046fc95d16a084a9486e5729196a64
normal_paired_run: 46514869191 IN_PROGRESS
normal_paired_inputs: both DFL4_DOMAIN_MODE 0/1 use identical recipe-authored 13 normal 1.5m edit-controller brushes; 7 shore +3 depth +3 flank; no solver-dependent target position; 12s warmup and 34s 1080p measured
invariants: unchanged DLL, engine, terrain authority, exact ledger and threshold 10pct FPS/4ms p95/8ms p99/2ms publication
next_action: inspect 46514869191; if PASS update DFL4 result methodology and launcher checkpoint; if fail diagnose real cause without relaxing criteria or fixtures
DFL5: PENDING; no implementation
human_visual: PENDING
```


## Fechamento automatizado — A–D PASS, launcher CI pendente (2026-11-30)

```yaml
status: AUTOMATED_A_D_PASS_HUMAN_PENDING
runtime_pin: d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3
core_run: 46498531916 PASS
native_run: 46498744199 PASS
native_artifact: 15415651598
gpu_final_run: 46513359543 PASS
gpu_final_artifact: 15423873206
gpu_final_source: 8743ce06a573eae29e148000660d0dda481c1f31
gpu_A: six exits, four finite owners
gpu_B: wet carve + build and split/merge 3014L, 1.5m full-sever 1313L FIFO deferred before mutation
gpu_C: two SDF certified spills 1638+16L delivered at gate; ledger exact
gpu_D: sampled basin SDF 91 known/0 unknown, no deeply-solid samples; FIFO dry-gap contract and five screenshots, publication p95 0.199ms
benchmark_run: 46512686917 PASS
benchmark_fps_loss_pct: 0.001305
benchmark_p95_delta_ms: 0.183
benchmark_p99_delta_ms: 1.180001
benchmark_limitation: old 6m ON/OFF fixture; GPU feature uses 1.5m
launcher: pinned preflight workflow pending
human_review: PENDING, close-up angular bank surfaces; no claim of human PASS
next_action: verify DFL4 launcher positive preflight and record run_id; provide manual command; STOP before DFL5
```


## Checkpoint final candidato — parser, cadeia GPU e benchmark (2026-11-30 18h BRT)

```yaml
objective: fechar DFL4 A-D automatizável, não iniciar DFL5
branch: v3/fluid-layer
status: IN_PROGRESS
baseline_runtime: d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3
latest_code: 8743ce06a573eae29e148000660d0dda481c1f31
godot_parser_fix: e7978dba568eb4cdf928af297705d0ab1adb8055, multiline if grouped in parentheses without weakening six wet-wet/dry assertions
core: 46498531916 PASS GCC/MSVC
native_original_gpu: 46498744199 PASS
native_artifact: 15415651598
native_sha256: 6CD48BC959DC65BD090A62FBDEC2C50AFC384529C0EED9D78F5276D699802759
godot_sha256: 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3
chain_gpu_after_sdf_smoothing_and_visual_join: 46512174077 PASS; 88 accepted, 4 legitimate no_effect; 6 links, 4 finite receivers, successive spill 1638L +16L at decision; split detached 3014L and rejoin; 4 SDF-certified camera views, exact ledger; capture artifact 15423832240
chain_gpu_runtime: e7978dba568eb4cdf928af297705d0ab1adb8055 (diff from d140 runtime restricted to test scripts/workflows)
benchmark_gpu: 46512686917 PASS on pinned d140 runtime
benchmark_artifact: 15423613051
benchmark_metric_fps_loss_pct: 0.0013049533902855413
benchmark_metric_delta_p95_ms: 0.18299999999999983
benchmark_metric_delta_p99_ms: 1.1800009999999972
benchmark_metric_active_publication_p95_ms: 0.209
benchmark_limit: 12s warmup, 34s paired GL1080p with historical four 6m brush inputs; 1.5m gameplay independently proven, not performance-paired
visual_inspection: five PNGs from 15423832240 actually opened; successive spill ribbon now connected, prior per-segment hole removed; severe low-angle near-water perspective and stepped SDF triangulated basin edges remain, no unqualified human visual PASS
additional_gpu_gate: 46513359543 IN_PROGRESS at 8743ce06; tests 1.5m real solid brush on occupied FIFO spill route fail-closed without mutating revision/litres, plus bounded SDF samples of rendered basin triangle centroids
remaining_gates: verify 46513359543, investigate any actual geometry/occupied-link failure, inspect final artifacts, launcher pinned preflight, stage contract/report/continuation/handoff; no DFL5
human_dependency: owner visual acceptance remains pending after automated gates
```


## DFL4-C/D — checkpoint de cadeia e continuidade (2026-11-30)

```yaml
stage: DFL4
branch: v3/fluid-layer
status: IN_PROGRESS
approved_runtime_after_open_floor_fix: 69def1d5654f09a754b32d85626f758c72d4516c
core: 46496723313 PASS GCC/MSVC
native_gpu: 46496723271 PASS Native+37-edit original-world GPU
native_artifact: 15413323849
native_sha256: 5D8E7C5A1A1909EECDA443989D38EBB24F5E892CB2B8CD7AECC83E431A7C73FE
gpu_chain: 46497459047 PASS, 88 accepted + 4 true no_effect, four finite receiving basin owners, two SDF-certified links, 1810L+16L positive delivered at gate, integer ledger exact
gpu_chain_artifact: 15413669342
gpu_chain_final_snapshot: first link 2603L, second 1605L cumulative delivered, zero invented sink, domain_unbounded_at_floor retains old certified finite C(h) for carve only
visual_repair_1: 675a25cc59bd96a91e400c67277114730d7b43d4, SDF-proved diagonal link path smoothing (C++20, ~0.125m samples, segment <=2.25m), core/native pending
visual_repair_2: d1403e73d1b60ff362ab5aed4f3327f8bf6be0c3, GDScript contiguous filled FIFO spans without joining a dry segment
visual_test: 12fead34866a27351a52a00c7451884afabcdb3a inline synthetic wet-wet vs wet-dry GPU gate
root_evidence: chain artifact SDF proof showed 24/28 Manhattan nodes, all near-horizontal, and each occupied link visual_span=(0,0.83) even for consecutive nonempty segments; two independent stair/gap defects, not a mass problem
next_gates: verify 46498531916 core, 46498744199 native latest, pin and run chain GPU after visual changes, inspect all PNGs, occupied-link partial obstruction gameplay, benchmark paired ON/OFF using same final native hash, final contract/results/launcher positive preflight
limits: visual inspection still NOT APPROVED; do not claim DFL4 PASS or start DFL5; preserve old C(h) without overlapping owners
```


## DFL4-C GPU — primeira triagem de receptores sucessivos (2026-11-30)

```yaml
status: IN_PROGRESS
baseline_runtime: 0d5ddc43c59394505051f6d6db55396beaf1422d
native_dll_sha256: E618303870AC42CE58BCA46CDBD0FCE00ACC2A5D01B57DB793255CE21DC5CB7C
gpu_attempt_1: 46494537712 FAIL in third basin physical certification, NOT ledger; first 49 revisions accepted, route14 awaiting_edited_air_connection; distal cave separated from SDF-certified approach
gpu_attempt_2: 46495224571 FAIL after third and fourth reservoirs became certified; four finite owners in same world, 76 terrain revisions, no spill link; previous 8-brush arc ended short of target owner centre
gpu_attempt_3: 46495926124 IN_PROGRESS at 023c3b4887f4d656ea1fad0b2ac6cf51964deab3
delta: bridge carved by normal 1.5m VoxelTool strokes between independently certified receiver centres; NOT solver waypoints
safety: all failed attempts kept exact integer material ledger and prevented claiming an unproved finite spill; no architectural constants adjusted
conditional_risk: a real receiver may report domain_unbounded_at_floor and remain dirty, which can suppress event-only spill discovery; inspect actual post-CSG SDF and dirty flags before changing algorithm
next: inspect third GPU attempt, then repair causal discovery versus genuinely blocked/unbounded corridor and validate current benchmark
```


## Retomada executora — validação da cadeia GPU em mundo único (2026-11-30)

```yaml
branch: v3/fluid-layer
status: IN_PROGRESS
head_at_resumption: 71f74a2b326d96abae64617417c2f9fc398dae6a
validated_runtime: 0d5ddc43c59394505051f6d6db55396beaf1422d
core: 46466887717 PASS GCC/MSVC, 3 owners, 2 physical spill links, 16569L transferred, exact ledger
native_gpu: 46466887866 PASS native and integrated original-world GPU 37 accepted + 2 legitimate no_effect, split/merge 3014L, exact ledger
native_artifact: 15400753290
native_sha256: E618303870AC42CE58BCA46CDBD0FCE00ACC2A5D01B57DB793255CE21DC5CB7C
gpu_artifact: 15401497109
godot_engine_sha256: 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3
latest_test_commit: 12fb9f90bd48523cb079b3db8ec638f257c1a697
gpu_chain: 46494537712 IN_PROGRESS, isolated GPU using pinned native run 46466887866
new_test: existing one-world 1.5m wet build/resize/split/merge/multioutlet PLUS fixed-position third and fourth outlets, two physically dug receptor corridors and positive delivered integer litres on each link
visual_evidence: downloaded and inspected 15401497109 PNGs; cave camera sees blue stepped/overlarge polygon and obscured far region, overview shows only source lake shore; DFL4-D visual continuity NOT certified
benchmark: 46462368070 PASS only on historical 5d8fa1ce native source, must re-pin/revalidate runtime 0d5ddc43
launcher: scripts/launch-dfl4-visual.ps1 exists, correctly fail-closed until contract DFL4 PASS; final pins and positive preflight pending
next_action: await 46494537712; if actual core/Godot failure correct without relaxing normal brush or ledger, then final relevant paired benchmark and targeted visual/remap gate; finalize only if A-D proven
remaining: GPU successive spill, independent cavity recognition and occupied-link interception proof, visual surface and shore continuity, current-runtime benchmark, launcher preflight, contract/results/handoff/continuation
DFL5: NOT STARTED
```


## DFL4 — checkpoint executável: split/merge e ligação finito→finito (2026-11-30)

```yaml
branch: v3/fluid-layer
status: IN_PROGRESS
approved_physical_baseline: 2889e34d7fe2483625bed6306a5fa5076b29d976
integrated_sdf_spill: c35efb4544c9a39b24171eb0608296a3fea68ad7
integrated_spill_test: 3210376deba2234b08cf11fd516a23ea31fa0458
benchmark_candidate: 5d8fa1ce033470a9440d1401fc51e5357aba2a9d
core_full: 46461566580 (GCC PASS, MSVC PASS; physical 1.5m carve basin-to-basin: one automatically discovered spill route, 909L delivered, exact ledger)
native_gpu: 46461311955 (Native PASS, one-world GPU PASS, source c35efb45)
gpu_split_merge: 46459364389 (one-world PASS, 37 accepted + 2 no_effect, detached owner 3014L and reunion, exact ledger, 2 independent lake outlets)
gpu_high_camera: 46460375587 (PASS; overhead/receiver/split photos, visible blue seams; NOT yet DFL4-D visual acceptance)
native_dll_sha256: E0F3FA604A7B8D89B61A8BB0C337B40FB7B1173CD1130ED92ACE3B3F8C763317
godot_engine_sha256: 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3
benchmark_pair: 46462368070 (pending; 1080p 12s warmup +34s; DFL4_DOMAIN_MODE OFF/ON with same active flow and four 6m historical benchmark edits)
```

**Alterações efetivas:** `dfl3_flow.hpp` invalida o raio do levantamento inteiro quando edições expandem bacias e preserva o piso profundo revalidado após somente remoção CSG. `dfl4_spill.hpp` certifica conexões seis-adjacentes finitas em SDF de Voxel Tools, fail-closed, sem um segundo campo/simulador. `FlowRuntime::discover_local_spills` ativa um link Core conservativo somente após edição/carve, quiescência do certificado e corredor hidráulico, entre **dois receptores que já existem**. `v3_world_session.cpp` separa `is_spill` para não sobrescrever a superfície do dono com malha vazia. Novo `test_dfl4_runtime_spill.cpp` e `test_dfl4_domain_runtime.cpp` verificam caminho real, pressão e ledger. `dfl4_gameplay_driver.gd` testa split/merge, múltiplas margens, edição molhada no mesmo mundo.

**Não confundir gates:** teste de conexão finito→finito do Core não equivale a spill sucessivo no GPU nem à **criação** automática de um reservatório a partir de cavidade totalmente nova. Ainda faltam descoberta de segundo receptor com soleira física, integridade/merge de domínios sobrepostos, remapeamento de link totalmente interceptado, screenshots que provem a cavidade/molhamento sem oclusão e benchmark pareado aprovado. Não liberar DFL4, launcher final, contrato aprovado nem DFL5 antes dessas provas.

**Próximos passos:** concluir/verificar Action 46462368070, testar cadeia receptor→novo receptor por escavações normais GPU, corrigir propriedade conectada/soleira e malha contínua; capturar fotos desobstruídas, benchmark e liberar somente após gates A-D. Artefatos aprovados podem ser reutilizados se dependências imutáveis.


## Retomada executora — split físico Core aprovado, GPU expandido (2026-11-30)

```yaml
objective: DFL4 A-D, branch-exclusive, no DFL5
branch: v3/fluid-layer
baseline_approved: 2889e34d7fe2483625bed6306a5fa5076b29d976
candidate: 2213750136ca493458355f261aa94c9c2d74f31c
status: IN_PROGRESS
implemented: receiver survey horizon invalidates distant accepted wet edits and preserves reverified monotone old floor after removal CSG; physical split/rejoin pass on normal 1.5m solid/carve brushes; new exact pinned real-GPU split/rejoin scenario on same world
verified: Core GCC+MSVC PASS 46457783514 at 2889e34d, owner Cmax 18972->26059 L, topology split detached_count=1 and rejoin=0, exact ledger=26383346; Native+one-world GPU PASS 46457783539 at 2889e34d, 30 accepted+2 no_effect, 2 source outlets, exact ledger; this GPU workload does NOT yet prove split/merge
pending_runs: 46458911277 fast-GPU at 2213750, reuses approved native 46457783539 DLL sha256 0B6F64E3DBB54CC535EC479E0A0558D26DDCC3A63A000D86029D2D1FD50E734E, Godot sha256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3
last_failure: resolved prior GCC/MSVC physical assertion by invariant-correct wet floor and full event horizon; new GPU split/merge gate pending
visual: manually inspected 3 PNGs from 46457783539, visible disconnected/angular blue ribbons, water/rock clipping and obstructed in-pocket camera, so DFL4-D NOT PASS
next_action: inspect 46458911277 real-GPU physical split/merge, repair actual failure; then implement spill to multiple arms/receivers and remaining continuity, paired ON/OFF, pin final launcher
remaining_gates: independent split/merge GPU, spill/chain, remap edges, visual shore continuity and unobstructed proof, paired 12s+34s 1080p ON/OFF, final pinned launcher/report/contract/continuation/handoff
human_dependency: NONE
launcher: DFL4 BLOCKED, DFL3.2 historical only
```


## Retomada executora — recertificação geométrica do split (2026-11-30, 13:00 BRT)

```yaml
objective: DFL4-C physical split without artificial fixture changes; DFL4 A-D remain authorized
branch: v3/fluid-layer
baseline_approved: 2043a7dd6a5b01aad5004563c86e1d19fe1921ef (Native/GPU 46434279699 PASS, Core 46434279768 FAIL)
candidate: ab04ed24681cd64ff02e301473f19f25c798ff28 (diagnostic-only; core pending)
status: IN_PROGRESS
implemented: reproducible diagnostics only, tests/v3/test_dfl4_runtime_split.cpp; no production code altered yet
verified: GCC/MSVC diagnostic run 46455900266 confirms certified receiver x=91.5,z=20.25, old wet footprint z in [18.75,21], 38 samples; newly dug side pocket extends z=26.5 but is NOT included in owner footprint; post-build partition of current owned footprint is one component. Additional run 46456363714 confirms domain revisions advance on first three side edits, but owner Cmax stays 18972L and two slices; later edits do not trigger resurvey.
pending_runs: fresh direct physical SDF recertification diagnostics on candidate ab04ed2
last_failure: physical split assertion after two accepted builds; old owner footprint never includes lateral excavations, not a safe basis for creating detached owner
next_action: inspect fresh survey status, post-SDF side probes and source-cut; repair structural bounded wet-domain growth/inlet ownership, then prove physical split/merge through GCC/MSVC and GPU
remaining_gates: runtime split/merge, spill arms and sequential receivers, exact link remap, SDF visual continuity, paired ON/OFF, pinned launcher and full A-D acceptance
human_dependency: NONE
launcher: DFL4 BLOCKED; historical DFL3.2 remains available
```

Do not replace the split assertion with a fabricated owner or move the barrier simply to satisfy a fixture. Preserve the accepted native/GPU baseline and exact integer ledgers.


## Checkpoint — subgate C runtime e renderização por owner (2026-11-30)
```yaml
runtime_checkpoint: d8a05643903d7a40b59a5f5ddb378e0dc0500683
core_stage_c_run: 46428921082
core_stage_c: PASS GCC/MSVC
native_stage_c_run: 46428921198
native_stage_c: PASS
gpu_stage_c: PASS historical one-world 32 edits, 2 outlets and wet solid, NOT split/merge
native_snapshot_renderer_run: 46429624880
native_snapshot_renderer: PASS native+Windows GPU; exposes per-owner basin geometry including detached tombstones and F9 diagnostic export
native_dll_sha256: 96D1016A31F0F09CE948F9FFC8A2C812500A06E72751BE9940D865B8175036EB
godot_sha256: 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3
next: run independent physical 1.5m neck split/rejoin GCC/MSVC; compare with real GPU split, repair causal failures; review frame-synchronized eye-level screenshots; spill still missing; benchmark and launcher still BLOCKED.
approval: DFL4 IN_PROGRESS
```
DFL4-C code physically prepares a local SDF partition, redistributes integer-owned litres and eventually reunites fragments on local edit events. The previous GPU scenario did not force that partition, so do not claim runtime split/merge proof yet. DFL4-D per-owner mesh is published but its unobstructed visibility remains unproven.

## Continuação executora — correlação de falhas 2026-11-30 10:24 BRT

```yaml
objective: DFL4 A-D, without DFL5
branch: v3/fluid-layer
baseline_approved: 43a542621c736fdd52c1ba323e4a260d3a8656be (native built; DFL3 GPU regression)
head_at_diagnosis: ca10d0c8065a8ae116b3dcf2eec794b8ca13f1a2
status: IN_PROGRESS
verified: Core GCC+MSVC PASS 46424799391 (43a5426); native+DFL1 GPU PASS 46424799940 (43a5426); historical DFL4 GPU wet carving/two outlets PASS 46421476999/46422617303
failure_dfl4: run 46425381879 (97648d0); phase build, point=(94,2.2,29.3), revision=17, can_edit_sphere=true, 15/15 link FIFO segments filled; DFL4_B: internal link needs midpoint split ownership; old test falsely emitted LOD0_BRUSH_NOT_EDITABLE
failure_dfl3: run 46424799940 (43a5426) first transfer 135.899ms, first ribbon 34.58ms, receiver 19915L, link drained, 2 full wet route segments; historical test expected >=4 arbitrarily and rejected despite proven transit, ledger/exact surface timing
instrumentation_fix: ca10d0c8 true defer classification and physically causal DFL3 gate independent of arbitrary path segment count; Actions 46427364092 and 46427364270 run on that SHA
pending_functional_patch: prepared but unpublished blob 108bca1fb08c7e3ca5624e41f3987d156b2c85a6 for native/src/fluids/dfl3_flow.hpp plus blob 479d1c0b1cca689fe4959d557a4b6b95e2189710 for tests/v3/test_dfl4_topology.cpp; intended precise interior segment partial CSG shrink with 5-point SDF upstream connection, return youngest FIFO to finite source, avoid shortcut on fully severed path
next_action: wait for 46427364092 GPU to finish; publish prepared 2-file native patch atomically on latest HEAD, verify GCC/MSVC and full native + GPU including no LOD0 confusion
remaining_gates: DFL4-B accepted midlink solid and true split; DFL4-C runtime split/merge/spill, second receiver, persistent in-memory topology; DFL4-D clipped lake edits and screenshot verification; paired 12s+34s 1080p ON/OFF, final launcher pinned/artifacts/hashes, diagnostics and handoff
human_dependency: NONE
launcher: historical only, DFL4 BLOCKED
```

Do not mark DFL4 PASS based on the core partition fixture alone: `dfl4_partition.hpp` is not yet wired to runtime, and the geometric full-severance/FIFO remap requires its own physical proof. A partial obstruction with a verified open upstream path is not equivalent to a complete disconnection. Do not rerun the old DFL3 segmentation count requirement; retain conservation, causal destination and visible flow invariants.

## Checkpoint transacional pós-evidência GPU — 2026-11-30

```yaml
branch: v3/fluid-layer
latest_candidate: 2368bc626df04676d3cc1cbfa7c68f210dfc9380
status: IN_PROGRESS
A_core: PASS 46421997962 GCC/MSVC, atomic owner/empty-link transaction and equilibrated finite basin merge with fault-injection; busy FIFO cannot retire
A_gpu: PASS 46421997940 after A Core change, existing one-world first/second outlet, grouped gate and exact ledger; does not cover automated merge
B_carve_gpu: PASS 46421476999 and 46421997940; wet receptor Cmax 33133->56234L, 5 consecutive normal brushes, all exact volume
B_add_candidate: 2368bc626 implements pre-CSG SDF preview, attached finite C(h) + integer displacement transfer through real connected inlet only when no orphan wet cells, live-link occupied add remains blocked; new GCC/MSVC tests; NOT APPROVED
C_domain_gpu: PASS 46421476999 and 46421997940 for initial basin survey and 2 outlets, not spill/split/merge complete
D_domain_renderer: mesh publication PASS, two visible owner pools after gate/dry, but roof-obstructed photographs do NOT demonstrate visible shore continuity; D NOT APPROVED
current_core_run: 46422617263 queued (new B additive test)
current_native_gpu_run: 46422617303 in_progress (new B additive preview source)
last_outcome: PASS one-world GPU 46421997940, independent fixed 1.5m sculpture; water transfer + local basin resize and two source portals
next_action: inspect new B preflight Core failure/success and then validate actual normal solid brushes in wet basin on GPU; implement physical split/spill/merge and owner-keyed boundary meshes before visual acceptance
launcher: BLOCKED until DFL4 A-D integrated gates PASS
human_dependency: NONE
```

Previous DFL4 gameplay snapshots/screenshots: [GPU run 46421476999](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46421476999), artifact 15379876121, 31 normal brush attempts, 29 accepted and 2 verified no_effect, first receiver capacity 33133→56234 L, two simultaneous source outlets, full drain and exact mass. Automated screenshots were largely obstructed by solid terrain despite published water meshes; do not count them as D PASS. [GCC/MSVC 46421997962](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46421997962) and [Native+GPU 46421997940](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46421997940) PASS after empty-link retirement and sum-capacity additions. No persistent hydraulic save/reopen.

## Retomada após primeira integração Godot — 2026-11-30

```yaml
branch: v3/fluid-layer
head_at_checkpoint: 835e9a0ffd7b8a8e1fe6040a5a4f3e1e4ff6a36e
status: IN_PROGRESS
A_core: PASS GCC/MSVC 46417406456, double independent source outlet and atomic split/merge transfer fixture
B_core: PASS GCC/MSVC 46418087245, monotone wet carve, no added mass; construction in occupied water still intentionally blocked
C_core: PASS GCC/MSVC 46418864420 including independently carved real 1.5m SDF 3D receiver, enlargement and exact ledger
D_implemented: SDF-clipped basin surface triangles by certified owner; render without arbitrary circular disk in DFL4 mode; GPU visual NOT certified
native: PASS build + A5, V3.1-3.3, DFL1 on run 46419575891, source d5ffd2b45ee209b45f79e8a94da421721f2c8587
native_artifact_id: 15379065585
native_sha256: 6E64A1F0B6484775F0FCE7773385914EA4D27CA5CE938BBCBF05B60B354AB0AA
gpu_first_run: 46419575891 FAILED only because GDScript driver line 124 had ambiguous inferred native snapshot and harness did not fail fast; process timed out after 200s
gpu_second_run: 46421247670 FAILED because invalid static call DRIVER.can_instantiate(); runtime source validated correctly against approved DLL
gpu_next_run: 46421476999 (queued on 835e9a after typed Script.can_instantiate repair)
next_action: inspect next GPU case stdout/stderr and latest hydraulic snapshot, correct only actual causal failure, then implement DFL4-B safe wet add and DFL4-C full spill/split/merge; core retirement/merge patch prepared but not published
runner_policy: dedicated fast GPU job reuses 46419575891 DLL/engine with strict source diff; test-only changes no longer trigger full native rebuild
launcher: DFL4 BLOCKED, historical DFL3.2 only
human_dependency: NONE
```

Do NOT report integrated gameplay PASS from these first two attempts: both failed instrumentation, without reaching physical assertions. DFL4-A native/GPU and B/C/D integrated gates still require validation; no DFL5. The history below remains a checkpoint of earlier source states.

## Incremental checkpoint — topology transactions and wet carve (2026-11-30)

```yaml
objective: DFL4-A/B/C/D entire implementation; authorized by owner
branch: v3/fluid-layer
base: 05fac39b6d476d66f2b07f4b37e83fce96ec400d
baseline_validated_runtime: e93ef6676888047e3f335bff204c455add2bf54a
last_functional_change: 0df03f184428faa5c9e7f47303332077b4ec7127
status: IN_PROGRESS
A_implemented: bounded local atomic owner/portal patch (capacity, mass transfer, create/retire, redirect, fault injection), two independent source exits with angular coalescing and gate-selective/source-wide controls; true source IDs in snapshots
A_verified: GCC/MSVC PASS 46417406456 for multioutlet and atomic patch, DFL2–DFL3.2 regressions preserved
B_implemented: allow remove-only strokes near previously wet receiver, mark dirty, local C(h) re-survey after accepted voxel event, conservative max(old,new) capacity curve and unchanged owned litres via staged patch; add in occupied water still deliberately blocked, so B NOT PASS
C_implemented: provisional outlet head now equals certified endpoint elevation (no -100m fake sink); C(h) remains legacy bounded eight-sector approximation; spill/split/merge not integrated, so C NOT PASS
D_implemented: renderer no longer skips a certified receiver whenever its link ribbon is dry; mesh still an approximate circular pool, so D NOT PASS
pending_runs: Core GCC/MSVC 46418087245 for 177a9ab; Native/GPU 46418275422 for 0df03f (queued at checkpoint)
last_failure: older test_dfl3_flow assertion expected wet removal to be blocked, fixed by checking safe removal allowed and occupied add still denied
next_action: inspect new CI, then implement SDF-linked basin domains and displacement-safe construction; integrate causal spill/merge/split and owner-based mesh before combined GPU
remaining_gates: A native/GPU multioutlet, B true per-voxel wet edit incl add, C multi-basin fill/spill/merge/split integrated, D SDF-clipped continuous surface, original paired performance, launcher/diagnostics/handoff
human_dependency: NONE
launcher: DFL3.2 historical, DFL4 NOT APPROVED
```

**Safety boundary:** no false PASS: source and receiver mass are unchanged on safe carving; occupied-solid edits still protected because conservative displacement/split cannot yet be committed. A, B, C and D require further integration. The DFL3.2 runtime remains historically approved; its tests must be rerun if affected.

```yaml
objective: DFL4-A/B/C/D implementation as explicitly authorized
branch: v3/fluid-layer
baseline_approved: e93ef6676888047e3f335bff204c455add2bf54a
checkpoint_plan: 05fac39b6d476d66f2b07f4b37e83fce96ec400d
status: IN_PROGRESS
subgate: DFL4-A
implemented: initial local Core::apply_topology staged patch for capacity resize, ownership transfer, creation, endpoint rewire and retirement, fault injection and revision epoch; new GCC/MSVC regression fixtures
verified: DFL3.2 historical native/GPU PASS 46408654644 and Core 46340543437 only; DFL4 candidate CI not yet run
pending_runs: NONE at checkpoint authoring
last_failure: NONE; fresh implementation unvalidated
next_action: run GCC/MSVC DFL4-A and correct any failures, implement multi-portal runtime integration without changing DFL3.2 fixtures
remaining_gates: DFL4-A multi-portal GPU and atomicity, DFL4-B wet edits, DFL4-C fill/spill/merge/split, DFL4-D continuous visual, integrated no-restart GPU, benchmark and launcher
human_dependency: NONE
launcher: historical DFL3.2 only; DFL4 BLOCKED
```

Plan and gates: [DFL4_PLAN.md](V3_4_DFL_DFL4_PLAN.md). Do not mark DFL4 PASS until all four subgates and integrated evidence are confirmed. No DFL5 or persistence.
