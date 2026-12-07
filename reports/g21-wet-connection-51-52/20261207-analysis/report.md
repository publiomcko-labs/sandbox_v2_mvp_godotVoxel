# G21 wet connection at the 51/52 spatial boundary

**Decision: HOLD_ORCHESTRATOR_REVIEW.** The first demonstrated veto is the strict wet-ceiling check on the previously connected local segment. This explains why that known path cannot be reused at the lower water level in the published 51/52 capture. The capture does not classify the first failed edge of every later 3D alternative, so this is not proof that all alternative paths are blocked by height.

## Published pending capture

Inputs: `reports/g21-owner99-recovery/20261207-flow-capture/metadata.json`, its F9 `rpl2-2026-12-07 11-25-38.json`, `milestones.jsonl`, and `owner99-flow.raw.jsonl`. Their hashes are recorded in `analysis-summary.json`. The capture reached revision 37 and the 282.75 s horizon with an exact ledger.

The owner centered at `(113.9321, 50.8474)` in XZ maps to the historical 99 region. It received 46,974 L from the adjacent owner centered at `(104.2051, 41.96795)` and 27,755 L from the western overflow. The adjacent owner maps to historical 100. The common boundary witness is `(103.4551, 43.46795)` in XZ. These spatial and feed matches identify the physical pair independently of the sequential IDs.

All 36 captured receipts from 247.60–282.75 s are `PENDING_BUDGET`, revision 37, generations 7/9, with the wet ceiling fixed at `-1.94132284450419 m`. Focuses change and the alternative/fallback counters increase monotonically; the trace does not show a reset. At the final sample it records 70 fast turns / 4,225 route probes and 587 fallback turns / 163,271 route probes (167,496 combined). No `UNKNOWN` result appears. This is resumable per-turn work: the runtime gives a 280-work slice to a fallback turn. The whole-basin survey counters are a different measure: 302,802 SDF queries and 521,848 cache hits at F9.

The receipts are sampled snapshots, not a per-turn trace. They do not include the selected alternative index, first failed edge, SDF samples for that edge, or the internal route grid cursor. `PENDING_BUDGET` alone therefore cannot classify why the 3D search did not connect before the horizon.

## One complementary Human37

Because that per-turn failure reason was missing, one original-fixture Human37 diagnostic was run: seed 20261119, 37 edits, scale 10, revision 37, horizon 282.75 s. It reached F9 with an exact ledger and the expected harness sentinel `OWNER_RECOVERY_ORIGINAL_HORIZON`; it is diagnostic evidence, not a gate PASS.

It found the same physical pair and witness under IDs 99→100. The owner's XZ center is 0.177322 m from the published 51 center; the neighbor centers differ by 0.000010 m. The route became `WET_CONNECTED` at 252.80 s using the local segment `(103.9799, -1.94090401242428, 44.13719)` → `(103.4551, -1.94090401242428, 43.46794)`, after 26 fast turns and 1,922 route probes. Its ceiling was `-1.93939811814561 m`; its path upper Y was `-1.94090401242428 m`.

The detailed per-turn arrays in this complementary metadata are empty. The diagnostic trigger compared `Basin.anchor` positions to the physical centers. In the F9, basin 99's certificate anchor XZ is `(104.2051, 41.96794)`, which is basin 100's center; it is not basin 99's physical center `(114.1049, 50.88719)`. The anchor-based predicate therefore did not arm. This run gives a useful spatial and hydraulic comparison, but it did not capture the requested per-turn SDF/event sequence. No second Human37 was run.

## First demonstrated veto

`G21WetSegment::advance` first requires both edge endpoints to be strictly below `ceiling - 1 mm`, before it calls the SDF sampler. The known segment is valid at the complementary replay's higher ceiling: after the 1 mm margin, it has 0.505894 mm of water clearance. At the published pending ceiling, the permitted height is below `-1.94232284450419 m`; the known route at `-1.94090401242428 m` is 1.418832 mm too high.

The production-header CPU focal confirms the branch: with the higher ceiling it returns `FREE` after 35 SDF calls; with the published lower ceiling it returns `BLOCKED` before any SDF call (0 calls). The ceiling drop between the two spatially matched captures is 1.924726 mm. This is a direct, reproducible rejection of the previously connected segment, not a terrain-wide proof and not a claim that every fallback candidate failed for the same reason.

## Reproduction and artifacts

Run commands are in `commands.txt`; the diagnostic harness, exact instrumentation patch, and CPU focal source/output are adjacent. `wet-route-timeline.jsonl` contains 106 compact snapshots: 36 from the published pending run, 35 from the complementary run, and 35 from the candidate10x comparison. `analysis-summary.json` anchors all input hashes and calculations. Text-file hashes use CRLF-to-LF normalization so they match the committed Git objects from Windows checkouts; the summary also retains the original Windows hashes for the raw trace and milestones. The full complementary metadata is included as `complementary-metadata.json.gz` (SHA256 `C133AC05A27933848E5D557EEC6FB67DDE1BA3E4D6E76A1478CBBBB6A82B920D`); its uncompressed source SHA256 is `ACC3A2DAB6AB6F38A577C2A15A78F7D732FA6822DCE962749CD8000F17B25A91`. The candidate10x metadata used for comparison is included as `candidate10x-metadata.json.gz` (SHA256 `D36346DBDABC2D0F28CC11DC9AF7B8860907E3B0576DECB65D8DD831B745E86E`), with its F9 copy alongside.

The diagnostic Native DLL was restored. Reference DLL SHA256: `70E5A0797432393C0711EDCB2A0E9D85D07495560C6951F40B1AE46A0273C1CC`; extension config SHA256 is unchanged at `2F9691AB70E8EA6978B43E32E2F256C3A63425C486C8B056D8ADE5575B03F13C`. Runtime reference remains `2c41c8c2d559d97b8d59ccdd126d97dd389c1d49`. No production guard, connectivity rule, merge rule, budget, or water-acceptance behavior was changed.
