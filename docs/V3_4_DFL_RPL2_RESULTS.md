# Sandbox V3.4 — RPL2 integrated reservoir experiment

Date: 2026-12-01. Branch: exp/v3-reservoir-parcels.
State: RPL2_AUTOMATED_PASS / HOLD_HUMAN_FLOW_REVIEW (no human approval issued).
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


## RPL2 execution continuation — 2026-12-01, after GPU physical arrival

objective: RPL2 certification and effective A -> B -> C with real VoxelTool SDF
branch: exp/v3-reservoir-parcels
baseline_approved: a83f9a24d5b66c92358c1bd87f257d1ce6246e78 (Core GCC/MSVC + Native build)
candidate: 8de89b4f0572611e15620abe09a297d01fe2f392 (pending new CI)
status: IN_PROGRESS
implemented:
- Reused native artifact 15530791244 from run 46723917382 and corrected GPU PowerShell stale exit handling in separate pinned continuation 46727115387, without rebuilding.
- Real GPU on 46727115387 reached the excavated depression with 512 RPL parcels / 2,560L near x~123, y~-1, z~27; ledger exact; UNKNOWN reentered and resumed; dry karst stayed isolated; emission and edits succeeded. F9 artifact 15532270455. Source B formation and overflow STILL FAIL; 512 parcels all ACTIVE rather than settling, outlet hit budget.
- Corrected native RPL2 trigger to survey geometry on revisioned actual SDF floor contact with moderate local motion; a slow parcel alone still does not certify a basin. Throttled per physical 2m floor patch and revision, NOT per individual parcel. Retained physical SDF sill/connected volume and UNKNOWN fail-closed proof.
- Added immutable lifetime outlet emitted_litres / emitted_parcels accounting and per-basin received_litres by source_opening, plus F9 survey reasons. Revised real-GPU assertion to require positively emitted B litres AND positive C receipt from B's outlet, rather than head >= sill / outlet existence.
- Made synthetic-core basin formation / absorption assertion mandatory, not conditional.
- Corrected primary workflow's GPU preflight to use a source-SHA/DLL-SHA/engine-SHA manifest, eliminating the old stale LASTEXITCODE bug.
verified:
- Run 46723917382: GCC and MSVC focal PASS; Native Windows PASS (DLL sha256 75879F6A25E0CBE53B2711652C82239D409ADE58419F314A1A796242F3CEBABC; engine sha256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3); GPU failed only preflight.
- Run 46727115387: exact original native hash matched, actual GPU physical arrival and ledgers confirmed, but no basin/overflow and no approval. Artifact 15532270455.
pending_runs: 46728383047 (full GCC/MSVC, Native DLL, real GPU at candidate source; do not assume PASS)
last_failure: NO_CERTIFIED_RECEIVING_BASIN; all 512 parcels remained ACTIVE in small real depression. Current candidate tests strictly require positive basin/absorption, may expose additional defects.
next_action: Inspect run 46728383047 jobs/logs; fix the first real failing Core/native/GPU gate; never weaken physical criteria. If Core passes, inspect F9 survey_reasons and actual B/C mass transfer.
remaining_gates: positive B formation/absorption, B outlet actually emits, distinct C physically receives B litres, extra physical outlet after edit, UNKNOWN same-owner resume, dry cave shell, native pin and launcher F9 preflight.
human_dependency: NONE until all automated essential gates PASS
launcher: BLOCKED by docs/V3_4_DFL_RPL2_EVALUATION_PIN.json until real-GPU and actual B -> C ownership proof.


## RPL2 R4 — physical receiver formed, overflow pending (2026-12-01)

- Source: 410c565d89f24207dcd2358c47fd42bea8c59d73, Action 46728584834: GCC PASS, MSVC PASS, Native Windows PASS, Godot parser PASS; GPU FAIL NO_EFFECTIVE_B_OUTFLOW. Native artifact 15531977968, DLL SHA256 A38B1666DB570BB1EBA36F39492B87A9B91BD701D609AFA9878ECF63EEE07032, engine SHA256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. GPU evidence artifact 15533845576; GTX1050 Ti.
- Real SDF automatically certified reservoir rpl:basin:1 at x101.37,z27 while the 43-brush physical corridor was still being constructed (revision21). It positively absorbed 2,720 L from rpl:lake-opening:0, while 40 L remained in 8 parcels. A emitted 2,760 L. Ledger exact and F9 valid. B head2.3805m, sill2.6189m, three reported overflow openings all at the same position x96.87,y3.269,z27, all emitted 0L. Cave dry, UNKNOWN/resume observed; actual B-to-C water remains NOT proven.
- Next correction: avoid permanent B certification during an incomplete sequence of physical edits (20 physics ticks of stable SDF before survey); require a distinct physically proven low SDF-open crest for each outlet and deduplicate coincident outlet positions. Record capacity-to-sill and maximum geometric head in F9. Source/overflow parcel target 20L within RPL0 geometry-halving rules to relieve the measured 5L/spawn congestion without changing the gravitational solver.
- Updated physical GPU scenario to dig two successive actual depressions with normal Godot EditController brushes: B near x123, C near x147, with a real crest between; no injected solver receiver, fluid, paths, or waypoint forces. GPU gate requires actual B emitted_litres>0 and a distinct C received_from_outlet_litres[B] >0. Same-owner UNKNOWN resume and six known solid shell probes required for dry karst.
- New candidate C++ commit 2326bd1960d1af5abc70bea290f407804b7293ae, GDScript proof 235923db2e83f4bda8de296e29bd4a12b96bce6c; Action 46731967248 on 2326bd19 (GCC/MSVC PASS; Native Windows/GPU pending at the time of this checkpoint). No native build has validated latest corrections yet; do not promote manifest or launcher.
- Next action after CI: inspect real-GPU F9 owner/cerification/outlets and first failure; if physical B still cannot spill, fix *true* flux/capacity and revisioned physical outgoing saddle, never a fake release or lower gate criterion. When A->B->C positive, add a short separate real-edit proof of two distinct upstream outlets and edit continuity before human HOLD. `docs/V3_4_DFL_RPL2_EVALUATION_PIN.json` stays WAITING_BUILD_AND_REAL_GPU until full proof; no RPL3.


## RPL2 R5 — GPU physical energy defect and corrective checkpoint

- Run 46731967248, compiled source 2326bd1960d1af5abc70bea290f407804b7293ae: GCC PASS, MSVC PASS, native DLL PASS, Godot parser PASS, real-GPU FAIL NO_EFFECTIVE_B_OUTFLOW. New DLL artifact 15535620252 SHA256 F704120AD81D856D12171D2AAF965E06D9502AEA137F742C68012919AD1A0830; Godot pin 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. GPU artifact 15534916287.
- Physically executed all 70 ordinary excavation strokes (B x123, downstream C x147), dry cave was proved air surrounded by six solid SDF samples, ledger remained exact. Primary source emitted 11,280L. Four candidate basins formed (B1 near x123 with 20L, B2 near x147 with 20L, B3 near x120 with 1,520L, B4 incorrectly far away at z60 with 20L). The rest **9,700L** remained in parcels, many with 50–70m/s unsupported velocities and WORK_BUDGET after repeated rock impact. No B outlet emitted and no C owner received from B. UNKNOWN occurred but same parcel-ID resume was not proven in this run. This is NOT RPL2 approval.
- Physical root cause: collision response could retain downward velocity when a concave-wall contact normal was lateral, letting gravity build artificial kinetic energy despite blocked sweep. Above the bounded 256-step work budget, the parcel was never advanced and retained the anomalous velocity; not a valid hydraulic limit. Merely increasing a timeout, source flow or artificial receiver would conceal this.
- Implemented RPL1 source-elevation plus local pressure-head energy cap, inelastic damping after genuinely blocked swept contact, explicit blocked_contact_ticks, and RPL2 geometric survey eligibility from repeated rock contact subject to the unchanged real SDF certificate. Added 320-step trapped-basin exact-ledger regression and F9 counters for energy_limited/work_deferred/blocked_contacts/birth_blocked. RPL1 independent GCC+MSVC regression run 46735392214 PASS.
- Integrated RPL2 workflow now reacts also to its RPL0/RPL1 unit test changes. Current full suite run 46735572442 (commit b933b037622b767f047b110fdf850abc6bd42d3b) is pending GCC/MSVC/native/GPU. Do not pin launcher or mark HUMAN_READY until real GPU confirms B outlet emitted_litres>0, **distinct C** received_from_outlet_litres[B]>0, same-ID UNKNOWN recovery, dry cave shell, multiple independent outlets and post-edit continuity.


## RPL2 R6 — energy correction passed hardware; two source outlets GPU pending

- Run 46735572442 (source b933b037622b767f047b110fdf850abc6bd42d3b): GCC PASS, MSVC PASS, new native DLL artifact 15536402448 SHA256 1824295A007E96C12A91D55F0ED8CD391230BA868E933252DB3334884DBF9012 PASS, Godot parser PASS. Real-GPU FAIL only on real overflow requirement NO_EFFECTIVE_B_OUTFLOW, diagnostic artifact 15534129714, NVIDIA GTX1050Ti.
- Measured improvement: A emitted 10,960L; only 1,300L remained in 65 moving parcels (prior run: 9,700L in 485 parcels). Two real certified basins absorbed 5,260L at x121.97 (sill needs 11,235L additional), 4,400L at x119.46 (sill needs 1,361L additional). Maximum observed parcel speed 5.3m/s (prior 50–70m/s), no WORK_BUDGET in final state, SDF step approx 23ms (prior 300ms). Conservation exact, 70 normal terrain edits accepted, dry cave shell proven solid on all six directions. UNKNOWN seen but same-ID recovery still not validated. No B outlet emitted, no C receipt: NOT APPROVED.
- The remaining failure is physical insufficient head at current basin crests rather than unbounded kinetic energy. 1,361L more in upstream B suffices to approach its measured spill level; accepted solution must physically feed and spill, not modify a solver-level value. Added a distinct second *actual* lake-margin excavation connected by ordinary diagonal player brushes, with explicit positive delivery required from two spatially separated SDF-admitted physical outlets. No transport routes, fake receiver or injected water.
- The more rigorous harness now observes SDF residency return each frame and cross-checks RPL1's same-parcel SuspendedUnknown->Active event. The 45s initial observation and 15s resumed observation were not increased.
- Reuse exact verified artifact 15536402448 in pinned real-GPU-only run 46738276710 against source b933b037 (only docs and test harness changed); native compilation is NOT repeated. Evaluation pin and launcher remain blocked until evidence shows actual A->B->C positive ownership transfer, two physical source outlets and same-ID UNKNOWN recovery.


## RPL2 R7 — physical exterior overflow correction (2026-12-01)

- Latest definitive real-GPU run [46738276710](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46738276710), using verified native 15536402448 / source b933b037622b767f047b110fdf850abc6bd42d3b, failed **NO_POSITIVE_B_TO_C_TRANSFER**. Metadata/F9 artifact 15535709081 downloaded and read directly. Exact ledger PASS; 93 normal edits, two positively emitting independent shoreline outlets (A0 10,280L, A1 9,420L), same-parcel UNKNOWN resume PASS, dry cave SDF solid shell PASS, three finite basins: B1 1,280L (below spill); B2 1,560L (below spill); B3 16,700L (above its 2.287m crest). B3 overflow:1 emitted 8,249L / 1,157 parcels, but B3 also reabsorbed **the same 8,249L from its own overflow**, while distinct basin C received 0L. This is a self-recirculation defect, not a missing source or dilution.
- Root cause in SDF survey: spill_edges are the **interior controlling rock crest** of a proven path to a survey-exit boundary, not the external discharge location. Previous RPL2 incorrectly spawned overflow at the internal crest, inside its own certified wet domain, so short-distance receiver proximity immediately reclaimed the source parcel. Changing the saddle alone would mask the issue.
- R7 correction: DomainCertificate now retains separate one-to-one spill_exits (actual SDF-connected exterior edge) and spill_paths (bounded survey connectivity evidence), preserving interior spill_edges as true physical head threshold. At reservoir formation, outlet creation additionally checks every segment of the connected geometry at the actual overflow waterline, then spawns at the exterior mouth; parcel motion remains pure gravitational RPL1 (no predefined route or destination). Subsequent terrain edits or UNKNOWN require SDF reproof of the full path. While a newly emitted parcel is still within its actual departure zone, it cannot immediately re-enter the same owner; after physical departure, later return and reabsorption remain possible. UNKNOWN remains distinct from solid.
- Source commit 1bca4c81719b5a0e1a041ecccb2b288e2544f324, full RPL2 CI run [46739482033](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46739482033) underway. GCC focal PASS, MSVC/native/GPU must be checked individually. No real-GPU proof has yet established positive source B emitted into **distinct C**. Do not update human launcher pin / claim HOLD_HUMAN_FLOW_REVIEW before real-GPU chain/ledger/UNKNOWN/cave/multiple-exit gates pass. Preserve main and v3/fluid-layer, no RPL3.


## RPL2 R8 — automated completion and FIRST HUMAN FLOW REVIEW (2026-12-01)

**Status:** RPL2_AUTOMATED_PASS / HOLD_HUMAN_FLOW_REVIEW. No human acceptance has been issued and no other fluid architecture/branch has been promoted.

- Executable source pinned to 1bca4c81719b5a0e1a041ecccb2b288e2544f324. [Action 46739482033](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46739482033) **completed SUCCESS**: RPL0/RPL1/RPL2 focal GCC PASS, MSVC PASS, native Windows DLL PASS, Godot parser PASS and real interactive GTX 1050 Ti / GL GPU PASS. Native artifact **15536963646**, binary SHA256 **143BD2E27765C685230EECDFB2A8E8E6657C66F92A313D211D102F6AA87379B3**, Godot SHA256 **4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3**. Artifact archive digest **dfdf930f6de9b4e0edee410eb24fd9ecc1a665c42cfd8cd5bc67431d20d5ef05** (not the DLL digest).
- **Physical evidence** [artifact 15537014173](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46739482033): metadata.json, F9 JSON, stdout, stderr. The exact runner report marked status PASS / reason RPL2_FOCAL_REAL_GPU, 342 positive exact-ledger checks, 93 terrain edits, three naturally certified reservoirs, two spatially separated source openings with positive emissions, autonomous overflow and positive distinct recipient. B = rpl:basin:3, C = rpl:basin:1; during gate B positively emitted 470 L and C positively received 458 L. Final F9 shows two B exterior overflow mouths emitted 539 L each and **C had received 526 + 539 = 1,065 L from B**. B did not immediately reclaim its own emitted litres. Geometry and volume provenance are verified using revisioned Voxel Tools SDF, not predefined routes or injected receivers.
- UNKNOWN residence and recovery of the **same parcel ID without edit** PASS. Deep karst cave remained dry with all six enclosing rock SDF samples negative, PASS. F9 file actually written, recorded native/engine SHA, positions, velocities, phases, basin heads, owner litres, exact per-outlet delivered litres and reasons. Diagnostic geometry remains rough by design; no RPL3 or final mesh.
- Human launcher **preflight** [Action 46742181280](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46742181280) SUCCESS on interactive Windows, with real artifact 15536963646 and manifest docs/V3_4_DFL_RPL2_EVALUATION_PIN.json. Log markers RPL2_HUMAN_PREFLIGHT_PASS and RPL2_HUMAN_LAUNCHER_PREFLIGHT_PASS with exact DLL/Godot SHA checks. This verifies the executable launcher preflight; only the owner can judge hydraulic visual feel.
- **First manual command (PowerShell from a local checkout of the repository):**

```powershell
git fetch origin exp/v3-reservoir-parcels
git switch exp/v3-reservoir-parcels
git pull --ff-only origin exp/v3-reservoir-parcels
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl2-visual.ps1
```

The launcher requires an interactive Windows desktop, the matching Git branch/source, authenticated GitHub CLI to download the artifact (or explicit -ArtifactZip/-ArtifactRoot), pinned DLL and Godot hashes, an isolated disposable world, and exposes F9 diagnostics. Fluid persistence is intentionally disabled. Do not start RPL3, geometric polish, persistence, benchmarks or modify main/v3/fluid-layer until the owner supplies the first human flow assessment. This is **automated completion**, not owner acceptance.
