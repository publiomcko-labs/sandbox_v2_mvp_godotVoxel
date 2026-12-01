# Sandbox V3 — RPL3 corrective execution report
Date: 2026-12-01. Branch: exp/v3-reservoir-parcels (isolated).
Status: SOURCE_IMPLEMENTATION_IN_PROGRESS / GCC_MSVC_FOCAL_PASS / NATIVE_GPU_PENDING.
Human feedback remains authoritative; no human approval claimed.

## Measured baseline and required outcome
Human 10x stress F9, rev38, source 361d7fb1447842722c8bc13817f14025d60a3865:
- Primary A emitted 125365 L; B absorbed 123167 L; B emitted 6099 L through three outlets and self-received 5085 L (83.374% gross return); no C.
- 124 moving owners / 3212 L; 67,816 SDF queries and 147.722 ms SDF in the final frame; approximately 60 to 7.6 FPS observed.
- Reservoir B was already a finite conserved native owner with 122153 L; its radial CylinderMesh was not a terrain-conforming surface. Do NOT confuse rendering with native ownership.

## Implementation checkpoint
- Core::absorb_at supports exact integer-litre partial intake with a corresponding ellipsoid volume scale; Core::absorb retains old full-bool semantics. revise_capacity refuses to delete mass.
- RPL2 directly traverses moving owners by index, avoiding find_if per ID; local 3D cell membership index avoids scanning every historical basin cell. Closed SDF-proven depressions may form cold owners without artificial overflow.
- Local revisioned negative survey cache avoids repeating identical 4096-cell flood each 40 ticks; invalidated by normal terrain edits. Dirty basin remapping keeps old owner litres, accepts only certified adequate capacity, exposes unknown versus solid failure. No silent deletion of mass.
- Bounded same-material/same-source local coalescence, supported by positive SDF and spatial exclusion, and conservative subdividing only for physically blocked larger parcels, with real counts.
- Parent overflow self-receipt requires physical departure from a strict connected wet-cell index before later return, rather than an arbitrary mouth-distance grace; real later returns remain eligible.
- VoxelTool SDF adapter reuses one tool for a fixed-revision probe batch and bounded 128 8x8x8 tiles instead of 24 before repeated 2x2x2 fallback; no fake SDF for unknown. A new rpl3_batch_probe API sends revision-verified known/NaN samples to the renderer with one cache per batch.
- Water renderer now builds clipped horizontal triangles from actual revisioned wet connected slice at C(h), using the original lake material. No CylinderMesh radii, each basin mesh rebuild only on a changed revision or 0.05m head threshold. A subthreshold rise follows native head without GPU mesh rebuild. Surface SDF sampling is batched by unique grid positions, no per-vertex Godot tool construction.
- GDScript only reconstructs hydraulic snapshots after real physics ticks, not every graphical frame.
- Native F9 includes exact source/receiver/provenance, secondary gross emissions, self-received and distinct-owner received litres, recirculation ratio; per-tick SDF query/ms, motion, absorption/survey, grouping, dirty reservoir counts, geometry updates, and stress mode.
- Opt-in RPL3_STRESS_SCALE=10 affects both real source and overflow target payload/max_lps without modifying gravitational solver. Separate fail-closed scripts/launch-rpl3.ps1 will check the *new* native DLL plus Godot hash and run 1x or -Stress10x in separate worlds. RPL3 evaluation pin intentionally remains WAITING.
- Focal smoke tests include exact 5L owner -> 3L receiver + 2L residual, closed rock basin no outlet, earlier RPL0/RPL1/RPL2 gravitational/UNKNOWN/ledger fixtures.

## Verified and unverified
- RPL0 GCC/MSVC [46756450647](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46756450647) PASS.
- RPL1 GCC/MSVC [46756450620](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46756450620) PASS. A proposed center-only SDF shortcut was correctly rejected by the UNKNOWN regression and reverted.
- Full focal GCC/MSVC for source 8fd754f6266d49e7f0b94424be489e7551827b5b: [46757446298](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46757446298) passed the GCC/MSVC steps; native Godot DLL and GPU still pending when this was written.
- Real 1x and 10x proof for these RPL3 corrections has NOT yet passed. An isolated same-brush/seed 1x and 10x GPU stability harness (godot/tests/rpl3_gpu_stress.gd and scripts/rpl3-gpu-windows.ps1) has been published without starting a separate stress workflow before a pinned native artifact exists. It requires positive physical A->B->C, six solid-sided dry cave, exact ledger, same-ID UNKNOWN resume; 10x tail >=20 FPS, <=100 ms SDF and <=50000 queries per tested frame, and <=0.35 self-return gross ratio. These are focal rejection gates, not performance guarantees for all hardware.

## Boundaries and next execution
1. Inspect the full latest GCC/MSVC/Native/Godot/real GPU Action, correct actual failures, then lock the native SHA.
2. Run focal real 1x and 10x with the same 93 normal terrain edits/seed on interactive GPU, record initial versus late per-frame cost, real changed surface and owner levels, and only then promote docs/V3_4_DFL_RPL3_EVALUATION_PIN.json and preflight the Windows launcher.
3. Remaining topological limitation: connecting two large existing basins may still need a conservatively certified owner union/split after edits; no fake transfer or invented connected volume permitted. Do not assert completed without a real proof.
4. DO NOT merge the isolated 10x historical branch, modify main/v3/fluid-layer, implement persistence or cosmetic final water, or label human review as complete without actual evidence.


## RPL3 R2/R3 — 1x physical PASS, 10x actual-mouth correction in native validation

- Action [46761893792](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46761893792), shared verified native SHA 3871d60cb14cebb46e9eda6c14f4e7a31f75cbf7, DLL 26FD3ECD2D11EFE0ADC1D89C966E087CC431408F8B0A72CDEC7E1AD512CD54FB, GDScript hotfix SHA256 41F19602A7FE097157860261E0E883D315BE23ACDB49735C7CE8B859586AFF2F: isolated 1x GPU job PASS artifact 15548063066; all 95 normal edits, positive A→B→C B3->C2, 746L physically delivered by final metadata (1x gate also PASS), exact ledger, same-ID UNKNOWN recovery, sealed dry cave. 1x observed initial 58 FPS and 60 FPS tail, no self-return of B overflow; 148–151 mobile owners, static surface 48 triangles / 6 event-driven rebuilds / 699 batched total SDF probes and GPU screenshot in artifact.
- Same Action 10x GPU job FAIL **NO_EFFECTIVE_B_OUTFLOW** artifact 15547518813 (not a performance timeout). 95 normal edits, four certified basins, primary A emitted 17,502L, B3 accumulated 15,151L and its rock-crest spill was 2.300576m while the actual THREE exterior lip throats were 2.800576–2.900576m; measured B3 head 2.652810m. None of B3's mouths were submerged and no B→C transfer happened. The test correctly rejected this, despite exact ledger, same-ID UNKNOWN recovery, dry cave, two source exits and no self-return. 10x physical cost improved substantially vs human baseline: early 42 FPS, majority 59–60 FPS, 51 FPS last sampled, event SDF ~10–16k queries and <=15ms vs 67,816 queries/147ms in historical human 10x. Stress 10x **not approved hydraulically**.
- Root cause correction native: the SDF survey previously returned many valid exterior exits but RPL2 selected the first three encountered by breadth-first floodfill, not the lowest true lips. Now it evaluates bounded SDF-verified paths at the actual waterline, sorts by certified external mouth height, chooses up to three independent (>=1.25m spaced) mouths, and sets effective sill to max(rock saddle, external lip-0.1m) without inventing a lower passage. F9 reports throat, physical mouth, source head, missing litres to mouth and true source discharge area.
- 10x source max_lps had previously been multiplied but orifice discharge was actually limited by unchanged 0.27m² area: this failed to apply a real 10x hydraulic stress. A 10x opening may now use up to 2.7m² only if revisioned SDF independently proves both concentric aperture rings at every ~0.25m along the excavated cut, otherwise retains 1x effective area. Added GCC/MSVC fixture verifying the SDF-wide versus SDF-narrow bounds. No fake receiver/route, no flow injection, no arbitrary timeout increase.
- New candidate code head 6309c8da8c0e6be7edb133ba4bcede580d67a843, Action [46763222124](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46763222124) GCC/MSVC focal PASS and native Windows build/GPU still pending as of this checkpoint. All prior RPL2/1x achievements remain immutable in earlier artifacts; **do not update RPL3 human pin or claim RPL3 completion until 10x A→B→C positive, exact ledger and performance pass on the new native**.
