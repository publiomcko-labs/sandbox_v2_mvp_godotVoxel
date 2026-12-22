# DOM8C — spill elevation causal plan

## Reuse gate
Inspected demand.hpp, discovery.hpp, frontier.hpp, boundary.hpp, mouth.hpp, extension.hpp and path.hpp at ffd6753e. Reuse DemandDiscovery fixed-ceiling reachability, DOM8A/B progressive capture, BoundaryScan/MouthScan, ExteriorRoute/SegmentProof and existing destination arbitration. Uniform Discovery minimax is diagnostic only; it cannot substitute adaptive geometry.

## Causal finding
DemandDiscovery enqueue uses first-seen and local leaf top, not persistent minimax path cost. Nevertheless, at a fixed completed ceiling, every admitted FREE leaf was reached through admitted FREE leaves below that ceiling. Progressive monotone levels preserve this reachability invariant. Do not infer historical bottleneck from queue cost. Avoid changing approved queue behavior unless a focal disproves fixed-level reachability. A proven route at a completed level gives an upper bound, not an exact minimum. A lower bound requires exclusion of every possible lower route, including unresolved mixed and unknown geometry; no-frontier alone is insufficient.

## Implementation order
1. Native causal focal: elevated saddle then descending branch, alternate lower route, progressive vs direct fixed-level reachability. Verify no downstream admission below saddle and equality at each level.
2. Add observational spill interval/evidence contract: certified source membership, exact mouth tile, exterior route at same revision/generation, explicit destination identity and semantics, maximum route elevation, conservative uncertainty. Reject unknown/mixed/search limit as proof. A connected storage basin is not automatically a sink. No arbitrary envelope boundary as outlet.
3. Reuse progressive discovery and mouth/route proof to search candidate levels; retain lowest verified upper bound; only tighten lower bound with actual exclusion proof. Distinguish inconclusive and resource exhaustion. Do not call an interval exact without proof.
4. Deterministic fixtures: irregular basin, lower competing outlet, connected basins, open slope, mixed/unknown, stale, bounded exhaustion. Then one real observational focal.
5. DOM8D handles authoritative publication and Scout integration only after separate gates.

No LINKS, stock transfer, default activation or optimization. Preserve DOM8A/B evidence; affected regressions only. Existing native APIs and prior phase components must be checked before new code.
