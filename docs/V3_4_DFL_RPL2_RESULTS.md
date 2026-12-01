# Sandbox V3.4 — RPL2 integrated reservoir experiment

Date: 2026-12-01. Branch: exp/v3-reservoir-parcels.
State: IMPLEMENTED_IN_SOURCE / GCC_MSVC_CORE_PASS / NATIVE_BUILD_AND_REAL_GPU_PENDING.
This is a non-canonical experiment. Main and v3/fluid-layer retain their historical algorithms and commits.

## Source implementation

- native/src/fluids/rpl2_basins.hpp uses RPL0 integer-litre Core and RPL1 physical MotionCore; reuses only the ED-DFL local SDF geometric survey (survey_local_domain), never its transport solver, FIFO, routes, reaches, routing destinations or injected receivers.
- Local bounded 3D survey runs only on settling parcels; it requires a revisioned, connected positive-SDF air domain, monotone volume capacity and a separately measured rock-backed spill sill. UNKNOWN, a survey horizon or an unclosed plane is not a physical basin. New finite reservoir is created at zero litres; Core::absorb transfers a parcel's complete integer owner only on certified physical arrival.
- Overflow openings originate from SDF-proven crossings; no predefined path. Local candidates and owners are material segregated, and all parcel/reservoir mass remains under RPL0's ledger. Primary lake uses pinned ED-DFL static geometry recipe only; real excavations across its physical rim are probed end-to-end before activating a lip emitter. No transport coexistence.
- native/src/v3_world_session.hpp/.cpp exposes enable_rpl2, rpl2_step, rpl2_snapshot, rpl2_sdf_probe on the established main-thread revision-pinned VoxelTool adapter. The normal material brush is the sole edit entrypoint; unsafe solid additions that intersect current wet owners defer rather than erase litres. The scene refuses DFL3 transport while RPL2 is active.
- godot/scenes/v3_rpl2_main.tscn, godot/scripts/v3_runtime.gd and godot/scripts/rpl2_diagnostic_layer.gd provide standalone GL playable scene and two MultiMeshes (parcel ellipsoids + indicative basin overlays). No individual physics body/node per parcel. HUD/F9 dumps owner litres, head, positions, velocities, states, revisions, reasons for suspension, renderer and hashes. It is diagnostic, not SDF-clipped final surface geometry.
- scripts/launch-rpl2-visual.ps1 accepts only SHA/hash-pinned native artifacts, checks exact engine and source tree, operates in a disposable isolated evaluation world and refuses to claim persistence. Gate manifest docs/V3_4_DFL_RPL2_EVALUATION_PIN.json is explicitly WAITING until build/GPU verified.
- tests/v3/test_rpl2_basins.cpp covers conservative source opening, no water from sealed rock, valid/unknown geometric survey with explicit certificate criteria, and RPL0 ledger. RPL0 and RPL1 regressions remain included.
- .github/workflows/rpl2-game.yml builds the actual custom Godot C++20 extension on Windows and runs real interactive GPU script godot/tests/rpl2_gpu_smoke.gd with normal EditController._do_edit; evidence captured by scripts/rpl2-gpu-windows.ps1. No fake receivers/paths/water. GPU gate requires real lake emission, certified B, autonomous spill, natural UNKNOWN/resume, dry cave and exact conservation, plus F9; passing pure tests is NOT a substitute.

## Validation status

At initial checkpoint, GitHub Actions [46720409197](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46720409197) had both GCC and MSVC focal jobs PASS. Native-windows locked build and GPU child job are not yet concluded; SHA used by this run is 8fb71b0ed5c0c2ac26210efaa526de4c2bfb95d6. Later commits to documentation/launcher do not change the test executables; verify this via source diff before pinning.

## Known limitations and fail-closed boundaries

- The 3D local survey has bounded radius/work and requires a physical spill sill; closed basins beyond its local search or unreachable behind UNKNOWN remain parcels rather than fake receivers. This may prevent B formation in some geometry; do not relax geometry certification to make a test green.
- RPL1 simplified local pressure and SDF swept/support approximations remain; high parcel load and stagnant outlets can backpressure. Distinguish lack of water from blocked geometry, UNKNOWN, entity budget, and slow transfer in F9.
- Terrain-conflict owner relocation for additions is not supported: defer unsafe addition, preserve owner. There is no DFL5 persistence.
- An existing candidate spill opening must be re-certified when the real SDF revision or voxel residence changes; lack of automatic retry on unloaded data is a next focal correction if GPU shows it. No fallback to historical ED-DFL solver is allowed.
- No real GPU gate success, DLL SHA, engine SHA or Windows human-approved launcher may be claimed until the actual Action artifacts are inspected. Initial launcher intentionally refuses unapproved pin.
- Next executor stays inside RPL2, diagnoses failed build or GPU findings, corrects only structural defects needed for primary lake → basin B → spill C, then records native run, SHA256 and real-GPU logs. Only after all gates pass set evaluation pin to AUTOMATED_PASS_READY_HUMAN and STOP for human gameplay review. Never start RPL3, mesh polishing, broad benchmarks, persistence, or alter other branches.
