param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_dynamic_network_20261226_142213_651",
    [int]$Seed = 20261119
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='9a742a0fa97d9d209c66bdeee22eec26c798d49e'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong dynamic owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Dynamic receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_adaptive_mouth.gd',
    'godot/tests/test_hydraulic_adaptive_mouth.gd',
    'scripts/hydraulic-adaptive-mouth.ps1',
    'scripts/hydraulic-local-mouth.ps1',
    'godot/scripts/hydraulics/hydraulic_local_mouth.gd',
    'godot/tests/test_hydraulic_local_mouth.gd'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since dynamic receipt' }
foreach ($entry in @(
    @{File='native_verdict.txt';Pattern='^HYD DYNAMIC NATIVE FOCAL PASS'},
    @{File='dynamic.focal.log';Pattern='^HYD DYNAMIC FOCAL PASS native=true .*conserved=true'},
    @{File='verdict.txt';Pattern='^HYD DYNAMIC SYNTHETIC VISUAL PASS'},
    @{File='runtime.log';Pattern='^HYD_LAB DYNAMIC_APPEND PASS .*conserved=true'},
    @{File='runtime.log';Pattern='^HYD_LAB DYNAMIC_SYNTHETIC PASS .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing dynamic marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/engine.txt"),'(?i)\b[0-9a-f]{64}\b')
$oldDllHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/dll.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or $oldDllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Prior engine/DLL receipt mismatch' }

if ((Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne $oldDllHash[0].Value.ToUpperInvariant()) { throw 'Prior native DLL hash mismatch; reuse the accepted dynamic binary' }
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_local_mouth_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD LOCAL MOUTH PRIOR DYNAMIC NATIVE AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$focalLog="$out/local.focal.log"
$focalErr="$out/local.focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_local_mouth.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(120000)) { $f.Kill(); $f.WaitForExit(); throw 'Local mouth focal timeout' }
Get-Content -LiteralPath $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD LOCAL MOUTH FOCAL PASS .*disjoint=DISJOINT_REUSED reset=LOCAL_RECAPTURE gap=LOCAL_RECAPTURE' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD LOCAL CALIBRATION FOCAL PASS old_cut=NO_DRY_BANK_WITHIN_LOCAL_32M .*no_saddle=NO_LOCAL_SADDLE_CUT stable_anchor=true empty_edit_receipt=true epoch_reuse=LOCAL_RECAPTURE' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD LOCAL RECOVERY FOCAL PASS .*cavity=OVERHANG_OR_CAVITY_IN_LOCAL_BAND unknown=SDF_CELL_UNAVAILABLE bankless=NO_DRY_BANK_WITHIN_LOCAL_32M single_flat_plane=true' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
    Get-Content -LiteralPath $focalErr -Tail 40
    throw 'Local mouth focal failed'
}
'HYD LOCAL MOUTH FOCAL PASS' | Tee-Object -FilePath "$out/focal_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_ADAPTIVE_MOUTH='0'
    HYD_LAB_LOCAL_MOUTH='1'
    HYD_LAB_PHYSICAL_RATING='0'
    HYD_LAB_PHYSICAL_SURCHARGE='0'
    HYD_LAB_PHYSICAL_NETWORK='0'
    HYD_LAB_PHYSICAL_HEAD_SWEEP='0'
    HYD_LAB_EXPANDED_SHORELINE='0'
    HYD_LAB_BACKWATER='0'
    HYD_LAB_DYNAMIC_NETWORK='0'
    HYD_LAB_NETWORK_FIXTURE='0'
    HYD_LAB_NETWORK_MERGE_FIXTURE='0'
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'
    HYD_LAB_NETWORK_AUTORUN='0'
    HYD_LAB_FOCAL='0'
    HYD_IMPLICIT_VIEW_ONLY='0'
    HYD_PROCEDURAL_WORLD_SEED="$Seed"
}
$old=@{}
foreach ($name in $flags.Keys) {
    $old[$name]=[Environment]::GetEnvironmentVariable($name,'Process')
    [Environment]::SetEnvironmentVariable($name,$flags[$name],'Process')
}
$log="$out/runtime.log"
$err="$out/runtime.stderr.log"
$run=-1
try {
    $p=Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline=(Get-Date).AddSeconds(90)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Adaptive mouth lab startup timeout' }
    if (-not $p.HasExited) {
        Write-Host 'HYD LOCAL MOUTH REAL: F9 em bacia natural. Boca laranja candidata; ajuste inicial do corte (ate 3 candidatas), vermelha medida; perfil rosa. Inicio na soleira; + sobe 25 cm, - desce. J escava e K eleva a MESMA boca quando centro observado; LMB/RMB edita na mira. Se inconclusiva, marcador permanece, vazao suspensa. R remede; N outra boca; C referencia DOM desligada por padrao. P pausa/retoma; feche para salvar.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|IMPLICIT_FINAL|ADAPTIVE|LOCAL_|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 120 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$normal=(Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (-not (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC' -Quiet))
# One scenario, same mouth/level and accepted edit, no intervening
# Scout launch. Check the actual chronological markers, not only a screenshot.
$pass=$false
if ($ok -and $normal) {
    $lines=Get-Content -LiteralPath $log
    $scenario=$null
    $launches=0
    $locked=@{}
    $levelResponse=@{}
    $edits=@{}
    $patched=@{}
    foreach ($line in $lines) {
        if ($line -match '^HYD_LAB LAUNCH PASS scenario=(\d+) ') {
            $scenario=$Matches[1]; $launches=1; $locked=@{}; $levelResponse=@{}; $edits=@{}; $patched=@{}
        } elseif ($line -match '^HYD_LAB LOCAL_CUT_LOCKED PASS scenario=(\d+) mouth=(\d+) ') {
            if ($Matches[1] -eq $scenario) { $locked[$Matches[2]]=$true }
        } elseif ($line -match '^HYD_LAB LOCAL_LEVEL_RESPONSE PASS scenario=(\d+) mouth=(\d+) ') {
            if ($Matches[1] -eq $scenario -and $locked.ContainsKey($Matches[2])) { $levelResponse[$Matches[2]]=$true }
        } elseif ($line -match '^HYD_LAB LOCAL_EDIT_ACCEPTED PASS scenario=(\d+) mouth=(\d+) old_revision=(\d+) revision=(\d+) .*measured_before=true') {
            if ($Matches[1] -eq $scenario -and $locked.ContainsKey($Matches[2])) { $edits[$Matches[2]]=@{Old=$Matches[3]; New=$Matches[4]} }
        } elseif ($line -match '^HYD_LAB LOCAL_EDIT_SECTION PASS scenario=(\d+) mouth=(\d+) old_revision=(\d+) revision=(\d+) .*same_level=true same_anchor=true scout_relaunches=0') {
            $mouth=$Matches[2]
            if ($Matches[1] -eq $scenario -and $edits.ContainsKey($mouth) -and $Matches[3] -eq $edits[$mouth].Old -and $Matches[4] -eq $edits[$mouth].New -and [long]$Matches[4] -gt [long]$Matches[3]) { $patched[$mouth]=$true }
        } elseif ($line -match '^HYD_LAB LOCAL_SESSION PASS scenario=(\d+) edited=true level_response=true export_ml=(\d+) supplied_ml=(\d+) no_authority=true') {
            if ($Matches[1] -eq $scenario -and $launches -eq 1 -and [long]$Matches[2] -gt 0 -and $Matches[2] -eq $Matches[3]) {
                foreach ($mouth in $patched.Keys) {
                    if ($levelResponse.ContainsKey($mouth) -and $locked.ContainsKey($mouth)) { $pass=$true }
                }
            }
        }
    }
}
$verdict=if (-not $ok) { "HYD LOCAL MOUTH RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD LOCAL MOUTH REAL VISUAL PASS (same anchored cut, fixed absolute head, changed rate after edit, no Scout restart)' } else { 'HYD LOCAL MOUTH REAL INCONCLUSIVE (inspect local section/edit markers)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD GENERAL PHYSICAL NETWORK NOT QUALIFIED (fixed reference footprint and controlled head; edited storage curves and dynamic equilibrium pending)' | Tee-Object -FilePath "$out/flow_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 40; exit 1 }
if (-not $pass) { exit 2 }
