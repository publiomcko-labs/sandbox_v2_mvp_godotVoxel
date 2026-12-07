# G21 wet segment 51→52: first below-ceiling edge — HOLD_ORCHESTRATOR_REVIEW

**Decision:** this selected edge is rejected by the authoritative SDF margin on the reconstructed revision-37 terrain. The proof does not stop for ceiling height, UNKNOWN, or work/cache budget. This conclusion is limited to this edge; it does not establish that the 51/52 basins have no other route.

## Source receipt and geometry

The first row of `wet-route-timeline.jsonl` (analysis commit `b4688af16f0e04b91f36aa9648df4148bcab1201`) is the 247.600000000022 s receipt at revision 37, generations 7/9. It is matched to metadata from capture commit `bef7c3cb85b56dafb111bc95e64c108fb3647fb2`. It selects origin `(103.8071, -1.943323, 44.0974)` and destination `(103.4551, -1.942423, 43.46795)` under the exact wet ceiling `-1.94132284450419 m`; the production margin is `0.001 m`. The corresponding metadata sample is index 198. The spatial owner 51 record has center `(113.9321, -1.941323, 50.8474)`, generation 7, 83,997 L, and pending local wet work.

The receipt serializes X/Z to four or five decimal places and Y to six. No higher-precision endpoint payload was present in the published timeline/metadata. Both the decimal values and a Godot `Vector3` float round-trip of those serialized values were tested. Both block at the same query (71); the SDF values differ by less than 1 μm. The 29.6 μm shortfall at that exact first adaptive sample is smaller than the worst-case endpoint rounding bound (about 0.071 mm in interpolated XZ), so its precise first-contact coordinate/value could shift. The overall edge rejection is robust to that bound: the separate straight-line preflight at `t=0.375` has SDF `-0.921863 mm`, far below both zero and the required +1 mm margin. The original, unrounded endpoint bits remain unavailable.

## Native proof

The terrain was rebuilt in a fresh diagnostic world with seed `20261119`, the original fixture (`11D16D1777B354A8BED34D5DE080CBEC6B10D371525EC527CF50AAD1BD61A1B7`), all 37 edits accepted in order, and revision 37. Geology was `earth:temperate`, cave profile `karst:natural`, stress scale 10. The hydraulic scheduler was paused before the focal; this was a geometry reconstruction, not a Human37 replay. Nine points along the edge were resident/editable at LOD0 and all nine preflight SDF samples were known at revision 37.

The native diagnostic called the production `G21WetSegment::advance` through `RevisionedVoxelProbe → RevisionCache::at`; margin remained 1 mm. The strict height limit is `ceiling - margin = -1.94232284450419 m`. Origin clearance below that limit is `1.000156 mm`; destination clearance is `0.100156 mm`; the height gate passed.

For the decimal endpoint input, adaptive sample 70 was `(103.733331093952, -1.943134386320, 43.965485687750)`, SDF `1.016913 mm` (16.913 μm above margin). Sample 71 was `(103.732776345803, -1.943132967930, 43.964493681436)`, SDF `0.970373 mm`, which is **29.627 μm below the 1 mm margin**. At that point wet-ceiling clearance after margin was still +0.810123 mm. The proof returned `BLOCKED / SDF_AT_OR_BELOW_1MM_MARGIN` after 71 authoritative SDF queries, 154 cache hits, and 225 of 280 work items in its first slice; 55 work items remained. All 71 samples were known on the resident revision-37 tile, so there was no UNKNOWN and no budget exhaustion. Since the state is BLOCKED, there was no pending cursor to resume.

The independent coarse preflight also samples SDF `-0.000006234 m` at `t=0.25` and `-0.000921863 m` at `t=0.375`. These are diagnostic straight-line samples, not calls made by the adaptive proof; the first adaptive veto remains query 71.

The exact-decimal run wrote the full trace and summary, then Godot exited `0xC0000005` during process teardown (`-1073741819`). A first run through the `Vector3` interpretation exited 0 and produced the same classification. No DLL or production source change remains in the checkout: the project Native DLL was restored to SHA256 `70E5A0797432393C0711EDCB2A0E9D85D07495560C6951F40B1AE46A0273C1CC`, and `extension_list.cfg` is `2F9691AB70E8EA6978B43E32E2F256C3A63425C486C8B056D8ADE5575B03F13C`.

## Scope and artifacts

This establishes a geometric obstruction on the selected straight edge at the captured low ceiling. It does not establish that no other connector exists, that the endpoints belong to valid operative domains, or that a basin-level connection is impossible. No wet-ceiling/margin rule, runtime budget, search state, water acceptance rule, or production behavior was altered. No new Human37, runner GPU job, or GPU campaign was started.

- `selected-receipt.json` preserves the original timeline row and its matching metadata identity.
- `segment-trace.compact.json` contains all 71 native SDF queries, 9 residency checks, the 9-point coarse preflight, slice accounting, and the `Vector3` comparison.
- `segment-trace.json` and `segment-trace-vector3.json` retain the full raw focal records; `execution-summary*.json`, stdout/stderr, command files, script, and diagnostic patch retain execution evidence.
- `native-diagnostic-full.patch` is the combined patch validated against the remote handoff checkpoint. `manifest.json` gives SHA256 hashes for the package files. Text files are UTF-8 with LF; hashes are over the exact stored bytes.

**Status: `HOLD_ORCHESTRATOR_REVIEW`.**
