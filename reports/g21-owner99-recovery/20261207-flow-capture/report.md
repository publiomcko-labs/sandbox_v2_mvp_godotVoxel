# Human37 owner99 publication-flow capture

**Decision: D — the target scenario did not reproduce.** The only instrumented Human37 run diverged from the candidate10x reference at edit revision 18, before basin99 existed. No `owner_recovery` publication decision for basin99 was observed, so this capture cannot determine whether that guard blocks a valid individual extension. Stop status: `HOLD_ORCHESTRATOR_REVIEW`.

## Run identity and result

- Runtime source reference: `2c41c8c2d559d97b8d59ccdd126d97dd389c1d49`; replay checkpoint: `cf872684ae2d448d1c4a9640dc1563418549321e`.
- Publication target: branch `exp/v3-reservoir-parcels`.
- Fixture: [`rpl3_human_20261204_rev37_edits.json`](../../../docs/fixtures/rpl3_human_20261204_rev37_edits.json), SHA256 `11D16D1777B354A8BED34D5DE080CBEC6B10D371525EC527CF50AAD1BD61A1B7`; seed `20261119`, all 37 edits, revision 37, scale 10, original horizon `282.75 s`.
- Engine: `.tools/godot.exe`, SHA256 `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`. Diagnostic Native SHA256 `6EE5FCAD080EB71AB8C94F3C8FB4E70BDE37F07739AA2171FF7A9F939C58DB71`; diagnostic header SHA256 `66CA321F22F5EB002F1950C8DD42726BE6576FE035B71DBAE452AB7DE6F91EA5`.
- Command: `powershell -NoProfile -ExecutionPolicy Bypass -File reports/g21-owner99-recovery/20261207-flow-capture/capture-human37.ps1`. It ran the original Godot Human37 harness with `--rendering-method gl_compatibility` and the water simulation active. No runner job or local Godot process was active at launch.
- The run reached `282.75000000003 s`, revision 37, and the original F9. Metadata reports exact ledger and zero mass-balance error; source emission was `193259 L`. The harness exits with code 2 at its intentional horizon stop (`OWNER_RECOVERY_ORIGINAL_HORIZON`); that sentinel is not a G21 gate PASS.
- F9: [`rpl2-2026-12-07 11-25-38.json`](rpl2-2026-12-07%2011-25-38.json), SHA256 `E2E83768AD63F1197496D0CA7C5949AC88F7022C3AB7EDA728EBCCB058A48CD7`. Metadata: [`metadata.json`](metadata.json), SHA256 `59BFC4BD964DA6FF0B30A31EC707731AD351E2F7632B69801F921F44C784BE2C`.

## What the trace shows

The target owner99 is absent from every captured Human37 sample and the final F9; participant100 is also absent. Final owners are `rpl:basin:15`, `rpl:basin:51`, and `rpl:basin:52`. The JSONL contains 3,973 `owner99_tick` events, all `NO_OWNER_PROGRESS`, and 1,253 scheduler-slot events selecting only basins 15, 51, or 52. It contains no basin99 turn start, recovery/union transition, publication decision, coverage result, connector result, or water attempt. This is evidence of a missing target path in this run, not a recovery-guard veto.

Against the candidate10x reference metadata (source path `reports/generated/g21-human-rev37/candidate-10x/20261206-234651-726/metadata.json`, SHA256 `5AD874D1018ED503EC082952E983E4F3A74E37D572992256BD8589EDEE591A83`), the first owner-signature divergence is revision 18. The branch includes a compact, hash-anchored excerpt for revisions 17 and 18 in [`candidate10x-revision18.json`](candidate10x-revision18.json):

| | Instrumented run | Candidate10x reference |
|---|---|---|
| Simulated time | `48.2 s` | `48.4 s` |
| Owner | basin15 | basin43 |
| Center | `(90.78442, -0.835505, 58.03383)` | `(90.9438, -0.835495, 58.18305)` |
| Capacity | `12720 L` | `12624 L` |

The earlier partial capture reached basin99 and stopped at `136.60 s` with reason `OWNER_RECOVERY_INDIVIDUAL_CAPTURED` (metadata SHA256 `46C612D5AA15D646A31B6DFFE019CAB3AB67D8941303694A068B7E8903AE5878`). That result remains historical evidence; it does not establish the target state in this run.

The diagnostic build logs per-parcel absorption-loop observations on every iteration. That instrumentation may have changed wall-clock-driven simulation progress; this single run cannot isolate its effect. This run also used a separate diagnostic world ID. The earliest observed divergence is therefore a reproducibility stop, not a causal attribution to instrumentation or to `owner_recovery`.

## Instrumentation audit

Before the replay, the diagnostic serializer was compiled and exercised through the real `g21_joint_cover` helper. The smoke produced 545 valid JSONL rows and exercised all seven coverage outcomes: `RANGE`, `MISSING_BAND`, `PENDING`, `COVERED`, `MISSING_CELL`, `SOLID_CONNECTOR`, and `UNKNOWN`. The smoke trace contains 297 SDF samples, 211 SDF probes, 22 connector results, and 15 coverage-return records. The complete replay trace has 5,226 valid JSONL rows, zero parse errors, and SHA256 `71F129B689C22BD8062D20C7A0FCD531B812ED64E6488D4049BF0D5117A43E2A`.

Because basin99 was absent, owner-specific events deeper in candidate formation, SDF coverage, overlap checks, and publication were correctly not reached; the per-tick queue and scheduler records show that absence. The smoke validates coverage-return serialization, not the live basin99 decision path.

## Reproduction artifacts and retention

- Full raw trace: [`owner99-flow.raw.jsonl`](owner99-flow.raw.jsonl), SHA256 `71F129B689C22BD8062D20C7A0FCD531B812ED64E6488D4049BF0D5117A43E2A`.
- Compact decision data: [`summary.json`](summary.json) and [`milestones.jsonl`](milestones.jsonl).
- Schema smoke: [`schema-smoke.jsonl`](schema-smoke.jsonl); run output and exact invocation are in [`execution-summary.json`](execution-summary.json), [`command.txt`](command.txt), [`stdout.txt`](stdout.txt), and [`stderr.txt`](stderr.txt).
- Diagnostic source and patches: [`rpl2_basins.diagnostic.hpp`](rpl2_basins.diagnostic.hpp), [`rpl2_basins.instrumentation.patch`](rpl2_basins.instrumentation.patch), and [`preexisting-native-probe.patch`](preexisting-native-probe.patch). Build, capture, and schema commands are retained as PowerShell scripts in this directory.
- The raw trace, metadata, and F9 are committed in this repository branch so they are remotely readable at these paths. Retention follows the repository's branch/commit retention policy; no separate expiring artifact host was used.

After capture, the project Native was restored to reference SHA256 `70E5A0797432393C0711EDCB2A0E9D85D07495560C6951F40B1AE46A0273C1CC`; `godot/.godot/extension_list.cfg` remains at its pre-run SHA256 `2F9691AB70E8EA6978B43E32E2F256C3A63425C486C8B056D8ADE5575B03F13C`. No production guard, coverage rule, budget, or water-acceptance behavior was changed. No second Human37 or GPU campaign was started. **Stop for orchestrator review.**
