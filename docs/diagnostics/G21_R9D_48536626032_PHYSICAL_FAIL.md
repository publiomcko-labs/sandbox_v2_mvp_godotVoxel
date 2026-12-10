# G21.1-R9-D — parecer pós-reexecução e falha humana

**FAIL_GATE_ORIGINAL / FAIL_HUMAN_FLOW / HOLD_ORCHESTRATOR_REVIEW.** 2026-12-10. Proprietário confirmou visualmente que água não escoa à caverna/buraco/soleira esperado. Não promover pin, DFL5 ou outras branches.

## Identidade e gates

[Action 48536626032](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48536626032) segunda tentativa: 12/13 jobs SUCCESS; 7 Core + 2 estruturais + core-verified + Native + GPU diagnóstico. Report 149181922746 FAIL pelo gate original; GPU 149170498682 encerrou exit=0, DIAGNOSTIC_NO_SILL_600S, 883.1s. Native artifact 16408366535; candidate 1d3cd00c2d1d55a264ae44be2cefb3232cc17965; DLL 13FEBAE16A52A3CECB6831BF9814DFBF7FEE66A5D402F712C6625D46E4B35943; Godot 4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3. Raw artifact 16410715487 downloaded, SHA256 25d3742ca17e26200c394ad1fb71121e3d90afedf437ada00dcd7b5d7cc9fdcb confirmed, ZIP CRC intact. Report artifact 16409128012; old interrupted artifact/report not valid for second attempt. 293 series rows, revision 37 and ledger exact with zero balance throughout, pair B112/C113 resolved throughout.

Original boundary at 282.75s: source 193229 < 193276 L by 47 L, receipt clean=true, growth=true, historical_numeric_gate=false, load_at_least_prior=false, accepted=false, physical=false, proof_mouths empty; do not relax threshold. This small load difference alone does not explain prolonged hydraulic failure.

## R8 versus R9 (same original fixture, different dynamics)

| Metric | R8 end | R9 end |
|---|---:|---:|
| Source L | 665076 | 665056 |
| B stored L | 430256 | 197411 |
| B certified capacity L | 477820 | 213167 |
| B C(sill) L | 390459 | 164522 |
| Mobile global L | 54010 | 295983 |
| B own emission L | 0 | 0 |
| B gross relay L | 0 | 338 |

B capacity 119018→163297→213167 at 343.25 and 436.1s; after 436.1, generation 10, B mass 197411, received 196253, head -1.278209221 remain invariant until 882.8s, while global mobile 15073→295983 and source 314169→665056. B has 32889 L above crest, full_storage_reserved=true. C final 97655 L, direct C→B final interface counter 1496 L, vs R8 22379 (gross counters, not net storage); C mouth g:8 INTERNAL_RETURN_INVALID, seal seen. B storage diagnostic 213167 reports g21_storage_limit, NOT actual g21_admission_limit; R9-C1 admission cap is separate. B head matches mouth flow_y+.025m within ~1.3 micrometres, strongly consistent with surcharge admission cap reached; actual admission function value not exported, do not claim exact receipt. This prevents more storage but leaves discharge unresolved.

## Causal localization

B rpl:basin:112 at X114.1049/Z50.88719. Sole remaining mouth overflow:0 accepted proof G21_SDF_INTERNAL_HYDRAULIC_DROP, sill -1.443207993m, throat (121.4799,-1.303208,48.63719), exit (121.6049,-1.303208,48.63719). Head -1.278209221m (0.165m above crest, 0.025m above throat). Minimum birth proof false. Mouth SEALED_DROP_PENDING, reason SDF_SOLID_OR_SEALED, seal CORE_BIRTH_SOLID; live_particle_block_reason NONE, wet_connection_certified true. No own birth/emission. At first observed publication 436.1s, relay 338 L in three parcels already counted; 234 L reached distinct basin 114 (center X108.8963/Y-41.23309/Z52.02221, formation 442.4s, first sampled 444.15s); 52 L reached basin 115 (X101.9594/Y-66.98974/Z78.08413, formation 447.4s, first sampled 448.15s); 52 L still mobile at end. Thus 338=234+52+52. This is finite relay of incoming parcels, not sustained discharge from B storage; no evidence that these deep receivers correspond to the visible expected cave. The prolonged detector requires a named live external link and can miss anonymous relay arrivals. Do not confuse DIAGNOSTIC_NO_SILL_600S with absence of any physical crest.

One adaptive attempt and one blocked throughout; 153 wet_band, 4 height, 1 approach_solid rejections. 3771 discharge-before-growth/pending-control observations. In rpl2_basins.hpp g21_refresh_adaptive_emission stamp suppresses repeated definite Solid for same rev/generation/pose/head delta < .01m; Unknown only has periodic retry. B head pinned by operational admission policy and generation unchanged, so no retry after failure. In g21_try_adaptive_pose inclined branch uses original horizontal direction and fixed throat; it breaks at a bend. Actual 421-point certified path turns from +X to -Z at index 390 (old exit): indices 389=(121.5799,-1.440395,48.63719), 390=(121.6049,-1.440395,48.63719), 391=(121.6049,-1.440395,48.61219). Thus inclined straight search along old direction cannot follow the right-angle exterior; plausible mechanism to test, not proven existence of a valid birth. Other search rejections are predominantly wet-band. End F10 and surface images inspected: visible depression right of B appears without discharge; no camera-space to world proof of its identity yet. 166 bounded surface receipts, none truncated; XZ surface does not certify 3D ownership of cave.

## Next authorized step to request: R9 corrective focal (R9-E)

1. Use existing revision-37 spatial focal and this raw artifact (no new prolonged campaign initially). Locate visible cave via SDF/camera mapping; use exact B waterline, crest and corner, reconstruct actual retained band and exterior route. Measure local positive clearance for full one-litre body at candidate throat/exit and compare old/current tangent. Add focal with 90-degree bent passage, upstream wet band, lower external drop and negative solid/UNKNOWN/peer controls. Distinguish real geometric infeasibility from search failure.
2. If reproduced, make local path-following recovery use individually certified contiguous approach and downstream tangent, allowing throat relocation along proven wet band; no shortcut, no crossing rock, no energy creation. Persist bounded search cursor across attempts; avoid retrying identical exhausted candidates; permit search continuation when admission cap holds head fixed. Preserve physical sill and separate relay from own emission, ensure revalidation for revisions and peer identity. Export actual g21_admission_limit separately from storage and distinguish seal reason from live head checks. No change to original load threshold.
3. Run short GCC/MSVC focals demonstrating actual debit, particle traversal and distinct downstream retention on corner fixture; verify existing R9 and R8 controls. Only then authorize a new integrated qualification; reuse matching validated CPU/Native evidence where permitted. Do not simply rerun old immutable candidate. No runtime edit or new Action during this verification; owner must authorize corrective implementation.
