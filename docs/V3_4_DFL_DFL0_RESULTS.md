# DFL0 — validated infrastructure and V3.3 no-water reference
Date: 2026-11-29. Candidate functional commit: `9798eb5efda2331163441bef2ed967bea72eecf8`.
Base: `12d4a85` directly descends from V3.3 `1872e5dcd8d064ffc0881d5d191e662b695f5b4d`. Only `v3/fluid-layer` updated. No old fluid solver, no second terrain streamer, no data migration.

## Gates and concrete provenance
- GCC + MSVC core regressions and executable DFL contract: **PASS** [run 46279902440](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46279902440). Tests still apply to the unchanged core at functional candidate.
- Pinned Windows native rebuild, A5 smoke, V3 external mods, World Core edits, SQLite reopen, geology and caves: **PASS** [run 46281151045](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46281151045).
- Real GPU 1080p GL Compatibility and opt-in V3.3 no-water cold survey: **PASS** [run 46281151075](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46281151075), [raw metrics, logs and PNG](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46281151075/artifacts/15318391199).
- Runtime asserts the legacy `Water` node is absent in DFL0 reference; A5 scene remains untouched outside the opt-in mode. Voxel Tools still owns terrain; six edits were accepted through V3WorldSession.
- Confirmed `V3_RUNTIME_CLEAN_CLOSE_PASS`: terrain revision 6, command 6, completed tick 460, backlog 0, queued events 0, checkpoint generation 1. Zero stderr errors. Screenshot is captured **after** measured frames.

## Survey of fixed reference
Host `DESKTOP-SAFGO15`: Intel Xeon E5-2690 v4, NVIDIA GTX 1050 Ti, driver 581.57, custom Godot 4.7.2/Voxel Tools 1.7, 1920x1080, GL Compatibility, VSync 1, Engine.max_fps 0. Seed 20261119, geology earth:temperate, caves karst:natural, isolated cold world.
Executable SHA256 `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`; native DLL SHA256 `1F9FC53E7A2F780946E144F4AE19F3269F075F5179405C3EE9D3366253711D07`.
12 s warmup + 34 s measured, 2,036 frame-start samples, FPS inferred from intervals 59.878, p95 17.568 ms, p99 18.203 ms, maximum 43.735 ms, 1% low 41.224 FPS, 0.1% low 25.733 FPS. Eight intervals >20 ms, five >33 ms. Six edits accepted, zero rejected; meshed coverage minimum 6/8 in 34 sampled 130 m probes. Screenshot shows resident terrain and no legacy water.

**Interpretation:** one valid untraced V3.3 reference, not a measured DFL-on/off difference. VSync limits FPS; do not treat mean as strict PERF-60. Recorded frame-start gaps are not GPU present/frame latency, and meshed probes are not proof of a complete 130 m 360-degree view. First presented pixel latency is unmeasured. All DFL1+ liquid startup/flow/performance/ledger gates are pending. No second cold run is justified for DFL0's minimal baseline; startup reliability target (3 cold launches) belongs to DFL1.

## Reproducibility and next actions
Use `scripts/dfl0-reference-windows.ps1 -OutputRoot reports/generated/dfl0` from the exact candidate checkout with pinned editor/DLL, real 1080p interactive Windows desktop. The standalone GPU workflow uses a run-unique checkout and downloads the exact known-good native artifact from run 46277021500; the checked-in native build workflow is also independently passing. No background or historical workspace deletion.
Integration API inventory and proposed schema in `V3_4_DFL_ADAPTERS.md`. DFL1 must build the paired same-geometry DFL OFF/ON comparator and separately qualify cold boot to first actual water patch, terrain-revision SDF snapshots and water-physics/render. Do not start DFL1 within DFL0's interaction.
