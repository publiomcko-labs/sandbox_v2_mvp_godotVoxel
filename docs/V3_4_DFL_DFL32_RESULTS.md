# ED-DFL — DFL3.2 geometric discovery and final validation

2026-11-30. Branch: v3/fluid-layer. Runtime SHA: e93ef6676888047e3f335bff204c455add2bf54a.
Historic DFL3.1 PASS is preserved. DFL4–DFL6 remain PENDING; V3.4 overall IN_PROGRESS.

## Evidence
- [Native/GPU complete PASS, run 46408654644](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46408654644) on e93ef667. Original image/metric artifact 15374586210 (ZIP digest sha256:3286a9cc852b4a4ba3dac5276b697c3a5fa992860fad610ae5da716d96aced18).
- Native artifact 15373908654 (ZIP digest sha256:8f29ff19034402a9be25511ae66adcc8059d3c9b68fb12df23bda7db73c70860), DLL SHA-256 004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52.
- [GCC/MSVC core PASS 46340543437](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46340543437) on 32fbca7, source core retained by e93ef667. Tests cover 3D barrier, bend, drop, angular independence and integer conservation.
- Pinned Godot SHA-256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. GPU: GTX 1050 Ti, GL Compatibility at 1920x1080. Original player EditController._do_edit with fixed 1.5m brush; fixtures authored independent of route solution.
- [Additional visual camera proof PASS 46411901825](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46411901825), image artifact 15376220217, with unchanged original geometry and functional DLL. A wider elevated camera-only proof [46412777379](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46412777379) also passed (artifact #15375292626), using the exact approved DLL, unmodified physics and terrain fixtures. Images show the blue channel and a receiver pool against the terrain, with some angular ribbon sections and close camera distance: human judgement of aesthetic continuity remains pending.

## Ten GPU gameplay scenarios

| Scenario | Accepted/idempotent/attempted | Admitted L | Receiver L | Outcome |
|---|---:|---:|---:|---|
| Short inlet | 12/0/12 | 16737 | 7302 | PASS, receiver 0.90m from sculpted pit |
| Curved canal | 15/0/15 | 21068 | 7966 | PASS, 4.584m lateral turn |
| Vertical fall | 13/1/14 | 17555 | 7072 | PASS, lowest route y=-0.75m |
| North | 12/0/12 | 16509 | 7072 | PASS |
| South | 12/0/12 | 15227 | 5790 | PASS |
| Incomplete solid barrier | 2/0/2 | 0 | 0 | PASS: impermeable |
| Widen during flow | 14/0/14 | 16737 | 7302 | PASS: portal area 4.50 to 8.25 square metres |
| Roof-open ON | 27/1/28 | 20737 | 7634 | PASS |
| Identical roof-open OFF | 27/1/28 | 0 | 0 | PASS |
| Feed closure/draining | 27/1/28 | 12579 | 7634 | PASS: gate closed, upstream dry |

All hydraulic snapshots: exact integer mass ledger, no cheating fixture edits or fabricated terrain revisions. Normal 1.5m player strokes were all attempted without rejects. Vertical failure in previous run was caused by the controller's genuine idempotent no_effect (already excavated voxel region), NOT denied hydrologic preflight and not receiver_stabilizing; harness now counts it honestly as one attempted/no-effect stroke.

## ON/OFF performance: 12s warmup + 34s measured

| Metric | OFF | ON |
|---|---:|---:|
| Frame intervals | 2039 | 2032 |
| Mean FPS | 59.967678 | 59.763700 |
| p95 ms | 16.898 | 17.246 |
| p99 ms | 17.291 | 18.042 |
| Maximum ms | 19.479 | 159.105 |

FPS loss 0.3401% (gate <=10%); p95 delta +0.348ms (gate <=4ms); p99 delta +0.751ms (gate <=8ms).
Active solver p95 0.0084ms; mesh publication p95 0.186ms (both gates <=2ms).
First debit 50.899ms (gate <=250ms), first mesh 83.145ms (gate <=500ms).
Active water for 2032 frames, 11302 litres admitted inside timed window. Paired script verdict PASS.

Prior 600–730ms frames were exactly synchronous image readback/PNG save calls, independently measured at ~540–748ms. The screenshot operations are now after the measured window. One isolated ON frame of 159.105ms remains unexplained; no evidence supports modifying the runtime for this one sample. Do not claim absence of rare stutter or general performance outside fixture.

## Structural change

Authoritative Voxel Tools SDF read via revision-pinned trilinear interpolation and bounded local cache; positive-space 3D connectivity, oriented-independent near-edit A* route search with vertex/midpoint clearance tests, immediate debit into causal links while discovering downstream, local SDF-derived portal width/sill/receiving capacity (no static 58k litre cup or arbitrary 24m path). Local revisioned snapshots, bounded frontier/frame work; no secondary streamer, no global volumetric cell simulation, and no ticks on stable reservoirs. Liquid visuals use local link widths/heads, not terrain authority. C++20, mod-first and GL Compatibility unchanged.

## Preserved limits and owner review

DFL4 complex topology and remap, DFL5 live hydraulic persistence/reopen, DFL6 V3.4 integrated release remain unimplemented. Automated pass does not prove unconstrained visual aesthetics, camera raycast, universal world coverage, or absence of transient visual gaps. Review visible water via pinned Windows launcher. Preserve V3.4 overall IN_PROGRESS.
## Windows launcher preflight final

[Action 46413095923](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46413095923) PASS: downloaded exact Native artifact 15373908654 from run 46408654644, checked source SHA e93ef667, DLL SHA-256 004CD41B5390242142A922D91DFBABE1BE6FC01BADD150F59123F04E6E5DDD52 and Godot SHA-256 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. Launch human review with:

    powershell -NoProfile -ExecutionPolicy Bypass -File ".\scripts\launch-dfl32-visual.ps1"

No dynamic-water save/reload until DFL5; prior launcher scripts/launch-dfl3-visual.ps1 remains unchanged and historically pinned.
