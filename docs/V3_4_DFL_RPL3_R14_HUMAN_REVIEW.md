# Sandbox V3 — RPL3-R14: Windows 1x/10x human review
Date: 2026-12-03. Branch: `exp/v3-reservoir-parcels`.

**Do not run on an unverified experimental build.** The R14 launcher fails closed unless `docs/V3_4_DFL_RPL3_R14_EVALUATION_PIN.json` has status `AUTOMATED_PASS_READY_HUMAN`, all four GPU run fields and G20.4 individual gate receipts, exact Native build manifest/DLL/Godot SHA-256, `human_preflight.status=PASS` for interactive launch, and `human_acceptance=NOT_ISSUED`. `-PreflightOnly` is allowed before the preflight receipt is published. An earlier R13 PASS does not grant R14 acceptance.

## Setup on interactive Windows with physical GPU
Install Git, GitHub CLI (`gh`) and PowerShell 7 (`pwsh`). Close all other Godot instances. Clone only the experimental branch, then check GitHub access:

```powershell
git clone --branch exp/v3-reservoir-parcels --single-branch https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel.git sandbox-v3-r14
Set-Location .\sandbox-v3-r14
gh auth status
# If necessary: gh auth login
```

Then run the identical pinned Native binary under both workloads, stopping the first game before starting the second:

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3-r14.ps1 -PreflightOnly
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3-r14.ps1 -PreflightOnly -Stress10x
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3-r14.ps1
# After closing 1x:
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3-r14.ps1 -Stress10x
```

Existing clean clones of this exact branch can be used instead. The launcher downloads the exact Native artifact from the pin, verifies SHA-256, installs the pinned Godot editor and uses distinct revisioned worlds in `reports/generated/rpl3-r14-human-<UTC>/`. It does **not** persist liquid.

## What to observe

In each mode use normal 1.5m brush removal at the lake edge and its downstream valleys. Inspect the *real* SDF-defined bottom and shoreline, a rising waterline on the same reservoir ID, and the lowest **physically accessible** saddle. Keep F9 reports and screenshots before/after a cut and before/after filling. F9 exports ledger, SDF/cache, backlog, motion and halo requests/leases/latency. F10 toggles certified search-cut and halo-request overlays in the normal scene; outlines are not walls and are not proof of residence. Halo is explicitly enabled in both modes.

Observe whether the last reservoir is:
1. Still below its first physically certified external mouth: water should fill without emitting;
2. Already connected to a lower region by a known SDF-clear section with positive head: water should cross the real throat and move gravitationally, possibly forming a new owner only after real SDF contact;
3. Physically closed or separated from a cave: no flood or outlet should be invented.

Do not infer outlet correctness from a camera view alone. Check `r14_real_bed_m`, `r14_certification_state`, `r14_rectangle_radius_cells`, `r14_sill_candidates` with per-candidate crest `sill_m`, acceptance reason, measured external bed/clearance profiles, `r14_volume_above_sill_litres`, and outlet reasons in F9. Re-entry after **certified external crossing** is a legitimate return; `r14_uncrossed_internal_litres` exposes failures to cross instead of artificially inflating the external-return statistic.

Observe the last basin after closing its feed: stable owner water, no microparcel storm or progressive loss of FPS. Evaluate both 1x and 10x: 10x changes discharge scale only and must obey identical SDF/transport rules.

Keep the original 36-brush fixture `docs/fixtures/rpl3_human_20261202_rev36_edits.json` as the automated replay reference. The independent GPU Action in `docs/V3_4_DFL_RPL3_R14_RESULTS.md` must prove 233s observation after the final edit, but camera timing can differ from the human recording.

**Human acceptance remains `NOT_ISSUED` until the user actually performs this review and explicitly declares its outcome.** Do not merge or start persistence, shader polish, or the next DFL stage without separate authorization.

### Limitações preservadas da campanha G20.4
A cadeia geográfica B→C foi positiva em 1x/10x no horizonte físico estendido, mas os gates geográficos curtos permaneceram FAIL por carga insuficiente. Não exigir overflow antes de atingir soleira e carga. O gate histórico curto genérico foi aprovado separadamente. Rev21 foi reconstruída com 21 edições e tempo registrado, sem câmera humana exata. Não confundir automação com aceite visual. O launcher histórico `launch-rpl3-r14-diagnostic.ps1` continua evidência G19, não utilizar para o candidato final.
