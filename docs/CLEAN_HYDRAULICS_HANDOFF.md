# CURRENT — DOM8C delivery 1/3 R3: real raw solver command and physical precommit (2026-12-23)

## Accepted owner curved route and replay

Owner console at `d45c98ace96f6e9f9441523e13ed891886a50900`, `worlds/scout_certifications/dom8c_curved_route_20261223_121827_562`: authenticated prior engine/20 gates, Core 1/1, Native build, **CURVED ROUTE PIPELINE REAL PASS (23/23)**; real route 698 steps, 3804 pieces, 13 roots, 228 eligible, 922 outer free, 40 recovery supported, 360 penetration-recovery labels, 2335 outer blocked, 111 limits, 66736 classifier operations / 168849 reported total Native operations. Separate physical blocked by kind (recovery,cast,applied) = (166,0,208), physical free (982,327,237), first blocked (66,0,65). These fields overlap; zero proved blocked casts is not proof all casts are clear. FULL ROUTE GEOMETRY INCONCLUSIVE. Clean close revision/command 0 tick 166 checkpoint 1 queues/backlog 0. No authority or publication. Prior 23/23 is preserved, not DOM8C closure.

Owner attached geometry_replay.json (664387 bytes, locally computed SHA256 29dfc29d29c1bb5d996fd57d2e1e837a2b5970ee5d41dccfb6515331b713c9af; owner hash receipt not separately supplied). Online GCC replay reproduced **3804/3804** original classification records exactly, including all outer/contact/eligibility/physical/normal labels. 475 steps have raw cast vs applied endpoint separation >1e-5. Step 64 raw and applied endpoints agree and physical clearance nevertheless unproved (limit); step 65 raw endpoint (-0.45819178223609924,19.642288208007812,18.53125) vs applied (-0.45841115713119507,19.6416015625,18.53125): projection removed ~0.687 mm vertical recovery. The original applied step passes guarded negative witness; step 66 begins penetrated. New physical-only precommit proof rejects original 64 (limit) and 65 (blocked) and independently proves a strict shortened part of the step 64 actual chord from exact owner bytes. Offline proof of a shortened chord is not proof of a new actual motion. Replay tool included (Python input conversion, C++ deterministic replay), full owner raw artifact remains local/attached rather than silently modified or treated as new engine evidence. No unchanged local rerun required for this analysis.

## R3 implementation and explicit experimental decision

- Old Godot trace/production behavior preserved. New opt-in two-file exact anchored extension of the already applied motion patch, validates unchanged solver and receipt-header hashes, existing collider patch unchanged. New `geo7_trace_motion_raw` calls actual GodotPhysics through the same scoped receipt producer, with cancel-sliding projection disabled, and conservative 0.002 recovery margin (old 0.001 preserved in legacy mode; physical sphere still 0.025, existing 0.027 outer envelope, SDF guard 0.001 and all certification thresholds unchanged). This explicitly changes experimental movement input/response, not the earlier receipt or default. Increasing recovery margin does not by itself pad the distance cast or prove clearance. Actual raw preview vs actual engine call, exact raw/adjusted travel equality, collider identities and same-frame owned coverage remain required.
- Before committing any actual raw chord, use dedicated bounded 0.025 physical-sweep proof from exact registered SDF16 roots, analytic and dyadic under existing 256 operation cap; allow only positive Free. Record preview reads in same owned readset, not the ordered actual chronology. Recheck actual applied chord separately after motion, require Free, same epoch and no projection. Other existing ordered/C5/physical/contact gates remain in force. Pre/post native work charged to existing frame budget (no frame budget or deadline increase).
- If raw preview lacks physical clearance, bounded replanning in subsequent physics frames (maximum 8 attempts per step, never applies rejected movement), shortening and one candidate tangent using prospective owned contact normal only as steering. No fake collision/rest, no authorization, no preview substituting actual movement. Velocity follows the chosen actual command; existing gravity timestep and drag on actual contact preserved. If no candidate qualifies, return INCONCLUSIVE and seal/revalidate the actual committed prefix for diagnostics; actual rest gate remains failed, no certification. This is a candidate, not a demonstration the corrected controller will reach rest; real margin/mesh mismatches or insufficient actual support can still stop it. Do not certify a stalled body or lower requirements to avoid this.
- Online strict GCC focal PASS, including actual root bytes and original first penetrating example, exact replay 3804/3804, anchored patch preimage/postimage/idempotence PASS and ordinary Godot parser checks PASS for backend, guard/job and new fixtures. Custom engine build, new Native build and actual route not executed online. Local run authenticates prior 23/23 + geometry INCONCLUSIVE + editor SHA256, applies only two new engine files, incremental editor build (prior binary/source backed up), new Core and Native incremental build, actual raw solver focal, actual 25-gate route (23 previous gates plus RAW_APPLIED_PREFLIGHT_POSTCHECK and RAW_NO_APPLIED_PENETRATION). Full physical and full route geometry gates strictly separate; no claimed completion. Engine build reuse available with authenticated same-HEAD receipt. If blocked, return console/replay and preserve earlier results; no repeated unchanged engine build.

Local command from established MSVC Developer PowerShell:
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-raw-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```

Three-delivery plan unchanged: finish actual full geometry and live dependencies, then source ownership/destination/earlier storage/minimality, then final integrated budget/lifecycle qualification. No stock/publication/default Scout/DOM8D/LINKS. If the corrected actual route still fails to reach rest or has unproved pieces, solve the precise actual controller/support conflict, not relaxed clearance or a synthetic replacement trajectory.

---

# CURRENT — DOM8C delivery 1/3 R2: curved support, physical-penetration diagnosis and exact replay (2026-12-23)

## Accepted owner result and outstanding geometry

Candidate `620628150cb80646531b551fdf3e86710678ca77`, owner console `worlds/scout_certifications/dom8c_certificate_route_20261223_110614_243`: authenticated ordered 17/17 engine reuse, Core 1/1 PASS, Native build PASS, **CERTIFICATE ROUTE PIPELINE REAL PASS (20/20 gates)**, clean close revision/command 0, tick 165, checkpoint 1 and zero backlog/events. Actual unchanged 698 steps, strict free prefix 61, 3804 pieces, 13 owned/revalidated roots, 184 eligible, 777 free capsules, 0 supported, 0 recovery-supported, 28 penetration recovery, 1560 blocked outer envelopes, 1033 limits, 436241 new classifier operations / 538354 total reported Native ops. **FULL ROUTE GEOMETRY INCONCLUSIVE**. Counts describe different properties and are not all mutually exclusive. No authority, stock or publication. This is owner console evidence; original raw files not independently downloaded. Preserve 20/20 and all prior evidence, no repeat of unchanged engine build. This is not completion of delivery 1.

## R2 implementation (same three-delivery plan, criteria unchanged)

- Extend restricted affine support to a conservative curved trilinear certificate. Root-local exact polynomial Taylor expansion, mixed-term remainder bounds, capsule linear extrema and clipped root-box bounds. Guarded negative points can only reject. Positive clearance requires the whole capsule, not endpoints or samples. The outer radius 0.027, physical sphere 0.025, field guard 0.001, support reach 0.25 and normal agreement 0.999999 remain binding. Exact shared-face equality required. A curved supported/recovery result requires independent guarded physical swept-sphere clearance, continuous near support and below probe along the whole piece, upward gradient cone aligned with the actual solver contact normal across the outer enclosure and non-negative outward field change on recovery. True penetration never becomes eligible; an outer block alone is not a physical penetration. Fallback dyadic subdivision remains bounded by the original 256 classifier ops per piece, analytic work charged; no raised cap, altered trajectory, source fixture or default activation.
- For actual ordered recovery, derive normals only from the recorded owned contact pairs and consistent correction contributions, not the arbitrary motion direction. Conflicting/absent normals remain unproved; old C5/ordered physics/provenance gates unchanged.
- Track separate inner-sphere classification for every recovery, cast and applied chord; first proved physical penetration per kind, free and blocked counts, normal matches. Record exact 13-root (up to 64 in this replay diagnostic, explicit incomplete beyond) SDF16 bytes from the already owned/revalidated Native read set, not later samples. Export route pieces, normal and contact/recovery inputs, old/new labels and epoch to `geometry_replay.json`, hash it. This enables future exact offline reproduction of the geometry without repeatedly running the actual engine; no transfer of proof authority. If actual applied chords are proved penetrating, changing classification/thresholds cannot close the gate: correct actual Scout producer/controller and qualify the actual new trace, not an alternate preview or a synthetic path. Unknown/curved-unproved/limit outcomes stay inconclusive. Do not advance to DOM8D/LINKS/default activation or waive performance criteria.
- Strict GCC existing + extended Core PASS: planar and curved supported/recovery, actual physical penetration, incompatible normal, downward recovery, limit, shared-face disagreement, exact byte alias/mutation, chronology and lease cleanup. Ordinary Godot 4.8 parser PASS for modified guard/job/new fixture (not custom-engine execution). New MSVC/DLL and custom runtime required; no complete real geometry certificate claimed. New real matrix retains the 20 gates and adds PHYSICAL_PIECE_PARTITION, PHYSICAL_PENETRATION_FAIL_CLOSED, GEOMETRY_REPLAY_CAPTURE (23 total); separate FULL_ROUTE_GEOMETRY marker unchanged. Local runner authenticates prior 20/20 and INCONCLUSIVE receipt, prior Core, unchanged engine inputs and actual editor SHA256; one incremental Native build.

Local command (existing MSVC Developer PowerShell):
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-curved-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```

Return console, and attach `geometry_replay.json` with `geometry_replay.sha256.txt` if full geometry is inconclusive. Preserve all three planned delivery gates: full actual geometry + live exact dependencies; source/destination/earlier storage/minimality with joint lifetime; final integrated and budget/lifecycle qualification. No further repeated local runs for purely mathematical classifier work where exact replay suffices.

---

# CURRENT — DOM8C delivery 1/3: ordered capsule and exact dependency pipeline candidate (2026-12-23)

## Accepted owner ordered route (preserve)

Owner console report for candidate `3e8bba595955014c30fea807508c8703009123fc`, evidence `worlds/scout_certifications/dom8c_ordered_route_20261223_095451_296`: Native DLL reused from authenticated swept 14/14; original collider producer verified applied; four motion source files patched; incremental custom Windows Godot engine build PASS; receipt focal PASS; actual GodotPhysics overlapping-body recovery focal PASS; **ORDERED ROUTE CANDIDATE REAL FULL PASS (17/17)**. 698 actual steps, 2408 ordered recovery transforms, 2534 corrections, 3804 ordered pieces, 120 historical clear / 3684 unresolved, 602 recovery-unresolved steps, 391 contacts/support candidates, 199 projected-no-hit, 2 collider requests / 4 waits, 102113 previous Native ops, strict free prefix 61 points. No authorization/certification/stock/publication; drain and clean checkpoint revision 0 command 0 tick 164 checkpoint 1 no backlog/events. Console evidence received, underlying owner files must be authenticated by reuse script. Do not repeat the approved engine build or ordered focals.

## Three-delivery plan (criteria unchanged)

1. Ordered independent geometry and owned exact dependency verification, including supported/recovery pieces. In progress: this candidate introduces the bounded native pipeline and real receipt consumption; complete physical eligibility is still mandatory.
2. Source ownership independent of connectivity, certified chronological exclusion of earlier natural storage, destination basin proof, lower/upper minimum and pinned declaration provenance, using an actually complete current route and jointly retained dependencies. Not implemented by this commit.
3. Integrated positive and negative matrices, actual edit/stream invalidation, lifecycle/drain, authenticated evidence and existing frame/operation/memory/time criteria. No DOM8D/LINKS/default activation or water authority until all mandatory gates are satisfied.

## Candidate implementation

New Native ordered capsule classifier uses conservative adaptive dyadic trilinear bounds, the existing 0.027 outer radius and 0.001 field guard, closed capsule/box separation and strict intersection witnesses. Exact common affine support allows a separate supported/monotone recovery classification only when the actual 0.025 physical sphere has guarded clearance, the padded shell contains only that one plane, a near upward support is independently proved and the actual solver contact normal agrees. This is not a reduced radius for free clearance. True penetration recovery never qualifies. Curved contact/recovery, missing normal, unknown geometry, resource limits and non-proved pieces remain unresolved, including when the raw Scout reaches rest. This restricted sufficient proof is not evidence of universal curved support.

Every piece is classified in actual solver chronological order (recovery, returned cast, actual node chord), matching anchors. Exact SDF16 bytes are registered before live capture using current GEO7 owned-read and dependency machinery; contradictory bytes including decoded aliases reject. Native bounds: 8192 pieces, 32768 roots, 256 classifier operations per piece; no silent truncation. All read roots revalidated incrementally by revision/generation and exact bytes; retire/drain on success, stale, cancel, close or orphan. The result returned after retirement is observational only, not a transferable live proof/authority. A later joined route/destination proof must retain/revalidate this read set through its decision; no authority is inferred from this diagnostic summary. Actual terrain collider before/after matching, historical C5 labels and strict free prefix unchanged. New path requires explicit opt-in environment variable; default behavior unchanged. Charge observed Native classifier work to existing frame scheduler (performance certification remains pending). Old matrices remain unchanged.

Online strict GCC Core PASS (positive free, supported, monotone supported recovery; curved free/blocked, penetration, normal mismatch, budget limit, raw byte alias/mutation, generation-only stale, invalid chronology, release failure and drain). Ordinary Godot 4.8 parser checks PASS for guarded job, collider guard, real fixture; geometry script parser checked with custom API stand-ins only. Actual Native Windows build, custom Godot runtime and all physical eligibility still pending. Real matrix keeps all 17 ordered gates and adds 3 pipeline gates: NATIVE_ROUTE_DEPENDENCIES, FAIL_CLOSED_ROUTE_GEOMETRY, CERTIFICATE_CANCEL_DRAIN. Independent FULL_ROUTE_GEOMETRY marker remains INCONCLUSIVE unless every piece qualifies. A pipeline 20/20 is not delivery 1 closure or DOM8C certification. No criteria waived.

Local command (existing MSVC Developer PowerShell):
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-certificate-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```
Authenticates exact prior ordered 17/17, engine builder and focal receipts plus editor SHA256 and unchanged engine/extension API inputs; builds new Native incrementally, runs new Core and real matrix. Evidence default points to owner ordered receipt above. Preserve both pipeline and geometry verdicts. If geometry inconclusive, use per-piece native labels to finish physical recovery/support proof before promoting the route; no endpoint/preview substitution or fabricated authorization.

---

# CURRENT — DOM8C actual ordered solver recovery observation candidate (2026-12-23)

## Accepted owner swept-route result (preserve)

Candidate `469958208bb11015fc55b0929a00eb2c0437d00f` owner evidence `worlds/scout_certifications/dom8c_swept_route_20261223_094250_573`: authenticated prior engine 15/15 and Core 1/1, Native DLL SHA256 reuse, custom Godot 4.7.2 enclosure focal PASS, **real swept route 14/14 PASS**. Real actual rest at 698 steps, all 698 observed, 60 independent free observations, 391 actual contact steps and 391 support candidates, 602 unresolved-recovery steps, first unresolved 61 / prefix 61 points, 199 projected no-hit steps, 2 collider requests, peak 2 blocks, 4 waits, 15411 Native ops. No authorization, certification or publication; final drain PASS and clean close revision/command 0, tick 129, checkpoint 1, no backlog/events. These are owner console results, not independently retrieved artifact files. Projection is demonstrably present; exact cause at the earlier failed step 245 was not independently recorded. Do not repeat approved campaigns or rebuild the Native DLL.

## Next implemented cohesive slice: ordered GodotPhysics producer and consumer

The prior endpoint/box witness cannot expose the internal actual solver recovery. New exact source patch targets pinned Godot `ed1daf0bf001b61586d9930840f2f1394092c079` (three existing files plus one added header). Original normalized source hashes, exact line hunks, postimage hashes, LF/CRLF-only canonicalization, preflight for all files and backup/rollback. Existing Voxel Tools producer patch remains untouched and must be verified applied. Online patch preflight, CRLF application, idempotence and corrupted-postimage rejection PASS using downloaded pinned source; custom Windows editor build is still pending.

- New opt-in PhysicsBody3D method calls the **same** move_and_collide implementation (same gravity/motion/drag/safe margin/max_collisions; default runtime unchanged). Scoped stack receipt targets actual body RID on synchronous GodotPhysics solver thread, fails closed for uninstrumented backend/thread or incomplete/overflow receipts. Records up to four actual internal recovery transforms and up to 128 correction contributions, actual contact-pair points, body RID and shape index, delta and accumulated correction, including replacement of full callback contact slots (original callback remains responsible for selection). Zero-net attempted recovery remains represented. Separately records safe/unsafe cast query positions/fractions, raw returned travel, adjusted travel and final node transform. Unsafe probes and internal virtual recovery are not falsely represented as actual applied node moves.
- Preview and actual traced call must agree (identity, frame, motion, chronology, all correction contributors and transforms, raw/adjusted motion, final contact). Existing raw Godot query and high-level preview checked independently. Every observed recovery point, correction pair, cast query and applied endpoint included in collider enclosure before the real move; actual before/after fresh collider receipts unchanged, with the actual PhysicsServer shape RID readback for each correction and final contact. Fail closed on any mismatch, missing receipt, uncovered point, change of epoch or capacity. All previous contact SDF, storage guard, cursor/rest and drain criteria stay binding. No repeated actual motion or substituted preview.
- Each chronological recovery piece, returned cast and separately applied node chord classified with existing independent owner SDF16/C5 envelope; recovery/contact cannot become positive free segments from endpoint agreement. Bounded route ledger (8192 pieces, pairs plus step/kind/clear labels) kept separately from raw trajectory, no silent truncation; checked for chronology and matching actual trace anchors. Existing scheduler/time accounting retained; no performance certification. Full independent supported/recovery swept-sphere clearance (not just observing and classifying the ordered pieces), dependency/lease integration, source owner/exclusion and global route/minimality/budget closure remain mandatory. No hydraulic authority gained.
- Focal receipt replay executed PASS in ordinary Godot 4.8: real PhysicsServer shape identity and rejection of missing corrections, changed frame, wrong shape index, altered correction and displacement. Parser checks PASS for new consumer, guarded backend/job and fixtures. New custom-engine focal uses actual overlapping sphere/plane motion to obtain nonempty actual recovery receipt; must pass locally. Real route matrix retains the original 14 gates and adds three: ORDERED_ALL_STEPS, RECOVERY_LEDGER_OWNED, ORDERED_C5_CLASSIFICATION. Prior scripts and native source unchanged. This is a candidate, not a completed supported-path proof or DOM8C closure.

Local command from project root (existing MSVC Developer PowerShell):
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-ordered-route.ps1 `
    -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe" `
    -VoxelModule "..\godot_geo7\godot\modules\voxel"
```
Runner authenticates exact prior 14/14 source and DLL/editor hashes, checks prior collider source, applies only four-file motion patch, backs up editor and source, incremental editor build using existing MSVC/SCons -j8, reuses Native DLL, executes receipt and actual solver focals then new real matrix. No cold build/Native build/historical campaigns. Expected `DOM8C ORDERED ROUTE CANDIDATE REAL FULL PASS (17/17 gates)`. If needed, same-HEAD authenticated build reuse is explicit. Preserve all prior passing evidence; no criteria relaxation and no DOM8D/LINKS/default activation. Full supported/contact proof and earlier-natural-storage exclusion still required after this producer/consumer gate.

---

# CURRENT — DOM8C swept-route focal recovery (2026-12-23)

## Owner result at `8f5ee4ddccdb5019a49507c8e41f010fba11378b`

Evidence: `worlds/scout_certifications/dom8c_swept_route_20261223_093305_330`. Engine reuse authenticated (prior 15/15), swept Core 1/1 PASS, Native incremental build PASS. Real matrix **FAIL**, 13/14 gates passed. Actual raw route terminated UNKNOWN after 245 observed steps: clear 60, contact 101, unresolved recovery 149, support candidates 101, first unresolved step 61, prefix 61 points, requests 2, peak box 2, waits 4, Native charged ops 5212. COLLIDER_ALL_STEPS, STRICT_FREE_PREFIX, CONTACT_NOT_CLEAR, NO_AUTHORITY and FINAL_DRAIN PASS; ACTUAL_REST FAIL. Clean close revision 0, command 0, completed tick 73, checkpoint 1, backlog/queued events 0. Owner console only; raw artifact receipts not downloaded independently. No certification, no publication, no DOM8C closure.

## Focal recovery candidate

The previous result did not record the branch of UNKNOWN; the exact cause at step 245 is not established. Two concrete enclosure defects identified and corrected, independently of whether either caused that particular failure:

- Actual Godot `ed1daf0bf` PhysicsBody3D::move_and_collide can project raw travel onto original motion even without a reported hit. The projected endpoint can exceed the prior hull on one axis. Include raw and projected alternatives before requesting/rechecking every collider block; confirm actual no-hit travel matches an alternative within the unchanged EPS; hit travel and contact remain subject to preview/RID agreement. Actual path recovery is still not certified by endpoint alternatives.
- Convert world-local bounds to integer voxel positions using outward floor, including the upper boundary neighbor, before Voxel Tools mesh-block mapping. No implicit truncation at negative fractional coordinates. Preview and real move derive next velocity using the exact same arithmetic. No gravity/drag/rest criterion/step limit change.
- Record explicit failing guard stage, step, frame, bounded identity or geometry details (including lost/stale tickets, transport bounds, preview/contact mismatch and coverage). Preserve the legacy SDF contact consistency and storage gate; print their detail on failure as well. Never replace an admitted failed ticket, relax EPS, accept uncovered movement, or promote contact or possible recovery to a positive continuous prefix. Additional observation is diagnostic, not a hydraulic certificate.
- Added independent GDScript focal for a genuine projection-outside-old-hull counterexample, zero motion, tiny motion and signed voxel boundary rounding. PASS executed in official Godot 4.8; parser checks PASS for guard/backend/job/real fixture. Exact custom Godot real rerun remains pending. No C++/Native/engine inputs changed. All previous case criteria remain, including ACTUAL_REST and 14/14 matrix; a new focal must pass first.

Run from project root:
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-swept-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```

The runner defaults to the owner evidence above for authenticated Core/executable/DLL reuse (exact ancestral source, identical inputs, Core markers and executable SHA256, DLL and engine SHA256 and prior functional runtime marker). Previous engine receipt is independently checked as before. No repeated build or Core execution when receipts match. Run new cheap enclosure focal and full unchanged real matrix; only when all 14 gates pass is the route candidate PASS. If the real route still fails, retain the precise new failure line for causal recovery; do not declare closure or weaken gates. Remaining ordered supported-contact/recovery proof, dependency/lease integration and independent route/destination/minimality closure remain mandatory under the prior handoff.

---

# CURRENT — DOM8C collider-integrated Scout swept-route candidate (2026-12-23)

## Owner collider-engine result — preserve the completed gate

Owner console at project candidate `e1ffd0b9fad59309766a9ecbb3374d3c8984d418`: evidence `worlds/scout_certifications/dom8c_collider_engine_20261223_084307_721`. Prior basin-route Native DLL authenticated/reused; exact patch preflight and application 15/15 files; incremental Windows editor MSVC/SCons -j8 build PASS; real engine matrix PASS, **15/15 gates**. CURRENT SHAPE actual ray/sphere body RID, wrong request rejected, missing box rejected, explicit empty and two-block box CURRENT, configuration stale, two real deferred installs, real edit stale, streaming stale, release/drain and no authority. Clean close revision 1, command 1, tick 93, checkpoint 1, backlog/queued events 0. This is an owner-reported PASS (console supplied); raw engine binary and receipt files are not independently downloaded in this turn. Do not rerun the prior campaign. Next runner authenticates receipt source, build and matrix verdict, ancestry, unchanged engine inputs and actual editor SHA256 before reuse.

## Implemented next cohesive slice — actual Scout collider + independent C5 envelope

- Opt-in unpublished spill observation only (`HYD_SCOUT_DOM8C_COLLIDER_TRACE=1`), default runtime/stock/publication semantics unchanged. Request fresh LOD0 collider provenance for every mesh block in the observed motion enclosure; no step while pending. Bounded 125 retained requests, at most one new request per physics frame; an admitted lost/stale ticket is not replaced. Verify actual epoch, frame, body/shape RID or explicit empty, identity before and after actual motion; reject mismatching collision RID/contact/normal and uncovered endpoint. Release on finish/cancel/tree exit. Existing deadline and motion budget accounting retained.
- Preview the actual Godot motion query and compare actual displacement/contact, include intended motion, reported raw travel and net recovery, preview and contact in the observed enclosure. Initial expanded-sphere overlap and nonzero net recovery prevent positive free-flight classification. **Godot's hidden iterative solver recovery is not certified**: net displacement and endpoint agreement cannot represent that full path. Contact, overlap, possible recovery and unproved C5 envelopes are not admitted to the continuous positive prefix. Raw contact/route/rest remain non-authoritative diagnostics.
- Added bounded independent native C5 swept-volume diagnostic using immutable live SDF16 owner capture, outward tick rounding and existing envelope/support proofs; no supplied caller geometry or authority. Native support is candidate only; full supported-path/recovery proof remains required. Positive prefix stops at first unresolved step; raw trace remains separate. No new stock, owner, storage exclusion or transfer publication. No assertion of a complete swept route certificate.
- New deterministic Core controls for positive free envelope, contact/recovery denial, revision mismatch, missing data, invalid endpoint, budget exhaustion and independent support candidate. Strict GCC C++20 -Wall -Wextra -Werror PASS. Official Godot 4.8 parser PASS for new guard, hybrid job, backend and real fixture; custom engine/GDExtension build and actual real matrix still pending. Native binding and custom geometry capture are new candidate inputs, not an approved binary. No performance certification claimed.
- New real runner requires authenticated engine evidence, builds only the new Core and Native incrementally, selects the same retained real spill tile, attempts actual rest with collider receipts for every observed step, positive contiguous free prefix, rejection of contact as free, no authority and final drain. Prior basin and provenance matrices unchanged. Runtime failure or timeout remains a failure, not a lower gate.

Run locally from project root in the existing MSVC Developer PowerShell:
```powershell
git fetch origin
git merge --ff-only origin/exp/v3-clean-hydraulics
.\scripts\dom8c-swept-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```

Expected candidate marker `DOM8C SWEPT ROUTE CANDIDATE REAL FULL PASS (14/14 gates)`. This is not DOM8C closure. After real result, complete the explicit ordered supported-contact/recovery motion proof (including any unexposed solver motion), native dependency/lease integration and independent route/destination/minimality closure gates under the existing handoff criteria. Preserve the previous passes, do not change procedures or loosen any acceptance criteria. Implementation first, measured improvement afterward without waiving original gates.

---

# CURRENT — DOM8C actual Voxel Tools collider producer candidate (2026-12-23)

Verified project documentation base `2f171db514bea4b0505652b1463d6961d2405838`. Received owner ZIP `dom8c_engine_inventory_20261223_082042_774.zip` (received SHA256 `a9d27f8dd57d592785e6d29ece4d94d2a2b6ba33dbfe0ae8fbca679a79fe95a1`). Inventory reports actual module HEAD `2ac9f5f8a8219bf499314cc0fad54ffc47df908f`, six tracked GEO-7 custom modifications, one added GEO-7 journal, and actual editor SHA256 `D72A0DF0695AD5FEC533D3DE8FAAAFB5661005D951FA7D30E8374393A15F8BA0`. Checked all 47 reconstructed/collected source files against inventory SHA256, including upstream voxel_data_grid.h reconstructed with exact recorded CRLF bytes and the existing journal independently reconstructed from project source with exact recorded SHA256. The ZIP has been received and checked internally, but executable bytes and owner Core raw receipts have not been independently retrieved.

## Actual engine implementation candidate
- Fifteen exact pre/post-image file changes in `engine/geo7/collider_engine_patch.json`, applied by `engine/geo7/apply_collider.py` only against the observed custom module state (including existing journal and map-file hashes). No overwriting of the existing GEO-7 changes, fuzzy hunks, or unapproved checkout updates. The applicator preflights every file before changing any, makes an original source backup and verifies postimages; reapplication only accepts already-exact postimages. Tested isolated exact-image reconstruction, idempotent verification, and corrupt postimage rejection online.
- Actual LOD0 asynchronous mesh request carries a distinct one-shot ticket through padded input selection and CPU copy. Complete cached data only, before/after storage/edit/config epochs; retain the exact used-channel values and depths in the actual mesher input buffer and transport with the actual output. Reject unsupported generator fallback, GPU, missing pad, outdated/newer ticket or changed epoch. Diagnostic bounded set (125 records, conservative 64 MiB global retained capture allocation cap); no automatic remeshing or default activation.
- Separate edit epoch guards in VoxelData write APIs and actual VoxelDataGrid write lock lifetime, including async grid operations; configuration setters/resource change signals, stream/world/transform and reset paths invalidate receipts. Core contract is preserved, engine copy differs only in journal include path.
- Main-thread output carries the receipt into immediate or actual deferred collision install; explicit empty is tied to mesher output, not missing map entry. Diagnostic explicit-empty removes any old body before recording, and current observation excludes pending engine main-thread removal tasks. Correct parent transform is applied after deferred shape creation. Actual body/shape RID, world, layer/mask, transform, and later physics frame read back from PhysicsServer; exact padded bytes are rechecked against live LOD0 data under the real spatial/map locks. Godot does not expose a general shape-disabled getter, so the body wrapper's actual enable calls are tracked and positive shape membership is independently checked with real ray and sphere body IDs. No false claim of direct disabled-bit readback.
- Explicit diagnostic APIs request/observe/release, current block-box coverage uses unchanged Core cover_lod0_box plus actual per-block query. Requires collision_lod_count=1 and rejects active overlapping coarse bodies, missing receipts, changed epoch or unresolved delayed installation. This is collider producer qualification only; CURRENT never sets authorized or certified. No Scout motion/stock/transport behavior activated or changed.
- Candidate scenario contains 15 gates: engine API, real terrain, current actual shape and body RID via ray/sphere, wrong request, missing box, explicit empty, two-block coverage, configuration stale, deferred installation, actual edit stale, actual stream generation stale, release/drain and no authority. Existing fixture and previous Native DLL; no Native rebuild or previous campaign. It does not yet certify the continuous intended/actual swept-sphere recovery enclosure along the full route, nor prove global source identity, storage exclusion or budget/closure criteria.
- Online: exact patch pre/post and corruption rejection PASS; unchanged Core GCC strict PASS (prior owner MSVC 1/1 preserved); official Godot 4.8 script syntax PASS. The complete custom Godot C++ source/toolchain and executable cannot be compiled or run online from this inventory alone. Native C++ compile, MSVC engine link, actual runtime and PowerShell runner are pending owner validation. Do not mark any new real gate as passed from this preflight.

## Next owner action — actual engine integration
Run in initialized MSVC Developer PowerShell, after closing Godot:
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-collider-engine.ps1 `
    -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe" `
    -VoxelModule "..\godot_geo7\godot\modules\voxel"
```
Runner authenticates original basin-route 16/16 receipt and existing DLL SHA256, checks the exact source patch and inventoried pre-build editor SHA256, backs up original source/editor, and performs one incremental Godot engine build in the existing checkout (default historical MSVC editor platform=windows target=editor -j8; supply -SConsArgs with the existing build flags if different). No cold build or Native DLL build. Optional -PrepareOnly applies/checks the patch without a build. An existing candidate build may only be reused using its authenticated same-HEAD -ReuseBuildEvidence. The runtime must produce DOM8C COLLIDER ENGINE CANDIDATE REAL FULL PASS (15/15 gates) and clean close; output/logs and hashes retained in evidence. Preserve original owner evidence and all previous accepted criteria; recover only affected gates on failure. Next connect these actual receipts to full intended/actual swept/recovery C5 proof, then complete source ownership and earlier natural-storage chronology/exclusion, and actual shared-budget closure. DOM8C remains open; no DOM8D/LINKS/transfer/publication/default activation.

---

# CURRENT — DOM8C collider provenance Core owner PASS; exact-source inventory collected (2026-12-23)

Repository HEAD verified before this documentation update: `906ea146749e56ea204f6720ea7c842707f02d19`. Owner reported:
- `worlds/scout_certifications/dom8c_collider_contract_20261223_082040_440`: DOM8C COLLIDER PROVENANCE CORE PASS; DOM8C COLLIDER CONTRACT CORE FULL PASS (1/1), local MSVC.
- `worlds/scout_certifications/dom8c_engine_inventory_20261223_082042_774`: DOM8C ENGINE INVENTORY COLLECTED (not a collider certificate).
- Inventory package: `worlds/scout_certifications/dom8c_engine_inventory_20261223_082042_774.zip`. Owner supplied console, not the raw receipts, ZIP or SHA256 sidecar; independent source verification remains pending.

The standalone Core candidate now has reported GCC and MSVC PASS. Retain prior scoped basin-route Core 2/2 and actual 16/16, and all previous accepted receipts. No need to rerun this Core or inventory absent changes.

## Immediate prerequisite and next implementation
Obtain the already-generated ZIP and, if available, its `.sha256.txt` receipt from the owner. Review exact module files, local differences, pinned comparisons and executable identity. Implement the actual producer/consumer hooks from this source: asynchronous padded input selection/copy identity, output propagation (including deferred and explicit empty), installed shape and later physics readback, fail-closed invalidation and full swept-volume coverage. Preserve existing C5, GEO-7 and DOM contracts. Do not presume public upstream is identical to the owner's custom engine. The source inventory is not evidence of actual collider freshness.

No change to implementation, development procedures, budgets, tests, authorization, or closing criteria in this documentation update. DOM8C remains open; full source identity, natural-storage exclusion, real contact/recovery and budget/closure criteria are still binding. DOM8D/LINKS/transfer/publication/default activation remain blocked.

---

# CURRENT — DOM8C basin-route R2 owner PASS; collider provenance Core candidate (2026-12-22)

Verified repository base `1961d234fad59dd28f798baad5d82ba18dfff49c`. Owner supplied the console for `worlds/scout_certifications/dom8c_basin_route_20261222_231536_153` at the intended R2 candidate. Raw owner receipt files have not been independently retrieved online.

## R2 owner evidence — scoped basin-route acceptance
- Original chronology Core reused 1/1, new dispatch Core PASS, aggregate 2/2. Positive capacity 4266601 ml, 75 exact live reads, dispatch counts 46535/803/424 at budgets 1/64/256; open cases one call at budgets 1 and 64. Preserve original receipt and all previously accepted campaigns.
- Real Godot matrix FULL PASS (16/16): all eight setup/identity gates, OPEN_SOURCE_NOT_OWNER, SOURCE_DRAIN, ACTUAL_CONTACT_REST, NATIVE_BASIN_ROUTE, INDEPENDENT_REST_AGREEMENT, NO_AUTHORITY, BASIN_LEASE_DRAIN, FINAL_DRAIN. Actual open source INCONCLUSIVE with zero capacity and roots, one shell rejection, one dispatch and 256 charged ops. No ownership established.
- Actual trajectory SPILL_REST_CANDIDATE in 698 steps, 16 contact records, eight distinct nominations processed; six positive, two inconclusive shell-rejected. Maximum local candidate capacity 11413574 ml; exact rest native and independent witness agree at 281738 ml. COMPONENT_OVERLAP with natural_basin_ready=false, natural_storage_exclusion=false, authorized=false and certified=false. 520 roots, 3211 assessment dispatches and 464761 charged ops. Candidate is neither global ownership nor exclusion of all earlier possible storage. Clean close, terrain_revision=0, last_command=0, completed_tick=468; zero queued events/backlog.
- The R2 timeout recovery is demonstrated in the scoped scenario. Do not rerun its accepted gates absent affected dependencies. This is not a budget/performance certificate or DOM8C closure.

## Next implementation — exact collider provenance
Existing GEO-7 storage journal/generation identifies readable data, not necessarily the immutable input consumed by an asynchronous mesher or the physics shape currently active. Existing Godot trajectory contact is not enough to prove fresh collision geometry; the safe margin and recovery also need continuous C5-compatible swept validation.

Public upstream Voxel Tools reviewed at pinned `2ac9f5f8a8219bf499314cc0fad54ffc47df908f` (not assumed identical to the owner's customized engine):
- `terrain/variable_lod/voxel_lod_terrain_update_task.cpp` selects the padded task blocks and `meshers/mesh_block_task.cpp` gathers/copies CPU meshing input, builds mesh and publishes BlockMeshOutput. Capture the real selection and immutable bytes under stable edit/storage identity, including padding. Unsupported generator/GPU/other LOD routes must be inconclusive until proven.
- `terrain/variable_lod/voxel_lod_terrain.cpp` updates collision_loaded before actual installation; has immediate and deferred collision shape paths, plus an empty-mesh branch that can delete the block. Carry provenance into the actual deferred/install path, retain a positive explicit-empty marker rather than treating missing blocks as empty; invalidate on edit, stream, collision disable/removal/config changes and competing active LOD.
- `terrain/voxel_mesh_block.cpp` installs the actual static body shape. Read back actual body/shape/world/transform/layer and enabled state only after a later physics synchronization. Cover all blocks intersecting the conservative swept enclosure, require exclusive LOD0; do not substitute mesh-loaded state or current generation for installed geometry. Reuse existing C5 continuous evidence to address the actual sphere sweep and recovery separately.

This delivery implements an independent C++20 producer/consumer state contract in `engine/geo7/collider_provenance.hpp`, with request/selection/copy/output/deferred/install/physics-observation stages, GEO journal and edit/config epochs, explicit empty vs shape, exact-live-input callback, invalidation, and bounded exclusive-LOD0 box coverage. Strict GCC focal PASS (`-Wall -Wextra -Werror -pedantic`) in the online environment. It is a fail-closed Core contract only: actual Voxel Tools hooks, live byte validator and PhysicsServer readback are not yet wired; no source/Scout default activation, hydraulic authority, or change to acceptance thresholds.

The actual custom Voxel Tools source used by the owner is outside this project repository. The inventory runner now compares 24 critical upstream Git blob IDs against raw local files, copies full source of those files and matched pipeline files (including edition), records local hashes/diff and executable SHA256, and packages the capture as a local ZIP. A mismatch (including checkout line endings) is diagnostic, not proof of correctness or permission to overwrite local source. No engine rebuild or upload.

## Next owner action
In initialized MSVC Developer PowerShell, update only this branch, run the new Core focal and collect the exact local module inventory:
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-collider-contract.ps1 `
    -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe" `
    -VoxelModule "..\godot_geo7\godot\modules\voxel"
```
Adjust VoxelModule to the actual module source directory if necessary. Expected DOM8C COLLIDER CONTRACT CORE FULL PASS (1/1), followed by DOM8C ENGINE INVENTORY COLLECTED and INVENTORY_ZIP. Return the console and attach the ZIP (and SHA256 receipt if available) for exact-source implementation. MSVC run and inventory script not exercised online. No prior accepted campaign or Native/engine rebuild in this command. Next use the actual captured engine source to implement and validate the selection/copy/install/empty/physics stage hooks and actual swept-contact coverage, including negative edit/stream/config and deferred cases. Complete source identity, global chronology/natural-storage exclusion, real budget evidence and all historical binding closure criteria remain pending. DOM8D/LINKS/transfer/publication/default activation remain blocked.

---

# CURRENT — DOM8C basin-route recovery R2: shell-first rejection (2026-12-22)

Owner R1 run `worlds/scout_certifications/dom8c_basin_route_20261222_220133_276` at intended HEAD `c5fb371ac68c17f272fdfec4b6a154f897c91398`: reused chronology Core 1/1, new dispatch Core PASS, aggregate 2/2; original exact capacity 4266601 ml and 75 live reads preserved. Eight real setup/identity gates PASS, OPEN_SOURCE_NOT_OWNER PASS (INCONCLUSIVE, processed 1, zero roots/capacity/authority; 3303 dispatches and 48033 charged operations), SOURCE_DRAIN PASS. Actual cursor admitted (valid signed ID, SUBMITTED). Route timed out at existing 120 s limit with phase PROVING, 48452 dispatches, 767975 charged ops, 3/8 nominations processed, one positive local basin 11413574 ml, two inconclusive, 233 owned roots, no final rest capacity and no authority. ACTUAL_CONTACT_REST/NATIVE_BASIN_ROUTE/INDEPENDENT_REST_AGREEMENT/NO_AUTHORITY FAIL because the cursor did not deliver a completed observation. BASIN_LEASE_DRAIN, FINAL_DRAIN and V3_RUNTIME_CLEAN_CLOSE_PASS. Matrix FAIL exit=0. This is owner console evidence, not independently retrieved raw files. Source timeout recovery and resource cleanup established in this run; route proof still pending.

## R2 causal implementation
- The independent positive-basin contract already requires a SolidShellProof of all sides and bottom below the reference level. The previous order expanded/counted the volume even when the required shell could not pass. Run that same existing shell classifier first on the exact owned immutable capture, cooperatively and under the existing 1000 us snapshot allowance. A known non-solid/mixed shell returns INCONCLUSIVE, retains the conservative possible-storage nomination and never becomes clearance/ownership. Unavailable shell data is UNKNOWN; epoch changes remain STALE. No positive proof or hydraulic bound is inferred from preflight. Only a passing shell constructs the original IncrementalProbe, which still performs the full discovery, positive capacity, shell, export and live exact-field checks unchanged. The preflight copy is released on transfer to the probe; no expanded resource limits.
- Use the scheduler's existing 256-op worker cap for immutable basin work when the existing >=1400 us margin is present; cap live verification to one read per native call and charge it singly rather than consuming the full immutable batch for one read. Report current basin phase and count of shell rejections; keep all existing 16 real gates, source/route deadlines, operation/time caps, cleanup and no authority. This is removal of avoidable work on the functional path, not performance qualification.
- GCC 14.2 C++20 affected dispatch focal PASS: same 4266601 ml and 75 exact live reads, at most one live read per dispatch, positive budget 1/64/256 call counts 46535/803/258 in this run. Open synthetic fixture, previously 64745 calls at budget 1 and 1012 (online R1) at budget64, now rejects in a single call at both budgets with zero live reads; missing shell data UNKNOWN and stale/contradictory controls fail closed. Original independent basin focal GCC PASS budgets 1/17/4096 as affected compatibility check. Official Godot 4.8 modified driver syntax PASS. These are synthetic results, not a claim of actual custom Godot completion or strict MSVC/native/performance PASS.

## Next owner action
The previous chronology focal is still unchanged. Reuse its original owner receipt, compile only the affected dispatch focal, do one incremental Native build and the same 16-gate real scenario:
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-basin-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe" -ReuseEvidence ".\worlds\scout_certifications\dom8c_basin_route_20261222_213825_837"
```
Preserve failed R1 receipt and all historical approved tests; no broadened campaign. If still failing, inspect current phase/candidate counts and diagnose targeted remaining work rather than raising deadlines or caps. Full actual collider freshness, swept contact/recovery, complete source identity and natural-storage exclusion remain binding; DOM8D/LINKS/transfer/publication/default activation remain blocked.

---

# CURRENT — DOM8C basin-route dispatch recovery R1 (2026-12-22)

Owner run at intended candidate `225119181fc236ac6e1419b75704cd0e490ea225`, receipt `worlds/scout_certifications/dom8c_basin_route_20261222_213825_837`: Core 1/1 PASS; Native DLL built and actual Godot launched. Eight setup/identity gates PASS (A1, BEGIN, GROWTH_RETAINED, LEVEL_READY, CHAIN_EXPANDED, UNPROVED_TARGET, NO_PUBLICATION, REAL_TILE). First actual failure was SOURCE_BASIN TIMEOUT at existing 60 s scenario deadline; OPEN_SOURCE_NOT_OWNER FAIL, SOURCE_DRAIN FAIL. Rest case admission was RUNTIME_BUSY_OR_DISABLED because the cancelled assessment had not drained; subsequent ACTUAL_CONTACT_REST, NATIVE_BASIN_ROUTE, INDEPENDENT_REST_AGREEMENT and NO_AUTHORITY were not independently exercised. BASIN_LEASE_DRAIN, FINAL_DRAIN and V3_RUNTIME_CLEAN_CLOSE_PASS observed, matrix FAIL exit=0. Owner-reported console only; original raw files not retrieved independently online. Do not repeat the already passed chronology Core focal.

## Causal correction
- The driver dispatched exactly one operation per rendered frame irrespective of the scheduler's actual remaining time/ops. The independent probe may require tens of thousands of operations. Use the existing assigned budget within its elapsed-time allowance; cap immutable discovery/export slices at 64 ops when at least 1400 us remain (probe's existing 1000 us time cap), otherwise use single operations, stop before 300 us remain. Charge the whole requested batch conservatively. No increase to the shared 2000 us/4096 ops, 256 worker cap, probe limits, 60 s source deadline or 120 s route deadline. Native caps live GEO reads to one per basin dispatch even with a larger snapshot slice; separate export completion from live verification so the same slice is not spent twice. Epoch, exact bytes, existing shell/capacity and unknown/authorization guards unchanged.
- The test's timeout remains a FAIL, but it now cooperatively cancels, drains and consumes within the existing 30 s cleanup allowance before independent rest admission; no busy session is considered ready. Added progress/dispatch accounting to isolate any next failure. Preserve all 16 original gates and clean close. No fake success, synthetic rest or relaxed storage criteria.
- New focused GCC 14.2 C++20 dispatch contract PASS: positive capacity exactly 4266601 ml; budget 1/64/256 required 46460/801/257 calls with the same 75 live reads, at most one per dispatch. Open synthetic fixture remained Inconclusive (64745 vs 1012 calls at budget 1/64). These are deterministic geometric/dispatch results, not a real latency or performance certificate. Contradictory data/epoch fail closed. Godot 4.8 official syntax checks PASS for modified driver and real test. Custom Godot/MSVC/Native and real outcome pending.
- Recovery runner can authenticate and reuse the unchanged chronology Core receipt (exact source ancestry and path whitelist, prior engine and executable SHA256, original gate/failure/clean-close markers and receipt hashes); compiles only the new dispatch focal and performs one incremental native build since the basin worker changed. Prior DLL is NOT reused.

## Owner action
Synchronize the explicit branch and run in MSVC Developer PowerShell:
```powershell
git fetch origin exp/v3-clean-hydraulics
git merge --ff-only FETCH_HEAD
.\scripts\dom8c-basin-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe" -ReuseEvidence ".\worlds\scout_certifications\dom8c_basin_route_20261222_213825_837"
```
Expected CORE REUSED PASS (1/1), BASIN DISPATCH CORE PASS, BASIN ROUTE CORE FULL PASS (2/2) including reused focal, and real 16/16. No earlier approved campaigns. If another failure occurs recover only affected gates. All previous binding criteria including collider provenance, complete source ownership/natural-storage exclusion and performance remain pending; no DOM8D, LINKS, publication or transfer authority.

---

# CURRENT — DOM8C native basin-route integration candidate (2026-12-22)

Resumed at verified HEAD `23b6991bb806cab9b33287181c5318cb83782d24`. Retain the owner independent-basin Core 1/1 (4266601 ml at budgets 1/17/4096), prior residual Core 8/8 and real 17/17, closure Core 2/2 and real 20/20, and R1 real 20/20 under their original scope. No repeated historical campaign. Owner directs architectural functionality first, later improvement; no relaxed proof, budget, authority or procedural criterion.

## Implemented in this grouped candidate
- Existing actual hybrid contacts and independently revalidated basin producer now run through the same Native single slot in order. An incomplete geometric shell is a conservative possible-storage nomination, not an early termination of all other basin discovery and never route clearance. Unknown/contradictory live bytes and stale epochs remain hard failures. Positive capacity, processed/inconclusive counts and exact final-rest basin capacity have separate telemetry; no complete natural-storage exclusion is inferred even with all nominations processed. Existing chronological subdivision prevents a later possible basin from hiding an earlier unique declared sink and blocks a later sink when earlier storage is possible.
- Native SOURCE_BASIN assessment and script begin_source_basin use a separate bounded capture, existing independent shell/capacity/dependency witness, the exact retained source seed, and ceiling no greater than its current completed level. Only independently confirmed local intersection may return LOCAL_SOURCE_MEMBER; open/incomplete evidence stays INCONCLUSIVE. No whole-reservoir identity, stock owner or publication.
- Actual final rest seed overrides the first contact seed in its root. Revalidate exact nominated captures at consume after cooperative Native lease drainage, in addition to existing source/epoch/topology validation and independent rest witness. The existing final-rest observer stays as a differential check. No limit increase: 16 nominations, existing reservation and scan limits. No change to collision authority or default Scout activation.
- Added one Core chronology focal and one real scenario, using the qualified stationary capture and actual Scout-rest fixture. The new scenario requires independent open-source rejection, actual contact/rest, all actual nominations processed, positive independently revalidated Native capacity for the actual final rest, agreement with the previously qualified local rest observer, no authority/stock, and complete dependency drain. It does not certify collider freshness or a complete hydraulic path.
- Added read-only `scripts/dom8c-engine-inventory.ps1` to collect the actual custom Voxel Tools module Git revision/status/diff, source hashes, collision/mesh task/install source and engine SHA256 locally. This is an input to the next collider provenance implementation, NOT a certificate or an engine modification.

## Online evidence
GCC 14.2 C++20 new `test_dom8_spill_basin_route.cpp` PASS, budgets 1/17/4096: reverse nomination order, earlier possible storage blocks later sink/no bound, later possible storage does not hide earlier unique sink, declaration epoch rejects stale nomination and invalidates proof. Compared 89 Core headers to the authenticated repository tree; only the intentionally modified trace header differed. Official Godot 4.8 --headless --check-only PASS for the modified assessment driver and new real script (syntax only). MSVC /W4 /WX, custom Godot Native DLL build, actual real matrix and PowerShell engine inventory have not been executed online; no full DOM8C certificate claimed.

## Owner action (one grouped candidate)
Synchronize exact branch with the existing explicit fetch/fast-forward procedure, close other Godot instances, use MSVC Developer PowerShell:
```powershell
.\scripts\dom8c-basin-route.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```
Expected `DOM8C BASIN ROUTE CORE FULL PASS (1/1)` and `DOM8C BASIN ROUTE CANDIDATE REAL FULL PASS (16/16 gates)`; new gates plus eight required fixture setup/identity gates, one incremental Native build, existing tracked-source/hash/clean-close receipts. If a failure occurs recover only affected gates under existing criteria. Do not repeat approved campaigns.

Separately collect exact engine input for block C, adjusting the module path to the actual local source checkout if needed:
```powershell
.\scripts\dom8c-engine-inventory.ps1 -VoxelModule "..\godot_geo7\godot\modules\voxel" -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```
No build or patch. Return inventory directory and collision index/source as needed for the anchored implementation. The installed custom source is not in this project's GitHub tree. Next implement exact collider build/install provenance and swept contact/recovery using the authenticated source and existing C5/GEO7 contracts. Full reservoir identity and complete natural-storage exclusion remain unproved; maintain INCONCLUSIVE where appropriate. No DOM8D, phase 6, LINKS, stock or publication before required closure; performance optimization deferred, thresholds not waived.

---

# CURRENT — DOM8C independent-basin owner Core PASS (2026-12-22)

Owner console receipt `worlds/scout_certifications/dom8c_independent_basin_20261222_181822_909`: `DOM8C INDEPENDENT BASIN CORE FULL PASS (1/1)`. Positive capacity 4266601 ml at budgets 1, 17 and 4096. Receipt reported by owner; raw artifacts not independently inspected. Preserve this focal evidence while its implementation remains unchanged. Native integration, complete natural-storage exclusion and collider provenance remain pending. The following historical candidate section predates this owner result.

---

# CURRENT — DOM8C independent-basin Core candidate (2026-12-22; NOT YET TESTED)

## Online implementation, scope and evidence
On branch `exp/v3-clean-hydraulics`, following the retained candidate `7216fe6d`, added `native/src/clean_hydraulics/spill_independent_basin.hpp` (commit `f75f18eb`), `tests/clean_hydraulics/test_dom8_spill_independent_basin.cpp` (commit `af414b74`), and the isolated `scripts/dom8c-independent-basin.ps1` MSVC focal (commit `dd03ab77`). **Online implementation only: no GCC/MSVC compile or run, no Native DLL or custom Godot test, and no functional PASS is claimed.** Historical approved Core/real receipts remain valid under their original revisions; no previous campaigns were rerun or superseded.

The new `SpillIndependentBasin` runs an *independent* immutable GEO SDF16 `IncrementalProbe` with the existing `SolidShellProof` and exact retained capacity. It cooperatively exports retained read roots/leaves and re-reads every dependency through the caller's current GEO provider; contradictory fields, incomplete shell, zero capacity, changed revision/generation or unavailable feed fail closed. `spill_local_source_member` reports positive **bounded local basin intersection** only where independent FREE basin membership and the established source's admitted connectivity both hold at the same epoch. It does not establish an authoritative entire reservoir/source identity or dispose of mass.

`spill_natural_before_destination` orders independently positive, *nominated* natural basin witnesses along a piecewise proposal; a potentially overlapping earlier segment reports `PossibleIntermediateStorage` and must prevent treating a later declared drain as the first actual encounter. Broad-phase overlaps are conservative, not certified contacts. No witnessed overlap reports **Unknown**, NEVER negative clearance; the set of natural basins has not been proven complete and this helper is **not yet wired into the real continuous producer or chronological native sink gate**. This is progress toward blocks A/B, not closure. The exact collision mesh build/install provenance, swept contacts/recovery (block C), authoritative source identity and complete along-route natural-storage exclusion remain outstanding. No publication, stock, default Scout, DOM8D, phase 6, LINKS or optimization changes.

## Single new local Core-only focal
Synchronize this branch by the existing explicit fetch/fast-forward procedure and run in MSVC Developer PowerShell:
```powershell
.\\scripts\\dom8c-independent-basin.ps1
```
This compiles **only** the new focal with `/W4 /WX` and saves source, executable/hash, build, run and verdict receipts under `worlds/scout_certifications/`. Expected marker, not yet observed: `DOM8C INDEPENDENT BASIN CORE FULL PASS (1/1)`. On failure correct only the focal or new helper; do not repeat earlier 8/8, 17/17 or 20/20 campaigns. Next implementation must couple independent-basin evidence and chronological candidate blocking to the actual retained Scout assessment producer, and separately inspect the exact locally installed custom Voxel Tools source/diff and collider build/install epoch before any full DOM8C closure claim.

---

# CURRENT — DOM8C residual candidate: owner functional PASS (2026-12-22)

## Result and retained evidence
Verified repository HEAD `51ea87345f9b0c7f3810e6c4822d67ca0d4c1e0a`. Owner local console evidence `worlds/scout_certifications/dom8c_residual_20261222_174015_011`: DOM8C RESIDUAL CORE FULL PASS (8/8), including DOM4A/B, LEVEL, RETAINED WITNESS, CONTINUOUS TRACE, CLOSURE CORE, IRREGULAR LOWER CUT and PINNED CATALOGUE, and DOM8C RESIDUAL CANDIDATE REAL FULL PASS (17/17 gates), P_TRAJECTORY_MATRIX PASS and V3_RUNTIME_CLEAN_CLOSE_PASS. Raw evidence directory/hashes are not independently retrieved online; record the actual owner-reported run, not a second execution. Retain original R1 and closure 20/20 results and historical failures. Do not rerun the approved residual or previous campaigns merely for this documentation change. Local branch fetch is single-branch FETCH_HEAD: explicitly `git fetch origin exp/v3-clean-hydraulics` then `git merge --ff-only FETCH_HEAD` on the intended branch; verify HEAD and runner presence. No force/history replacement.

## Causal real and Core evidence
- Finite rim passed in actual MSVC at budgets 1/17/4096: 12564 leaves, 27416 external tiles, 0 mouths, geometric lower48/upper80; exact differential and unchanged existing copy/scan limits. Irregular lower cut and pinned mod catalogue focal PASS. These are geometric bounds, not an authoritative minimum hydraulic spill.
- Real capture root (-1,20,18), generation3433/revision0, stable_frames15 available=true; one growth to capacity2996093 ml/92 leaves, mixed=true, boundary_at_level=true, SEARCH_LIMIT, containment_certified=false. Chain two connected leaves, ceiling336. A1, BEGIN, GROWTH_RETAINED, LEVEL_READY, CHAIN_EXPANDED, UNPROVED_TARGET, NO_PUBLICATION PASS.
- PINNED_CATALOGUE: actual pinned world snapshot, two filtered declarations, SINK_CANDIDATE 4, clear_segments0, roots1, upper336, topology_version1, unauthorized/uncertified. PINNED_SEARCH BOUNDED_CONNECTIVITY upper336 destination4; CATALOGUE_INJECTION_REJECTED PASS. OPEN_CUT_NOT_EXCLUDED returned INCONCLUSIVE (experimental caller, roots2), no lower. CONTRADICTORY_BYTE_REJECTED injected one altered byte in a copy of real capture -> STALE; BYTE_DRAIN PASS. Not actual engine data corruption.
- GENERATION_ONLY_STALE and REAL_UNAVAILABLE: actual stream generation3433->6841, same storage identity1 and unchanged terrain revision0; writing=false, pending=true, active_at_change=true, old root unavailable, proof STALE unauthorized/uncertified. This closes the specific real generation/unavailability lifecycle gap for that active producer. NO_STOCK_OR_EDIT and RESIDUAL_DRAIN PASS. Clean close revision0, last_command0, completed_tick52, backlog/queued0, checkpoint_generation1, open=false. Setup diagnostics peak737us and no active frames are not temporal/performance qualification.

## Next closure scope
The scoped residual candidate is accepted on owner evidence; DOM8C hydraulic closure remains gated on the binding requirements immediately below. Next cohesive implementation must distinguish actual collision-mesh provenance from the GEO7 storage/data journal, authenticate collider construction/installation and coverage at the exact swept contact/penetration-recovery epoch, and reuse C5 contact/support/continuation and dependency proofs. The repository contains only the GEO7 storage journal/anchored patch and its pinned Voxel Tools base 2ac9f5f8a8219bf499314cc0fad54ffc47df908f, not the installed custom engine source or a collider build/install certificate. Inspect the exact local custom module revision/diff and relevant meshing/collision install paths before an anchored patch; do not assume that any data-generation/physics ray/endpoint SDF match proves collider freshness. Independently strengthen source reservoir membership and chronology of natural storage before a sink, using exact retained lower cut, certified containment/capacity, and existing arbitration, without publishing a synthetic source or equating a connected component with ownership. Keep unproved geometry/path/storage INCONCLUSIVE, preserve prior criteria and limits, and do not enable stock, publication, default Scout activation, DOM8D, phase 6, LINKS or optimization. No further local run for this documentation-only record.

---

# CURRENT — DOM8C residual closure candidate (2026-12-22)

## Authority and reuse
Resumed at `e70836aaa9509c6b2c6f9077028ab72c86356b3c` after the owner's grouped MSVC 2/2 and custom Godot 20/20 PASS at `worlds/scout_certifications/dom8c_closure_20261222_170234_740`. Those receipts and original R1 20/20 remain preserved; do not repeat those campaigns. Reused retained DemandDiscovery, IncrementalProbe, BoundaryScan/MouthScan, exact trilinear dyadic classification, ScoutDependencies/GEO7 owned lease, the existing V3WorldSession single-slot evidence producer and shared budget, content Registry/Snapshot/pins, current world revision/generation and established real stationary viewer. No threshold, conservation rule, default activation, hydraulic authority, stock, publication, LINKS, DOM8D, phase 6 or optimization change.

## Implemented together
- Finite-rim resource cause: the previous SpillLevel default required copying every admitted leaf into a separate vector/index and rejected more than 4096. New default streams the ordered already bounded retained discovery map through the existing BoundaryScan/MouthScan, not a new discovery or raised copy limit. Explicit bounded copy API still rejects >4096; scan keeps existing 262144 external-tile cap and 4096 max operations per call; mouth staging is cooperative. Each scanned boundary root is checked against exact immutable probe bytes; same-probe observation version invalidates stale views even at the same revision/generation (raise, growth, seal, drain). Borrowed broad phase preserves 4096 inspected-cell per-query work bound; exhaustion conservatively reports overlap, never clearance. Scope: complete enumeration of boundary tiles of the admitted FREE component, NOT complete hydraulic containment; MIXED/SEARCH_LIMIT still unresolved.
- Continuous component paths: the centre/shared-face segments lie wholly inside individual closed dyadic FREE leaves; independently re-read/reclassify the full covering leaf using exact retained field comparison and existing dependency seal/revalidation. This avoids the previous over-rounded integer envelope spilling into adjacent uncertain cells while retaining the same strict SDF guard. Exterior line sphere-envelope proof and chronology arbitration unchanged. Core finite rim now positively completes and has a paired geometric lower/upper (48/80 ticks); does not turn the chain into a hydraulic spill certificate.
- Irregular lower exclusion: new SpillCutWitness walks the conservative possible-root graph (26-connected, including MIXED, with only certified SOLID clipped boxes blocking). Any reachable applicable declaration, lateral/bottom opening, unavailable/contradictory data, resource exhaustion or incomplete snapshot blocks exclusion. Every visited field is retained/revalidated in existing ScoutDependencies; exposed as opt-in LOWER_CUT through the same native assessment/lease and optional progressive lower spec. Core membership query is an independently witnessed *potential source region below the proven reference level*: reachable potential roots are not positive ownership, excluded roots cannot be reached below H. Above H and stale epochs are unknown. This distinguishes lower-source geometry from expanded-component connectivity but does not establish complete reservoir ownership.
- Pinned declaration provenance: new strictly validated data-only mod type `spill_observation_sink` with fields world, seed, material (liquid reference), root, offset and level. Native compiles the complete world+seed-scoped list from the immutable loaded/pinned Snapshot; one-based session-local IDs derived from records, >256 rejected, wrong world/seed ignored, malformed/unresolved records rejected by existing loader/ref and pin checks. Explicit opt-in `set_pinned_catalogue()`; native rejects caller injection in this mode, derives the complete list again at admission (metadata enumeration merely selects positive progressive targets), reports PINNED_MOD_SNAPSHOT vs EXPERIMENTAL_CALLER. No default records or physical sink/stock-disposal authorization; declared geometry still needs current GEO proof. Legacy explicit experimental snapshots preserved.
- Real residual scenario isolated from previous campaigns: actual mod loader + chronological same-component catalogue and progressive search, native rejection of injected declaration list, real open-cut negative, a changed copy of actual capture bytes through the real Native binding, and actual viewer streaming generation change/unavailable original root without terrain edit. Require stale evidence and no upper, no stock or publication, lease drain and clean close. The deliberate contradictory-byte input is fault injection using a real capture, not a claimed engine corruption event. Generation-only case moves the real viewer with an outstanding lease and validates at consumption; diagnostic active_at_change distinguishes proof-in-progress from already-computed-but-not-consumed. No fake feed/generation or force-ack.

## Online evidence
GCC 14.2 C++20: seven affected focals passed (boundary, mouth, spill_level, spill_retained, spill_continuous, spill_closure, spill_cut). Finite-rim fixture at budgets 1/17/4096: 12564 retained leaves, 27416 exact external tiles, 0 mouths, identical full tile/mouth results to independent established vector scanner, geometric lower48/upper80, explicit old 4096-copy limit still rejects. Tests include stale view after drain, stable-but-contradictory source field, irregular lower proof with unrelated opening, competing declaration, unknown, open path, budget, changed field and generation/availability gates. Standalone official Godot 4.8 --check-only passed for spill_assessment_driver.gd, spill_level_search.gd, test_dom8c_residual.gd (syntax only). The pinned catalogue focal requires the project's nlohmann-json dependency, absent in this online workspace; MSVC, custom Godot and Native build not run here. No strict MSVC/GCC-Werror or real verdict claimed online. Existing performance thresholds remain deferred, not waived.

## One grouped owner action
Synchronize explicit branch with the established fetch/fast-forward procedure, close other Godot instances, use MSVC Developer PowerShell:
```powershell
.\scripts\dom8c-residual.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```
Eight affected core gates (/W4 /WX, including the pinned catalogue loader/pin/negative focal), one incremental Native build and one real 17-gate scenario. Expected DOM8C RESIDUAL CORE FULL PASS (8/8) and DOM8C RESIDUAL CANDIDATE REAL FULL PASS (17/17 gates). Source/engine/core executable/DLL/build/runtime receipts and clean close recorded as before. Only seven necessary real fixture setup/identity gates recur, not the old 20-gate campaigns. If a gate fails, preserve prior evidence and recover only the affected part.

## Binding residuals — no full hydraulic closure yet
Even both new grouped PASS markers do not certify actual contact/recovery/collider freshness, complete independent source reservoir ownership, or chronological exclusion of natural storage along every actual candidate hydraulic route. Inspection confirms GEO7 data generation/availability is a storage journal, not collision-mesh revision/coverage provenance; the hybrid body's inspect_contact_sdf is sparse observational sampling and inspect_motion_coverage certifies only data availability. No endpoint approximation, contact chord or current data generation can certify the actual collision sweep. Reuse the qualified C5 trilinear impact/contact/support/continuation contracts and require separately authenticated collider build/install provenance and covered swept contact/recovery before promoting any actual path; this still needs implementation/evidence in the custom engine/runtime. Natural-storage local positive witness remains valid but not an exclusion along a route. The irregular lower cut and pinned catalogue are sufficient geometric evidence under their explicit scope, not general minimum hydraulic spill height or production disposal. Further strengthen source membership and chronological natural storage certification without publishing an artificial source or assigning authority to declarations; retain INCONCLUSIVE for every unproved case. Preserve all earlier binding criteria including real lifecycle, and do not advance DOM8D/phase 6/LINKS or enable stock/publication. No independent owner raw receipts imported.

---

# CURRENT — DOM8C grouped closure candidate: owner functional PASS (2026-12-22)

## Recorded owner evidence and decision
Candidate HEAD `2d97098d9992f7758b2aa40a4dbc70404a231dc3`, owner-reported local execution `worlds/scout_certifications/dom8c_closure_20261222_170234_740`, command `scripts/dom8c-closure.ps1` with the established custom GEO7 Godot executable. The supplied console output reports DOM8C CONTINUOUS TRACE PASS, DOM8C CLOSURE CORE PASS, DOM8C CLOSURE CORE FULL PASS (2/2), P_TRAJECTORY_MATRIX PASS, V3_RUNTIME_CLEAN_CLOSE_PASS and DOM8C CLOSURE CANDIDATE REAL FULL PASS (20/20 gates). All 20 named functional gates passed. This records the owner's execution rather than an independent verification of raw evidence files, hashes or build receipts (not retrieved online). Prior R1 real 20/20 receipt and historic failure remain preserved. No repeat of the already approved grouped campaign or separate continuous focal is requested for this documentation-only update.

## Causal interpretation of the real output
- Authentic runtime capture: revision 0, generation 3433, root (-1,20,18), stable_frames=15, available=true. Retained source grew once to SPILL_LEVEL_READY, 2996093 ml, 92 leaves, mixed and boundary_at_level true, containment_certified=false, discovery_status=SEARCH_LIMIT. Actual connected two-leaf chain, ceiling 336, and candidate tile 1670; neither growth nor connectivity constitutes hydraulic containment or publication.
- Component order: SINK_CANDIDATE 71, connectivity_upper_ticks=336, roots=2, topology_version=1, declarations=2, unauthorized/uncertified. LEASE_DRAIN, EARLIER_UNKNOWN and DECLARATION_STALE passed.
- Continuous actual proposal: CLEAR, one clear segment, roots=2, declarations=5, no sink or authority; CONTINUOUS_REAL and TRACE_RETIRE passed. Open shell was INCONCLUSIVE (11 roots), OPEN_NOT_EXCLUDED passed. No lower bound was inferred.
- Real natural rest after 698 steps: SPILL_REST_CANDIDATE, COMPONENT_OVERLAP, 11 clear segments; independent NATURAL_STORAGE_WITNESS of 281738 ml, shell=true, unauthorized/uncertified. NATURAL_STORAGE passed. This is sufficient local storage evidence, not a certified whole trajectory or verified outlet.
- Progressive bound: BOUNDED_CONNECTIVITY, upper=352 ticks, destination 73, unauthorized/uncertified. PROGRESSIVE_BOUND passed. This is a geometric upper (22 m, at 16 ticks/m), not an exact hydraulic spill level or proof of a lower exclusion.
- NO_STOCK_OR_PUBLICATION, EDIT_DURING_PROOF and CLOSURE_DRAIN passed. Clean close revision=1, last_command=1, completed_tick=123, backlog_ticks=0, queued_events=0, checkpoint_generation=1, open=false. Budget diagnostic frames=0; this output does not certify performance.

## Next grouped implementation scope (criteria/procedure unchanged)
This accepts the scoped owner-reported functional candidate, not full hydraulic DOM8C closure. The binding residual list immediately below remains in force. First address the finite-rim counterexample (retained discovery reached 12564 leaves at the higher connected level, beyond existing SpillLevel scan limit 4096): trace the resource stop and examine reuse of retained discovery, dependency/lease and incremental boundary scanning to obtain a complete level proof within bounded work. Preserve fail-closed behavior on incomplete scan; do not raise the limit merely to make a fixture pass, or substitute a positive chain for a complete boundary/exclusion proof. In the same coherent delivery, address and distinguish independently established source ownership from admitted-component connectivity, authentic current declaration provenance, real contact/recovery/collider freshness proofs, chronological natural storage along candidate routes, general lower exclusion and exact lifecycle controls (generation-only, unavailable and contradictory bytes). Reuse existing GEO7/DOM/Scout certificates and algorithms; add only affected deterministic causal tests and the necessary real integration gates, with their existing criteria and exact evidence authentication. If any required proof remains incomplete, document the specific blocker and keep the corresponding result inconclusive/unauthorized. Existing default-off behavior, conservation, no stock or publication, all earlier criteria and certification procedures remain binding. No DOM8D, LINKS, phase 6, default Scout activation or optimization/performance qualification is authorized by this scoped result.

---

# CURRENT — DOM8C consolidated functional closure candidate (2026-12-22)

## Authority and retained evidence
Resumed at verified branch HEAD `75f7fe0326718e8e058f46e82013c3129bff7e57`. Owner requested one cohesive implementation delivery/certification rather than per-component commits or repeated local campaigns. No owner MSVC receipt for the standalone continuous focal was received (the earlier command was not found locally); it is included in the new grouped gate. Prior R1 actual 20/20 PASS and original failure/receipts remain unchanged and are not rerun as their own campaign. Eight setup prerequisites recur inside the new scenario to authenticate its own source and exact geometry. All existing criteria/procedures, defaults, authority boundaries and thresholds remain binding. No default Scout activation, stock admission/transfer, DOM8C publication, LINKS, DOM8D, phase 6 or optimization.

## Reuse inventory and grouped implementation
Inspected existing retained IncrementalProbe/DemandDiscovery predecessor maps, SpillLevel/BoundaryScan, SpillContinuousTrace/ScoutEnvelopeProof/ScoutArbitration, ScoutDependencies/ScoutGeoLease/GEO7 registration, ScoutSession topology/publication version and shared budget, SolidShellProof and positive capacity, existing real hybrid CharacterBody3D producer, source cursor lifecycle, frame budget and cleanup, previous real basin/rest fixture and runner. Existing source of truth retained; no second terrain, custom contact solver, ledger or fabricated published source.

- `SpillComponentPath` derives a separate continuous centre/shared-face route from the actual retained predecessor chain, with authentic same discovery instance/level, positive seed-leaf anchor and conservative independent SDF envelopes. The whole admitted component is explicitly NOT a source-owner exclusion mask. A declaration overlapping the seed anchor blocks the claim; competing/unknown declarations and possible published/suspended storage are chronologically arbitrated. A linked route includes the independent seed-to-mouth crossing and actual exterior line proposal; no rounding or upgrading raw samples. The observed connectivity upper includes the completed source ceiling and maximum of proved route segments, never an inferred exact spill height. No upper when the destination or path remains unproved.
- New opt-in runtime single-slot assessment driver and V3WorldSession Native bindings connect this evidence to the actual hybrid Scout and retained DOM. Explicit complete external declaration snapshot required, validated cell geometry and loaded fluid material, revision/generation/serial/availability, exact source capture at admission/consumption, copied declaration data versus live data, topology version/owner/serial and no staged publication. Existing GEO7 owned read/retain/revalidation/drain callbacks and shared frame worker reused. Slot reserves bounded estimated 8 MiB through existing session budget; retirement/drain on stale, cancellation, orphan, timeout and clean close; no fresh reads on closed gate and no cleanup false PASS. Existing raw cursor default unchanged; opt-in evidence material binds the job's own no-contact line proposal. Native proof encloses the swept 0.027 m sphere-clearance box against authoritative trilinear SDF; only no-hit, nominal-displacement-matching proposal prefix admitted, identity terrain basis required. Contact/recovery/collider freshness are NOT established by endpoint samples. The original raw status/trace remain separate from the geometric result.
- Natural rest: recurrent actual Godot support/rest event triggers a separate bounded no-publication DOM probe. Requires a distinct box from the admitted source component and published topology, positive capacity, genuine SOLID side/bottom shell below the level, no boundary at that level, exact natural capture bytes repeated at consumption, and unchanged revision/generation/topology. Otherwise possible storage/inconclusive; never a drain. This is a sufficient local storage witness, not proof of the extent of every natural basin or of its access trajectory.
- Lower-exclusion witness reuses SolidShellProof on an independently FREE source seed, complete current explicit declaration set, and excludes every applicable declaration inside the shell below H. Every geometry read is recorded and revalidated. No lower bound from no-frontier, exhausted candidates, MIXED, unknown or resource limits. Bounded progressive driver raises the SAME retained source, enumerates explicit cell-centre positive probes and retains the first verified connectivity upper at monotone complete levels; an unexamined declaration centre is not an absence proof. Lower and upper are explicitly geometric connectivity bounds, not an authoritative hydraulic interval, and contradictory bounds are rejected. Native reducer tested separately; runtime driver uses the first monotonic verified upper and independently witnessed lower. Rest does not become a verified outlet.
- The complete external declaration snapshot is an explicit experimental caller contract; this branch still has no production authenticated mod drain catalogue for unpublished sources. Initial seed-leaf membership is a positive geometry witness, not an independently certified entire reservoir/source identity. No authorization is inferred from a synthetic fixture declaration.

## Checks performed by online executor
GCC C++20 focal executions `test_dom8_spill_continuous.cpp` and new `test_dom8_spill_closure.cpp` both PASS, budgets 1/17/4096. New focal verifies same-component competing declarations/order, seed overlap rejection, unavailable earlier sink, no invented drain, linked source/continuous route upper including elevation, wrong discovery rejection, GEO lease failed release/retire/drain, true lower-exclusion shell and interior/unknown/open controls, positive independent natural basin SDF16 capacity + solid shell, contradictory bound/epoch rejection and retained level progression. Added a continuous finite-rim causal case: actual higher connected component reached 12,564 leaves in the diagnostic run, exceeding existing 4,096-leaf SpillLevel scan limit; focal requires INCONCLUSIVE and no upper from that limit, while preserving the independent lower shell proof. No threshold increase or substitution of the chain for a hydraulic certificate. Strict GCC `-Wall -Wextra -Werror` still reports the pre-existing demand.hpp reorder and misleading-indentation diagnostics; no strict GCC PASS claimed or criteria changed. Official Godot 4.8 --check-only PASS for the new real test, spill_assessment_driver, spill_level_search, spill_proposal_cursor, hybrid_scout_job and scout_native_backend (syntax only). Custom Voxel Tools/GDExtension parser, MSVC and Native build, real runtime and performance not executed online. The previous original candidate owner receipts are unchanged.

## Single grouped owner action
Synchronize the explicit branch using the established fetch and fast-forward procedure, close existing Godot instances, and use MSVC Developer PowerShell:
```powershell
.\scripts\dom8c-closure.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```
Compiles only the two affected/new native core focals (/W4 /WX); if both pass, one incremental DLL build then one real Godot scenario with 20 named gates (eight retained-geometry prerequisites and twelve new gates: COMPONENT_ORDER, LEASE_DRAIN, EARLIER_UNKNOWN, DECLARATION_STALE, CONTINUOUS_REAL, TRACE_RETIRE, OPEN_NOT_EXCLUDED, NATURAL_STORAGE, PROGRESSIVE_BOUND, NO_STOCK_OR_PUBLICATION, EDIT_DURING_PROOF, CLOSURE_DRAIN). Natural storage and progressive bound are positive requirements, not an allowlist of inconclusive responses. Each independent later subcase is attempted when setup and its necessary resources remain valid, avoiding a purely cascading verdict. Source/engine/core/DLL logs/hashes, verdict, runtime stdout/stderr and clean close recorded in one evidence directory. Expected `DOM8C CLOSURE CORE FULL PASS (2/2)` and `DOM8C CLOSURE CANDIDATE REAL FULL PASS (20/20 gates)`. Preserve previous 20/20 receipts, no separate old focal/routine rebuilds; if grouped gate fails recover only affected part, with source/hash/evidence checks. No pass claimed before actual owner output. Even a candidate matrix PASS is not automatic full hydraulic closure.

## Binding residual limitations / decision
This is one large functional candidate, not a declaration that every DOM8C criterion has been satisfied. Full source-reservoir membership separate from positive seed connectivity, authenticated live production declarations, general real-contact swept/collider freshness certification, actual natural-storage exclusion along every candidate hydraulic route, scalable complete level proof in complex geometry (finite-rim 4096 cap), general lower exclusion and real generation-only/unavailable/contradictory-byte lifecycle cases require further evidence/implementation where not established above. Connectivity intervals may remain open and no exact minimum can be inferred from the bounded positive search. Performance remains deferred, not waived. Return owner results for causal review before any advancement. All earlier handoff sections remain historical/binding for criteria and procedure.

---

# CURRENT — DOM8C real block 1 PASS; continuous trace core candidate (2026-12-22)

## Recorded owner result — recovery R1
Recovery HEAD `eb94aaebf4f9f9c51e86599ff45a85bda1242cab`, owner console evidence `worlds/scout_certifications/dom8c_real_integration_20261222_162201_341`: DOM8C CORE REUSED PASS (1/1; original owner receipt), DOM8C NATIVE DLL REUSED (authenticated engine and DLL SHA256; no build), DOM8C REAL INTEGRATION FULL PASS (20/20 gates), P_TRAJECTORY_MATRIX PASS candidate, V3_RUNTIME_CLEAN_CLOSE_PASS. Original failed evidence `...161633_159` remains preserved. Raw receipts were not independently retrieved by the online executor; this is the owner-reported successful recovery and local runner authentication, not a new independent execution.

All required gates in the grouped real scenario passed, including A1, BEGIN, GROWTH_RETAINED, LEVEL_READY, CHAIN_EXPANDED, UNPROVED_TARGET, NO_PUBLICATION, REAL_TILE, EMPTY_EPOCH_GATE, CURSOR_CANCEL, CURSOR_ORPHAN, CURSOR_TIMEOUT, EMPTY_STOCK, STORAGE_CONTROL, STORAGE_STOP_CONSUME, STOCK_AND_NO_SOURCE, REAL_EDIT, STALE_REJECTED, STALE_STOCK and DRAIN. Signed negative engine IDs were valid, resolved, active and submitted. At revision 0 / generation 3433: one growth, 2996093 ml, 92 leaves, mixed=true, boundary_at_level=true, SEARCH_LIMIT, no containment certificate or authority. Positive two-leaf chain at ceiling 336; actual upward diagnostic tile 1670. Real intermediate published storage stopped the first segment as POSSIBLE_STORAGE (accepted_trace retained only start), unauthorized and uncertified; no new source or stock effect. Real edit incremented revision to 1, clean close with backlog/queue zero. Budget diagnostic frames=0, so this is NOT performance qualification. No repeated real/core/Native campaign requested. Existing scoped evidence and historical failure remain unchanged.

## Reuse inventory and next functional block
Inspected SpillLevel, SpillSource, SpillCandidates, SpillEvidence/Search, component and discrete route destination reducers; ScoutEnvelopeProof, ScoutDependencies, ScoutGeoLease/GEO7 readers; existing ScoutArbitration, scout_sink/arc/slide destination adapters, DomainPublication version and conservative broad phase; real hybrid Scout body, GDScript cursor and unpublished segment gate. The hybrid actual-motion trace is not a swept-path or collider freshness certificate. There is no authenticated live explicit drain snapshot bound to this unpublished cursor. Do not synthesize drains, convert rounded samples to a physical path, interpret rest as a verified drain, or treat admitted connected component as authenticated source ownership.

Implemented one native Core-only conservative continuous line-segment witness contract (`spill_continuous_trace.hpp`). It accepts terrain-local floating positions of an independently specified piecewise-linear proposal starting at the exact exterior tick centre of a completed READY level/tile; no rounding of points into a discrete route. Outward-rounded closed whole-segment envelopes reuse ScoutEnvelopeProof for strict FREE geometry; all field reads are recorded and revalidated using ScoutDependencies before returning a positive observation. The existing GEO7 owned reader/lease must be provided by the eventual runtime adapter. Chronological subdivision reuses ScoutArbitration and explicit scout_sink declarations, actual point presence, conservative possible-storage and admitted-component overlap tests. Earlier uncertain overlap blocks later candidates; later known storage cannot hide an earlier uniquely observed sink. Published and suspended storage are possible storage, not drains. Unknown, mixed, blocked, invalid, stale or exhausted evidence is not a verified endpoint. Source membership is not asserted: the new SpillLevel continuous overlap query explicitly reports the admitted component, not certified source ownership. Rest is only a candidate flag; neither CLEAR nor sink/rest candidate yields an upper/lower bound, containment or transport authority. Epoch includes revision, GEO generation, availability and external declaration snapshot serial; topology version and staged publication checked before/after cooperative work; never exclude any owner for unpublished source. Caller must maintain authenticated live snapshots, exact continuous producer semantics and retained GEO lease. Existing runtime and procedures remain unchanged; no native binding or default runtime activation yet.

New focused `test_dom8_spill_continuous.cpp`: GCC C++20 PASS, budgets 1/17/4096, continuous positive fixture; strict competing/out-of-order sink declarations, narrow actual crossing vs diagonal broad-phase non-hit, authorized/material identity, clear/rest non-authority, earlier stale/unknown and ambiguity, admitted-component return, solid/MIXED/unavailable swept geometry, contradictory re-read, changed declaration serial/generation/availability, topology changes, possible and suspended storage, invalid origin/oversize. Supplementary GCC -Wall -Wextra -Werror attempt encountered pre-existing demand.hpp reorder and misleading-indentation diagnostics (unchanged; not a strict GCC PASS); normal GCC focal PASS. Existing MSVC /W4 /WX gate retained. New header is not yet called by the Godot runtime; no new DLL build needed for the isolated owner focal. No claim of custom-engine, MSVC, or performance PASS for this candidate.

## Next owner action (affected focal only)
Synchronize explicit branch via established fetch/fast-forward procedure. In existing MSVC Developer PowerShell:
```powershell
.\scripts\dom8c-continuous-trace.ps1
```
Expected DOM8C CONTINUOUS TRACE FULL PASS (1/1), evidence directory with clean tracked source, compile/run logs and executable SHA256. No scons, Godot launch or prior approved scenario repeat. Return console/evidence. Any failure: diagnose, preserve gates and recover only the affected focal.

## Remaining binding scope
Next integrate authenticated retained geometry and declaration snapshot with actual continuous Scout segment producer; prove swept/collider path and contact semantics independently (raw trace and envelope *availability* are insufficient), maintain dependency lifetime/cleanup, establish source membership separately from admitted component, independently recognize natural/intermediate storage, and verify chronological sink/destination arbitration on real terrain. Then complete conservative level search with actual source reachability/route proof, lowest verified upper-bound handling and genuine lower-route exclusion only; unknown/MIXED/SEARCH_LIMIT/no-frontier/exhaustion must never certify as outlet or exclusion. Real unavailable/generation/contradictory-byte and lifecycle gates, containment/publication and broader performance remain open as documented below. DOM8D, phase 6 and LINKS blocked; no stock transfer or production publication. No procedure, threshold or criterion is modified or waived.

---

# CURRENT — DOM8C real integration recovery R1: signed ObjectID (2026-12-22)

Owner console from intended HEAD `b5cd14e813f40655f91dbdbb792fbe1ed352955f`, evidence `worlds/scout_certifications/dom8c_real_integration_20261222_161633_159`: MSVC retained-witness focal PASS (1/1), Native build completed (the real runner launched). Eight consecutive real gates PASS: A1, BEGIN, GROWTH_RETAINED, LEVEL_READY, CHAIN_EXPANDED, UNPROVED_TARGET, NO_PUBLICATION, REAL_TILE. Revision 0, generation 3433, one capture growth, 2996093 ml / 92 leaves, mixed=true, boundary_at_level=true, SEARCH_LIMIT, unauthorized and uncertified. Connected two face-adjacent 16-tick leaves at ceiling 336; actual in-envelope upward diagnostic candidate index 1670, inside (-8,335,296), outside cell (-8,336,296). First failure EMPTY_EPOCH_GATE; subsequent chained checks did not establish their independent results, including DRAIN. No separate motion/stock/edit failure diagnosis from these cascading FAILs. Matrix FAIL exit=0, clean close PASS, no terrain edit (revision 0). Raw local receipts not independently retrieved; preserve original verdict, not an overall DOM8C PASS.

Causal finding: previous runtime admission/live guards rejected cursor_id <= 0 and id <= 0. A real RefCounted instance ID can have its high bit set and is exposed as a negative signed GDScript int. Reproduced on available official Godot 4.8 using actual cursor class: id=-9223372009457580559, is_instance_id_valid=true, instance_from_id returns the same cursor, old positive-only guard false. Recovery centralizes resolution in spill_proposal_cursor.resolve_id (zero sentinel, engine validity, RefCounted type) and reuses it in both guards. Preserve all existing script/owner/observer/serial/deadline/epoch/storage checks; no Native change, no weakened authority. Added named admission-guard and empty-epoch diagnostics in real focal to isolate any second blocker. Supplementary local official Godot signed-ID test PASS (live negative ID, zero, dropped ID and wrong object type); test script syntax check PASS. Custom-engine real recovery remains pending.

Owner next: synchronize explicit branch fast-forward and run only the affected real integration, using authenticated previous core/DLL/engine evidence (no repeated MSVC or Native build). Runner `-ReuseEvidence` verifies original source, clean tracked status, source ancestry and exact recovery-path whitelist; verifies DLL/engine SHA256 against original receipts, presence of original logs, native focal PASS, eight original real gates, original FAIL/clean close, and records hashes in reuse.txt. It fails closed if any receipt is absent/incompatible or source differs; do not silently rerun or override. The eight prerequisite observations reoccur within the single real scenario; they are not a separate repeat campaign. Preserve all twenty required gates, original verdict, criteria and existing recovery procedure.

```powershell
.\scripts\dom8c-real-integration.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe" -ReuseEvidence ".\worlds\scout_certifications\dom8c_real_integration_20261222_161633_159"
```

Expected DOM8C CORE REUSED PASS (1/1; original owner receipt), DOM8C NATIVE DLL REUSED, DOM8C REAL INTEGRATION FULL PASS (20/20 gates) and clean close. If blocked, return precise reuse/admission guard and log. Do not repeat an unchanged build/core or advance to DOM8C closure/DOM8D/LINKS until actual result. All outstanding proof and performance gates below remain binding.

---

# CURRENT — DOM8C real integration candidate (2026-12-22)

Resumed from audited HEAD `d73e7faa321f49d8faa432a62bab26d3eb304ca9` (1eadf97a runtime ancestry; owner-reported 52541e7 seven-case PASS preserved). This cohesive candidate is published together with its new focal and runner. No previous approval, procedure, threshold, default or authority is replaced. The prior consolidated handoff below remains binding except where this update records new implementation/test status.

## Mandatory reuse inventory and implementation
Inspected actual DemandDiscovery predecessor maps and cooperative drain; IncrementalProbe authenticated capture growth/retained discovery; SpillLevel and BoundaryScan (FreeExterior is adjacency, not an outlet); DomainSnapshotProbe and GeometryQuery capture identity; the existing real DOM8B stationary positive/edit fixtures; hybrid Scout runtime/body/cursor and H3 publication/stock control; ScoutSession, DomainPublication conservative bounds, existing publication/ledger/epoch APIs. No second discovery, terrain provider, custom contact solver, separate ledger or invented source ID.
- Native witness capture is now explicitly opt-in via retained spill observation; ordinary adaptive sessions preserve the non-witness default. Capture identity is verified before creating a spill scan; positive chain remains bounded, observational and unpublished. Actual candidate launch uses the centre of the adjacent proved FREE tick cell, not the previous far-face integer corner. This is a diagnostic motion proposal, not physical path certification.
- Unpublished Scout proposal admission initializes a topology epoch only for a genuinely empty, unobserved, idle session with matching revision; current known topology is reused and different epoch, staged publication, recovery, stock or outstanding work cannot be destructively reset to get an empty registry. Segment gate checks exact native revision/generation and possible published/suspended storage; staged topology fails closed. A retained source observer identity, observation serial and exact capture revalidation at admission/consumption are bound to the cursor. No owner exclusion for unpublished source. Cursor ID/identity and deadline are passed in admission, checked before motion, and runtime reaps dropped/expired cursor slots even without caller polling; explicit consumption/cancel preserves no-authority results.
- Existing real DOM8B terrain and stationary seed retained. New fixture extends initial capture one root upward to expose a real in-envelope exterior adjacency; chain target is in the grown +X root at the same ceiling. The separately published upper receiving root is an explicitly labeled legacy structural CONTROL through existing H3/DOM fixture APIs with a real owner and stock; the DOM8C source is never published. No artificial drain or forced trajectory; only possible-storage stop, not certification.

## Local supplementary checks (not owner certification)
New `tests/clean_hydraulics/test_dom8_spill_retained.cpp` executed using GCC 14.2, C++20, on fetched repository core headers: DOM8C RETAINED WITNESS PASS. Exercises witness off/on, budgets 1/17/4096, growth overlap, chain to both sides, exact bytes/revision/availability controls, stale and drain, current/incorrect epoch, staged/published/suspended storage; synthetic continuous positive SDF16 only. Official Godot 4.8 --check-only passed for test_dom8c_real_integration.gd, spill_proposal_cursor.gd and hybrid_scout_job.gd (syntax only, no custom Voxel Tools or GDExtension build). No MSVC, Native DLL build, actual Godot terrain execution, custom runtime parser or real performance qualification has occurred here. Historical owner evidence is unchanged and not independently authenticated.

## Next executable action — owner local grouped certification
In the existing MSVC Developer PowerShell in the correct sandbox_v3_clean branch/worktree, synchronize using the established explicit branch fetch/fast-forward procedure and run (close Godot first):
```powershell
.\scripts\dom8c-real-integration.ps1 -GodotExe "..\godot_geo7\godot\bin\godot.windows.editor.x86_64.exe"
```
Runner compiles the new core focal (/W4 /WX), then one incremental Native build (no stale DLL reuse), then one real Godot scenario with 20 named gates, source/build/engine/DLL/runtime receipts and clean close. It verifies growth/retained level, exact epoch/observation identity, expanded seed chain, unproved target, real tile, no source publication, empty epoch init, actual motion/cancel, dropped cursor, unpolled timeout, empty stock, actual separate published storage control/stop and consume, no source/stock changes, real edit -> stale chain/job/stock, cooperative observer/domain drain and budget-contract faults. Expected DOM8C CORE FULL PASS (1/1), P_TRAJECTORY_MATRIX PASS candidate, DOM8C REAL INTEGRATION FULL PASS (20/20 gates). Return full result and evidence directory; if any gate fails, causal diagnosis and affected recovery only under the existing procedure. No broad repetition. No claim of PASS until actual owner evidence.

## Still open
Real unavailable/generation change and contradictory-byte cases beyond the scoped native and actual-edit controls; broader cursor/source lifetime, full path bytes and collider freshness/coverage, explicit chronological sink arbitration on continuous trace, natural intermediate basin recognition, conservative spill interval/lower exclusion, containment/publication and broader lifecycle gates remain as documented. A connected cell chain or FREE neighbor is neither a physical path nor a certified spill. DOM8C functional closure requires the outstanding evidence; DOM8D, phase 6 and LINKS remain gated. Performance deferred, not waived; the existing thresholds/failures and owner decisions remain unchanged. No runtime transfer, production or DOM8C publication authority.

---

# CURRENT HANDOFF — DOM8C grouped real integration (2026-12-22)

## Authoritative resumption point
- Branch: `exp/v3-clean-hydraulics`. Audited source/documentary HEAD: `1eadf97a11545909d38c7dbc4d122731f19dbf0b`. Last owner-reported test checkpoint: `52541e766b0f35bf960c5dff6c247c6f852513b7`. GitHub comparison is ahead 9 / behind 0: eight implementation commits followed by the documentary commit 1eadf97a. This update is documentation only; it does not certify or change the runtime.
- This consolidated status is the current resumption point. Earlier CURRENT/next-action headings below are chronological history where superseded by later evidence or owner decisions. All standing engineering rules, operational procedures, original contracts, thresholds, evidence, unresolved gates and owner authorizations remain binding. No previously required criterion is removed or relaxed.

## Established progress and evidence boundary
- Dry V3.3 baseline; GEO1–7/E9, DOM0–7 and LEDGER have their documented scoped closures. Preserve their checkpoints, Voxel Tools/SDF authority, mod-first contracts, stock conservation and remaining integration limitations. LEDGER MSVC 9/9 is not a claim of GCC, persistence or all runtime gates.
- Historical custom Scout contact/slide/edge implementation is frozen and preserved. The owner-approved hybrid architecture uses Godot terrain collision to propose physical motion and authoritative SDF/DOM for geometry, capacity, ownership and certification. H1–H3 demonstrate scoped observational receiver/rest discovery, resource isolation, actual terrain-edit invalidation, stock invariance and clean drain; not final Scout certification. H2 local collider differential is not global collider freshness/coverage; continuous path byte-dependency revalidation, staged-publication edits and wider lifecycle/queue coverage remain open.
- DOM8A: scoped native progressive/direct equivalence and irregular geometry PASS. DOM8B: spatial expansion, adaptive frontier policy, authenticated capture growth/request and scoped real positive/negative integration PASS. Real positive at intended HEAD 5a82d5a6 (2996093 ml, 92 leaves, SEARCH_LIMIT, no containment/publication); actual edit negative at c00d2d00 (revision 0->1, STALE, no publication, IDLE drain). These results do not certify maximum capacity, containment or spill elevation.
- DOM8C.1–3: fixed-level reachability, evidence/reducer, progressive level scan, source/lease, destination/route and candidate scheduler have the scoped native PASS reports recorded below. The later causal correction established that an actual drain may lie inside the admitted connected component and need not appear as an adjacent FreeExterior tile. Do not revert to boundary-only discovery or infer that a connected component is an independently identified source reservoir.
- Latest owner-reported console block at 52541e7: `scripts/dom8c-component.ps1` 1/1 PASS, `scripts/dom8c-reachability.ps1` 1/1 PASS, `scripts/dom8b-certification.ps1` 5/5 PASS (dom8_expansion, dom8_progressive, dom8_irregular, demand, incremental_cleanup). Irregular capacity 11013671 ml / 3287 leaves. Total 7/7 in this block, not seven newly certified independent production contracts. Component/reachability fixtures isolate graph connectivity; they do not establish continuous real SDF or physical trajectory certification. Raw local receipts have not been independently authenticated.

## Source present at audited HEAD; execution still pending
- Verified the actual comparison since 52541e7: retained discovery and exact immutable capture matching in IncrementalProbe/DomainSnapshotProbe; native `spill_chain` and observer binding; growth guards while a spill level is retained; cursor instance ID replacing the strong self-reference; unpublished physical-segment gate checking all possible published storage, without inventing a source owner.
- Relevant runtime files: native/src/clean_hydraulics/incremental_probe.hpp, native/src/domain_snapshot_probe.{cpp,hpp}, native/src/v3_world_session.{cpp,hpp}, godot/scripts/hydraulics/domain_incremental_observer.gd, hybrid_scout_job.gd and spill_proposal_cursor.gd. Changes after 52541e7 are not owner-compiled or Godot-validated. Earlier experimental bridge commits are likewise not certified merely because their source is present.
- Static review findings requiring targeted validation: the native witness constructor currently receives adaptive as its witness flag, so every adaptive session enables predecessor bookkeeping even when retain_spill_level is false. Audit opt-in scope and metered resource accounting without changing qualified defaults or starting speculative optimization; verify predecessor continuity across envelope/capture expansion and cooperative retirement; verify explicit cancellation, timeout, stale and dropped-cursor ownership/lifetime, including no orphan motion job or retained observer. These are open checks, not confirmed runtime failures.
- No real DOM8C runner/test exists at the audited HEAD; existing real DOM8B stationary capture and stale fixtures are available for reuse. No source, receipt or runtime approval is implied by this documentary comparison.

## Next executable delivery — grouped real DOM8C integration
After the mandatory reuse inventory (actual implementations, native/Godot APIs, existing fixtures and contracts), complete one cohesive affected block, not a sequence of tiny user-driven test rounds:
1. Reuse the actual DOM8B stationary real fixture and retained progressive observation; add a grouped real DOM8C focal and runner. Verify capture identity (origin, size, bytes, revision and generation), retained current level, seed-to-target connected FREE face chain, and preservation across authenticated expansion. Reject stale/edit, unavailable, invalid/mixed or resource exhaustion as applicable; no false publication or containment claim. Distinguish invalid/no-witness/unknown from proof of absence. Require cooperative cancel/drain and clean close.
2. In the same functional integration block, validate the physical proposal cursor and existing hybrid job ownership/lease, consume/cancel, bounded deadline and cleanup, possible-storage exclusion for an unpublished source, and stale/unknown controls. A published or suspended possible intermediate owner must not be bypassed. Do not fabricate a source ID, weaken existing owner checks, or turn raw/accepted motion traces into certified routes. Preserve source ledger/stock and no-publication/no-authority invariants.
3. Native changes require the existing incremental Native build procedure (not reuse of a stale DLL). Group only affected regressions and the new real focal; preserve the prior accepted evidence rather than repeat unchanged campaigns. Report exact source, build/run receipts, results, actual limitations and clean drain; apply existing recovery and acceptance procedures unchanged. Do not claim a PASS until actual local evidence is returned.

## Subsequent gates — not authorization to skip the current block
- Finish DOM8C observational spill evidence: explicit chronological sink/destination arbitration on the continuous trace, natural/intermediate storage identification, competing outlets, source membership distinct from the admitted component, and continuous conservative SDF/path/dependency proof. The recovered discrete chain proves connectivity only, not the physical Scout path or a spill certificate. Independently prove any discrete route; never round a continuous path and relabel it certified. SearchLimit, no frontier, MIXED/UNKNOWN and missing candidates are not outlets, walls or lower-bound exclusion. Verified upper bounds must include completed source reachability ceiling; lower bounds require actual exclusion of every possible lower route. Preserve unresolved/inconclusive outcomes and the requirements of CLEAN_HYDRAULICS_DOM8C_PLAN.md.
- DOM8D (authoritative publication and Scout integration) remains a later separate gate after DOM8C evidence and applicable proof/ownership prerequisites, including containment, dependencies, collider freshness/coverage and publication-stage edit revalidation. Then close remaining Scout integration and phase 6 before any separately authorized LINKS/transfer work. Do not enable default/production authority, change stock, implement LINKS or hydraulic visual transport during DOM8C.
- Performance optimization remains deferred per owner, not waived. Preserve actual H2 work-only budget failures (including 7/338 overruns, 2.071%) and H3 rest 7/346 (2.0231%) and the existing nominal 2 ms, <=2% active overruns, p99 <=3 ms, peak <=4 ms criteria in their documented scopes; no relabeling, threshold relaxation, replay denominator dilution, or unnecessary benchmarking. Existing global resource, conservation, dependency, lifecycle and fail-closed contracts remain applicable.
- Keep the standing reuse-inventory gate, remote development/local owner validation, branch-only workflow, incremental build, evidence provenance, grouped functional deliveries and rollback/recovery/acceptance procedures exactly as documented below. Neither a new phase nor any transfer/publication authority is granted here.

---

## CURRENT — DOM8C grouped integration (2026-12-22)
Owner console at 52541e7: component 1/1, reachability 1/1, DOM8B certification 5/5 PASS; irregular capacity 11013671 ml / 3287 leaves. Raw receipts not independently authenticated.
Grouped work since: optional metered predecessor chain, conservative component witness, retained IncrementalProbe discovery, exact capture matching, native spill_chain, GDScript observer, cursor ID rather than strong reference, unpublished physical segment gate excluding no owner. Native/GDScript changes after 52541e7 uncompiled. No transfer/publication authority. 
Next: grouped real focal using existing DOM8B stationary fixture and retained level; verify seed chain, stale/edit rejection, drain, then physical proposal cursor lifecycle and possible-storage gate. No fabricated source ID. Explicit sink arbitration on continuous trace and natural basin identification remain unresolved; chain is connectivity only, not physical spill certification. Review witness opt-in cost, predecessor preservation during expansion and cursor cancellation. Keep optimization deferred. Group tests by functional block rather than each commit. Reuse inventory gate remains mandatory.

# CURRENT — DOM8C causal correction gate (2026-12-22)

HEAD inspected: bad588ba198fc400937262e43d7ee51d550d6814.
Do not advance the bridge or LINKS until the following causal focal is resolved.

## Findings and next executable scope
- Completed fixed-ceiling DemandDiscovery absorbs reachable FREE cells below the ceiling. BoundaryScan FreeExterior is adjacency only; the lateral/downward candidate filter can therefore miss actual drainage inside the admitted component. Upward candidates alone do not resolve this.
- Reuse DemandDiscovery progressive levels, observation_cells, explicit ScoutSinkDeclaration, DomainPublication ownership and existing path proofs. First establish a deterministic connected-component destination focal: source seed, low drain, higher saddle, alternate route, connected storage without drain, unknown/mixed and envelope exhaustion. A reachable explicit drain can support an observational upper bound at the completed ceiling only after authenticated geometry and destination checks. No absence-derived lower bound.
- Distinguish source seed/independent source membership from the entire admitted component. Do not use the entire component as the exclusion mask for a route to a destination inside it. Preserve chronological destination ambiguity rejection. Inspect existing discovery predecessor/path APIs before adding any new search; if no witness exists, justify the minimal extension.
- Physical Scout traces are continuous and can contain contact. ExteriorRoute requires exact integer tick waypoints and independently FREE segments. Do not round and certify the original trace. A separately proved discrete witness is a different route; preserve that distinction.
- Recent bridge commits f896a235 through bad588ba are experimental and uncompiled. Audit exact capture identity, native growth guards, candidate cursor lifetime/ownership, cancellation, and actual Godot APIs before integrated testing. Do not claim automatic hydraulic certification.
- Existing native source, destination, route and async candidate focals were reported PASS by owner; raw receipts not independently authenticated. Preserve those scoped results.
- Next deliverable: deterministic causal focal and minimal correction proposal, then affected tests. No optimization, publication, transfer or LINKS.

# DOM8C.3 — Scout integration boundary

Owner reports candidate positive/negative and async polling focal PASS (a944bffe, d6cdd51e); raw receipts not supplied. Hybrid job d7aceccd and runtime 066d7f3a add opt-in spill observation, accepted trace, rest without DOM creation; not yet executed in Godot. Integration blocker: hybrid_submit_observation requires a published source owner, whereas progressive DOM8 observation is deliberately unsealed/unpublished. Do not fabricate owner or relax existing ownership gate. Next inspect source snapshot/lease and chronological destination arbitration APIs; implement explicit observational lease contract or use existing published-source focal only, with no claim of prepublication integration. Preserve generation/revision, cancellation/drain, no LINKS or stock changes. Poll limit 20000 is not wall time; cancel producer on exhaustion. Route rounding must be independently proven, endpoint-only destination is not chronological arbitration. Real focal and continuous SDF integrated search remain pending.

# DOM8C.3 — progressive level scan focal accepted

Owner reports PASS for corrected evidence 4ce75a21, search reducer 18dc1592 and level integration 3270c38d. No raw receipts supplied. Diagnostic observation_cells ef318b89, SpillLevel b4d4e980 reuse DOM8A/B and boundary/mouth scans without sealing. Next candidate route investigation; use existing hybrid Scout actual trajectory as proposal, not certified route. Integer waypoint rounding cannot certify actual motion; independent SegmentProof required. SearchLimit tiles are not FreeExterior. Lower exclusion and full runtime wiring remain pending. No authority or LINKS.

# DOM8C.2 — destination adapter focal accepted

Owner reports PASS for d8e70704 runner; no raw receipt supplied. Adapter 8c5e4ff8 and focal 462dee0d reuse native DomainPublication and scout_sink. Native endpoint scope only; no runtime wiring or chronological arbitration claim. DOM8C.3 next: progressive candidate search, conservative interval and bounded exhaustion. A completed source discovery at H proves source reachability at H, not at a lower route maximum. Any upper bound must include source reachability ceiling unless separately certified at lower level. No lower bound from missing candidates. No LINKS or authority.

# DOM8C.2 — native spill evidence contract focal PASS

Owner console DOM8C EVIDENCE FULL PASS (1/1), intended HEAD a79d43f1. Header spill_evidence.hpp 03cc2dd6, focal 3495c377, runner a79d43f1. ExteriorRoute reuse, route maximum elevation upper bound, connected storage vs verified drain, self/unknown/blocked/mixed rejection, stale revision/generation, budgets 1/17/4096. Synthetic resolver only; source membership and verified drain semantics are caller contracts, not independently authenticated. Owner console only. DOM8C.2 native focal accepted, integration outstanding. Next inspect existing destination resolver and explicit sink support; never invent a drain or promote connected storage. Then bounded progressive candidate search and lower-bound exclusion proof; continuous SDF and real focal pending. No runtime authority, LINKS or optimization.

# DOM8C.1 — causal reachability PASS

Owner console DOM8C REACHABILITY FULL PASS (1/1), intended HEAD c0001b71. Focal da3a1342, runner c0001b71, plan b6efbd2a. 18 progressive/direct comparisons over three levels, three budgets and two routes; saddle 48 ticks, alternate 32 ticks, downstream exclusion below saddle and stale rejection. Abstract discontinuous root provider isolates graph traversal, not physical SDF certification. Owner console only, no independent receipt authentication. No runtime changes. Next DOM8C.2 observational spill interval evidence contract, reuse BoundaryScan/MouthScan/ExteriorRoute/SegmentProof and destination arbitration; do not treat first-seen queue costs as minimax proof or search limits as outlets. Continuous SDF and real focal remain pending. No LINKS, authority or optimization.

# DOM8B — scoped functional closure; DOM8C next

Owner console dom8b_real_stale_20261222_135638_975, intended HEAD c00d2d00, reused native DLL from positive. A1/BEGIN/GROWTH_PENDING/EDIT_ACCEPTED/STALE_REJECTED/NO_PUBLICATION/DRAIN 7/7, matrix and clean close PASS. Actual edit revision 0->1, STALE authorized=false, no publication, drain IDLE. Focal 99b0fbb8 runner c00d2d00. Native and real positive/negative DOM8B scoped functional closure accepted, owner console only, receipts not independently authenticated. Preserve evidence; no unchanged repeats. DOM8C next: inspect existing minimax discovery, demand frontier, mouth scan, exterior route and containment contracts before implementing spill elevation. Distinguish proven lower outlet from search limit, unknown, mixed and connected basin; require deterministic causal tests. Review first-seen cost semantics and staged capture buffer accounting; generation-only/unavailability negatives remain native or untested real scope, not global certification. Optimization deferred per owner. No authoritative publication, default activation or LINKS.

# DOM8B — real Godot adaptive capture positive PASS

Owner console dom8b_real_capture_20261222_135312_121, intended HEAD 5a82d5a6, native rebuild runner. A1/BEGIN/GROWTH/NO_PUBLICATION/DRAIN and matrix/clean close PASS. One capture request, SEARCH_LIMIT, 2996093 ml, 92 leaves, mixed=true, boundary_at_level=true, authorized=false, containment_certified=false, revision 0 generation 3433, peak native 276192 bytes, final iteration 320 us (not campaign peak). Native bindings 65c85b88/8e439c94, observer 0c3d2995, focal 34408efd, runner 5a82d5a6. Owner console only, receipts not independently authenticated. Positive real integration accepted; next targeted real negative edit during pending capture growth, verify stale, no publication, drain. Preserve existing positive and native tests; no unchanged repeats. Review generation mismatch and availability handling, staged buffer accounting, and minimax path semantics before DOM8C. No containment/spill proof, default activation, optimization or LINKS.

# DOM8B — automatic capture request PASS

Owner console DOM8B REQUEST FULL PASS (3/3): capture request, capture growth, auto. Candidate 7f2cf30d, focal 0c7794f5, runner 59b92851. Native request/response/resume accepted within tested scope; no independent receipt authentication. Next expose opt-in native request and growth operations through DomainSnapshotProbe and connect existing geometry_query.capture_field in domain_incremental_observer, preserving revision/generation checks, bounded lifecycle and no authoritative publication. Existing default unchanged. No optimization, spill certification or LINKS.

# DOM8B — dynamic capture growth PASS

Owner console DOM8B CAPTURE FULL PASS (4/4): capture growth, auto, irregular (11013671 ml, 3287 leaves), cleanup. Candidate 2db3fb67, focal d72ffa8a, runner a46370c7. Scoped native capture replacement accepted: same revision, full old overlap byte equality, bounded 32 samples per axis, cooperative verification; initial copy synchronous. No independent receipt authentication. Preserve results, no repeat unchanged. Next connect automatic frontier growth to explicit capture request/response with revision and generation checks; reuse existing geometry_query capture_field and observer interfaces. Review staged buffer release/accounting and invalidation before integration. No spill proof, Godot activation, optimization or LINKS.

# DOM8B — automatic directional expansion PASS

Owner console DOM8B AUTO FULL PASS (4/4): auto, expansion, irregular (11013671 ml, 3287 leaves), demand. Policy commits 2459c3d7/cde3ada9/9cf6c701, focal e8fee718, runner 27f3a766. Scoped automatic expansion within immutable capture accepted; no independent receipt authentication. Preserve results, no repeat unchanged. Next authenticated dynamic SDF16 capture growth, with cooperative overlap verification, unchanged revision/generation and bounded memory; reuse existing capture/recorder/dependency mechanisms. NoFrontier is not containment; Limit is not spill. No Godot activation, optimization or LINKS.

# DOM8B — irregular spatial expansion PASS

Owner console DOM8B IRREGULAR PASS capacity_ml=11013671 leaves=3287; FULL PASS (1/1), focal bacfa322 runner 6165c36b. Combined DOM8B scoped 6/6. Exact final cells and recorded dependencies match direct discovery in tested irregular fixture. No independent receipt authentication. Preserve results, no repeat unchanged. Next bounded automatic envelope policy based on actual unresolved exterior frontier, then authenticated capture growth. No spill proof, Godot activation, optimization or LINKS.

# DOM8B — initial native expansion PASS

Owner console DOM8B FULL PASS (5/5): expansion, progressive, irregular DOM8A (11013671 ml, 3287 leaves), demand, cleanup. Candidate documented at 533821c5. Scoped immutable-capture expansion accepted; no independent receipt authentication. Preserve results, no repeat unchanged. Next irregular spatial expansion focal, then bounded automatic envelope policy and authenticated capture growth; review minimax before spill semantics. No Godot activation, optimization or LINKS.

# DOM8B — bounded native expansion candidate, awaiting local validation

Reuse inventory: DemandDiscovery adaptive queue, IncrementalProbe immutable SDF16/RecordingField and existing budgets; DomainExtension requires caller-selected leaves, ExteriorRoute requires waypoints, neither discovers new frontier. 4e23a383 retains exterior tick frontier in opt-in metered map, charges existing seen limit, reopens cooperatively on monotone envelope growth; legacy default unchanged. 86d77d00 integrates expansion within a larger immutable capture, span <=30 root difference, same revision/availability, unsealed progressive terminal only. No dynamic capture growth or automatic policy yet. be071f18 focal checks expansion/direct equivalence, invalid bounds, stale during expansion, resource cap and drain; da577d9a runner groups affected tests only. Run scripts/dom8b-certification.ps1 in MSVC Developer PowerShell, expected DOM8B FULL PASS (5/5). No execution yet. First-seen minimax correctness and irregular expansion remain pending; no spill proof, Godot activation, optimization or LINKS. DOM8A prior 5/5 preserved.

# DOM8A — irregular equivalence PASS

Owner console: DOM8A IRREGULAR PASS capacity_ml=11013671 leaves=3287; FULL PASS (1/1), focal 173a23b8 runner c5597e39. Combined scoped DOM8A 5/5. Preserve results, no repeat unchanged. Native progressive equivalence accepted for tested fixtures; not a maximum capacity or spill proof. Next DOM8B bounded envelope expansion: inventory existing extension/frontier/demand and capture APIs; review first-seen minimax queue before relying on spill semantics. No Godot activation, optimization or LINKS. Owner console only, no independent receipt authentication.

# DOM8A — scoped native validation PASS

Owner console MSVC Developer PowerShell 17.14.13: DOM8A PASS, DOM6D3A PASS, DOM6D3D1 PASS, DOM2C PASS, DOM8A FULL PASS (4/4), candidate documented at ef5727c1. Owner console only; no independent receipt authentication. Preserve all four results, no repeat unchanged. Progressive aligned fixture and legacy compatibility accepted; irregular geometry equivalence and minimax first-seen queue review remain next before DOM8B envelope expansion. No DLL/Godot activation, spill certification, optimization or LINKS.

# DOM8A — native progressive probe candidate

4c99950f adds opt-in progressive mode to IncrementalProbe, reusing immutable capture, DemandDiscovery queue and recorder. Monotone bounded ceiling changes after LevelReached, reset capacity pass, explicit irreversible export seal, early cooperative export rejected. Legacy default unchanged; progressive shell combination rejected until a separate proof policy exists. Seal is structural export permission only, not containment or spill authority. Focal 2d724e8f and runner c50a68b8 cover incremental/direct equivalence on aligned free fixture, budgets, stale and intermediate export rejection, plus affected incremental probe/cleanup/demand regressions. Not executed yet. Run scripts/dom8a-certification.ps1 in MSVC Developer PowerShell; no DLL build required. No Godot binding or runtime activation yet. Next after PASS: review minimax/first-seen queue and irregular geometry equivalence before DOM8B; do not certify spill from this focal. No optimization or LINKS.

# Permanent engineering rule — mandatory reuse inventory before implementation

Before developing any new functionality, including fixes, integrations and new phases, inspect existing components from all relevant previous phases, current repository code, native engine APIs and libraries, GDExtension modules, and already integrated third-party libraries. Check actual implementations, contracts, versions, tests, evidence and compatibility; do not assume absence from a handoff summary or invent APIs. Record what exists, what can be reused directly, what requires adaptation/integration, and the precise remaining gap. Prefer reuse of qualified components over duplicate implementations; justify any new implementation or replacement with concrete evidence of insufficiency or incompatibility. Preserve existing contracts and evidence, run only affected regressions unless broader qualification is justified. If local native source/API or library availability cannot be inspected remotely, request the minimum targeted local inspection before committing to a new implementation. This is a standing gate for all future executors, orchestrators and evaluators, not just DOM8. Carry it forward in every successor handoff.

# DOM integration inventory — scope clarification

See docs/CLEAN_HYDRAULICS_DOM_INTEGRATION_INVENTORY.md. Existing DOM1–7 primitives and scoped evidence preserved. H3 observational function accepted in tested scenarios, not production certification. Proposed separate DOM8 integration follow-up: progressive level, bounded envelope expansion, real spill evidence and unpublished intermediate discovery. No mandatory rectangular shell, no duplicated DOM implementation, no optimization or LINKS. Inventory only; implementation not yet started. Scout path/collider and staged-publication edit gates remain pending.

# H3 discovery-stage stale PASS — containment and path proof next

Owner console hybrid_h3_dom_stale_20261222_120643_761 intended HEAD 2e065cb1 reused DLL: real mouth1 reached rest at step516, local DOM observer active, actual edit revision0→1, STALE unauthorized uncertified, no additional steps, source invalidated, destination rejected, ledger1000000ml unchanged version2, AUTO_DRAIN/P5/matrix PASS and clean close. No repeat of approved focals. H3 observational positive receiver/rest and resource isolation plus active-motion/discovery edit negatives accepted in scoped fixtures. Next containment proof and bounded adaptive envelope/level discovery; distinguish open/mixed/unknown from proven containment, no promotion of local capacity alone. Path byte dependencies and collider freshness authority remain pending, as does staged-publication edit coverage; performance deferred by owner. Owner console only, receipts not independently authenticated. No LINKS or transfer authority.

# H3 discovery-stage stale focal ready

New test_scout_hybrid_h3_dom_stale.gd and scripts/scout-hybrid-h3-dom-stale.ps1 wait for actual real-mouth rest and active pending DOM observer before real terrain edit. Require stale terminal, unchanged steps, no destination visibility, source invalidated, ledger invariant, automatic drain before explicit cleanup, clean close. No native/runtime changes. Reuse DLL. Pending owner execution; timing gate must observe actual pending discovery, not merely queued request. No positive rerun beyond prerequisite motion. Performance deferred.

# H3 active-motion stale PASS — discovery-stage stale next

Owner console hybrid_h3_stale_20261222_120310_456 intended HEAD f6be6e6c reused DLL: edit accepted revision0→1, step8 stopped, STALE unauthorized uncertified, internal motion stopped/body removed, ledger balance/incoming/total1000000ml outgoing0 version2 unchanged, source invalidated, P5 and matrix PASS clean close. No rerun unchanged. Next focal edit while additional DOM discovery pending (before publication), verify stale terminal, no destination publication, ledger invariant and drain; preserve global invalidation. Full containment/path dependencies and performance remain outstanding. Owner console only, no independent receipt authentication. No LINKS.

# H3 active-motion stale focal ready

New test test_scout_hybrid_h3_stale.gd and runner scripts/scout-hybrid-h3-stale.ps1 reuse real mouth1 source fixture, edit actual terrain after at least 8 committed steps while pending, require revision change, stale unauthorized result, internal terminal STALE and unchanged step count/body removed, unchanged ledger, invalid source domain, zero indexed roots and clean close. No runtime/native changes, reuse DLL. Pending local execution. This is active-motion negative only, not full path/collider proof or edit during DOM discovery. No repeat of positive or resource isolation focals. Performance deferred.

# H3 resource isolation PASS — integrated stale negative next

Owner console hybrid_h3_isolation_20261222_115952_512 intended HEAD d5dc59b0 reused native. Exact historical request reproduced RESOURCE_LIMIT seen65536 reads96 peak8472176 bytes, restored domain1 publication capacity1000000ml, RESOURCE_LIMIT/SOURCE_PRESERVED/P5/matrix PASS, clean close revision0. Scoped pre-publication resource failure isolation accepted; no rerun unchanged. Next integrated stale negative on real terrain edit during hybrid motion or discovery, require no authorized result, preserve ledger and drain roots. Other failure classes, path dependency proof, containment and scheduler accounting remain outstanding; performance deferred. Owner console only, no independent receipt authentication. No LINKS.

# H3 resource failure isolation focal ready; positive visual confirmed

Owner confirmed visual rest: scout descended, climbed slightly with accumulated energy, stabilized at bottom. Positive H3 rest visual accepted. Commits 032decbe,13cf2c09,f2041939,64418ca4 implement pre-publication RESOURCE_LIMIT-only cooperative rollback of additional DOM, restore previous lease/result, retain failure receipt separate from source, and direct exact historical failing request focal. Global geometry invalidation and other failures remain fail-closed. Run scripts/scout-hybrid-h3-isolation.ps1 -ReuseNative; no native changes. Require RESOURCE_LIMIT, SOURCE_PRESERVED (same ledger and valid domain), P5 and clean close. No repeat of positive trajectory. Implementation not locally validated; rollback scheduler accounting and stale negative still need verification. No optimization or transfer authority.

# H3 real-mouth rest positive PASS — failure isolation next

Owner console hybrid_h3_rest_20261222_115442_399, intended HEAD 851b1ed9, reused native: 516 steps/517 trace points, local seed root(3,17,18), envelope(0,15,15)..(5,18,21), ceiling288, domain2 capacity281738ml, 608 leaves,91 reads,2040 seen,263768 peak bytes, boundary_at_level=false, solid_shell_proven=false, containment_certified=false, authorized=false. Source ledger and domain validity unchanged, all functional gates PASS, clean close. Shared 346 frames peak2349us p99 2150us overrun7/346=2.0231%, exceeds historical 2% criterion; performance deferred, not qualified. Visual trace gate PASS, owner visual confirmation still pending. No repeat of positive focal unchanged. Next isolate additional DOM resource failure from source publication and validate negative/stale lifecycle; do not waive global invalidation on actual geometry change. Full containment, path dependencies and broader lifecycle remain pending. Owner console evidence only. No optimization or LINKS.

# H3 rest causal recovery — resource limit confirmed; source isolation outstanding

Owner console hybrid_h3_rest_20261222_115243_649: real mouth PASS, 516 steps, seed(48,286,288), envelope(-8,4,10)..(8,22,26), ceiling320, RESOURCE_LIMIT seen65536/65536, reads96, no capacity. Ledger balance/incoming/total 1000000ml, outgoing0, version2 unchanged; source domain_valid true→false due to global cancellation on additional DOM failure. Cleanup/consume/close PASS. Earlier run 115009_367 same terminal UNKNOWN. First causal correction uses rest seed-relative 6x4x7 root local probe, ceiling next root top, no increased limits, no claim of full basin/spill level. For observed seed this gives lo(0,15,15) hi(5,18,21) ceiling288, close to qualified H2 witness. Source failure isolation remains mandatory even if positive probe passes; do not declare H3 closed. Preserve separate P4 and SOURCE_DOMAIN_VALID gates. No native change, reuse DLL. No optimization. Owner visual confirmation still absent.

# H3 real-mouth rest discovery focal ready — pending owner execution

Commits f4e7ac11,34baa7c0,00114db4 add bounded actual segment trace, basin fixture with real mouth index1 (historical V7 selection), no prepublished receiver, rest DOM candidate gate, source stock invariant, replay of actual trace, result consumption and cleanup. Uses current experimental mouth-relative discovery envelope and friction/drag; does not assume H2 manual launch trajectory or capacity repeats. No native changes since approved H3 receiver, run scripts/scout-hybrid-h3-rest.ps1 -ReuseNative with same DLL. Visual confirmation required from owner. Candidate does not certify containment or transport; report boundary/shell telemetry. Stale negative and broader lifecycle/dependency qualification remain pending. Performance deferred. No rerun of existing receiver focal.

# H3 real-mouth existing receiver focal PASS — next rest discovery and visual (2026-12-22)

Owner console evidence hybrid_h3_20261222_114628_619, intended HEAD 441811f1: native build completed, six mouths scan ready (3716ms,223 frames), P2 admission PASS, receiver owner2 observed after 43 steps, 0.358333s simulated, distance1.002794m, velocity y=-4.515248m/s, authorized=false certified=false. P3/P4/H3_CONSUME/P5 PASS, indexed roots0, dom_idle true, clean close and matrix PASS. Shared 22 frames peak/p99 741us zero overruns pending0; scoped measurement excludes prior scan, not global performance qualification. Owner console only, source/build receipt not independently authenticated. Do not repeat this focal unchanged. Next real-mouth downhill/rest DOM discovery and visual trace, stale/unknown negative, preserving stock and cleanup. Existing receiver path observational only; global collider freshness, exact path dependencies, queue/retry expansion and final performance remain outstanding. No optimization or LINKS.

# H3 first integrated mouth-to-receiver focal — pending local build/run

H3 opt-in HYD_SCOUT_HYBRID_RUNTIME=1 now routes existing geo7_session_submit_mouth through native prepare_hybrid_mouth, reusing owned scan admission, retiring scan cooperatively before motion. Single observation slot, explicit consume/cancel, historical default unchanged. Experimental envelope relative to mouth (±8 horizontal, -16/+2 vertical, ceiling mouth root height); friction used as experimental drag, not viscosity. First focal test_scout_hybrid_h3.gd / scripts/scout-hybrid-h3.ps1 reuses qualified vertical receiver fixture, checks actual mouth admission, receiver identity, no authority, unchanged stock, consumption and drain. Run without -ReuseNative (native changes). Performance telemetry only. No visual replay in this first focal; rest via real mouth, visual, stale negative and broader queue/retry/dependency contracts remain pending. No local build or execution yet. Do not claim H3 complete.

# CURRENT — H2 functional focal PASS; H3 observational integration next (2026-12-22)

Owner console hybrid_receiver_20261222_101533_157 at df23f760: contained matrix PASS exit0, 454 steps/258 hits, 17 consistent contacts, 281738ml, EDIT_SDF PASS, EDIT_COLLIDER PASS (same terrain collider, hit y17.75385 to18.4, +0.64615m, SDF residual gate passed), stale old motion/DOM, indexed roots0, accounting integrity and clean close PASS. Budget remains FAIL 7/338=2.071%, peak2146us p99 2050us; deferred by owner, no optimization now. H2 local functional focal closed; H3 observational integration authorized under owner decision. Global collider freshness/coverage and exact path dependency revalidation remain unproven; no certified path, no transfer authority. Next implement isolated opt-in runtime orchestration of native physics jobs, preserve historical default, bounded queue/lifecycle, chronological receiver arbitration, rest DOM discovery, stale/unknown cancellation, and shared accounting. Do not repeat H2 unless affected. Evidence owner console only.

# H2 collider differential focal pending execution (2026-12-22)

90a7fc8a adds actual terrain-only vertical ray before edit and bounded physics-frame observation (5s maximum) after edit. Require changed hit height >0.1m and new hit SDF residual <=0.125, alongside prior stale token, SDF sign change, stock and drain gates. This is local collision-response evidence, NOT global collider coverage or authenticated mesh revision. No runtime authority added. Runner separates BUDGET_UPPER from functional verdict per owner authorization, retains historical VerifyEvidence semantics, requires ACCOUNTING_INTEGRITY. Run contained focal with -ReuseNative once; no optimization or unrelated campaigns. If witness passes, still establish engine freshness contract before certified path authority; observational H3 design may proceed with explicit unknown/stale restrictions. Unexecuted.

# CURRENT OWNER DECISION — functional validation before optimization (2026-12-22)

Owner explicitly directs continuation without performance optimization: validate functionality first, optimize afterward. Owner confirms terrain edit was visually observed in hybrid_receiver_20261222_101030_737. Preserve the actual work-only budget FAIL (7/333, 2.1021% vs 2%, peak2835us, p99 2090us); do not relabel PASS, relax thresholds, repeat unchanged benchmarks, or spend time tuning scheduling/coverage now. Performance qualification is deferred, not waived for final acceptance. Continue H2 functional closure: authenticate collider coverage/freshness contract and demonstrate changed collision response after real edit, with stale/unknown fail-closed behavior; then proceed to H3 observational integration once functional prerequisites pass, recording budget as outstanding rather than a blocker to functional-only work. Preserve existing evidence, mass/stock invariants, bounded resources, dependency revalidation and cleanup. No LINKS, transfer authority, or production certification. Prior instructions blocking H3 solely on budget are superseded for functional-only integration; collider correctness remains a prerequisite. No new tests required for this documentation decision.

# H2 work-only budget and real SDF edit (2026-12-22)

Owner console hybrid_receiver_20261222_101030_737 at 911a5973: 454 steps/258 hits, 17 consistent contacts, capacity281738ml, stock and drain PASS, EDIT_SDF PASS (+0.244148 to -0.244148, revision0 to1), stale motion and DOM PASS. Work-only shared budget 333 frames, peak2835us p99 2090us 7/333 overruns (2.1021%, limit2%) FAIL; matrix FAIL despite exit0. Replay excluded from shared samples, DOM diagnostic still includes replay. No owner visual confirmation of edit yet. Collider rebuild remains unproven. Do not rerun unchanged focal or relax budget. Next causal replan: identify expensive physics/coverage slices, reserve dispatch headroom, authenticate local engine collider API and prove edited collision response. Preserve functional evidence; H3 blocked. Owner console evidence only.

# H2 grouped recovery: functional PASS, budget qualification caveat (2026-12-22)

Owner console hybrid_receiver_20261222_100504_963: edit invalidation and drain PASS, visual penetration reported (replay after edit), budget FAIL 11/345 overruns. Recovery 4a0ae7f8 batches swept coverage and replays before edit. Owner console hybrid_receiver_20261222_100714_634: matrix and runner PASS, 454 steps/258 hits, 17 consistent contacts, 281738ml, edit accepted revision1, old motion and DOM STALE, indexed roots0, clean close. Owner confirms no visual penetration but did not see edit. Shared peak2198us p99 1949us 4/994 overruns; replay added ~649 active frames, diluting denominator, so budget gate not independently qualified for work-only interval. Motion total94802us vs 60525us pre-coverage. Next: isolate replay from budget samples without resetting prior work, show edit with camera retained, verify actual SDF change and collider rebuild via authenticated engine interface or explicit fail-closed limitation. No repeat of unrelated geometry tests. H3 blocked. Evidence owner-reported.

# H2 grouped coverage/edit/drain focal (2026-12-22)

b4f59cdc/b35db89f and subsequent commits: bounded swept SDF availability before every motion step; stale token negative; real accepted brush edit after contained observation must invalidate old motion token and DOM result; retire leases before combined budget verdict, require zero indexed roots. Existing native publication already revalidates recorded roots through capture_scout_root and generation callback; observer compares full captured bytes. No independent duplicate mechanism. Collider freshness remains UNPROVEN: repository lacks local custom engine extension_api.json and no authenticated collider revision/coverage API was identified. Do not treat SDF availability or sparse contact agreement as mesh certification; no resume/authority after edit, H3 blocked until engine contract resolved. Run one contained focal -ReuseNative; no C++ changes. New gates unexecuted. Legacy VerifyEvidence is historical recovery only. Edit wall time charged conservatively; may exceed budget and needs causal diagnosis if so.

# H2 runner recovery PASS (2026-12-22)

Owner confirmed RECOVERED_LOG_GATES PASS=True original_exit=owner_reported_0 for hybrid_receiver_20261222_095836_106. Preserve original runner FAIL and recovered log verdict; no simulation rerun. Contained geometry and scoped shared budget PASS. Next work: collider coverage/freshness and geometric dependency revalidation, then full drain accounting. H3 remains blocked. Evidence owner-reported, not independently authenticated.

# H2 shared budget PASS; runner gate recovery (2026-12-22)

Owner console hybrid_receiver_20261222_095836_106: 330 active frames, combined peak2086us p99 1989us overrun ratio1/330=0.303%, pending0, faults0. All internal gates PASS, geometry unchanged 281738ml, 17/17 contacts, clean close, exit0. Outer FAIL caused by contained mode selecting receiver-only P1/P1_STOCK/NATIVE_COMPOSITE gates. Corrected dispatch and added -ContainedOnly -VerifyEvidence for existing stdout/stderr, no rerun. Original exit owner-reported, not independently authenticated. Preserve original verdict. Remaining H2 collider coverage/freshness and dependency revalidation, full drain accounting; no H3 or LINKS.

# H2 budget recovery implementation (2026-12-22)

557533ac/df7b0c05 and subsequent focal harness change: prior physics elapsed and step count deducted from next process geometry allowance; multiple physics callbacks accumulate; pause new steps at 1600us prior charge, cooperative tail remains non-preemptible. Active combined samples gate nominal overrun ratio <=2%, p99<=3000us, peak<=4000us, zero pending charge and accounting faults. Separate maxima retained diagnostic only. Experimental harness, not production orchestrator; excludes unrelated engine work and post-E9 session ticks, and final drain/replay. No native changes. Owner run contained focal once with -ContainedOnly -ReuseNative; no independent repeat of geometry. Unexecuted code; freshness/dependency gates remain.

# H2 contained focal — geometry PASS, budget gate FAIL (2026-12-22)

Owner console evidence hybrid_receiver_20261222_095141_389: 608 leaves, 104 reads, 281738ml, boundary=false, boundary_at_level=false, solid_shell_proven=true, publication_status=1, containment_certified=false, authorized=false. REST_PROOF_TELEMETRY, REST_CANDIDATE, stale control, stocks, visual trace and clean close PASS. 454 steps, 258 hits, 17/17 SDF samples consistent. Physics batch p99 1835us peak2325us, DOM peak2016us, 2 overruns/321 active frames (denominator not necessarily aligned), zero accounting faults. Combined separate maxima4341us exceeds4000us gate; matrix FAIL despite process exit0. Preserve functional evidence; do not repeat geometry independently. Next causal recovery: integrate physics work accounting and DOM scheduling across actual frame boundaries, distinguish measured combined cost from separate maxima, retain 2ms nominal/4ms peak/p99 and overrun criteria. No threshold relaxation. Dependency revalidation and collider freshness still pending. No H3 or LINKS. Console evidence not independently authenticated.

# H2 visual acceptance and contained focal (2026-12-22)

Owner confirmed visible recorded trail followed by Scout replay; visual gate PASS. Next focal uses the same real basin and actual rest seed, with envelope roots (0,15,15)..(5,18,22), ceiling 18m. Existing terrain walls exceed ceiling on all four sides and bottom; expected boundary_at_level=false and solid_shell_proven=true, still unauthorized and containment_certified=false pending dependency/freshness gates. Run scout-hybrid-receiver.ps1 -ContainedOnly -ReuseNative with previously built H2 DLL. No native changes in this focal. No repeat of approved open/receiver matrix. New fixture not yet executed.

# H2 observational matrix PASS — owner evidence 2026-12-22

Owner console evidence hybrid_receiver_20261222_092641_462: DOM2 FULL PASS 8/8; native build and both Godot cases PASS, exit 0. Receiver 137 steps, 35 hits, 3/3 consistent SDF samples, 14646us total, physics batch peak/p99 1804us, DOM peak1953us, combined upper3757us. Rest 454 steps, 258 hits, 17/17 consistent, 59583us total, physics batch p99 1826us peak1867us, DOM peak1998us, combined upper3865us. Zero DOM overruns and budget faults both cases; stocks and clean close PASS. Rest capacity9502441ml, boundary_at_level=true, solid_shell_proven=false, containment_certified=false, authorized=false: expected open negative. Visual trace programmatic PASS; owner visual confirmation pending. Console evidence only, not independently authenticated. No repeat of these cases absent affected changes.

Next H2: actual contained positive basin and dependency revalidation, collider freshness/coverage, integrated shared budget accounting. Sparse SDF samples and sum of separate peaks are not certification. H3 remains blocked; no LINKS or transfer authority.

# H2 checkpoint — grouped observational validation pending (2026-12-22)

H1 remains observational PASS (rest focal 090629_345). H2 implementation through c16dfa5c adds level-aware envelope telemetry, optional conservative rectangular solid-shell proof with recorded dependencies, native contact/SDF samples, physics batch timing, DOM publication timing and replay of actual trajectory. The existing real rest fixture is intentionally an OPEN negative for containment: lateral bounds do not enclose the basin at ceiling 19m. Do not treat its published observational candidate as a reservoir certificate. The deterministic demand test covers the positive solid shell and negative open/mixed/unavailable/stale cases. No production authority or LINKS.

Owner next: from Developer PowerShell run scripts/dom2-certification.ps1 then scripts/scout-hybrid-receiver.ps1 with GodotExe and WITHOUT ReuseNative. One grouped run, report full verdict and CONTACT_SUMMARY, REST_DISCOVERY, PHYSICS_BUDGET, SHARED_DOM_BUDGET, COMBINED_UPPER_US, visual observation and clean close. No prior H1 reruns separately. At most one focal recovery before causal replan.

Remaining H2 gates: actual positive contained basin with free interior seed, incremental proof integration and dependency revalidation evidence, collider coverage/freshness (sparse contact agreement is not proof), true shared scheduling and combined active-frame percentile/overrun accounting (current sum of peaks is diagnostic only). Visual replay must be owner-confirmed. No H3 until these gates pass. All new code uncompiled/unexecuted as of this checkpoint. Preserve historical backend.

## H1 observational functional PASS — owner evidence (2026-12-22)

DOM-specific focal 090629_345 PASS after 19a9d68e: 454 steps, 37691us total, 212us peak, stale rest PASS, domain 2 publication_status=1, 4678 leaves, 9502441ml, 24 reads, boundary=true, mixed=true, authorized=false, stocks and clean close PASS. Preserve receiver evidence 085643_411; no repeat isolated motion/receiver/rest tests. Evidence owner console only. H1 observational functional path demonstrated, not full certification. Next H2: inspect boundary semantics and physical containment (open envelope not proof), mesh/SDF coverage/freshness and shared full-frame budget including publication; combine with actual trajectory visual replay and affected DOM regression checks, then H3 orchestrator integration only after gates. No LINKS or production backend switch. Publication optimization touches shared runtime worker; qualify affected regression and time budget before production acceptance.

## H1 DOM publication causal recovery (2026-12-22)

Owner console receiver run 085643_411 PASS: 137 steps, 8 detailed queries, 9921us total, 190us peak, stocks and close PASS. Rest initially failed; focal 090003_773 after stationary window fix: 454 steps, 37388us total, 188us peak, STALE_REST PASS, DOM LEVEL_REACHED 4678 leaves, 9502441ml, boundary=true, publication_staged=true without terminal publication status, stocks and close PASS. Evidence is owner console, not authenticated artifacts. Causal bottleneck: publication worker calls one native operation per invocation; at least 4678 leaf operations before curve and dependency proof. Commit 19a9d68e batches up to 256 single-operation calls within supplied ops/us, checks revision/generation each iteration, returns actual charged ops. No native change. One new DOM-specific focal run with -ReuseNative -RestOnly; inspect terminal publication and budget diagnostics, do not rerun receiver. Boundary/containment and full-frame budget still unqualified; no transfer authorization. Single native operation can exceed remaining time; measure rather than assume hard bound.

## H1 grouped observational campaign ready for first local build (2026-12-22)

Run `git pull --ff-only origin exp/v3-clean-hydraulics` then `./scripts/scout-hybrid-receiver.ps1 -GodotExe ../godot_geo7/godot/bin/godot.windows.editor.x86_64.exe` from sandbox_v3_clean. Do not reuse old DLL. Runner builds once and executes receiver and basin/rest (including stale revision rejection) in separate worlds. Report both logs, build errors if any, and evidence directory. This is observational only: collider freshness, continuous SDF proof, physical containment and full-frame budgets remain unqualified. No transport or production backend switch. One focal recovery maximum before causal replan.

## H1 implementation checkpoint (2026-12-22)

Native observational segment binding, cached conservative bounds (maximum 16 domains), experimental CharacterBody3D adapter, one-shot rest discovery request and receiver runner are published. Opt-in HYD_SCOUT_HYBRID_BASIN adds downstream and lateral walls to V7; not yet exercised. No build or runtime validation performed. Next: wire basin rest case and unavailable/stale negative into grouped campaign, inspect collider identity and seed/containment, verify parser/build and stock invariance. Do not claim certification from collision alone. Existing production backend unchanged. No LINKS authorization.

# CURRENT HANDOFF — Hybrid Scout / native collision + SDF hydraulics (2026-12-22)

Owner decision: adopt hybrid architecture; freeze the custom contact/slide/edge solver as historical reference. This section supersedes ALL earlier next actions, including V7 custom solver recovery and SCOUT-2 implementation prescriptions. Preserve source, commits, tests and scoped evidence; no deletion, rollback, or hydraulic authority. Baseline checkpoint 34f2fdb3eff6032535e92d912de3ed74fcf47ca8. Contract invariants remain binding; implementation-specific custom contact prescriptions are historical.

## Evidence and decision
Custom real V7 failed repeatedly: two committed ballistic steps, ~52.7s wall time, ~26k contact operations by frame 3000, no supported motion or receiver. Last run 5c5_v7_20261221_202303_614; diagnostic V7_FIELD output filtered by runner, not evidence of absent instrumentation. Native PoC (test 753870b8, runner 34f2fdb3) owner run native_poc_20261222_083852_431: supported=true, departed=true, 60 hits, 186 steps, total measured loop work 8309us, peak 421us, mean 44.7us/step; stock invariant and clean close PASS. Composite FAIL because receiver_box=false: trajectory x=2.332429 y=18.28238 below receiver y=[19,20). Not proof of a native physics defect or of fixture correctness. No certified receiver, no DOM discovery from rest, no full frame budget or general terrain qualification yet. Console evidence only, not independently authenticated. PoC uses 25mm sphere, collision mask 1, dt=1/120, zero explicit tangential drag, velocity projection, four steps per physics frame; these are experimental choices, not final physical parameters.

## Architecture and ownership
- Preserve GEO/SDF as authoritative volumetric geometry, DOM discovery/capacity/ownership/mouths, LEDGER and lifecycle, mod properties, dependency index, scheduler, event-driven retry, destination arbitration, section proof, telemetry and visual replay. LINKS remains future, explicitly unauthorized.
- Native Godot collision queries propose motion against Voxel Tools terrain collision mesh. Start with existing move_and_collide PoC or PhysicsServer3D body_test_motion; isolate behind a backend interface, no persistent dynamic mass or global time-scale changes. Preserve analytic ballistic math where useful; bounded simulated dt/substeps independent of render FPS. Apply mod-derived gravity/drag/impact policy, distinguish probe radius/margin from liquid volume. Collision mask/RID must select terrain only. Use world/local transforms consistently. No automatic acceptance of nonterrain hits.
- Backend outputs chronological motion segments with start/end, velocity, simulated time, phase, hit point/normal, support, collision availability and terrain revision/generation; account for actual travel and remainder, not requested displacement. Use native contact/support/loss-of-support rather than custom affine seam solvers. Rest is only a candidate, not proof of containment. No polling at rest.
- Collision mesh is a proposal source, not authoritative SDF. Establish collider coverage, LOD, freshness after edits and unload; absence of collision is not proof of free space. Unknown or stale coverage suspends; if freshness cannot be established, remain observational. Track SDF dependencies along trajectory and revalidate before publishing certified results. Near-contact SDF/mesh discrepancy needs explicit conservative tolerance and proof; do not silently waive MIXED or bridge unproved segments. Separate observational candidate from certified path; no transport on either in this phase.
- Check existing DOM receiver membership and level chronologically along each actual segment, exclude source, arbitrate explicit sinks; no AABB-only receiver. At stable rest with no earlier receiver, send seed to existing DOM discovery, validate free seed and containment/capacity/boundaries using SDF. Open slope/escape/unknown are not reservoirs. Discovery request staged and bounded, no stock admission or automatic link. Future section/rate proof remains SDF-based.
- Preserve custom backend and historical tests as reference; do not extend or repeatedly run them. Do not silently fall back to it on unknown mesh coverage. Existing default runtime remains unchanged until explicit backend integration gate; use isolated experimental selector, then switch only after approval.

## Execution — short integrated path
H1 (next): implement isolated native backend adapter and connect actual segment stream to existing receiver arbitration / DOM discovery interface. Reuse V7 slope and add a geometrically valid receiving depression or receiver intersecting actual downhill trajectory; document fixture changes before execution. One combined run: positive existing receiver, rest seed -> new DOM candidate, negative open/no-outlet or unavailable/stale geometry control. Reuse existing stock, cleanup, revision and budget assertions. No artificial steering, no forced receiver, no new synthetic contact solver.
H2: evaluate integrated evidence; record native work and complete frame cost, simulated vs wall time, actual contact/support/departure, first receiver, DOM capacity, stock invariance, stale/unknown rejection, clean drain and visible actual trajectory. Nominal shared 2ms budget, <=2% active overruns, p99<=3ms, peak<=4ms; distinguish PoC microtiming from scheduler measurements. At most one focal recovery run for this block; if still failing, causal replan rather than expanding unit-test loops. Only affected regressions, grouped in same run where feasible.
H3: integrate approved backend into ScoutOrchestrator/ScoutJob, preserving leases, limits (400m, 20000 steps, 32768 roots, 128MiB shared, 16 active/256 pending), chronological arbitration and event-driven suspension. Main-thread physics access at valid physics synchronization points; do not block physics thread or assume arbitrary worker access. Validate one real integrated positive/negative matrix and owner visual confirmation, then phase 6 checkpoint. No LINKS or active transfer until separately authorized.

Owner runs local tests; publish exact commands and evidence. Do not claim compilation or certification without execution. Keep R3.2 optimization freeze; only correctness and budget-contract work. Current next action H1 implementation, not another custom V7 rerun.

---

# HISTORICAL REFERENCE — superseded custom Scout continuity plan and evidence

## CURRENT HANDOFF — 5C.5 functional search expansion + visual certification (2026-12-21)

Owner-confirmed direction: these are two complementary fronts of the same phase, not a repetition of the already qualified ballistic search. Functional front expands gravitational exploration through contact, supported sliding, loss of support and renewed fall toward a receiver. Visual front observes the actual runtime trajectory to diagnose and certify that expansion; it must not simulate an alternative path, alter physics or grant authority. Preserve all prior scoped approvals; historical "next" entries below are superseded by this current plan.

Baseline: real ballistic receiver discovery, obstacle rejection, stock invariance, recovery, queue and endurance already have scoped PASS evidence. V1 real gravity and human-visible replay PASS. V2–V6 isolated mathematical/support controls PASS, but integrated continuous contact behavior is not certified. V5 real obstruction is a scoped negative control, not proof of sliding. V7 composite and V8 depression remain open.

Causal gate: ScoutOrchestrator constructs ScoutJob(*request) with recovery=false. Production observational jobs therefore stop at ContactUnresolved. Optional diagnostic recovery attempts one begin_slide/confirm_slide/evaluate_support sequence; continue_slide is not dispatched and approximate paths are excluded from receiver arbitration. Do not merely enable recovery or remove the approximate guard.

Execution order:
1. Reproduce the existing default and diagnostic job behavior with deterministic plane fixtures; preserve negative controls.
2. Implement bounded contact/slide continuation with explicit certified versus approximate segments, support loss and renewed ballistic motion. Require geometry/dependency proof, revision/generation/epoch validity, conservative path/step/root budgets and fail-closed UNKNOWN. Extend receiver arbitration to certified segments only; never bridge an uncertified gap.
3. Qualify affected controller/job transitions and regressions, then real Godot V2–V6 controlled terrain: slope, rest, impact, obstruction and support loss. V7 composite fall/contact/slide/fall/receiver and V8 depression/no outlet follow. Reuse unaffected prior evidence.
4. Visual certification runs alongside each integrated case: actual sampled position, velocity, phase, contact/support state, distance and physical time where instrumented; visible marker, oblique follow camera, persistent trail and slow replay. Distinguish sampled trace from complete internal proof; do not infer contact or continuity from interpolation. Human confirmation complements quantitative gates, never replaces them.
5. Final 5C.5 matrix and phase 6 checkpoint: positive receiver and negative/no-outlet cases, physical coherence, no penetration, valid transitions, unchanged stocks, bounded resources, stale/UNKNOWN rejection, clean drain and owner visual confirmation. No LINKS implementation or transport authority without explicit authorization.

Keep R3.2 performance optimization freeze. Required correctness and budget-contract fixes are in scope; speculative speed tuning is not. Nominal 2ms scheduler budget, owner policy <=2% active overruns, p99 <=3ms, peak <=4ms, zero functional/conservation/budget-contract faults; conservative existing <=1% gate may be retained. Consolidate implementation and affected tests per block; at most two focal recovery rounds before causal replanning. Owner runs local tests; publish commands and evidence, do not claim execution or independent authentication absent proof.

Current next action: step 2 design/implementation of certified continuity. Step 1 causal focal PASS in owner local MSVC run 5c5_causal_20261221_192057_727: C5_CAUSAL PASS default_contact diagnostic_single_slide. Test commit 6acb74a8, runner 14bd4704. Owner console evidence only; source receipt and full log not independently authenticated. Runtime unchanged since read-only velocity telemetry fix 16085d16. Preserve the historical causal fixture against the pre-change baseline; do not require the corrected production path to retain the defect.

Step 2A restricted multi-root support candidate a59f7892; focal c518d86f and runner f296c7c3. Owner MSVC run 5c5_multiroot_20261221_192326_147: C5_MULTIROOT PASS crossing unknown discontinuity curved stale edge budget. Console evidence only, not independently authenticated. New helper is not dispatched by runtime; existing single-root certificate remains unchanged. Next: certify contact transition and cooperative dependency/budget accounting before integrating multi-root support; edge rejection is not edge departure proof.

Step 2B affine clearance-shell contact approach candidate 383f05ca, focal 392a697c, runner f237c7b8. Owner MSVC run 5c5_approach_20261221_192548_197: C5_APPROACH PASS continuity time tangent clearance stale unknown curved edge. Console evidence only, not independently authenticated. Restricted shell response (field threshold 0.002, clearance <=0.01m), not exact impact; caller must prove prefix to lo. No runtime dispatch yet. Next: integrate contact prefix and shell response with explicit arc accounting, cooperative dependency/budget enforcement and receiver arbitration before extending supported motion. Verify compatibility of the shell threshold with actual contact bracket; do not assume focal lo matches runtime lo.

Step 2C explicit controller contact commit 04f6115f, focal 127ba33b, runner 0897e675. Owner MSVC run 5c5_controller_20261221_193126_204: C5_CONTROLLER PASS contact arc continuity accounting unknown stale reach. Console evidence only, not independently authenticated. Explicit controller method qualified on affine fixture; production ScoutJob dispatch unchanged. Next: supported multi-root continuation with bounded reads, dependency recording and separate slide arc arbitration; preserve diagnostic path and do not enable production dispatch until integrated gates pass.

Step 2D restricted supported multi-root continuation 2be95410, focal 6d1010ea, runner 6d553a1f. Initial owner run 5c5_continuation_20261221_193315_301 failed line 31 (first slide proof). Recovery 75ed87ed uses the restricted affine swept clearance certificate directly rather than generic 1/16m quantized envelope, which can intersect the floor at the 0.002 field shell. Owner rerun 5c5_continuation_20261221_193434_524: C5_CONTINUATION PASS crossing continuity receipts unknown stale, unchanged focal. Causal mechanism consistent with recovery; full logs not independently authenticated. Explicit controller path only; production dispatch unchanged. Next: prove continuous edge departure and renewed ballistic motion using real shared geometry, not provider switching. Remaining gates include per-read cooperative budget accounting, dependency invalidation, slide arbitration and affected legacy regressions before production dispatch.

Step 2E restricted convex seam departure candidate c7bca0ca, focal 35f587f6, runner c1516730. Owner local MSVC run 5c5_edge_20261221_193750_325: C5_EDGE PASS convex seam continuity unknown stale uphill flat discontinuity curved. Console evidence only. Restricted horizontal source, positive axial X motion, zero drag, two continuous affine roots; proves supported prefix to descending seam, not subsequent ballistic clearance. Next integrate explicit controller transition and certify renewed ballistic arc against the same provider, preserving budgets and dependencies. General slope/orientation/friction and production dispatch remain open.

Step 2F explicit controller edge transition 5d33c75e, integrated focal 29bb63cc, runner bb79ceb8. Initial owner run 5c5_edge_controller_20261221_194007_885 failed line 48 (no committed post-edge ballistic arc). Recovery d3eddbb1 adds a restricted affine ballistic prefix <=10 ms, charging a full step, with endpoint positive clearance and concave field along gravity. Owner rerun 5c5_edge_controller_20261221_194100_280: C5_EDGE_CONTROLLER PASS integrated contact slide edge ballistic. Console evidence only. This proves one post-seam prefix, not sustained ballistic continuation or receiver discovery. Next: extend certified ballistic continuity until generic proof can resume or a new certified contact occurs; test negative post-seam geometry and resource limits. Preserve restricted scope and no production dispatch. Generalization and cooperative accounting remain open.

Step 2G sustained restricted post-edge ballistic prefixes 8fd8efc1, focal a8ccf0e6, runner 0385decd. Owner local MSVC run 5c5_edge_flight_20261221_194256_660: C5_EDGE_FLIGHT PASS continuous ballistic prefixes and safe recontact. Requires >=3 contiguous receipts and safe ContactUnresolved at next collision, same geometry provider. Console evidence only. Distance charged conservatively per prefix; step count still increments per prefix and full-step remaining-distance precheck remains conservative. No proof of second contact recovery or receiver discovery. Next generalize seam departure direction, slope and friction, then cooperative accounting/dependencies and receiver arbitration before ScoutJob dispatch. Earlier next-action entries are historical.

Step 2H horizontal seam drag/oblique generalization 34d1c2e2, extended focal e2da8874. Owner local MSVC runs 5c5_edge_flight_20261221_194425_899 and 5c5_edge_20261221_194453_442 both PASS. Extended helper focal checks drag velocity, oblique displacement, unreachable seam and lateral exit rejection. Integrated flight regression remains zero drag; do not claim integrated drag/oblique certification. Console evidence only. Next inclined source plane and other seam orientations, then integrated controls. Existing production dispatch remains unchanged.

Step 2I inclined seam helper 82f00163, focal 6b8262f5, runner 17df54f0. Owner local MSVC run 5c5_inclined_20261221_194626_047: C5_INCLINED PASS slopes drag continuity unknown stale uphill flat curved discontinuity. Three slopes, drag 0 and 1, positive X seam, two affine roots. Console evidence only; not controller integrated. Next generalize signed X/Z seam orientation and post-seam root selection, then integrate inclined/drag controls. Production dispatch unchanged.

Step 2J signed X/Z orientation adapter c40c4e37, focal 66f5626a, runner a2647f31. Owner local MSVC run 5c5_oriented_20261221_194807_926: C5_ORIENTED PASS signed XZ slopes drag continuity unknown stale obstacle curved. Sixteen positive combinations and 32 geometric negative controls; invalid axis/sign also rejected. Console evidence only. Next integrate oriented departure into controller, including destination root selection at negative-facing seams and ballistic extrema bounds for nonzero vertical launch velocity. Do not enable production ScoutJob dispatch yet. Integrated inclined/drag/orientation tests and cooperative accounting remain open.

Step 2K oriented controller integration e915f1ad, focal d6a60812, runner e835528a. Owner MSVC edge-controller 5c5_edge_controller_20261221_194952_137 and edge-flight 5c5_edge_flight_20261221_194955_763 PASS. Integrated focal initially failed at seam admission, then contact admission, then inconsistent fixture horizon; fixture-only changes a6ea1ae5, 0906b7aa, b957fa95. Final owner run 5c5_oriented-controller_20261221_195218_228 PASS all 16 signed X/Z, ascending/descending, drag combinations, missing destination rejection and first ballistic receipt. No runtime changes during recovery. Console evidence only. Next repeated certified contact/slide/departure cycles in one controller with receipt continuity and bounded accounting; audit edge-launch handback and stale receipts before ScoutJob dispatch. Production dispatch remains unchanged; no receiver or transfer authority.

Step 2L second contact: receipt reset 1793813a, focal ef5075d5, runner 358d4430. Initial owner run 5c5_repeat_20261221_195401_916 failed at second commit_contact_approach after five ballistic arcs. Runtime recovery 25304707 retains exact affine recontact witness before generic quantized prefix loss. Owner run 5c5_repeat_20261221_195447_869 PASS after four arcs, second contact and supported continuation on unchanged continuous geometry. Console evidence only; affected regressions and negative recontact controls pending. Audit witness root binding, horizon/path budget and stale/unknown rejection before production dispatch. This is one departure and two contacts, not two complete departure cycles. No receiver or transfer authority.

Step 2L affected regression closure: owner MSVC controller 5c5_controller_20261221_195524_099, continuation 5c5_continuation_20261221_195526_551, edge-controller 5c5_edge_controller_20261221_195528_904, edge-flight 5c5_edge_flight_20261221_195531_292, oriented-controller 5c5_oriented-controller_20261221_195534_299 (16/16) all PASS after 25304707. Repeat focal PASS 5c5_repeat_20261221_195447_869. Console evidence only. Next audit and negative controls for affine recontact witness binding, full arc budget, dependency and stale/unknown rejection; then bounded ScoutJob dispatch and supported receiver arbitration. No production activation yet.

Step 2M recontact guards: root and arc budget binding 5c1ce170; focal f941dcae, runner 164aab727. Owner repeat 5c5_repeat_20261221_195739_603 PASS. Initial guard run 5c5_recontact-guards_20261221_195735_748 rejected the fixture's expectation of ContactUnresolved after seven steps; actual ResourceLimit was correct. Fixture-only correction ce3df0fc. Owner 5c5_recontact-guards_20261221_195819_244 PASS all five scenarios: positive, unavailable, stale field, generation mismatch, step exhaustion. Console evidence only. Next bounded ScoutJob dispatch design and implementation, including dependency recording and certified slide receiver arbitration; production activation remains pending. No transfer authority.

Step 2N opt-in autonomous ScoutJob 6bf68a22, focal 8e4ce788, runner 80fced7d. Owner causal regression 5c5_causal_20261221_200052_060 PASS. Initial job focal 5c5_job_20261221_200047_005 failed because fixture conflated step reservation with motion commit; fixture-only correction 6dcf2cd6. Owner 5c5_job_20261221_200135_231 PASS: 2 contacts, 9 supported segments, 4 ballistic segments, terminal Supported (6). Console evidence only. Terminal Supported is not certified rest or receiver discovery. Next supported-arc receiver arbitration with cooperative bounded work, dependency sealing and explicit terminal reason; continuity destination interface currently blocked and orchestrator default unchanged. No transport authority.

Step 2O supported destination probe e8380a3b, isolated focal ab535639 and runner 9e0cabcc: owner reports PASS (no evidence path supplied). Opt-in job arbitration 9bf2f900, integrated focal f8e47e0e, runner b5c62934. Initial publication failures 5c5_job-slide-dest_20261221_200533_318 and 5c5_job-slide-dest_20261221_200619_606; causal replan identified strict FREE guard. Fixture f9d0b184 uses floor 5.4985m, receiver lower plane 5.5m, shell 5.5005m. Owner 5c5_job-slide-dest_20261221_200827_124 PASS: lower 0.00050001, upper 0.065, steps 15, state 6, x 1.04569, arbitration 15, supported receiver sealed/revalidated and epoch invalidation. Affected regressions 5c5_job_20261221_200538_663 and 5c5_causal_20261221_200544_123 PASS. Console evidence only. Next: sink conflict/unknown ordering, numerical boundary and bounded-work audit, terminal reason/rest and production opt-in integration before real Godot certification. No transport authority.

Step 2P supported sink arbitration focal 5ebc7e00, runner b9c0e6d6: owner 5c5_slide-sink_20261221_200952_768 PASS ordering unavailable stale unauthorized material overlap multiple. Console evidence only. Next numerical boundary and bounded-work audit; rest/terminal reason and production opt-in remain open. No transport authority.

Step 2Q workload focal 943d2176, runner dceb7f18: owner 5c5_slide-budget_20261221_201103_880 PASS 10000 samples, p99 24.7us, peak 304us, signed boundaries and declaration/interval caps. Empty DOM and 256 nonoverlapping declarations; not worst-case integrated frame certification or exhaustive numerical proof. Console evidence only. Next audit seam continuity and rest/terminal reason before production opt-in. No transport authority.

Step 2R MAIN INTEGRATION: owner directs reuse of prior isolated evidence and advancement on main integration path, no redundant focal campaign. Orchestrator a5e8fe3a enables certified continuity by default, configurable only when idle. Owner real Godot regression 5c5_real_gravity_20261221_201409_863 PASS candidate: receiver 2 unauthorized, stocks unchanged, six samples, gravity 9.809995546–9.810003140, peak 1867us, 290 active frames, zero overruns, zero residual roots, clean close. Console evidence only; receipt counters zero after retirement, not proof of contact. NEXT MAIN GATE: prepare controlled real terrain V7 composite fall/contact/slide/departure/fall/receiver with actual runtime trace, then V8 negative; reuse prior isolated evidence. No links or transport authority.

Design constraint for step 2: existing contact bracket certifies only its lower free prefix, not exact physical impact. The current impact response changes velocity at that prefix using a later crossing estimate; do not relabel this as certified. Existing planar support certificate requires the full slide and vertical probe inside one affine root. Cross-root support and edge departure therefore need explicit proof, with UNKNOWN fail-closed; no approximate-to-certified promotion by flag change. Keep receiver arbitration disabled for any path containing an uncertified gap. No new runtime approval claimed.

## 5C.5-B — analytic V1–V6 and V1 real PASS (2026-12-21)

Owner local evidence (not independently authenticated):
- 5c5_gravity_20261221_183329_539: six cases, 120 ballistic steps PASS.
- 5c5_contact_20261221_183440_386: V2 slope, V3 drag, V4 impact PASS.
- 5c5_support_20261221_183647_333: V3 rest, V5 blocked, V6 resumed candidate and UNKNOWN controls PASS; fixture type fix ee78f712.
- 5c5_real_gravity_20261221_184014_493 at 16085d16: six actual position/velocity samples, five gravity estimates 9.809995546–9.810003140 m/s², receiver 2 unauthorized, stocks unchanged, peak 1800 us, 286 active frames, zero overruns, zero indexed roots, clean close. Native change read-only velocity telemetry; initial misplaced insertion fixed before PASS.
- Real gravity inferred from speed squared versus vertical displacement, not direct physical clock instrumentation. Synthetic support loss switches providers, not a continuous integrated edge crossing. V2–V6 real contact trajectory remains open.
- Next: controlled real terrain slope/contact fixture, continuous slide and support-loss trace, then composite V7 and depression V8; no LINKS authority, preserve R3.2 freeze.

## 5C.5-A visual replay — PASS

Owner run 5c5_visual_20261221_183033_516 candidate e9c3db68, matrix PASS and owner explicitly confirmed visible motion. Six sampled positions steps0–5, x0 z18 y22 to20.75 in 0.25m increments, receiver2 unauthorized, stocks unchanged, peak2104us 1/287 overruns, zero residual roots and clean close. Replay outside measured hydraulic interval. This proves sampled downward displacement, not acceleration, velocity, contact or full internal trace. Next 5C.5-B V1–V6: inspect actual motion integration and time/velocity semantics, qualify gravity and contact with deterministic controls and real terrain; no physics changes before causal diagnosis. Owner logs not independently authenticated. Optimization freeze unchanged.

## 5C.4 endurance — scoped PASS

Owner run 5c4_endurance_20261221_181800_467 candidate 3591548a. First run 181655_648 failed fixture receipt count (same OBSERVED state across cleanup frames); transition counter corrected, runtime unchanged. 218/218 repeated free trajectories over120042ms, job p99 567ms, stocks unchanged and indexed roots14 at every cycle boundary, final zero roots, peak1964us,7489 active frames, zero overruns, clean close. Godot static memory start76989709 end76999653 peak sampled77003841 bytes; delta9944 and14132 bytes. Not full process/native heap measurement or mixed workload endurance. Owner logs/DLL not independently authenticated. Before final SCOUT checkpoint, resolve human visual concern: marker often stationary; qualify real gravity, slope slide/contact, support loss and resumed fall with sampled replay and explicit motion evidence; do not claim visual interpolation is physical trace. R3.2 optimization freeze unchanged. No transport authority.

## 5C.3 scheduler saturation — PASS / scoped closure

Owner run 5c3_saturation_20261221_181503_758 candidate f68397c5, MSVC focal PASS: pending256, active16, combined272, duplicate and overflow rejection, FIFO drain272, revision retirement and fresh admission. Combined with real two-request admission/cancel and completion, closes scoped 5C.3. Scheduler capacity is not integrated parallel execution capacity: orchestrator remains single active job and two domains. No claim of integrated saturation. Next 5C.4 prolonged performance and resource stability, then final certification matrix. R3.2 optimization freeze unchanged. Owner logs not independently authenticated.

## 5C.3 queued completion — PASS

Owner run 5c3_completion_20261221_181220_963 candidate 9f4518e5, reused DLL not independently authenticated. Two distinct OBSERVED transitions (receiver2 then destination0), both unauthorized; queue pending/waiting/active/cleanup zero at end, unchanged stocks, elapsed38635ms, peak2053us, 1/2604 overruns (0.0384%), zero indexed roots and clean close. Baseline scan3500ms flight552ms total4587ms. Scoped two-request completion; receipt identity inferred from order, not explicit IDs. Next bounded queue saturation focal; R3.2 freeze unchanged. Owner logs not independently authenticated.

## 5C.3 initial concurrency — PASS

Owner run 5c3_concurrency_20261221_181028_122 candidate 5c6ebd17, reused DLL not independently authenticated. Baseline receiver2 observed unauthorized, scan3516ms, flight570ms, total4637ms. Burst accepted first and distinct mouth, duplicate rejected; competing scan and third domain rejected; active job with pending2, roots5; stocks unchanged; cancellation drained indexed roots to zero; peak1838us,294 active frames, zero overruns, clean close. Scoped concurrent admission/cancellation, not queue completion, saturation or parallel active jobs. Next qualify queued completion and bounded capacity before prolonged performance. R3.2 freeze unchanged.

## 5C.2 direct obstruction — scoped PASS

Owner run 5c2_blocked_20261221_180711_808 candidate d638eddb, reused DLL not independently authenticated. Brush radius .75 and 2s stabilization after rejected .4 brush. Accepted rev1 gen3433, center solid exterior free. Source 2M mL; mixed receiver 265 leaves capacity1857421mL. Six mouths, active contact_ops >=13686, geometry_ops >=15539, steps0 at sampled checkpoints, terminal OBSERVED destination0 kind0 unauthorized, stocks unchanged, one free visual sample. Log expected=2 is stale diagnostic label; actual negative assertion passed. Scan3500ms, flight36938ms, hydraulic50311ms, peak2041us, 1/3027 overruns (0.033%), clean close. Direct obstruction negative control passed; does not prove sliding or continuous trajectory from sampled positions. Contact latency backlog for later optimization, R3.2 freeze unchanged. Next 5C.3 concurrency/scalability; retain explicit sliding qualification gap for final matrix. Owner logs not independently authenticated.

## 5C.2 real lateral obstacle — PASS

Owner run 5c2_real_20261221_180257_715 at b9d2974d, reused R3.2 DLL (hash not independently verified). Initial run 180100_867 failed fixture because edit revision advanced without streaming generation advance; corrected fixture requires revision and available sampled geometry, not a new streaming generation. Real brush accepted, rev0->1, gen3433 unchanged, center SDF25.0557->-0.7477, exterior +0.2441. Both domains capacity2M mL, six mouths, receiver2 OBSERVED unauthorized, unchanged stocks, scan3583ms/215 frames, flight586ms, total4737ms, peak1859us,294 active frames, zero overruns, clean close. Scoped lateral obstacle coexistence; no evidence of direct contact or sliding, nor proof of changed mouth topology. Next direct obstruction fixture with certified obstacle on flight path and explicit no-through/contact evidence. No runtime changes or new optimization. Owner logs not independently authenticated.

## 5C.2 Core geometry focal — PASS

Owner run 5c2_geometry_20261221_175854_726 at cb0c9bd1: MSVC compile and C2_EQ/C2_INVALIDATION PASS, 736 solid,64 mixed,1760 free tiles,5 mouths. Adaptive adjacent leaves, scalar vs batch exact tile/mouth equality, original classifier comparison, area sum, UNKNOWN retry and revision invalidation. No runtime changes. Scoped synthetic geometry evidence; does not establish full cache generation invalidation or real terrain complex trajectory. Owner logs not independently authenticated. Next real Godot complex geometry integration.

## Owner direction — freeze optimization at R3.2; resume architecture

Owner explicitly directs stopping optimization iterations at b0a29583/R3.2 (4.621s hydraulic, 20.57x baseline) until the entire architecture is demonstrated. Preserve current candidate; no R3.3 implementation now. Backlog only: bounded generation-owned SDF cache with explicit revision/gate/lease validity and memory cap; root capture and boundary/grouping counters; reuse DOM proof where equivalent; homogeneous face aggregation preserving exact mouth connectivity/anchors/area; native bridge overhead and adaptive batches after profiling. Do not treat these as prerequisites to architectural progression. Required correctness checks are not optional optimizations: differential boundary/mouth equivalence, cache invalidation, recovery and concurrency regressions remain open and must be included in subsequent qualification. Resume 5C.2 complex geometry, then 5C.3 scalability/concurrency and 5C.4 prolonged performance, final certification/checkpoint. 5C.1 automated focal PASS, human visual confirmation remains open. No transport authority without explicit authorization. Avoid iterative performance tuning before architecture proof.

## 5C.1 R3.1/R3.2 — focal PASS

Owner R3.1 run 5c1_fast_20261221_175229_721 at 09bd2a1b: native build and all gates PASS, scan5901ms/354 frames, total7004ms, peak1857us, zero overruns. Strict homogeneous corner fast path showed no material latency improvement. R3.2 run 5c1_fast_20261221_175423_002 at b0a29583: native build/all gates PASS, scan3534ms/212 frames, prelaunch4067ms, flight553ms, total4621ms, peak1786us,288 active frames, zero overruns, six mouths/samples, receiver2, unchanged stocks, clean close. Consecutive root cache scoped to one synchronous BoundaryScan::advance, no unavailable caching. 40.11% scan improvement vs R3.1, 20.57x total vs original. Owner logs not independently authenticated. Differential tile/mouth equivalence, cache invalidation and recovery/concurrency regression pending; generic BoundaryScan provider stability contract must be checked before extending cache lifetime. Next profile operation counts and consider bounded generation-owned scan cache only with explicit validity proof. No transport authority; human visual confirmation pending.

## 5C.1 scan batching R2 — focal PASS

Owner run 5c1_fast_20261221_175011_388 at 157f6836: all gates PASS; scan5918ms/355 frames, prelaunch6450ms, flight552ms, total7003ms, peak1946us,431 active frames, zero overruns, six mouths/samples, receiver2, stocks unchanged, clean close. Native microbatch up to4 using existing binding, cap32, threshold600us, tail300us; conservative requested-op charging. R1 scan7101ms, improvement16.66%; original total95035ms, 13.57x. No C++ changes. Scoped focal only; owner logs not independently authenticated. Recovery/concurrency regression pending. Next profile boundary vs mouth grouping and geometry capture counts before algorithm changes; no further blind batch increases. Human visual confirmation pending; no transport authority.

## 5C.1 scan batching R1 — focal PASS

Owner run 5c1_fast_20261221_174721_460 at d66fe498 (runtime dd466793): all gates PASS, setup1540ms, first drain15ms, scan7101ms/426 frames, prelaunch7651ms, flight552ms, total8205ms versus baseline95035ms (11.58x, -91.37%). Six mouths, receiver2, stocks unchanged, six visual samples, peak1928us, 503 active frames, zero overruns, clean close. Cooperative scan batching max32 single native calls with existing shared deadline and 300us tail. No native changes. Scoped focal acceptance only; recovery/concurrency regression and native algorithm profiling pending. Owner logs not independently authenticated; human visual confirmation pending. Next inspect boundary and mouth grouping work counts and repeated native-call overhead before further changes. No transport authority.

## 5C.1 fast fixture — PASS, latency bottleneck

Owner run 5c1_fast_20261221_174315_539 at 8a3c6f69: all gates PASS, setup 1441ms, first drain 15ms, prelaunch hydraulic 94482ms, launch-to-receipt 552ms, hydraulic total 95035ms, six visual samples, peak1720us, 5709 active frames, zero overruns, clean close. Earlier fast attempts failed on streaming generation and observer drain respectively; fixed by 250ms quiet window and actual drain readiness. Prelaunch latency dominates; mouth scan suspected, exact attribution requires per-stage timing and op counts. No runtime changes or transport authority. Owner logs not independently authenticated; human visual confirmation pending.

## 5C.1 visual telemetry — functional and revised timing acceptance

Owner run 5c1_visual_20261221_173301_980 at 5facf55c: native build passed, P1–P4 and VISUAL PASS, six distinct sampled positions, destination 2 receiver, stock unchanged, zero roots/backlog/events, clean close. Historical P5 FAIL preserved: 1/5950 active frames over 2000us, peak 3522us. Revised policy passes (p99 <=2000us by count, peak <=4000us). Visual fixture now uses conservative <=1% over 2ms gate sufficient to prove p99 without histogram; full 2% policy needs distribution instrumentation in 5C.4. Human visual confirmation pending; sampled trajectory not complete internal path. No transport authority. Owner logs not independently authenticated.

## 5B6.5 / 5B6 scoped closure — owner approved

Owner explicitly approved 5B6.5 despite strict historical P5 FAIL. Evidence 5b65_closure_20261221_171952_033 at d381e82b: all functional cases PASS including I_EDIT/I_STALE/I_STOCK, revision 1, clean close, zero residual roots/backlog/events. One overrun in 12088 active frames (0.00827%), peak 2858us; GEO7 923us + recovery 1886us + residual 49us, 197+1 ops. Preserve original FAIL verdict; owner acceptance is separate. Forward certification policy: nominal 2000us scheduling budget, <=2% active-frame overruns, p99 <=3000us, absolute peak <=4000us, zero functional/conservation/budget-contract faults. P99 bounded by observed maximum in this run. No change to scheduler budget. Next 5C real Godot scenarios/performance, then 6 final certification. No transport authority. Owner logs not independently authenticated.

## 5B6.4 scoped closure PASS

Owner evidence 5b6_recovery_unknown_20261221_171203_308 at 514ae0fb, reused Native DLL. R_UNKNOWN_MATRIX PASS. Explicit UNKNOWN generation 10249, session ops 5770 -> 5770 during stable idle window, R_WAIT/R_BYTES/R4/R_RESUME/P5 PASS. Peak 1855us, 12086 active +198 idle frames, zero overruns/indexed roots/backlog/events, revision 0, clean close. Buffered timing instrumentation and removal of synchronous retarget/UNKNOWN logs correlate with lower peak; exclusive causality not established. Prior functional approvals retained. 5B6.4 scoped matrix closed; next 5B6.5 integrated closure, then 5C and 6. No transport authority. Owner logs not independently authenticated; empirical timing is not hard realtime proof.

## 5B6.4 prolonged UNKNOWN R1 functional PASS, timing FAIL

Owner evidence 5b6_recovery_unknown_20261221_170348_773 at 27538a4c. Explicit UNKNOWN generation 10249, phase 1, stable idle window session ops 5766 -> 5766, R_WAIT PASS; R_BYTES/R_RESUME/R4 PASS. Revision 0, zero roots/backlog/events, clean close. P5 FAIL peak 2919us, four overruns, 12087 active +195 idle frames. Need original unfiltered R_BUDGET_OVERRUN lines before causal attribution; console summary omits them. Preserve functional approvals; no blind timing retries. Owner log not independently authenticated.

## 5B6.4 prolonged UNKNOWN focal FAIL

Owner evidence 5b6_recovery_unknown_20261221_165606_203 at 8493a2a9. R_WAIT FAIL: fixture started 120-frame idle window at generation 6841 while streaming continued to 10249; session ops 5728 -> 5764. Does not isolate same-generation polling or prove UNKNOWN branch. R_RESUME/R_BYTES/R4 PASS, revision 0, clean close, zero roots. P5 FAIL peak 2386us one overrun, 11916 active +194 idle frames. Next focal: require explicit UNKNOWN wait marker and stable acknowledged generation before measuring idle, retain strict 2000us criterion and instrument budget overrun attribution. Do not relax criteria or repeat unrelated approvals. Owner log not independently authenticated.

## 5B6.4 late streaming retarget PASS

Owner evidence 5b6_recovery_late_20261221_164910_626 at 150bc3d3, reused Native DLL. R_LATE_MATRIX PASS first run. Phase 6 second viewer move at generation 3721 owner 5; fresh generation 4217 owner 7, six mouths, active/pending job restored. Stock unchanged, revision 0, peak 1835us, 11740 active +197 idle frames, zero overruns/indexed roots/backlog/events, clean close. Remaining focal prolonged UNKNOWN during recertification; no transport authority. Owner log not independently authenticated.

## 5B6.4 real SDF recovery R1 PASS

Owner evidence 5b6_recovery_sdf_20261221_164334_900 at 085d47b5, reused Native DLL. R_SDF_MATRIX PASS. Actual unload at generation 6841 phase 2, identical bytes restored at 7929 phase 2, R_RESUME PASS, revision 0, stocks unchanged, peak 1809us, 11785 active +199 idle frames, zero overruns/indexed roots/backlog/events, clean close. Runtime UNKNOWN recertification now waits for newer acknowledged generation. Log does not show UNKNOWN branch reached; causal attribution to this change remains unproven. Prolonged UNKNOWN at recertification and later-phase retarget remain separate coverage gaps. Owner log not independently authenticated. No transport authority.

## 5B6.4 actual SDF unload diagnostic: R_RESUME FAIL

Owner evidence 5b6_recovery_sdf_20261221_163814_810 at b1c1144b. Real unload at generation 6841 phase 2, reload with identical SDF bytes at generation 8021, revision 0 throughout. R3/R_BYTES/R4/P5 PASS, R_RESUME FAIL: phase 0 owner 0 scan_ready false after reload. Peak 1733us zero overruns, clean close. Exact cancellation branch not yet identified; inspect global event policy, lease rebind and recertification UNKNOWN paths before modifying runtime. Preserve stock and revision fail-closed contracts; do not treat global event as local without evidence. Owner log not independently authenticated.

## 5B6.4 real edit during recovery PASS

Owner evidence 5b6_recovery_edit_20261221_163353_402 at 6a8ccba6, reused Native DLL. R_EDIT_MATRIX PASS first run. Real accepted edit during phase 6, generation 3721, owner 5, scan pending; revision 0 -> 1. Automatic cancellation without explicit cancel, intents cleared, stale domain rejected, stocks unchanged, zero indexed roots/backlog/events, peak 1851us, 6078 active +197 idle frames, zero overruns, clean close. Remaining actual SDF unavailability/recovery and later-phase local retarget coverage; no transport authority. Owner log not independently authenticated.

## 5B6.4 integrated recovery round 1 PASS

Owner evidence 5b6_recovery_20261221_162721_672 at 6cdee418. Incremental Native build and full R_RECOVERY_MATRIX PASS. Real streaming generations 3433 -> 3559 -> 3721, retarget during phase 2, fresh scan owner 5 (previous 3), six mouths, active=true pending=1 waiting=0, job_pending=true. R1/R2/R3/R4/P5 and setup passed. Peak 1842us, 11727 active +196 idle frames, zero overruns, zero indexed roots/backlog/events, revision 0, clean close. This certifies retarget during drain, not arbitrary later recovery phases or actual unavailable SDF (parked receiver level unknown). Explicit edit during recovery remains pending. Owner log not independently authenticated. No transport authority.

## 5B6.4 integrated recovery first run: R3 FAIL

Owner evidence 5b6_recovery_20261221_162324_693 at dc074060. A1/A2/B1/P1/P1_STOCK/P2/R1/R2/R4/P5 PASS; R3 FAIL. Real viewer displacement triggered recovery phase >1, then phase 0, generation 0, scan_ready false, owner 3, event 0. Revision stayed 0. Consistent with a subsequent streaming batch causing fail-closed cancellation; exact cancellation branch not instrumented. Peak 1750us, 6070 active +197 idle frames, zero overruns, indexed roots/backlog/events zero, clean close. Preserve unaffected evidence. Recovery round 1 should diagnose cancellation reason and handle repeated local generation events without exposing stale certificates or dropping parked intents. Do not relax global/edit cancellation. Owner log not independently authenticated. No transport authority.

## 5B6.4 event bridge focal PASS

Owner evidence 5b6_event_bridge_20261221_162100_960 at d8c6340c: incremental Native build and SCOUT5B6_EVENT_GATE PASS candidate. Simulated feed verifies acknowledged event coalescing, global dominance and single consumption. Does not exercise runtime recovery state machine or real streaming. Owner evidence not independently authenticated. Reuse DLL for subsequent Godot-only tests if native source unchanged. Remaining: real GEO7 integrated recovery, revision cancellation, shared budget and clean retirement. No transport authority.

## 5B6.4 owned restoration focal PASS

Owner evidence 5b6_owned_restore_20261221_161930_323 at 91e08b97: SCOUT5B6_OWNED_RESTORE PASS after fixture correction (generation-tagged ScoutGeoCapture rather than FieldCell). Six mouths, waiting=1 active=0 pending=0, idle reads=1. Owned scan restoration and revision-triggered dependency drain passed. No runtime change in correction. Owner log not independently authenticated. Native bridge compilation, event gate focal and real GEO7 integrated recovery/budget remain pending; no transport authority.

## 5B6.4 owned restoration preparation regression PASS

Owner logs at 4d595cf9: 5b6_recertify_20261221_161121_038 PASS; 5b6_restore_20261221_161126_822 PASS, six mouths, waiting=1 active=0 pending=0, reads=1. Two existing focals preserved. Owned restoration itself not exercised by these tests. Next real GEO7 event semantics, owned recertification and restoration, integrated budget and cleanup. Logs not independently authenticated.

## 5B6.4 owned restoration preparation

98e4bdf6 reverse identity index; fb206975 scan source accessor; 30ddbc43 single launch validation and owned restore; 60efe167 session owned restore with generation checks. Not yet locally tested. Export still bounded to 256 intents but not sliced; real event bridge and owned focal pending. Do not claim 2ms certification. Next inspect GEO7 event semantics and distinguish availability-only from global geometry invalidation; recertification must retain dependencies before publishing. No transport.

## 5B6.4 parked intent restoration focal PASS

Owner evidence 5b6_restore_20261221_160654_179 at de4a5bb0: scan complete six mouths, waiting=1 active=0 pending=0, R1_R2_R3_SAME_EPOCH PASS reads=1, SCOUT5B6_RESTORE PASS first execution. Core explicit recovery retains intent, recertifies original source, rejects wrong anchor, enqueues once and preserves stock. Revision invalidation clears authority. Owner log not independently authenticated. Remaining: owned callback restoration, bounded incremental anchor lookup/export (current reverse lookup scans identity registry and restore repeats request validation), event authentication and GEO7 bridge, integrated budget and cleanup certification. No runtime approval or transport authority. Preserve prior recertification evidence.

## 5B6.4 recertification focal PASS

Owner evidence 5b6_recertify_20261221_152744_370 at 93627962: SCOUT5B6_RECERTIFY PASS first execution. Explicit availability recovery suspends all DOM certificates, retains accounting identity, recertifies unchanged complete dependency proof, rejects changed proof and old tokens, preserves stock through revision invalidation. Core only; no runtime bridge or parked intent recovery certified. Owner log not independently authenticated. Next: bounded parked intent preservation and fresh mouth identity matching, then real GEO7 event bridge. No transport. Local update workaround: git fetch origin refs/heads/exp/v3-clean-hydraulics; git merge --ff-only FETCH_HEAD.

## 5B6.4 causal diagnostic PASS

Owner evidence 5b6_retry_diag_20261221_152048_057 at 6fbc564c: completed scan six mouths, waiting=1 active=0 pending=0, one unknown read and no further reads during 120 idle calls, same epoch wake rejected, generation transition waiting=0, stock preserved. Initial fixture failed scan due missing budget begin_frame, corrected. Loss reproduced, not recovery certified. Next design must distinguish availability from geometry changes and preserve fail-closed domain authority; no blind reuse of stale IDs or stock reassignment. Logs not independently authenticated.

## 5B6.4 frozen recovery matrix and causal boundary

R1 park UNKNOWN with no terminal receipt or stock mutation; R2 no dispatch/read while waiting; R3 same epoch wake rejected, newer availability event requires fresh certified launch; R4 revision change retires request and preserves stock; R5 owned dependency drain and shared budget; R6 real GEO7 event bridge. Native orchestrator already supports wake_owned but ScoutSession.observe rebuilds DOM/orchestrator on any generation change, clearing retry identity. Runtime global invalidation also cancels publication. Do not bypass generation checks or reuse old domain IDs. First isolate session-level loss with deterministic focal, then design fresh publication/rebinding or safe preservation of identity before real event bridge. No automatic stock reassignment. No transport. One consolidated validation after implementation; diagnostic focal separate.

## 5B6.3 scoped PASS

Owner-reported evidence 5b6_trajectory_20261221_151416_442 at 08aa42db: P1/P1_STOCK/P2/P3/P4/P5 PASS first run. Two vertically separated real GEO7 domains, six mouths, index 2 submitted, OBSERVED destination_id=2 kind=1 authorized=false, both stock snapshots unchanged. Peak 1862us, zero overruns across 6142 frames, zero residual indexed roots/backlog/events, clean close. Mouth orientation inferred from deterministic fixture ordering, not separately exposed in receipt. Bounded free-volume domains, not closed natural reservoirs; terminal counters reset, not proof of exact path operation count. Logs owner-reported, not independently authenticated. Next 5B6.4 availability recovery: inspect native retry and runtime event bridge, freeze matrix, preserve fail-closed behavior and stocks. No LINKS or transport.

## 5B6.3 frozen matrix

P1 two real GEO7 domains vertically separated by a free gap, same revision/generation, stocked same material; P2 source-owned completed scan, downward mouth selected by certified orientation (fixture expects six rectangular faces, sorted axis/direction index 2); P3 terminal OBSERVED receiver id equals second domain, kind Receiver, authorized=false; P4 ledger unchanged; P5 measured shared 2ms and complete retirement/close. This is a bounded free-volume receiver fixture, not a closed natural reservoir certification. No transport. One integrated validation, max two focal recovery rounds. Preserve 5B6.1/.2.

## 5B6.2 scoped PASS

Owner-reported evidence 5b6_multidomain_20261221_151142_533 at 30cedbb9: M1/M2_STOCK/M2/M3/M4/M5/M6 PASS first run; two live domains each 2000000mL capacity, stock 2000000+1000mL preserved, ledger version 3, revision 1, peak 556us, zero overruns across 474 frames, zero indexed roots/backlog/events, clean close. M2 explicit owner excess rejection and source scan admission, not positive explicit owner stock addition; M5 edit followed by explicit cancel, not isolated event-only retirement proof. No full scan/job in this fixture; affected full-cycle regression remains for 5B6.5. Owner logs not independently authenticated. Next 5B6.3 real positive trajectory to second domain, no transport. Preserve prior evidence.

## 5B6.2 frozen matrix

M1 two distinct live DOM publications in same revision/generation, atomic visibility; M2 explicit owner admission and source selection, legacy latest-domain API preserved; M3 independent retained leases and bounded maximum two domains initially; M4 reject third request and unknown owner; M5 real edit invalidates both and preserves stocks; M6 shared budget and complete retirement/close. Serial publication only, no publication during scan/job; conservative global invalidation, no transport. One consolidated real validation, maximum two focal recovery rounds.

## 5B6.1 PASS — receiver core prerequisite

Owner-reported MSVC SCOUT5B6_RECEIVER PASS, evidence 5b6_receiver_20261221_150113_449, candidate 014c40bb. Two distinct domains, unknown empty receiver, positive same-material receiver candidate, stock conservation and revision invalidation passed. Synthetic point-level receiver proof only; no real trajectory or transport authority. Next 5B6.2: bounded multi-domain runtime publication, distinct dependency ownership, atomic visibility, source-specific admission, shared budget, fail-closed invalidation and complete drain. Preserve single-domain API compatibility and A–D evidence. Freeze acceptance matrix before runtime changes. Evidence not independently authenticated.

## 5B6 continuation — positive receiver prerequisite

A/B/C/D evidence retained. Real runtime currently admits only one live DOM request; native session supports multiple publications. First focal test_scout5b6_receiver.cpp verifies two domains, unknown empty receiver, positive same-material receiver candidate, conserved stocks and revision invalidation. This is synthetic core prerequisite, not a real trajectory or closed reservoir proof. Next implement bounded multi-domain runtime publication/leases and real positive trajectory fixture, then retry/availability and affected regressions; 5C performance and 6 final remain pending. No LINKS or transport. Run scripts/scout5b6-receiver.ps1 in MSVC developer shell. Not executed remotely.

## Block D CLOSED — R5.6 scoped integrated closure

Owner-reported block_d_20261221_145431_160 at 93f9a418: D1/D2_PRE/D2/D3/D5/D6_IDLE/D6 PASS first run, D4 inherited from unchanged C runtime d6fb911f. Terminal OBSERVED destination_id=0 kind=0 authorized=false, stock 2000000mL preserved, peak 1913us, zero overruns across 8252 frames, zero indexed roots/backlog/events and clean close. A/B/C/D closed within frozen focal matrices. No resolved destination, transport authority, exact global native operation proof, universal starvation freedom or hard real-time guarantee. Owner logs not independently authenticated; D2 stale admission tested after cancellation, D3 receipt retention not exact emission multiplicity. Preserve evidence and runtime; next review original SCOUT roadmap and remaining 5B6/5C/6 gates before authorizing further implementation. Do not assume whole SCOUT or hydraulic project complete.

## Block D frozen acceptance matrix — R5.6

D1 full real GEO7 producer-to-terminal observation on post-C runtime; D2 invalid mouth and stale admission rejection with no ledger mutation; D3 concurrent observer and session actual progress, terminal receipt retained once; D4 active invalidation and retirement (reuse C evidence at unchanged runtime); D5 shared 2ms measured gate and clean close; D6 affected scheduler/cleanup regressions, including idle after terminal and zero residual roots. Reuse A/B/C evidence; no transport authority or resolved-link claim. One consolidated validation, maximum two focal recovery rounds. Exact native global accounting remains outside demonstrated external dispatch accounting; document limitations.

## Block C CLOSED — scoped R5.4–R5.5 qualification

Owner-reported block_c_20261221_143946_239 at d6fb911f: C1–C6 PASS first run, B6_ACTIVE PASS, clean close PASS. Peak 1865us, zero overruns across 6239 frames, 91 cleanup dispatches, zero accounting faults, peak charged 270, stock 2000000mL unchanged, revision 0->1, zero residual indexed roots/backlog/events. Concurrent session charge increased 1070 and observer charge 30720 over 120 frames; observer charge is conservative allocation, not exact native work. C2 scoped to session dispatch and lease charge during stable idle, not absence of all GEO7 polling. C3 scoped to external scheduler accounting; no exact global native op proof. C4 demonstrates concurrent dispatch in focal scenario, not universal starvation freedom. Logs owner-reported, not independently authenticated. Preserve A/B/C evidence. Next D R5.6 integrated positive/negative/concurrent closure and affected regressions; freeze matrix before implementation. No LINKS or transport authority.

## Current continuation — C implementation

A and B closed on owner-reported evidence. C matrix frozen at d99b82b1. Implement event-driven hydraulic invalidation, idle dispatch elimination, shared accounting and concurrent progress; preserve GEO7 invalidation priority and 2ms gate. C not yet validated. D remains blocked.

## Block C frozen acceptance matrix

C1 real invalidation event delivery and stale rejection; C2 no idle hydraulic polling; C3 shared operation accounting including cleanup; C4 concurrent worker progress without starvation; C5 measured shared peak <=2000us and zero overruns; C6 cancellation/close with zero residual dependencies. Preserve A/B, no LINKS/transport, one consolidated local validation, at most two focal recovery rounds. Instrument actual dispatches, not merely configured caps. No D until C passes.

## Block B CLOSED — scoped functional and temporal qualification

Owner-reported b4_real_20261221_142309_669 at 95c2be84: final reserve full contact path B1/B2/B3/B4/B5/B7/B_BUDGET PASS, destination_id=0 kind=0 authorized=false, peak 1907us, 0 overruns across 8076 frames, clean close with zero backlog/events. Combined with b_impact_20261221_141711_610 (active invalidation, peak 1747us, zero overruns) and historical B6, B1-B7 and scheduler impact gates are closed. Preserve A/B evidence. No hard real-time guarantee, resolved destination or transport authority; owner-reported logs not independently authenticated. Next: Block C R5.4–R5.5 events and shared budget, freeze its acceptance matrix before implementation; do not repeat unaffected A/B tests or advance D prematurely.

## B impact recovery R1 PASS

Owner-reported b_impact_20261221_141711_610 at a6bd5575: B_BATCH peak 13, B6_ACTIVE revision 0->1 and unchanged 2000000mL stock/ledger version 2, B7 PASS, shared peak 1747us, zero overruns across 5979 frames, clean close PASS. Preserve all results. Remaining narrow qualification: B4 terminal completion under final 300us reserve, with E9 timing enabled through full contact path. No hard real-time guarantee or independent authentication. Do not repeat B6 or other unaffected tests. C remains gated on this final focal.

## B impact recovery R1

Owner-reported b_impact_20261221_141051_057 at 09b283ae: B_BATCH PASS peak 14 ops, B6_ACTIVE PASS revision 0->1, stock 2000000mL and ledger version 2 preserved, no observation after retirement, B7 and clean close PASS. B_BUDGET FAIL peak 2044us, 8 overruns across 5967 frames. Aggregate telemetry does not isolate the offending worker. Recovery adds 300us native-call tail reserve to active job batching only; existing 200us shared dispatch reserve and 2000us gate unchanged. Re-run focal impact; if still failing, attribute overruns by worker before further changes. Full contact completion under adjusted reserve also remains to be checked. Evidence not independently authenticated.

## Block B — B4 real focal recovery PASS; impact closure pending

Owner-reported evidence b4_real_20261221_140611_134 at 59400bc9, reused DLL built at 27bb11b3. Prior diagnostic b4_real_20261221_140135_799 established continuous geometric progress, then contact proof, not deadlock. Bounded job batching (cap 32, existing frame deadline) produced 7114 geometry ops at frame 600 versus 532 previously. B1/B2/B3/B4/B5/B7 PASS, observed destination_id=0 kind=0 authorized=false, clean close backlog/events zero. B6 historical PASS at block_b_20261221_135011_002; cumulative 7/7, but post-batching active-job invalidation and shared temporal accounting remain to be qualified before unconditional closure. No resolved reservoir link or transport authority established. Evidence owner-reported, not independently authenticated. Do not repeat unaffected matrix; carry scheduler accounting and invalidation impact into targeted closure before advancing C.

## B4 causal focal — no-destination receipt PASS

Owner-reported MSVC focal at 36f08dac, evidence worlds/scout_certifications/b4_diag_20261221_135908_535: 1302 operations, peak same-step 493, active/pending/waiting zero, receipt=1, destination=0, B4_NO_DESTINATION PASS. Baseline c32797e9: 1233 operations, receipt=0. Sealed terminal paths now undergo dependency revalidation without requiring positive destination ID. Real step-98 latency remains unresolved; no integrated rerun authorized yet. Evidence not independently authenticated.

# Block B — recovery budget exhausted; causal review required

Owner-reported run at c4413ba6, evidence worlds/scout_certifications/block_b_20261221_135011_002. B1/B2/B3/B5/B6/B7 PASS; B4 FAIL. Six certified mouths, mouth 0 accepted. Job frames 600: steps 68 roots 54; 1200 through 3000 and timeout: steps 98 roots 80, active=true pending=1 cleanup=false waiting=0 status=PENDING, no observation. Real edit revision 0->1, domain invalid, 2000000 mL conserved, ledger version 2 unchanged. B7 drain PASS, clean-close not established by failed run. Both focal recoveries consumed. Stop integrated retries; preserve passed evidence subject to impact analysis. Next causal review must distinguish controller substeps, arbitration cursor/reinitialization, dependency revalidation and scheduling starvation. Reproduce deterministic stall before correction; verify no-destination terminal semantics separately from positive destination. No timeout inflation, no C/D or transport authority. Evidence not independently authenticated.

# R5 Block B — frozen integrated acceptance matrix

B1 real published DOM and admitted stock reused as fixture; B2 owned scan reaches Complete and exposes nonzero certified mouth count; B3 invalid index rejected and valid mouth accepted with pinned fluid; B4 actual job produces observed destination (including explicit unresolved outcome, never transport authority); B5 ledger unchanged throughout scan/job; B6 real terrain edit invalidates source and rejects subsequent mouth submission; B7 owned scan/job and DOM dependencies drain, clean close. Require real rendered GEO7, bounded deadlines, individual receipts, no transport or shared-budget redesign. One consolidated validation, at most two focal recovery rounds. An unresolved destination is not evidence of a resolved reservoir link.

# R5 Block A — functional closure, 2026-12-21

Owner-reported complementary certification PASS at source a09c0f5e, evidence `worlds/scout_certifications/block_a_complement_20261221_133433_478`. Incremental Native build and real rendered Godot passed. A2_HIDDEN and A2_CAPACITY PASS (2000000 mL); A6_REAL_EDIT PASS (accepted terrain edit revision 0->1, stale admission rejected, domain invalid, stock/incoming/total 1000 mL, outgoing 0, ledger version 2 unchanged). A7_DRAIN and clean close PASS, backlog/events zero. Together with prior candidate evidence, frozen A1–A7 functional matrix is approved within tested scope. Evidence owner-reported, not independently authenticated. Boundary=true does not certify a closed reservoir or transport authority. Preserve both evidence sets; no repetition absent affected changes.

Next: Block B integrated SCOUT cycle using actual GEO7/DOM/LEDGER producers. Freeze focal matrix before implementation; consolidated delivery and bounded local validation. Verify real scan, mouth selection, job lifecycle, destination resolution, revision invalidation, conservation and retirement. No LINKS transport, redistribution or rendering work; shared event/budget integration belongs to C. No authority escalation.


## R5 Block A — preliminary real producer acceptance (2026-12-21)

Owner-reported evidence: `worlds/scout_certifications/block_a_20261221_090810_433`, source candidate `545dfe52`. Correct launch: sibling godot_geo7/godot/bin/godot.windows.editor.x86_64.exe, gl_compatibility, reused successful Native DLL. A1–A7 implemented matrix PASS candidate; clean close PASS, backlog/events zero. Generation 3433, revision 0, domain 1, 2 leaves, 2 reads, 2000000 mL, boundary=true, mixed=false. A3–A5 stock receipts and unchanged balance checks passed. A6 explicit cancellation only; A7 drain passed. Recovery budget 2/2 used for fixture/launch. No hydraulic runtime regression demonstrated. Evidence is owner-reported, not independently authenticated.

Do not repeat passed matrix or build without affected source changes. Block A remains open against frozen criteria: independently compare published capacity with producer capacity, verify no token visibility before Ready, exercise real terrain revision/generation invalidation with conserved stock and rejected stale admission. Boundary=true is not proof of a closed reservoir. Plan a bounded complementary certification before B; no scout cycle or transport authorization yet.

## R5 — protocolo operacional congelado

A: produtores GEO7 real, DOM incremental e LEDGER: publicação válida, capacidade, identidade, fluidos pinned, admissão idempotente, rejeição de desconhecido/obsoleto. B: ciclo scout real, boca, lançamento, destino, invalidação, drain, massa invariável. C (R5.4–5.5): eventos, orçamento compartilhado, progresso sem starvation, ausência de polling ocioso, cancelamento e fechamento. D (R5.6): fechamento integrado positivo/negativo/concorrente e regressões afetadas.

Por bloco: congelar matriz antes de implementar; entregar código, testes e script juntos; revisão estática; uma validação local consolidada; máximo duas rodadas de recuperação focal. Após duas falhas, interromper para diagnóstico causal e revisão do plano. Não ampliar escopo durante recuperação. Reutilizar evidências não afetadas. Não avançar com bloqueadores. Registrar resultados reais, distinguir relato do proprietário de autenticação independente. LINKS, transporte, redistribuição, renderização e benchmarks extensivos excluídos.

Bloco A matriz obrigatória: A1 captura GEO7 real e geração válida; A2 publicação incremental com token invisível até Ready e capacidade comparada ao produtor; A3 fluido pinned válido e estoque aceito dentro da capacidade; A4 repetição idempotente e conflito de comando; A5 rejeição de fluido inválido, excesso e mistura; A6 invalidação por revisão/geração, sem nova admissão em token antigo, conservação do estoque existente; A7 drain e fechamento sem dependências residuais. Teste integrado Godot obrigatório; focais sintéticos não substituem A1–A7. Estado: planejamento congelado, implementação/teste integrado pendentes.

## R5.1–R5.3 — structural stabilization (2026-12-20)

Owner-reported PASS at source 282e95ce: initial Core 18/19, orchestrator line 66 recovered by preserving DOM generation independently of GEO7 availability generation (e0cd7c86). Recovery Core 4/4, incremental Native build successful, existing Godot checks 3/3. Consolidated coverage 19 distinct Core cases and 3 Godot cases. Evidence: worlds/scout_certifications/20261220_180953_727. Raw receipts not independently authenticated.

This is structural stabilization, not integrated operational certification. Next gate: exercise the persistent V3WorldSession through real GEO7 capture, incremental DOM publication, pinned fluid stock admission, owned mouth scan, zero-mass scout and dependency retirement/close. Verify no mass mutation from scout and fail-closed invalidation. Do not claim R5.1–R5.3 complete until this gate passes. Preserve R5.4–R5.5 event/budget scheduling and R5.6 functional closure as subsequent work. No LINKS or transport authority.

## R5 entrega estrutural — fundação parcial
Inspeção confirmou DOM runtime apenas observacional GDScript, sem publicação persistente; LEDGER sem produtor de estoque ativo. Criado ScoutSession dono de DOM/LEDGER/budget/orchestrator, integrado à State de V3WorldSession, revisão monotônica e gate finish. Sem estoque fictício. Binding diagnóstico e observe explícito. Ainda falta ponte de publicação certificada DOM, admissão de estoque autorizada e conexão de fluid lookup ao submit real; não declarar R5.1–3 concluída. Focal scout_session e build incremental pendentes. Preservado observador anterior.

## SCOUT-5B5 R4 — PASS
Owner reportou 8/8 focais PASS em MSVC /W4 /WX: orchestrator, budget, geo_lease, mouth_identity, mouth_source, retry, dispatch_resources, availability. Base documental fc8ff0cc. R4 encerrada no escopo Core; logs brutos não autenticados independentemente. Próxima entrega consolidada R5: integração runtime Godot, produtores reais DOM/LEDGER, registro de materiais, orçamento compartilhado, eventos e fechamento com drain obrigatório. Sem LINKS ou autoridade de massa.

## SCOUT-5B5 R4 — fechamento consolidado
R4C.2C.2B.1 recuperação PASS reportada. Entrega única R4: scan owned com APIs advance_owned_scan/submit_owned/wake_owned, owner separado do job, verificação GEO7 antes/depois, retenção da reserva de scan até drain_scan e retirada dos trabalhos admitidos, wake cobrado, begin_close irreversível cancela fila/retry/resultados, close_ready exige ausência de leases; destruição com raízes externas pendentes é violação fatal de contrato. Runtime R5 deve manter sessão viva e drenar antes de destruir, inclusive em falhas. Testes orchestrator/budget/geo_lease/mouth_identity/mouth_source/retry/dispatch_resources/availability pendentes. Contabilidade estimada, sem garantia hard real-time, sem autoridade de massa. Próximas entregas agrupadas R5 integração e R6 certificação, sem subdivisões operacionais salvo impedimento relevante.

## R4C.2C.2B.1 — recuperação focal
Owner reportou FAIL 126 orchestrator. Diagnóstico estático: guard job sem lease bloqueia avanço antes da primeira leitura. Corrigido binding de owner antes de advance, mantendo rejeição de caminho legado e owner diferente. Critério focal preservado; reexecutar orchestrator e focais restantes. Ainda não certificado.

## SCOUT-5B5 R4C.2C.2B.1 — armazenamento e isolamento
R4C.2C.2A PASS reportado. Reserva persistente estimada 4MiB para identidade, sem consumir slot de job; namespace exclusivo agora 515 IDs. Proteção de owner e caminho owned, close_ready consultável. Focal pendente. Ainda falta lease scan/admissão e fechamento obrigatório no runtime; estimativa não é medição de heap. Sem massa.

## SCOUT-5B5 R4C.2C.2A — lease do job
R4C.2C.1 PASS reportado após pull. Integra advance_owned e drain_owned, mantém reserva ativa até retirada de raízes, bloqueia novo job durante cleanup, teste UNKNOWN e release falho. Focal pendente. Contrato exige drain antes de destruir sessão; ainda falta tornar fechamento obrigatório no binding real, proteger mistura de caminhos legado/owned, leases de scan/admissão e memória de identidade. R4C.2C.2B fecha contratos restantes antes de R5. Sem massa.

## SCOUT-5B5 R4C.2C.1 — contrato de lease GEO7
R4C.2B três focais PASS reportados. Novo ScoutGeoLease registra antes de ler inclusive UNKNOWN, deduplica raízes, limita 32768, bloqueia leitura após retirement, drena incrementalmente e preserva registro se release falhar. Focal sintético pendente. Lease exige proprietário externo que mantenha objeto até drained; ainda não ligado ao orquestrador, não é RAII de callbacks externos. R4C.2C.2 deve ligar ciclo de vida e orçamento incluindo identidade; R5 consumidor real. Sem massa.

## SCOUT-5B5 R4C.2B — identidade e manutenção incremental
R4C.2A três focais PASS reportados. R4C.2B adiciona retirada explícita sem reciclar IDs, cursor progressivo e manutenção limitada a 256 registros por chamada, cobrada do orçamento, somente sem referências pendentes e usando tokens DOM. GEO7 availability isolada preserva identidade. Revisão diferente limpa registro após retirada dos trabalhos. Focais pendentes. Limites: manutenção exige quiescência, chamada explícita, registro ainda não contabilizado em bytes compartilhados; leases GEO7 e contabilização restante R4C.2C. Sem massa.

## SCOUT-5B5 R4C.2A — transferência de reserva
R4C.1 três focais PASS reportados. R4C.2A transfere reserva retry->fila sem duplicar capacidade, mantém espera em saturação, rollback se adoção falhar, request fresco. Focais retry/orchestrator/dispatch_resources pendentes. Identidade e leases GEO7 permanecem R4C.2B/C; sem massa.

## SCOUT-5B5 R4C.1 — orçamento temporal dos scans
R4B quatro focais PASS reportados. R4C.1 cobra fatias de scan de até 256 operações, reduz fatia quando orçamento insuficiente e cobra admissão/wake. Sem frame disponível não avança scan. Focal ampliado pendente. Cobrança conservadora por fatia e por admissão, não mede custo interno nem garante deadline rígido. R4C.2 permanece: identidade, transferência retry/fila e leases GEO7, integração real posterior. Sem massa.

## SCOUT-5B5 R4B — reservas pendentes
R4A três focais PASS reportados. R4B reserva scan 8MiB estimados, fila 512B por request e retry via ScoutBudget existente; namespace exclusivo de 514 IDs a partir da reserva base, liberar em ativação, invalidação e destruição. Focal ampliado pendente. Transferência retry->fila exige capacidade temporária adicional, fail closed; identidade e alocação real não contabilizadas, scan ainda não consome orçamento temporal compartilhado. R4C deve tratar esses limites e leases GEO7; sem massa.

## SCOUT-5B5 R4A — orçamento ativo
R3 três focais PASS reportados. R4A integra ScoutBudget opcional externo ao orquestrador, reserva ativa de 8MiB estimados, operação por chamada, retenção até consumo e liberação em cancelamento/destruição. Focal saturação compartilhada e release pendente. R4 subdividida: B reservas pendentes/retry/scan e C leases GEO7 e integração de orçamento temporal; estimativa não é medição de heap, caminho legado sintético permanece. R5 binding real posterior. Sem massa.

## SCOUT-5B5 R3 — retry orientado a eventos
R2 três focais PASS reportados. R3 integra ScoutRetry ao orquestrador: UNKNOWN estaciona, idle não consulta, wake exige epoch posterior e reconstrução de lançamento via scan certificado e lookup de fluido. Retry não reutiliza prefixo nem request antigo; mudança de revisão limpa espera. Focal ampliado pendente. Limites: consumidor GEO7 real, reservas compartilhadas, descarte de identidades antigas sem evento e wake automático ainda pendentes R4/R5; sem LINKS ou massa.

## SCOUT-5B5 R2 — dispatch cooperativo
R1 focal PASS reportado. R2 acbcefc1 adiciona job único, avanço observacional por operação, revalidação incremental antes de expor destino, consumo único e descarte por epoch/gate. UNKNOWN na revalidação encerra tentativa sem polling; retry/eventos R3. Ainda sem leases externos, orçamento global ou binding real; nenhuma autoridade de massa. Focal ampliado test_scout_orchestrator e regressões snapshot/job_destination pendentes. Não requer DLL nesta rodada.

## SCOUT-5B5 R1 — fundação de admissão
5B4 R5 PASS 78 Core + 3 Godot reportado pelo proprietário; recibos brutos não autenticados. R1 ScoutOrchestrator possui identidade, scan e fila; referencia DOM/LEDGER e snapshot, exige geração GEO7 válida, propriedades fluidas válidas via lookup e boca certificada. Invalida fila e scan em mudança de epoch. Focal test_scout_orchestrator pendente. Ainda não há dispatch, leases, binding real ou orçamento global; fila não executa jobs. Próximos R2 dispatch e lifecycle, R3 eventos/retry, R4 orçamento e leases compartilhados, R5 binding de sessão/runtime, R6 certificação. Sem LINKS ou massa.

## SCOUT-5B4 R5 — fechamento consolidado
R4 quatro focais PASS reportados. R5 script scout5b4-certification.ps1 inventário explícito 78 Core (64 SCOUT + DOM/capacity/publication e LEDGER), 3 Godot, logs e hash DLL. Build incremental antes do gate para incorporar headers R4; sem build frio. Aprovação local pendente. Escopo MSVC e interfaces observacionais; GCC, orçamento global, binding obrigatório do ScoutObserver e admissão multimaterial continuam pendentes. Próxima 5B5 após PASS.

## SCOUT-5B4 R4 — arredondamento conservador
R3 build incremental e SCOUT_FLUID_BINDING PASS liquids=2 reportados. R4 corrige igualdade ao piso em mL: folha finest 244.140625mL, estoque 244 não certifica tick superior. CapacityCurve required_millilitres usa ceil inteiro, publication exige token, scout valida altura final. Capacidade de admissão e inverse históricos preservados; excesso continua fail closed. Focais scout_dom, ledger_level, ledger_destination, snapshot pendentes. Próximo R5 fechamento, incluir novo focal e binding Godot; sem LINKS.

## SCOUT-5B4 R3 — recuperação focal
Build incremental PASS reportado; focal FAIL liquids=0 sem erro de abertura. Auditoria confirmou base first-party contém exclusivamente content/stone.json; fixture external vazia não fornecia líquidos. Corrigido somente teste para instalar dois líquidos distintos em mod data-only isolado, exigir ambos e IDs distintos. Reusar DLL, repetir apenas test_scout_fluid_binding.gd. R3 ainda pendente.

## SCOUT-5B4 R3 — binding de líquidos no registro da sessão
R2 focal PASS reportado. R3 012a8854/98d518de/56df30d5 expõe get_fluid_id/get_fluid_properties em V3WorldSession, usando snapshot imutável existente, índice lexical +1, zero inválido, tipo liquid obrigatório. IDs locais à sessão/pins, não persistir isoladamente. Focal Godot test_scout_fluid_binding usa mods reais e fixture isolada, build incremental e execução pendentes. Ainda não conecta ScoutObserver ao registro; admissão obrigatória e lifecycle em 5B5. Próximo R4 arredondamento. Sem massa ou LINKS.

## SCOUT-5B4 R2 — contrato genérico de propriedades
R1 três focais PASS reportados. R2 a4305428/e3c9cfce compartilha FluidProperties entre loader e hidráulica, preserva schema density/viscosity e limites positivos finitos <=100000. Não deriva atrito de contato de viscosidade sem modelo físico; parâmetros numéricos permanecem independentes. Focal test_scout_fluid_properties pendente; loader alterado requer validação de registro e build incremental no fechamento R3. Próximo R3 identidade e binding de registros reais; sem massa ou LINKS. R6 histórico inventário 63 preservado; novo fechamento 5B4 terá inventário atualizado.

## SCOUT-5B4 R1 — ocupação multimaterial conservadora
Auditoria: loader registra liquid density/viscosity; ScoutParameters ainda defaults; LedgerAdmission capacidade por material. R1 adiciona consulta bounded por material_limit e bloqueia nível SCOUT quando estoque de outro material ocupa mesmo domínio; trânsito e outros donos não contam. Não altera admissão nem massa; não certifica mistura/estratificação, custo global ou integração mod runtime. Focais ledger_level, ledger_destination, snapshot pendentes. Próximo R2 contrato de parâmetros e identidade do registro de mods, depois arredondamento e fechamento. Sem rebuild DLL.

## SCOUT-5B3.6 R6 — PASS, fechamento do escopo disponível
Proprietário reportou Core MSVC 63/63 em 20261220_141158_137. Falha inicial Godot 0/2 com logs vazios; execução direta confirmou ambos marcadores PASS. Correção de infraestrutura 8b9dc08d e recuperação 6e6d733c: godot_recovery_20261220_141825_340, ambos exit=0, SCOUT5B36_R6 PASS core=63/63 godot=2/2. Evidências textuais reportadas, arquivos brutos não autenticados independentemente. Nenhum runtime alterado na recuperação. Fechado escopo Core/interface observacional 5B3.6; integração produtores ativos, retry real, identidade obrigatória, orçamento global, GCC e certificação integrada continuam pendentes. Próxima fase 5B4: auditar registro de conteúdo, propriedades genéricas de fluidos, identidade material, ocupação multimaterial e arredondamento conservador; sem LINKS, transporte ou massa autorizada.

## SCOUT-5B3.6 R6 — fechamento de núcleo, gate pendente
R5 availability/retry PASS reportados pelo proprietário. c20eaeb0 publica scripts/scout5b36-certification.ps1: inventário fixado de 63 focais Core MSVC e dois focais Godot usando DLL R4B.1, logs por caso, HEAD/status e hash DLL. Executar uma regressão integral SCOUT no fechamento, não repetir GEO7/DOM/LEDGER ou build DLL. Exigir SCOUT5B36_R6 PASS core=63/63 godot=2/2. Aprovação fecha somente núcleo e interface observacional; GCC, produtores ativos DOM/LEDGER, identidade obrigatória de sessão, prova de lançamento, retry real, orçamento global e integração Godot permanecem gates posteriores 5B5/5B6/5C. R1–R5 resultados reportados, não autenticados independentemente. Após R6 PASS, avançar 5B4 mod-first; sem LINKS ou massa.

## SCOUT-5B3.6 R5 — retomada por evento GEO7 no núcleo
R4B.2A PASS reportado pelo proprietário. 280aecd0 introduz scout_geometry_wake: usa epoch compartilhado da geração GEO7, sem incremento por boca; gate zero bloqueia, exige revalidação de lançamento pelo consumidor, token DOM vigente e epoch posterior ao estacionamento. 0ca15fb3 focal cobre geração repetida, gate fechado, recuperação sem revalidação, wake único e descarte de geração DOM obsoleta. Caminho legado mantido. Revalidação é bool contratual, não prova geométrica; consumidor real, deduplicação de eventos de capacidade e ownership de recursos permanecem em 5B5. Focais availability/retry pendentes, sem rebuild DLL. Próximo R6 fechamento do escopo disponível, sem declarar integração Godot completa.

## SCOUT-5B3.6 R4B.2A — avanço de snapshot com gate externo
R4B.1 PASS reportado pelo proprietário. 18888fbf adiciona advance_observed ao ScoutSnapshot: amostra callback de geração antes/depois da operação, retira job se geração mudar, sem contador GEO paralelo; sync_producers privado. b795f662 focal interrupção durante avanço e rejeição de revival. Teste MSVC pendente. Integração ainda no núcleo com DOM/LEDGER reais em fixture, não no Godot: publicação ativa de domínios e ledger de sessão são dependências do futuro orquestrador 5B5. Não simular produtores no runtime nem declarar integração concluída. Próximo: fechar retry por evento no núcleo e explicitar gate de integração 5B5; sem LINKS. Sem rebuild DLL para este focal.

## SCOUT-5B3.6 R4B.1 — latch nativo do gate
R4A PASS reportado pelo proprietário. Auditoria identificou que ScoutObserver podia retornar STALE pelo callback GEO7 sem invalidar internamente o job. 911e98b7 encaminha divergência/zero ao job antes e após avanço; 59364ff9 estende focal Godot para retorno da geração antiga sem revival nem leitura. Build incremental e focal Godot pendentes. R4B.1 não integra ScoutSnapshot com produtores DOM/LEDGER reais, que ainda não existem no observador runtime; essa integração e retry permanecem pendentes. Sem alteração do coordenador ou autoridade de massa.

## SCOUT-5B3.6 R4A — ponte de epoch GEO7 no núcleo
R3 focais PASS reportados pelo proprietário. R4A 364a823f adiciona ScoutSnapshot::observe_geometry(revision,generation), separa geração GEO7 da geração DOM e invalida epoch ao entrar/sair de gate zero ou mudar geração. sync retorna zero enquanto gated; repetição de geração não incrementa epoch. Focal f2e0e3b0 cobre transições e revisão regressiva. Ainda não ligado ao runtime: ScoutObserver real não possui DomainPublication/Ledger; não inventar produtores nem declarar integração real. Próximo R4B: ligar consumidor ao coordenador e definir ownership de snapshot e retry com produtores reais; preservar gate GEO7 e massa zero. Focal MSVC pendente; sem build DLL necessário. Evidências R3 não autenticadas independentemente.

## SCOUT-5B3.6 R3 — identidade de boca, focal pendente
R2 PASS reportado pelo proprietário, sem recibo independente. R3 introduz registro exato limitado por sessão (source/revision/generation/axis/direction/anchor canônico), IDs não reciclados, falha fechada na saturação; ScoutMouthSource aceita registro compartilhado. Caminho legado scan-local permanece para fixtures; integração obrigatória do registro e lifetime no orquestrador ainda pendente. Não garante identidade entre edições ou envelopes diferentes; não usar como certificado geométrico. Focais test_scout_mouth_identity e test_scout_mouth_source publicados, não executados. Sem mudança DLL necessária para estes focais. Próximo: validar e integrar snapshots/epochs/retry, distinguir geração DOM e GEO7. Sem LINKS.

## SCOUT-5B3.6 R2 — focal de estados publicado, execução pendente
Novo godot/tests/test_scout_observer_states.gd: captura sintética indisponível e campo livre até limite natural, autorização sempre falsa, estados terminais estáveis sem novas leituras. Reutilizar DLL R1, executar .\\.tools\\godot.exe --headless --path godot --script res://tests/test_scout_observer_states.gd; exigir SCOUT5B36_R2 PASS e exit 0. Não constitui teste de streaming real nem certificação integrada. Próximo após aceite: identidade de boca e snapshot/retry real. Nenhuma mudança runtime nesta entrega.

## SCOUT-5B3.6 R1 — focal e build PASS reportados
Proprietário confirmou SCOUT5A_JOB PASS e build incremental MSVC da DLL (register_types.cpp, scout_observer.cpp, link concluído; godot-cpp reutilizado). D9025 C++17 substituído por C++20, não impeditivo. Evidência textual fornecida pelo proprietário, sem recibo independente. Próximo: focal Godot de estados UNKNOWN/RESOURCE_LIMIT e continuidade de identidade/snapshot/retry; não repetir build sem alteração de fonte nativa. R1 não constitui fechamento integrado.

## SCOUT-5B3.6 — retomada focal R1 (validação pendente)
Auditoria inicial: ScoutObserver usa captura GEO7 com retenção por owner, runtime faz guarda de revisão/geração e limpeza incremental; ScoutSnapshot/ScoutEpoch e retry por disponibilidade existem no núcleo, mas não estão ligados ao observador real. Não confundir geração GEO7 com epoch de destinos. Lacunas corrigidas: d878df4d torna STALE terminal no ScoutJob, limpa candidato e selo; 19083f43 distingue UNKNOWN/RESOURCE_LIMIT de COMPLETE no observador. Focal test_scout_job.cpp estendido para rejeitar revival após geração divergente. Fonte publicada, nenhum teste executado nesta entrega. Próximo: validar focal MSVC e build incremental DLL; auditar contrato de status e teste real de UNKNOWN/RESOURCE_LIMIT, depois identidade de boca e integração de snapshot/retry com eventos reais, sem duplicar GEO7. Preservar E9.5; sem transporte. Não declarar 5B3.6 concluída.

# V3 Clean Hydraulics — handoff operacional consolidado (2026-12-20)

## Autoridade e ponto de retomada
Este bloco é a única referência operacional vigente; o histórico integral abaixo é preservado como evidência, não como autorização. Branch de trabalho: `exp/v3-clean-hydraulics`. Checkpoint imutável: `checkpoint/v3-clean-geo7-e9-certified-20261220`. Base V3.3c 1872e5d, baseline seco b1ef9bc. GEO7-E9.5 encerrou o gate focal que motivou a pausa do SCOUT. Retomar planejamento SCOUT-5B3.6/5B4; não iniciar LINKS, transporte ou VISUAL. Esta consolidação é exclusivamente documental.

## Estado e evidências
- GEO1–6C e DOM0–7 aprovados nos escopos documentados. DOM6 F4C: MSVC 30/30, Godot 3/3, real 3/3, matriz 12/12; máximo 1166 us. DOM7 não certifica publicação ativa ou domínio vertical arbitrário.
- LEDGER: MSVC 9/9, benchmark 5B; GCC, persistência, idempotência externa, tokens geométricos, ocupação multimaterial e orçamento global pendentes.
- SCOUT2/3/4: MSVC 29/36/40 casos; 5A 48/48; 5B1 integração SDF real 125 raízes/375 amostras; 5B2 56/56. 5B3.1–5B3.5 e 5B3.6.2 PASS reportados, fonte focal 83efd9e4b5ba1ed53c79400de036a952410ad86d. Não equivalem a fechamento integrado.
- GEO7 E9.4 MSVC 62/62 reportado. E9.5: edição real 20261220_135022_978 e falha permanente injetada 20261220_135031_426, 8 frames simultaneamente pendentes em cada cenário, 406 raízes, ambos STALE/idle, raiz independente preservada, picos 1908/1893 us, zero violações, backlog zero. Streaming anterior 20261220_133946_065 preservado. d9ee3663 reserva 200 us dentro do limite externo de 2 ms. Recibos locais recentes não autenticados independentemente.
- Pendências GEO7: arquivar patch do engine e hash/recibos; estresse prolongado, limite global de memória, substituição real de storage e invalidação simultânea por streaming não certificados. Orçamento cooperativo, não hard real-time. Não repetir campanhas aprovadas sem dependência alterada.

## Plano de retomada SCOUT
1. Inventariar implementação e testes de 5B3.6 versus GEO7 E9.5: scout_observer, scout_snapshot, scout_epoch, scout_availability, scout_dependencies, scout_resume/retry, DOM lease, SpatialFieldQuery e coordenação runtime. Mapear requisitos satisfeitos, parciais e ausentes antes de editar. Reutilizar ownership/index/gate GEO7; não criar segunda autoridade de disponibilidade.
2. Fechar lacunas efetivas de 5B3.6: identidade de captura e boca, revisão/geração independentes, dependências completas, rejeição fail-closed, retomada por evento, isolamento de proprietários e limpeza incremental. Diferenciar edição, streaming, reset e falha permanente; não declarar cobertura não demonstrada.
3. 5B4: auditar registro de conteúdo e parâmetros de mods; identidade genérica de material, validação de propriedades, ocupação multimaterial e arredondamento conservador nos limites DOM/LEDGER. Sem identidade água hardcoded, sem débito ou autoridade de transporte. Detalhar contratos e focais antes de implementar.
4. 5B5: orquestrador real, epochs automáticos, reservas identificadas, recursos compartilhados DOM/SCOUT, ausência de starvation/polling infinito, lifecycle e telemetria. Limites propostos no contrato (2 ms/4096 operações por chamada, 128 MiB, 16 ativos/256 pendentes) não são garantias certificadas; verificar escopo e aplicação real.
5. 5B6 integração funcional; 5C cenários Godot e desempenho; 6 certificação consolidada e checkpoint. LINKS somente após aceite explícito posterior. Preservar arbitragem temporal, UNKNOWN bloqueante, provas conservadoras, determinismo entre budgets e massa zero. Nenhum candidato observacional autoriza transferência.

## Fluxo operacional
ChatGPT publica commits focais na branch de trabalho; proprietário sincroniza e executa localmente, sem agente local. Verificar conector antes de declarar indisponibilidade. Para refspec restrito: git fetch origin refs/heads/exp/v3-clean-hydraulics:refs/remotes/origin/exp/v3-clean-hydraulics; git merge --ff-only origin/exp/v3-clean-hydraulics (na branch correta, árvore limpa). Agrupar por funcionalidade, focais afetados, regressão integral no fechamento, reutilizar binários e build incremental; fechar Godot antes de linkar DLL. Não repetir bootstrap. Atualizar handoff e distinguir fonte publicada de execução reportada. Preservar terreno, persistência, baseline seco e checkpoints; não importar RPL/Hybrid/ED-DFL. Voxel Tools é autoridade geométrica. Consultar CLEAN_HYDRAULICS_SCOUT_CONTRACT.md, CLEAN_HYDRAULICS_LEDGER_CONTRACT.md e CLEAN_HYDRAULICS_GEO7_PLAN.md. Próxima entrega: inventário causal e plano focal 5B3.6/5B4; nenhuma alteração runtime nesta consolidação.

---

# Histórico integral — somente referência, instruções antigas superadas

## GEO7 E9.5 focal integrated closure — owner reported PASS
Evidence 20261220_135022_978 (real edit) and 20261220_135031_426 (injected permanent coordinator fault): eight simultaneous pending frames each, 406 indexed roots before retirement, both STALE and idle after, one independent root preserved, peaks 1908/1893 us, zero overruns, 39/38 active frames, clean close ticks49/51 backlog0. Prior 20261220_134852_611 failed only budget (2057us, eight overruns); d9ee3663 reserves 200us within unchanged 2ms external limit. Earlier streaming PASS 20261220_133946_065 retained. E9.5 focal gate closed; resume SCOUT5B3/5B4 planning, observation only, generic mod-defined fluids. No claim of prolonged stress, hard real-time, global memory cap, actual storage replacement or simultaneous streaming invalidation; raw receipts not independently authenticated. Engine patch archive/hash and broader stress remain outstanding. Do not repeat approved campaigns.

## E9.5 partial real certification
Owner reported GEO7E2 PASS evidence 20261220_133946_065 after db5f91cc; revision 0->1, generation 3427 unchanged on edit, streaming recovery 29611. Scout STALE and retired, legacy root preserved, DOM completed before edit (LEVEL_REACHED, zero capacity), four active frames, initial combined peak 1284 us, coordinator streaming peak 1554 us, clean close tick399 backlog0. Prior timeout 20261220_133701_936 was caused by requiring availability generation change for revision-only edit. Remaining simultaneous active invalidation, permanent fault retirement, representative shared budget; do not repeat streaming. Raw receipts not independently authenticated.

## GEO7 E9.4 focal closure (owner reported)
MSVC 62/62 PASS evidence 20261220_132649_084; incremental extension build PASS; E8 and DOM lease PASS; ScoutObserver focal PASS after fixture correction e5ca9d25 (first controller operation initializes segment, no read required). Native adapter 5227a0ec, owned read 79a387b7, bridge 3192524a/e6099fd7/344daa54, runtime 72248c00. Raw receipts not independently authenticated. E9.5 must validate real runtime requests, shared budget, cleanup, stale rejection and no ledger authority. Single sessions, cooperative timing, permanent fault cleanup and native retirement cost remain limitations. SCOUT remains paused pending integrated qualification.

## GEO7-E9 DOM dependency groundwork
Owner reports focal PASS 10908f75. Gate rebinding protection 9122a9a4; owned index d8e50f29; DOM generation check f8c87dea; runtime API e1bf079b; lease a76c671e; shared budget scheduling b376f5a0. This certifies synthetic lease only; native observer lifecycle not connected to lease, permanent fault cleanup and legacy reference isolation pending. Do not claim operational DOM or SCOUT integration. Next: isolate legacy refs and connect DOM observer lifecycle before SCOUT.

## GEO7-E8 — 2026-12-20

Owner reports focal PASS ee361822; real E2 PASS evidence 20261220_120154_223, max 1302 us, generation 3427 -> 29771, clean close tick444 backlog0. Shared cooperative budget primitive 831b4eb0 and runtime integration 7eafefca: 2000 us/4096 ops, GEO7 cap256. DOM/SCOUT consumers not yet connected; no preemptive guarantee. Next E9: audit gate identity/rebinding and actual dependency ownership before connecting consumers. Archive E7 patch and binary receipt still pending.

## GEO7-E7 — 2026-12-20

Owner-reported PASS: native B1, synthetic E7 identity/reset and C5 (E6 32768 roots, 4096 hits, 17 calls, max 685 us), generated seven-file patch git apply --check, incremental engine build 118.42 s. Real E2 evidence 20261220_115715_415 PASS, generation 3427 -> 29771, stale rejected/fresh accepted, max profile 1507 us, clean close tick444 backlog0. Identity process-local, sticky consumer rejection; real storage replacement not directly exercised. Patch generated locally, not yet archived remotely; raw receipts and binary hash not independently authenticated. Next shared cooperative budget and real DOM/SCOUT dependency ownership; no ledger authority or water-specific low-level behavior. SCOUT remains paused until integration contract is ready.

## GEO7-E6.2 — 2026-12-20

Owner-reported focal PASS: 32768 roots, 4096 selective hits, 17 calls, max 727 us, index static memory delta 28066580 bytes. E6.1 real E2 profile evidence 20261220_114235_677: max 837 us, stale rejected, fresh accepted, generation 3427 -> 29771, clean close. Deadline cooperative (64f6be35), stress fixture ca9369ff. No hard deadline guarantee, shared DOM/SCOUT budget or full process memory proof. Next audit storage identity/reset and versioned patch reproducibility, then real consumer integration. SCOUT remains paused. Raw receipts not independently authenticated.

## GEO7-E5 — 2026-12-20

Preliminary performance PASS from owner logs 20261220_112900_964 (gate OFF) and 20261220_113424_437 (gate ON), each cache off/on, 150s, 1498 ticks, zero backlog, clean close. Typical 59.97 FPS; sampled static RAM peaks cache off 206.79/206.77 MB, cache on 241.17/239.98 MB. FPS capped, no CPU or coordinator timing, no populated dependency stress; native journal exists in both modes. Do not infer full overhead certification. Next audit E2 dispatch/markers, bounded coordinator work, identity/reset and instrumentation before SCOUT resumes. No rebuild or repeated historical benchmarks required yet.

## GEO7-E4-R1 — 2026-12-20

Functional coverage 9/9 across FULL and focal recovery. Fixture-only correction f0b96920. Owner logs OFF 20261220_112510_455 PASS, ON 20261220_112606_510 PASS, old generation 3331 fresh 29691, stale rejected, bytes equal, interpolation consistent, clean close. Eight unaffected FULL cases retained. Next paired performance OFF/ON on same custom engine. Raw source receipts not independently authenticated. SCOUT remains paused.

## GEO7-E3 — 2026-12-20

Owner reports PASS for expanded synthetic consumer focal 38f751e (513 events, budget one, idle, global reset, fail closed). Raw log not supplied. Next E4 affected regressions and paired performance with same custom engine GEO7 off/on. Operation count does not certify wall-clock or memory bounds. SCOUT remains paused.

## GEO7-E2 — 2026-12-20

Owner-reported runner PASS at worlds/geo_certifications/20261220_111534_022, candidate 9292698e. Stationary generation, cross-block root recovery, stale batch/grid rejection and fresh batch acceptance scenario passed with clean exit. Only summary supplied; detailed markers and source hash not independently authenticated. Cross-block selective notification and idle CPU cost not established by E2. Next E3 overflow/global/reset and bounded consumer controls, then affected regressions and performance. SCOUT remains paused.

## GEO7-E1 R3 — 2026-12-20

Owner-reported PASS evidence worlds/geo_certifications/20261220_111314_999, source 6064a27e. Real native root read, selective unload/reload hits 1 each, global 0, generation 1259 -> 29291, revision 0 and identical SDF bytes, clean process exit. Initial E1 functional pass but native shutdown crash (20261220_105403_643). GEO3 controls disabled (20261220_105549_317) and enabled (20261220_111120_019) both PASS. R3 explicitly disconnects certification signals before shutdown; causal attribution remains provisional, repeatability not yet established. Engine/DLL unchanged. Next E2 stationary idle and cross-block dependencies, stale capture rejection, overflow/reset controls, bounded processing and affected regressions. SCOUT remains paused; E1 is not full GEO7 certification.

## GEO7-D5/D6 — 2026-12-20

Owner supplied extension API dump matches both geo7_data_state and geo7_drain_data_changes; new console editor runs synthetic GEO7_C5 PASS in existing project. Preliminary startup only, not proof of native DLL method execution or real streaming. D build/API scope complete. Next E: deterministic native producer/consumer real terrain tests, extension method execution, stationary streaming, invalidation and regression/performance. Preserve original executable and DLL; SCOUT paused. Evidence owner-reported.

## GEO7-D — 2026-12-20

Owner logs: patch applied 7 files, diff --check only CRLF warnings; ANGLE and D3D12 installed. R1 -j12 C1060 after 10:12.33; automatic pagefile and reboot increased commit headroom; R2 -j8 linked successfully in 11:25.64, cache preserved. AccessKit dependency warning, not certified for accessibility. Editor 189449216 bytes SHA256 0E0D34F1CC7BF0E7FE6798D0D00530900455268538484983071ED9A75F4510F4, console launcher 301056 bytes. Base version ed1daf0bf. Original editor preserved. Next verify actual API and existing extension compatibility, then real streaming certification E. Logs/hash owner-reported, not independently authenticated. SCOUT paused.

## GEO7-C — 2026-12-20

Owner reports synthetic C5 focal PASS at 637612a2. No raw evidence authenticated. C1–C5 adapter/index/invalidation/capture gate and opt-in WorldCore wiring published. DOM/SCOUT consumers not connected; no transport authority. Remaining risks: synchronous index enumeration, callback cost, storage identity, real API/build compatibility. Next D1 apply pinned storage patch in isolated engine and inspect diff; D2 dependencies and build; E real streaming and regression certification. Preserve original editor. SCOUT paused. Local restricted refspec requires explicit fetch refs/heads/exp/v3-clean-hydraulics:refs/remotes/origin/exp/v3-clean-hydraulics then merge --ff-only.

## GEO7-B4 — 2026-12-20

User reports pinned-source `--check` PASS for B2/B3 applicator at `7d98f460`. No engine build or actual patch application yet. Structural preflight only; native integration certification remains pending. Next C: single-consumer runtime adapter, dependency reverse index and fail-closed capture gate. D: apply patch/build isolated engine; E: integrated certification. SCOUT paused.

## GEO7-B1 — 2026-12-20

User-reported MSVC focal certification: `GEO7_B1 PASS compiler=cl.exe`. Evidence `worlds/geo7_certifications/20261220_091952_968` (local, not independently authenticated). B2/B3 applicator published but not applied or compiled. Next: pinned-source anchor validation and patch check, then B4 integration certification preparation. SCOUT remains paused.

## 2026-12-20 — GEO7 source setup PASS (user-reported)

Local setup R3 reported GEO7_SETUP PASS at C:\Dev\sandbox-self-godot-voxel-fluids\godot_geo7. Godot ed1daf0, Voxel Tools 2ac9f5f, Python 3.14.6 (deviation from lock), SCons 4.10.0, pywin32 312, MSVC 2022 detected. Log setup-20261220-090348.log. No compilation; ANGLE/D3D12 deferred to D. Next GEO7-B journal implementation and focal tests. SCOUT paused. Evidence user-reported, not independently authenticated.

## 2026-12-20 — GEO7-A design audit complete

See docs/CLEAN_HYDRAULICS_GEO7_A_AUDIT.md. Next: isolated source-only engine setup, then GEO7-B native journal patch. No engine build until D; SCOUT paused. Design approval is not runtime certification.

# Estado vigente prioritário — pausa SCOUT / abertura GEO-7 (2026-12-19)

Autorização do proprietário: pausar SCOUT e resolver infraestrutura de disponibilidade em GEO-7 antes de retomar. Fonte focal aprovada: `83efd9e4b5ba1ed53c79400de036a952410ad86d`. SCOUT-5B3.1–5B3.5 e 5B3.6.2 PASS informados pelo proprietário; logs não autenticados independentemente. Não constitui certificação integrada. GEO-7 é a única frente autorizada agora; ver `docs/CLEAN_HYDRAULICS_GEO7_PLAN.md`. Não avançar SCOUT, LINKS ou transporte. Retomar SCOUT-5B3.6 após aprovação GEO-7. Preservar mod-first, checkpoints anteriores e baseline seco.

## SCOUT-5B2 — focal certification (2026-12-19)

User-reported MSVC 56/56 PASS, evidence `worlds/scout_certifications/20261219_181219_507`, source `1f281e4f7f4f15bad7dd1b99487adaff649bc83d`. Local evidence not independently authenticated. DOM/ledger levels, source-bound mouth scans, queue admission, material identity and ledger destination adapter passed. No transport authority. Remaining: stable mouth identity, exact conservative level rounding, mixed-material occupancy, shared resource accounting, automatic epochs and real runtime ownership. Next SCOUT-5B3 snapshots/events/invalidation; preserve mod-first generic fluid contract.

# V3 Clean Hydraulics — Handoff

## Ambiente

- Repositório: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel
- Branch: `exp/v3-clean-hydraulics`
- Base original: `1872e5dcd8d064ffc0881d5d191e662b695f5b4d` (V3.3c).
- Baseline seco: `b1ef9bc`.
- Ambiente local: `C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean`.
- Windows, PowerShell, VS Code, Godot customizado com Voxel Tools e extensão C++.

## Estado vigente (2026-12-19)

GEO, DOM e LEDGER encerradas nos respectivos escopos certificados. SCOUT-1 e SCOUT-2 encerradas no escopo sintético MSVC 29/29. SCOUT-3A–D: sete focais PASS informados pelo proprietário. SCOUT-3E PASS 36/36 MSVC. SCOUT-4A–D PASS focal informado pelo proprietário. SCOUT-4E PASS 40/40 MSVC. Próxima ação: SCOUT-5, integração e correção das pendências operacionais. Não implementar LINKS ou integração antecipadamente. Consultar o fechamento LEDGER no final deste documento. Seções antigas de próximas ações são históricas, não autorizações vigentes. Fluxo prioritário: publicação remota pelo ChatGPT, sincronização e execução local pelo proprietário, feedback e atualização documental.

## Objetivo

Desenvolver incrementalmente uma arquitetura hidráulica independente sobre a V3.3c, sem interferência dos mecanismos hidráulicos experimentais anteriores.

Arquitetura pretendida: reservatórios estacionários, exploradores gravitacionais sem massa, links de transferência com conservação volumétrica e representação visual desacoplada.

## Método de trabalho

### Fluxo prioritário vigente — desenvolvimento remoto e validação local

1. ChatGPT consulta a branch exclusiva, verifica o handoff e implementa diretamente no GitHub pelo conector disponível, com commits focais e testes/scripts completos.
2. ChatGPT informa commits, arquivos, comandos PowerShell copiáveis e resultado esperado. Usuário sincroniza com `git pull --ff-only origin exp/v3-clean-hydraulics`, executa localmente no VS Code/PowerShell e devolve logs ou veredito.
3. ChatGPT analisa feedback, corrige no remoto ou avança somente após aceite; atualiza handoff e publica evidências/checkpoints quando aplicável. Não declarar teste executado sem evidência. Não utilizar agente local.
4. Verificar efetivamente o conector antes de concluir indisponibilidade. Não usar main, force push ou modificar checkpoints históricos. Preferir testes C++ isolados quando suficientes, build incremental apenas quando necessário, automatizar campanhas repetíveis.

### Alternativas preservadas (quando publicação remota não for viável)

- Entregar alteração pequena como função completa, caminho e âncora Ctrl+F, ou comando preciso para aplicação manual.
- Para múltiplos arquivos, entregar ZIP verificado com arquivos completos, caminhos relativos à raiz e scripts necessários para acoplar/substituir localmente. Comando obrigatório na raiz: `try { Expand-Archive -LiteralPath .\ARQUIVO.zip -DestinationPath . -Force -ErrorAction Stop; Remove-Item -LiteralPath .\ARQUIVO.zip -Force } catch { throw }`. Remover ZIP somente após extração bem-sucedida. Usuário executa e fornece feedback; publicar fonte e evidências posteriormente.

### Procedimento histórico (preservado, subordinado ao fluxo prioritário)

- ChatGPT consulta o repositório, planeja e fornece trechos exatos de código, arquivos e instruções de alteração.
- Usuário aplica as alterações manualmente no VS Code e executa os testes locais.
- Não utilizar agente local.
- Implementar e validar uma funcionalidade por etapa.
- Reutilizar componentes anteriores seletivamente, sem importar arquiteturas hidráulicas completas.
- Preservar terreno, cavernas, geologia, materiais, edição e persistência.
- Atualizar este handoff após cada etapa concluída. Fornecer funções completas quando houver múltiplas alterações, com âncoras Ctrl+F. Priorizar certificações automatizadas em mundos isolados.

## Progresso

- [x] Clonar V3.3c e criar branch independente.
- [x] Compilar dependências e DLL nativa.
- [x] Executar baseline original.
- [x] Desativar oceano A5, flutuação, arrasto, correntes e natação.
- [x] Validar inicialização, edição, persistência e encerramento do baseline seco.
- [x] Interface SDF, otimização nativa e automação GEO-1 a GEO-6C aprovadas localmente e publicadas.
- [x] DOM-0: contratos aprovados.
- [x] DOM-1: núcleo geométrico sintético aprovado e publicado.
- [x] DOM-2: descoberta incremental sintética aprovada e publicada.
- [x] DOM-3: capacidade volumétrica e exclusividade sintéticas aprovadas e publicadas.
- [x] DOM-4: fronteiras, bocas e extensão sintéticas aprovadas e publicadas.
- [x] DOM-5: ciclo de vida aprovado e publicado.
- [x] DOM-6: certificação real e otimizações F encerradas no escopo certificado.
- [x] DOM-7: fechamento contratual e fixtures Clean certificados no escopo documentado.
- [x] LEDGER: núcleo contábil certificado MSVC 9/9 e benchmark 5B; GCC e gates de integração pendentes.
- [ ] Implementar explorador gravitacional.
- [ ] Implementar links de transferência.
- [ ] Implementar representação visual.
- [ ] Validar integração e desempenho.

Etapas futuras são preliminares e devem ser detalhadas antes da implementação.

## Execução local

Compilação inicial:

`powershell -ExecutionPolicy Bypass -File .\scripts\bootstrap-windows.ps1`

Execução:

`.\.tools\godot.exe --path godot --rendering-method gl_compatibility res://scenes/v3_caves_main.tscn`

Preservar os objetos compilados e utilizar builds incrementais. Build incremental validado: `scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8`. Fechar Godot antes de vincular a DLL; não repetir bootstrap.

## Restrições e pendências

- Voxel Tools deve permanecer como autoridade geométrica.
- Mod-First: motor genérico de simulação e operações intensivas podem ficar em C++; mods definem tipos, propriedades e conteúdo dos líquidos. Evitar regras hardcoded por identidade de líquido.
- Geometria desconhecida não deve ser interpretada como espaço livre.
- Não importar runtime hidráulico RPL, Hybrid ou ED-DFL.
- Não modificar checkpoints históricos.
- O custo elevado da geração de cavernas permanece uma limitação conhecida.
- Baseline quantitativo de desempenho ainda não estabelecido.
- Testes históricos específicos do A5 não foram requalificados para o ambiente seco.

## Estado atual — checkpoint 2026-12-18

Código publicado no commit `2a4daf1`, tag `checkpoint/v3-clean-sdf-optimization-20261218` (push confirmado pelo log do usuário). Arquivos: godot/scripts/hydraulics/geometry_query.gd, godot/scripts/v3_runtime.gd, native/src/spatial_field_query.hpp/.cpp, native/src/register_types.cpp. A classe temporária HydraulicGeometry foi renomeada para SpatialFieldQuery; não manter arquivos antigos. SConstruct já usa Glob("src/*.cpp"). Build incremental aprovado, sem recompilar Godot.

- Interface GDScript RefCounted: configure, sample(world_position), on_terrain_edited, get_statistics; UNKNOWN=0, SOLID=1, FREE=2. World→local, guarda AABB 2³ via is_area_editable, SDF <=0 sólido, revisão pelo sinal terrain_edited. Sem cache hidráulico próprio.
- Antes de ativar cache: 33 edições com SDF/revisão imediatos; ponto distante UNKNOWN; fronteira X=143, 29 UNKNOWN recuperados após streaming, 36 valores anteriores idênticos. Disponibilidade não depende apenas da revisão.
- Voxel Tools v1.7 fixado em 2ac9f5f8a8219bf499314cc0fad54ffc47df908f. Consultados edition/voxel_tool_lod_terrain.cpp, storage/voxel_data.cpp, storage/voxel_buffer.cpp/.h, storage/voxel_buffer_gd.cpp, storage/funcs.h e constants/voxel_constants.h. Sem cache, copy quantiza SDF16 (mesmo se buffer previamente configurado 32 bits); erro máximo 0,0131738633 e uma divergência de sinal; 7016/10000 vértices divergentes. is_area_editable delega a is_area_loaded; semântica auditada na GEO-3, ver certificação abaixo.
- Solução: terrain.cache_generated_blocks = true antes de add_child(world) em _ready. RAM observada ~350 MB, sem baseline comparável. Com cache, vértices exatos em três rodadas; lote sem divergências de sinal. Edições, streaming e memória reavaliados nas certificações abaixo; custo isolado de geração não estabelecido.
- SpatialFieldQuery (RefCounted registrado em register_types.cpp) expõe interpolate_batch(values,size,points), interpolate_sdf16_batch(bytes,size,points), interpolate_sdf16_grid(bytes,size,grid_size,origin,step). Campo ZXY, índice z*size.x*size.y+x*size.y+y; coordenadas relativas ao buffer. SDF16 little-endian, signed int16, max(v/32767.f,-1.f)*(1.f/0.002f), conforme fonte fixada. Decodifica em PackedFloat32Array e reutiliza interpolação trilinear. Pontos inválidos/fora da célula interpolável retornam NaN; tamanho inválido retorna array vazio. Grade gera posições nativamente em ordem x,y,z, limite defensivo 10 milhões de pontos; ainda usa array intermediário. Não confundir validade do buffer com disponibilidade real do terreno.
- F8 e certificações usam geometry_diagnostics.gd; geometry_query.gd contém apenas API de produção. Diagnósticos de edição opt-in HYD_EDIT_DIAGNOSTICS=1. Não versionar logs.
- Tempos médios por 10 mil: direta original sem cache 448,070 ms; lote sem cache 24,910 (reprovado precisão); lote com cache 16,113; array GDScript 7,305; interpolação C++ 1,696 (exclui preparação); bytes C++ 0,255 (com preparação GDScript 1,423); grade nativa 0,292 ms incluindo geração de posições. Últimas três rodadas 0,312/0,287/0,276 ms, referência 22,667/22,152/22,262 ms; erro máximo 0, zero mismatches >1e-4, zero sign_mismatches, zero invalid_results. Ganho indicativo 1536x sobre referência original, ~34,3 milhões consultas/s. Microbenchmark, não FPS global nem garantia de escala linear. Sem necessidade de novas micro-otimizações antes da certificação.

## Certificação operacional

- GEO-1 PASS focal: 38 edições aceitas (17 remoções, 21 adições), revisões 69→107, 208544 consultas em 76 grades de 14³ pontos, passo 0,5 m, buffer 8³. Erro máximo zero, zero divergências de sinal/inválidos; contagens sólidas variaram na direção esperada em todas as edições. Alternância repetível. Teste histórico certify_edit_region, posteriormente movido para geometry_diagnostics.gd; chamado antes/depois em submit_brush, log HYD_GEO1. Diagnósticos posteriormente publicados no checkpoint GEO-6C. Não certifica toda extensão de pincéis grandes.
- GEO-2 PASS focal: seis execuções em cinco origens distintas, revisões 109–115, 509368 consultas arbitrárias próximas de SDF zero, 5383 com abs(SDF)<=0,001, 240 exatamente zero, 10724 células de transição (contagens agregadas, não únicas). Erro máximo zero, zero divergências de sinal e inválidos. Função local certify_surfaces, F8, log HYD_GEO2; buffer 25³, amostragem 1/8 m em células de transição. Não prova continuidade geométrica nem seis regiões independentes. Diagnósticos posteriormente publicados no checkpoint GEO-6C.
- GEO-3 PASS experimental: 28 pontos descarregados na revisão 121; 28 recuperados e 7 lotes disponíveis na revisão constante 134. Edições intermediárias foram marcações de orientação do usuário. Zero falhas observadas. GEO-3B: 257 buffers, 131584 verificações, 106 completos, 144 indisponíveis, 7 parciais todos rejeitados. Auditoria do commit fixado: is_area_editable delega a VoxelData::is_area_loaded, que verifica presença de todos os blocos LOD0 sob locks, mas recorta pelos limites do mundo; sem streaming retorna _full_load_completed.
- GEO-4A PASS focal: guarda local _is_region_available verifica finitude, tamanho positivo, contenção em get_voxel_bounds e is_area_editable; aplicada às guardas de consulta. Oito casos rejeitados, controle válido aprovado. Limites ±536870912 sujeitos à precisão float; não prova todos os casos de fronteira. GEO-4B PASS focal: campo sintético linear ZXY, 7 pontos válidos e 10 inválidos em ambas interfaces, 4 buffers e 3 grades inválidas rejeitados, 320 consultas em cinco espaçamentos, erro máximo 0,00000166700187, zero falhas. Sete mensagens ERROR esperadas dos guards C++; clean close revisão 134, backlog/eventos zero. Limites extremos posteriormente testados em GEO-6A. GEO-5 PASS operacional preliminar: controlador GDScript geometry_benchmark.gd e scripts/geo5-benchmark.ps1 locais, OFF→ON, 150 s cada, percurso 1080 m a 18 m/s, seed e revisão 134 iguais, clean close ambos. FPS 59,964/59,948; pior frame após primeira janela 32,708/32,902 ms; RAM residente média após 10 s 475,54/517,37 MiB (+8,8%), pico 508,72/555,59; CPU acumulada última amostra 42,297/20,953 s. Uma rodada por modo, FPS próximo ao limite, ordem não contrabalançada, geração não isolada. Manter cache por padrão; não atribuir causalmente toda redução CPU. Diagnósticos e guarda posteriormente publicados.

- GEO-6A PASS: limites nativos de 10 milhões de valores/pontos, multiplicação protegida antes de alocar; 25 rejeições esperadas e controle válido aprovados, GEO-4B revalidada. Não é orçamento global de memória.
- GEO-6B PASS: API local capture_field, sample_field_batch e sample_field_grid, guarda de disponibilidade antes/depois da captura, revisão global e disponibilidade na reutilização. Quatro rodadas de 8000 pontos por interface, 64000 resultados, erro zero, 28 operações inválidas rejeitadas, 16 NaN esperados, reutilização aprovada. Captura média 0,118 ms, batch 0,186 ms, grid 0,205 ms.
- GEO-6B.2 PASS automatizado: geometry_certification.gd e scripts/geo6b2-certification.ps1 locais, cenário GEO6B2 em mundo exclusivo geo6b2_test_20261218_165221_458. Captura revisão 0, edição oficial aceita revisão 1, campo antigo rejeitado ainda disponível; nova captura, deslocamento 360 m, região indisponível e campo rejeitado; retorno e recuperação consistente na mesma revisão. HYD_AUTO_SUMMARY PASS, GEO6B2_CERTIFICATION_PASS, clean close, backlog/eventos zero. Esperas fixas de 30 s. Não certifica atomicidade nem invalidação espacial localizada. Correção de compilação: consistent explicitamente bool. Código posteriormente publicado em 5f3e4e7.

## Fechamento GEO-6C (publicado, 2026-12-18)

Checkpoint final confirmado no GitHub: `5f3e4e76e962e0ff0116dfc295b096dc97bcda36`, tag `checkpoint/v3-clean-geometry-certified-20261218`. Branch e tag apontavam ao mesmo commit antes desta atualização documental. Nove arquivos de código/scripts publicados; nenhum mundo ou log no commit.

GEO-6C.1: separação de diagnósticos aprovada pela repetição GEO6B2. GEO-6C.2: executor unificado scripts/geo-certification.ps1 -Mode quick|full|performance; wrappers anteriores preservados. Corrigido ID do mundo para minúsculas. QUICK 4/4 e FULL 9/9 aprovados conforme logs locais; quatro edições, 21952 consultas GEO1 e 61479 GEO2 sem divergências, sete buffers parciais rejeitados. Campanha focal não substitui cobertura exploratória histórica. Esperas condicionais com timeout. PERFORMANCE PASS: mundos isolados OFF/ON, 150 s cada, 1080 m, clean close ambos, revisão 0. RAM estática inicial 142,02/166,81 MiB, distante 206,47/240,80, retorno 186,13/221,32; FPS típico 60, pico pós-inicialização 24,81/131,52 ms. Pico ON no retorno registrado; CSV CPU/processo não apresentado nesta rodada. Manter cache ON pela precisão e velocidade SDF previamente certificadas. GEO4A mantém aviso de precisão float nos extremos; rejeição correta. Erros esperados GEO4B/6A são testes negativos. Evidências locais worlds/geo_certifications/20261218_170949_077 (quick), 20261218_170958_314 (full), 20261218_171255_636 (performance).

## Contratos arquiteturais — Clean Hydraulics

DOM-0 aprovada pelo usuário e DOM-1 publicada; a autorização atual permite DOM-5 incremental, não autoriza importar RPL nem executar modo sombra. Referências históricas: branch exp/v3-scout-transfer-links, docs/V3_4_DFL_SCOUT_TRANSFER_PROPOSAL.md e docs/V3_4_DFL_SCOUT0_RESULTS.md, scout_link.hpp, scout_terrain_adapter.hpp e respectivos testes. SCOUT0/1 são evidência sintética, não certificação de terreno real.

- Reservatório estacionário: ID, material, domínio conectado certificado, revisão, curva monotônica C(h), inversa e bocas/soleiras. AABB apenas broad phase; não prova pertencimento. Domínios não podem duplicar capacidade. Repouso sem consultas SDF recorrentes.
- Certificação incremental 3D, com orçamento, fronteira e dependências completas; distinguir piso aberto, poço, saída, limite de busca e UNKNOWN. Não inferir continuidade por amostras pontuais. SDF <= 0 sólido conforme GEO; usar provas conservadoras por célula/segmento, subdivisão e limites do interpolante, não presumir SDF 1-Lipschitz.
- Massa inteira por material, operações verificadas contra overflow, dono único; excedente PENDING_EXTENSION contabilizado sem inventar domínio molhado ou capacidade. Extensão, merge/split e persistência devem preservar massa.
- Scout gravitacional de massa zero, descoberta por evento, orçamento e retomada determinística; caminho, tempo, seção e receptor certificado. Certificar segmentos, arestas, sondas laterais, halo de interpolação e dependências; não aceitar receptor antes de validar caminho.
- Links por taxa com fila de trânsito, débito/crédito atômicos, resíduo fracionário determinístico e contrapressão pelo volume comprometido (estoque + todas as entradas em trânsito). Sem débito novo em UNKNOWN/invalidação. Trânsito anterior conserva dono; política de entrega/retenção após edição deve ser certificada antes de integração.
- Revisão e disponibilidade independentes: rejeitar captura obsoleta, suspender em UNKNOWN e retomar após disponibilidade/revalidação. Inicialmente invalidação global conservadora; espacial somente após prova de cobertura integral e eventos confiáveis.
- Visualização somente leitura, sem massa e sem influência sobre física. Sumidouros/fontes explícitos, sem oceano implícito por y=0 no baseline seco.
- Mod-First: C++ genérico, tipos/propriedades/coeficientes de líquidos definidos e validados pelos mods; nenhum comportamento por identidade hardcoded.
- Comparar fixtures históricas rev7 (docs/fixtures/rpl3_human_20261203_rev7_edits.json) e rev36 (localizar e autenticar antes do ensaio): receptor, conservação, tempo de chegada, consultas SDF, repouso e latência visual; tolerâncias fixadas antes da execução. Não importar runtime histórico. Aceite humano separado.

## Plano incremental — domínio e certificação (proposto)

DOM-0: contrato e inventário. Fixar unidades, coordenadas, resolução, estados, orçamento, dependências, tolerâncias de capacidade e critérios de prova; inventariar componentes geométricos históricos reutilizáveis sem RPL. Aceite: matriz de contratos e fixtures com resultados esperados, nenhuma mudança runtime.
DOM-1: Core C++ puro, tipos independentes, domínio 3D e prova conservadora de células/arestas/segmentos; fixtures sintéticas de parede fina, diagonal, cavidade, zero SDF, NaN, UNKNOWN e limites. Aceite: zero falsos FREE nos controles, GCC/MSVC estritos, determinismo e orçamento.
DOM-2: descoberta incremental de domínio a partir de semente, fronteira 3D e distinção entre piso aberto, poço, saída e limite. Aceite: caixas, rampas, cavernas/saliências, fissuras, poços intermediários; nenhum domínio fechado por limite/UNKNOWN; equivalência de resultado entre orçamentos.
DOM-3: curva C(h), pertencimento e exclusividade geométrica; volumes analíticos de caixas/degraus e limites conservadores em superfícies parciais. Aceite: monotonicidade, inversa dentro da tolerância pré-fixada, zero dupla contagem, nenhuma capacidade acima do domínio provado.
DOM-4: fronteira incremental e bocas/soleiras certificadas; extensão preserva domínio e capacidade anterior quando revisão não muda. Aceite: múltiplas saídas, boca fechada, rebaixamento, conexão lateral e controles negativos; sem saída inventada.
DOM-5: ciclo de vida e invalidação: revisão, streaming, UNKNOWN, retomada e publicação transacional. Aceite: nenhuma publicação obsoleta, nenhuma progressão por UNKNOWN, equivalência após retomada em mesma revisão, reinício seguro após edição. Sem exigir invalidação espacial nesta fase.
DOM-6: adaptador real GeometryQuery/SpatialFieldQuery, lotes e executor automatizado em mundos isolados. Aceite: equivalência com autoridade GEO, edição/streaming, encerramento limpo, logs e veredito por caso, orçamento de consultas e tempo registrados. Reutilizar executor GEO sem repetir campanha integral; regressões focais conforme dependências.
DOM-7: fechamento: fixtures históricas autenticadas e comparação geométrica aplicável, desempenho em repouso e descoberta, revisão dos contratos e evidências. Aceite: zero falhas obrigatórias, nenhuma dependência RPL, baseline seco preservado; métricas hidráulicas completas ficam para integração posterior.

Ordem posterior: ledger/armazenamento -> scout -> links -> integração/persistência -> visual -> comparação hidráulica rev7/rev36 e aceite humano. Cada etapa exige aprovação antes de avançar; builds incrementais, evidências reutilizadas por identidade de fonte/contrato. Usuário aplica arquivos no VS Code e executa testes; sem agente local. Entregas completas, ZIP quando múltiplos arquivos, ou função integral com caminho e âncora Ctrl+F para alteração pequena.

## Complementos obrigatórios de DOM-0

- Descoberta orientada por demanda: certificar apenas o domínio necessário à semente, ao volume/nível requerido e à fronteira relevante; antecipar extensão com orçamento, sem varrer grandes volumes indiscriminadamente. Avaliar Priority-Flood incremental 3D contra alternativas e fixtures com cavernas/saliências, sem pressupor sua adequação.
- Definir orçamento global de processamento, consultas, memória e trabalhos pendentes, além dos limites individuais GEO; escalonamento determinístico, retomada e ausência de perda de massa sob saturação. Aplicar à descoberta DOM-1/2 e medir em DOM-6/7.
- Formalizar contratos de merge/split, dormência e reativação: exclusividade de domínio, redistribuição conservativa, dependências e revisão, repouso sem consultas recorrentes. DOM-3/5 certificam pré-requisitos geométricos; execução volumétrica e persistência pertencem às fases posteriores de ledger/integração.
- Fixar contrato do scout para movimento balístico em queda livre e tangencial sob contato, passo espacial determinístico independente de dt, parâmetros físicos configuráveis e prova conservadora do caminho. Implementar somente na fase scout.
- Fixar contrato dos links: Q efetiva = min(Q_soleira, Q_canal), respeitando carga hidráulica, contrapressão comprometida, volume disponível e conservação. Calibrar leis de vazão e seção antes da implementação dos links; não introduzir transporte em DOM.
- Higiene documental: manter apenas estado vigente e evidências históricas claramente identificadas; não repetir qualificações GEO aprovadas sem mudança relevante.

DOM-0 entrega contratos, critérios mensuráveis e inventário, não runtime. As escolhas de resolução, orçamento, tolerâncias e algoritmo devem ser justificadas e aprovadas antes de DOM-1.

## DOM-0 — decisões aprovadas

Grade local alinhada aos voxels de 1 m; refinamento diádico até 1/16 m. FREE/SOLID/MIXED/UNKNOWN; limites conservadores do interpolante trilinear dentro de cada voxel, sem hipótese Lipschitz. Margem SDF inicial 0,001; equivalência numérica real pendente DOM-6. Conexão por face de área positiva, não mero contato por aresta/vértice. Priority-Flood 3D incremental minimax como candidato, comparar com busca volumétrica de referência em DOM-2; fronteira computacional nunca parede. Capacidade inferior certificada e superior limitada ao envelope analisado, sem extrapolação; unidade futura int64 mL, arredondamento final conservador, curva monotônica com patamares. Meta inicial erro irregular <=2%, caixas alinhadas exatas salvo quantização, soleira incerteza <=1/16 m ou inconclusiva; zero falsos FREE, sobrecapacidade e publicação obsoleta. Orçamento global proposto: meta 2 ms/frame, 32768 consultas, 4096 operações, 128 MiB, 16 trabalhos ativos e 256 pendentes; validar experimentalmente, escalonamento determinístico e sem starvation. Repouso zero consultas. Inventário estrutural R14/G20/G21/SCOUT: reutilizar conceitos e fixtures, não cabeçalhos/runtime; evitar amostragem pontual, cache arredondado e dependências incompletas. Rev36 ainda não localizada/autenticada; obrigatório antes do ensaio histórico.

## DOM-1 — fechamento funcional publicado

Checkpoint `26cda87adb4141ab0a5b2293ba9a43eca7237ba8`, push confirmado pelo usuário. Núcleo independente: native/src/clean_hydraulics/{geometry,adaptive,path}.hpp; testes tests/clean_hydraulics/test_{geometry,adaptive,path,contract}.cpp; executor scripts/dom1-certification.ps1. GCC C++20 estrito 4/4 conforme execução anterior; MSVC 19.44 x64 /W4 /WX 4/4 confirmado pelo log local DOM1 FULL PASS (4/4). Evidência sintética, sem integração Godot ou alteração da DLL. Limitações: refinamento por voxel, máximo 4096 folhas, segmentos em grade 1/16 m, busca por caixa envolvente sem DDA, possíveis falsos negativos conservadores; equivalência real e orçamento global pendentes. Não repetir GEO integral. Inicializar MSVC no PowerShell com vswhere e Launch-VsDevShell.ps1 -Arch amd64 -HostArch amd64 -SkipAutomaticLocation; Unblock-File no executor se necessário.

## DOM-2 — fechamento funcional publicado

Checkpoint `6460d80683d761131be406d609de2e8185d60f9d`, push confirmado pelo usuário e demand.hpp recuperado pelo SHA remoto. Novos arquivos native/src/clean_hydraulics/{discovery,frontier,demand}.hpp, tests/clean_hydraulics/test_{discovery,frontier,demand,discovery_contract}.cpp e scripts/dom2-certification.ps1. DOM2 FULL PASS (8/8) em MSVC conforme log local; GCC estrito 8/8 conforme execução anterior. DOM-1 preservada.

DOM-2A: expansão minimax por seis faces e fila persistente. DOM-2B: classificação de fronteiras, UNKNOWN e limites sem inferir fechamento; evidências de saída externas. DOM-2C: folhas diádicas FREE até 1/16 m, expansão por teto crescente, fronteira persistente, suspensão UNKNOWN, revisão e limite de recursos. DOM-2D: comparação BFS volumétrica sintética com piso inclinado, três níveis, orçamentos 1 e 4096, não sobreposição e revisão. Não certifica interpolador independentemente nem todas as topologias.

Limitações: classificação de fronteira ainda não incremental/autônoma; soleiras e poços reais pendentes. DemandDiscovery admite somente folhas inteiramente abaixo do teto, enumera faces em tiles de 1/16 m e pode executar até cinco classificações por operação. Teto de busca não implica fechamento. Capacidade parcial de folhas deve ser tratada conservadoramente em DOM-3, sem extrapolar domínio admitido. Orçamento global, disponibilidade de folhas previamente admitidas na mesma revisão e publicação transacional ainda pendentes DOM-5/6. Sem alteração DLL/Godot, sem importação RPL.

## DOM-3 — fechamento funcional publicado

Checkpoint `488b900fe082343a87ab5a1ba0515b34f9361bf4`, push confirmado pelo usuário. DOM3 FULL PASS (12/12) em MSVC conforme log local; GCC estrito 12/12 conforme execução anterior. DOM-1/2 preservadas. Componentes capacity.hpp, ownership.hpp, capacity_bounds.hpp; testes test_capacity.cpp, test_inverse.cpp, test_ownership.cpp, test_capacity_contract.cpp; executor scripts/dom3-certification.ps1.

DOM-3A: C(h) conservadora sobre células FREE certificadas, interseção parcial vertical, soma antes da quantização em mL, rejeição de sobreposição. DOM-3B: inversa discreta, menor nível admissível, estados explícitos de vazio/excedente, sem extrapolação. DOM-3C: pertencimento e exclusividade entre resoluções, rejeição atômica de conflitos, revisão global. DOM-3D: limites inferior certificado e superior potencial condicionado ao envelope; somente inferior autoriza capacidade. Limite superior pode incluir regiões desconhecidas ou desconectadas. Testes sintéticos de caixas/degraus, monotonicidade, subdivisão, quantização e contratos integrados.

Limitações: resolução vertical 1/16 m, capacidade linear em número de células, inversa O(N log H), limite de 262144 células; pressupõe certificação FREE anterior. Precisão irregular e desempenho global ainda não certificados. Merge/split, transferência de propriedade, streaming e publicação transacional pendentes. Sem DLL/Godot, ledger ou transporte.

## DOM-4 — fechamento funcional publicado

Checkpoint `093f166b5ca077557f90df405a23682faf3c2ffa`, push confirmado pelo usuário e extension.hpp recuperado pelo SHA remoto. DOM4 FULL PASS (16/16) em MSVC conforme log local; GCC estrito 16/16 conforme execução anterior. DOM-1/2/3 preservadas. Componentes boundary.hpp, mouth.hpp, extension.hpp; testes test_boundary.cpp, test_mouth.cpp, test_extension.cpp, test_boundary_contract.cpp; executor scripts/dom4-certification.ps1.

DOM-4A: fronteiras externas incrementais, exclusão de faces internas, resolução de área 1/256 m², distinção de limite/UNKNOWN/MIXED. DOM-4B: agrupamento de faces livres coplanares de mesma orientação, área e intervalo geométrico de soleira. DOM-4C: extensão por faces conectadas, preservação de capacidade anterior na mesma revisão, prova de segmentos exteriores fornecidos pelo chamador. DOM-4D: integração sintética, múltiplas saídas, fechamento e rebaixamento de soleiras em geometrias distintas, conexão lateral e controles negativos.

Limitações: preparação dos índices não incremental; boca geométrica não prova transbordamento efetivo; extensão exige ordem conectada; trajetória fornecida externamente não garante permanência fora do domínio nem descoberta autônoma do destino. Edição dinâmica e streaming ainda não certificados. Não autorizar transporte com essas provas isoladas. Sem DLL/Godot ou ledger.

## Próxima ação

DOM-5: ciclo de vida e invalidação global por revisão, disponibilidade independente de revisão, suspensão/retomada e publicação transacional. Proposta de divisão: DOM-5A estados e tokens de validade; DOM-5B dependências e revalidação por disponibilidade, inclusive certificados previamente concluídos; DOM-5C publicação atômica, dormência e reativação, exclusividade e limites de recursos; DOM-5D certificação integrada. Garantir nenhuma publicação obsoleta, nenhuma progressão por UNKNOWN, equivalência após retomada na mesma revisão e reinício seguro após edição. Repouso sem consultas SDF recorrentes, com eventos de disponibilidade ou guarda explícita antes de uso; não presumir que revisão constante implica disponibilidade. Não implementar redistribuição de massa, ledger, scout ou links. Adaptador real reservado à DOM-6. Sincronizar handoff via git pull --ff-only antes de novos arquivos.


## DOM-5 — fechamento publicado

Checkpoint `b5396f17fcc651be267bed0ba30a76bc9438acec`. Push confirmado pelo usuário; publication.hpp recuperado pelo SHA remoto. Log MSVC DOM5 FULL PASS (20/20), incluindo as 16 certificações anteriores. DOM-5A lifecycle.hpp, DOM-5B dependencies.hpp, DOM-5C publication.hpp, DOM-5D test_lifecycle_contract.cpp e scripts/dom5-certification.ps1. Estados, tokens, invalidação por revisão, suspensão por disponibilidade, revalidação incremental e exclusividade espacial em publicação monothread. Limitações: dependências e eventos fornecidos pelo chamador; publicação inicial síncrona, sem orçamento temporal comprovado; integração real pendente. Sem ledger ou transporte.

## Autorização vigente — DOM-6 (substitui próxima ação anterior)

DOM-5 encerrada. DOM-6A: adaptar captura SDF16 real e registrar dependências dos produtores; DOM-6B: integrar descoberta, capacidade e publicação com GeometryQuery; DOM-6C: testar edição e streaming reais, invalidação e retomada; DOM-6D: certificação automatizada isolada e medição de orçamento por frame. Reutilizar executor GEO e build incremental, sem repetir GEO1–6C integralmente. Não alterar baseline seco, não importar RPL, não implementar ledger/scout/links. Verificar contratos reais antes de definir interface nativa. DOM-7 permanece pendente. Sincronizar handoff antes de aplicar arquivos.

## Estado vigente — DOM-6, checkpoint local pré-otimização (2026-12-19)

Esta seção prevalece sobre as próximas ações anteriores. DOM-5 publicada e aprovada. DOM-6A–E2B implementadas e testadas localmente; **fonte DOM-6 publicada e autenticada no remoto** no commit `8f83d4abac45b575f208af0cf29c8d40b64fb94f`, tag `checkpoint/v3-clean-dom6-preoptimization-20261219`. Comparação remota confirmou identidade entre tag, commit e branch antes desta atualização documental; 36 arquivos de fonte/testes/scripts, nenhum artefato temporário. Evidências de execução permanecem locais. Checkpoint preservado; F1 é a próxima etapa. Sincronizar este handoff com git pull --ff-only quando a árvore permitir.

- A: field_adapter.hpp, captura SDF16 e registro de dependências. B1: DomainSnapshotProbe nativo, snapshot_probe.hpp; B2: domain_observer.gd, observação sem autorização. B3 R2: equivalência real dos oito vértices (captura DOM 2³, referência GEO 3³ para halo de interpolação), 116 raízes livres, PASS. B4: controles misto (semente sólida rejeitada), sólido e conectado (2.000.000 mL, duas folhas), PASS. Não constitui publicação de reservatório fechado.
- C1: edição real, revisão 0→1, capacidade 1.000.000→0 mL, captura antiga rejeitada. C2: streaming 360 m, UNKNOWN na descarga, recuperação de bytes e capacidade na mesma revisão, PASS. Sem publicação ativa de reservatório.
- D1: 90 amostras de raiz única, máximo 247 µs. D2: falha 2005 µs e reinício da descoberta a cada chamada. D3A/B: IncrementalProbe persistente, orçamento temporal, wrapper Godot, testes sintéticos MSVC PASS. D3C: limite de registros e picos de limpeza identificados. D3D1–3: limpeza incremental, estados DRAINING/IDLE/BUSY, compactação de visitados, testes locais PASS. D3D4/R1: 12/12 funcionais após separar timeout de prontidão (60 s) e processamento (300 s); correção GDScript em geometry_certification.gd: var timeout_seconds: float = 300.0 if processing else TIMEOUT. R1 evidência worlds/geo_certifications/20261219_113006_318/DOM6D3C.log.
- E1: campanha consolidada 12/12, evidência 20261219_113419_452/DOM6D3C.log, 5523 chamadas, máximo 1186 µs, zero violações, limpeza máxima 843 µs, pico de visitados 42605/65536, 120 consultas IDLE máximo 36 µs. Resultados determinísticos por largura para budgets 256/2048/4096 (capacidade mL, folhas, raízes, operações): 2 m = 3995117,54,4,10203; 4 m = 15512939,695,16,47697; 8 m = 49841552,4903,60,197425; 16 m = 120674804,9863,146,440223. Todos boundary=true, mixed=true, authorized=false, revisão 0.
- E2A: test_probe_telemetry.cpp MSVC PASS; sintético livre 16×16: peak_bytes=1452948, retained_bytes=26124, face_tiles=393216, queue_pops=119281, classifications=256, sdf_reads=256, unique_roots=256, capacity_ops=257.
- E2B: integração dos contadores à DLL, build incremental e Godot PASS. Evidência local 20261219_114234_293/DOM6D3C.log, largura16 budget2048, 682 chamadas, 440223 operações, 120674804 mL, 9863 folhas, 146 raízes únicas, 325272 face_tiles, 105086 queue_pops, 87533 classifications, 18218 root_requests e sdf_reads, 9864 capacity_ops. Contadores sobrepostos, não somar como operações exclusivas. Pico 5376420 bytes (~5,13 MiB), live_bytes após conclusão 2486692, após limpeza 15564, session_live=false. Máximo 1288 µs, zero violações, oito chamadas de limpeza máximo840 µs, 120 IDLE máximo41 µs, pico visitados42605, clean close. Memória contabiliza bytes solicitados pelos alocadores instrumentados, não overhead do heap/Godot nem orçamento global. Não confundir raízes únicas com decodificações efetivas; 18072 acessos repetidos candidatos a eliminação. FPS limitado ~60, não prova ganho global.

### Próxima ação — DOM-6D3F (planejada, ainda não implementada)

F1: cache de raízes SDF16 decodificadas dentro do snapshot imutável, sem reutilização entre revisões/capturas incompatíveis. Preservar UNKNOWN, disponibilidade, invalidação, dependências e resultados. Testes sintéticos negativos e diferenciais, medir root_requests vs sdf_reads, memória e latência real.
F2: processamento adaptativo de faces, substituir enumeração de tiles somente quando prova conservadora de conectividade por área positiva permitir; preservar limites, fissuras, MIXED/UNKNOWN, soleiras e determinismo.
F3: reduzir operações redundantes de fila, preservar minimax, retomada e fronteira.
F4: certificação diferencial consolidada, comparação com E1/E2B, resultados geométricos exatos e critérios físicos inalterados; contagem de operações pode mudar por otimização. Comparar tempo acumulado e por frame em condições equivalentes, sem inferir ganho causal de uma rodada. Não relaxar 2 ms/frame, 65536 visitados ou demais contratos. F2/F3 condicionadas às evidências de F1 e ao diagnóstico de risco.

Pendências: orçamento global de múltiplos domínios, cobertura completa de dependências e publicação real, custo de descoberta acumulado (E1 920 chamadas ~15,3 s a 60 FPS; E2B 682 ~11,4 s, variação entre rodadas), certificação de repouso do futuro runtime hidráulico, DOM-7 e autenticação rev36. Não avançar ledger/scout/links nem importar RPL. Não repetir GEO integral ou casos anteriores sem justificativa diferencial.

### Entrega local

Usuário aplica arquivos no VS Code, sem agente local. ZIPs devem conter arquivos completos e comando PowerShell na raiz: Expand-Archive -LiteralPath .\\ARQUIVO.zip -DestinationPath . -Force -ErrorAction Stop; Remove-Item -LiteralPath .\\ARQUIVO.zip -Force. Excluir ZIP somente após extração bem-sucedida. Verificar arquivo antes de disponibilizar. Build incremental conforme seção Ambiente; fechar Godot antes de linkar. Testes MSVC /std:c++20 /EHsc /W4 /WX /I native/src. Certificação real: .\\scripts\\geo-certification.ps1 -Mode DOM6D3C. Recuperar log mais recente em worlds/geo_certifications, não versionar logs/mundos. Atualizar handoff após aprovação e distinguir evidência local de fonte publicada.

## DOM6 - Fechamento certificado (2026-12-19)

- F4C: PASS. MSVC 30/30, Godot 3/3, real 3/3, matriz 12/12.
- Runtime definitivo: F3B, incorporando F1, F2A e F3A.
- F2B descartada por regressao temporal.
- Benchmark F4B: reducao temporal de 14,85% frente a E2B.
- Operacoes em 16x16 m: 440223 -> 242905.
- Capacidade preservada: 120674804 ml, 9863 folhas.
- Matriz completa: 2891 chamadas, maximo 1166 us.
- Limpeza: maximo 758 us. Repouso: maximo 32 us.
- Nenhuma violacao do limite de 2 ms.
- Evidencias: docs/reports/DOM6-F4C.
- DOM6 encerrada. Proxima etapa: DOM7.
- Nao repetir DOM6 nem antecipar LEDGER.



## DOM7D — consolidação (2026-12-19)

DOM7A–C aprovadas no escopo abaixo; esta seção substitui próximas ações anteriores.
- B1: 43 pontos reais, equivalência SDF direta/captura. Replay histórico estrito B2/B3 não reproduz 24/43 edições (no_effect); não constitui equivalência histórica. Por decisão do proprietário, fixtures Clean derivadas substituem a referência histórica: Clean7 4/4, Clean36 15/15, sem importar RPL.
- B4A: 19/19 sondagens positivas. B4B: 18/18, larguras 2/4/8 m, camada vertical 1 m, budgets 256/2048/4096, determinismo integral. Capacidades 8x8: 51086914 e 10467285 mL.
- B4C: PASS 2/2, logs 20261219_142523_930 e 20261219_142537_281. Máximos 1121/1156 us, picos instrumentados 5396580/1161708 bytes, leituras 64/20, 120 chamadas IDLE por cenário, máximos 30/33 us. Limpeza e encerramento limpo.
- C1: teste nativo sintético de integração SDF16/discovery/publication, PASS confirmado pelo proprietário. C2A: captura real Clean7, run 20261219_143134_609, raiz (79,2,48), revisão 4, bytes 1e0041003900490020003e003d004900, PASS. C2B: teste nativo com esses bytes, commit 001fad840642fdaa52932cb7daa5279d172cdf57, DOM7C2B PASS confirmado pelo proprietário.
- Limitações explícitas: publicação testada offline, eventos simulados em C2B, não integrada ao runtime ativo; publicação inicial síncrona, dependências/eventos completos a cargo do chamador. Não certifica reservatório fechado, domínio vertical arbitrário, orçamento global concorrente nem redistribuição de massa. Não autorizar transporte. Preservar essas pendências como gates de integração posteriores.
- DOM7D: evidências locais ainda precisam ser preservadas no remoto e checkpoint autenticado. Não repetir GEO/DOM6/DOM7 aprovadas. Próxima fase após checkpoint: LEDGER-0, contratos de contabilidade inteira por material, proprietário único, overflow, transações atômicas e conservação; sem scout/links nesta fase inicial.

## Estado vigente — DOM7 encerrada

Checkpoint remoto `a0fe9d1c484f6a6f20feb60cf8a01c1bc7f9f72d`, tag `checkpoint/v3-clean-dom7-certified-20261219`, autenticado por comparação remota identical (0 ahead/behind) antes desta atualização. 16 logs publicados em docs/reports/DOM7. C1 e C2B PASS confirmados pelo proprietário, sem recibos nativos independentes publicados. Normalização LF/CRLF avisada pelo Git; não se afirma identidade binária dos logs locais. Próxima ação LEDGER-0: definir contratos e critérios antes de implementar. Preservar checkpoint e gates de integração pendentes; não antecipar scout/links.

## LEDGER — fechamento certificado MSVC e próxima ação vigente

Checkpoint `ba06f4ad0b20315e002cbd3e384c2eafad995a1c`, tag `checkpoint/v3-clean-ledger-certified-20261219`, autenticado por comparação remota identical (0 ahead/behind) antes desta atualização. Evidências remotas docs/reports/LEDGER: verdict.txt MSVC 9/9 PASS, results.csv nove casos, source.txt HEAD 97a7aa36db20487f2db0a79578c54454650c01a2 (apenas arquivos não rastreados listados), ledger5b.log PASS. Contratos e resultados: docs/CLEAN_HYDRAULICS_LEDGER_CONTRACT.md. Núcleo ledger.hpp e ledger_admission.hpp, nove testes e executor scripts/ledger-certification.ps1. Benchmark 94000 operações, médias reserva/despacho/entrega/redistribuição 0.338887/1.03237/0.975117/1.20547 us, P99 0.4/1.6/1.5/1.4 us; sem otimização adicional agora. GCC não executado. Limitações: histórico finito, idempotência externa pendente, validade booleana sem tokens geométricos, capacidade por material sem arbitragem física multimaterial, monothread, persistência e orçamento global pendentes. Núcleo conhece fluidos genéricos, nunca água como tipo privilegiado; mods definem materiais e propriedades. Próxima ação SCOUT-0: contratos, inventário seletivo de protótipo histórico, prova conservadora de caminho, UNKNOWN, revisão/disponibilidade, orçamento e determinismo; massa zero e sem débito/links. Não repetir certificações aprovadas sem dependência alterada. Novo aceite humano após integração substitui exigência de equivalência histórica estrita.


## SCOUT-2 — pré-fechamento 2F14
SCOUT-1 e 2A–2F13 aprovadas por feedback local, sem recibos agregados ainda. Controlador balístico, primeiro impacto restrito, resposta tangencial, deslizamento certificado em plano dentro de uma raiz, repouso candidato e transição FreeBelow. Desprendimento testado na função de transição, não em trajetória integrada sobre borda real. Recuperação usa âncora livre anterior ao impacto, aproximação conservadora; não representa contato exato. Geometrias fora do escopo permanecem inconclusivas. Dependências completas e revalidação ficam em SCOUT-3/4, adaptador real e cobertura de terreno em SCOUT-5. Sem massa, links, DLL ou transporte. Executor scripts/scout2-certification.ps1 pendente de execução local; não declarar fechamento certificado antes do veredito. Próxima fase após PASS: SCOUT-3 conforme contrato.


## SCOUT-2F14 R1 — fechamento sintético
PASS 29/29 compiler=cl.exe conforme saída local fornecida pelo proprietário. Executor corrigido em 03ea8e40de6a28556b30a2abe830deb7ff18f215 para stderr nativo. Evidências locais worlds/scout_certifications/20261219_153637_044; recibos e logs ainda não publicados, GCC não executado. Preservar limitações do pré-fechamento: recuperação aproximada a partir de âncora livre, suporte planar intrarraiz, desprendimento sem trajetória integrada completa. Não há autorização de transporte nem integração ativa. Próxima ação SCOUT-3A: receptor/domínio certificado, exclusão da origem e primeiro encontro ao longo do caminho; depois 3B sumidouro explícito, 3C seção conservadora, 3D dependências completas, 3E consolidação. Não repetir SCOUT-2 sem alteração de dependência.


## SCOUT-3A–D — fechamento focal
Sete testes MSVC aprovados por feedback local: receiver, receiver_segment, receiver_arc (R1 ff47efb4), receiver_slide, sink, section, dependencies. Candidatos observacionais; certificação contínua robusta nas fronteiras, ordenação conjunta receptor/sumidouro, seção perpendicular e gargalo global, integração obrigatória do provedor de dependências e autorização externa real permanecem pendentes. Seção local axial não prova vazão. SCOUT-3E usa scripts/scout3-certification.ps1, mínimo 36 casos; aguardar veredito antes de SCOUT-4. Nenhuma DLL ou massa alterada.


## SCOUT-3E — fechamento sintético
PASS 36/36 compiler=cl.exe conforme saída fornecida pelo proprietário. Evidências locais worlds/scout_certifications/20261219_172034_770; logs e recibos não publicados, GCC não executado. Preservar limitações SCOUT-3A–D: candidatos observacionais, fronteiras numéricas não certificadas, seção axial local, ordenação conjunta e integração obrigatória das dependências pendentes. Próxima ação SCOUT-4 conforme contrato, sem LINKS ou alteração de massa.


## SCOUT-4A–D — fechamento focal
Scheduler, resume, budget e dispatch aprovados individualmente pelo proprietário em MSVC. SCOUT-4E: scripts/scout4-certification.ps1, mínimo 40 testes. Limitações: dispatcher sequencial com callback sintético; orçamento de memória declarativo, sem identidade de reserva nem integração ao dispatcher; limite de 2 ms cooperativo, não medição real; suspensão pode exceder limite de pendentes quando fila cheia; retomada exige dependências seladas, descoberta incompleta reinicia; API de retomada booleana ainda acessível; eventos externos devem ser serializados pelo proprietário do dispatcher. Não declarar limites globais certificados. Resolver estes pontos na integração SCOUT-5 antes de certificar SCOUT-6. Nenhuma alteração de massa ou LINKS autorizada.


## SCOUT-4E — fechamento sintético
PASS 40/40 compiler=cl.exe conforme saída do proprietário, worlds/scout_certifications/20261219_172805_232. Logs locais não autenticados remotamente; GCC não executado. Próxima etapa SCOUT-5: integrar controlador, GEO, DOM, dependências e orçamento; corrigir excesso de pendentes na suspensão, identidade de reservas, bypass booleano e compartilhamento efetivo de recursos antes de certificação final. Preservar mod-first, massa zero e ausência de autoridade de transporte. Não antecipar LINKS.


## SCOUT-5A — baseline intermediário
42/42 MSVC PASS informado pelo proprietário, worlds/scout_certifications/20261219_173616_440. Scheduler com descarte na saturação, retomada privada, reservas identificadas, dispatcher com reserva ativa e ScoutJob balístico registrado. Recuperação opcional ainda sem focal integrado. Diretriz do proprietário: agrupar entregas por funcionalidade, executar focais afetados, reutilizar binários com dependências intactas e reservar certificação integral para fechamento de etapa. Próximo bloco: recuperação observacional e arbitragem de destinos, sem autoridade de transporte. Logs locais não autenticados remotamente.


## SCOUT-5A — continuidade prioritária
Baseline 42/42 preservado. Correções de sincronização terminal e exposição de arco em 1dc4ce847fd20f642917558260408984e5cf866f ainda não testadas. Incorporar arbitragem progressiva do contrato c4aff61be02855b302de6717b2a1dce8b312907f dentro da integração de destinos da própria 5A: precedência temporal, refinamento incremental, retomada por eventos, diagnóstico residual e conservação. Não criar fase independente. Retomar implementação restante da 5A, agrupar focais e só então solicitar execução local. 5B GEO/DOM real, 5C cenários e desempenho, 6 certificação final. Não antecipar LINKS.


## SCOUT-5A — checkpoint funcional sintético aprovado
Candidato b165be47bc135971c0be5ec9594f5fad34f67dfb. Usuário reportou SCOUT4E PASS cases=48/48 compiler=cl.exe (executor reutilizado), evidência local worlds/scout_certifications/20261219_175332_754. 42 anteriores + 6 novos. Logs não autenticados remotamente. Próxima etapa SCOUT-5B: integração GEO/DOM real, snapshots e eventos reais, orçamento compartilhado, preservar mod-first e nenhuma autoridade de transferência. Limitações: arbitragem numérica conservadora não prova instante exato; descoberta indisponível reinicia, não retoma prefixo não certificado; reservas estimadas, IDs por namespace externo; recuperação de contato aproximada não autoriza destino; cobertura integrada real e desempenho ainda pendentes. SCOUT-5C cenários Godot e desempenho; SCOUT-6 certificação final. Validar focais por funcionalidade e regressão completa apenas no fechamento.


## SCOUT-5B — plano de integração
5B1 adaptador GEO SDF16 real; 5B2 DOM bocas/propriedade/níveis; 5B3 snapshots/eventos; 5B4 mods genéricos; 5B5 orquestrador e orçamento compartilhado; 5B6 certificação integrada. 5C Godot/desempenho, 6 fechamento. 5B1 iniciou decoder de captura 2x2x2, teste focal pendente; ainda falta ponte real Godot e equivalência com autoridade GEO. Sem autoridade de transferência.


### SCOUT-5B1 — PASS local report
Runtime/source ab035bfd717866e9847219d424381d6f46a81a98; incremental MSVC build PASS; Godot SCOUT5B1 PASS, 125 roots, 375 samples, 125 varied, max error 0.00000075995922 (<0.001), edit revision guard PASS, clean close PASS. Evidence user-reported worlds/geo_certifications/20261219_180411_659, not independently fetched. Shared DOM Sdf16Capture decoder, existing GEO capture and SpatialFieldQuery bridge. Streaming recovery deferred to 5B3; actual ScoutJob provider ownership to 5B5. Next 5B2 DOM integration. No transfer authority.
