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
