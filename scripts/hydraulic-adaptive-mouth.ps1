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
    'scripts/hydraulic-adaptive-mouth.ps1'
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
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_adaptive_mouth_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD ADAPTIVE PRIOR DYNAMIC NATIVE AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$focalLog="$out/adaptive.focal.log"
$focalErr="$out/adaptive.focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_adaptive_mouth.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(120000)) { $f.Kill(); $f.WaitForExit(); throw 'Adaptive mouth focal timeout' }
Get-Content -LiteralPath $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD ADAPTIVE FOCAL PASS .*stale=true epoch=true overhang=true vertical_extension_guard=true .*no_authority=true' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
    Get-Content -LiteralPath $focalErr -Tail 40
    throw 'Adaptive mouth focal failed'
}
'HYD ADAPTIVE FOCAL PASS' | Tee-Object -FilePath "$out/focal_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_ADAPTIVE_MOUTH='1'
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
        Write-Host 'HYD ADAPTIVE REAL: F9 lance em bacia natural. Aguarde a secao rosa. + duas vezes (25 -> 75 cm), N outra boca se inconclusivo. J/K edita soleira; LMB/RMB na mira. Nova busca automatica, mesma carga. R refaz; F10 volta; feche para salvar.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|IMPLICIT_FINAL|ADAPTIVE|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 120 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$normal=(Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (-not (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC' -Quiet))
# Verify the order for one actual edited run, not unrelated observations.
$pass=$false
if ($ok -and $normal) {
    $lines=Get-Content -LiteralPath $log
    $extended=@{}
    $edits=@{}
    $retired=@{}
    $launched=@{}
    $reobserved=$false
    foreach ($line in $lines) {
        if ($line -match '^HYD_LAB ADAPTIVE_EXTENSION PASS scenario=(\d+) .*revision=(\d+) ') {
            $extended[$Matches[1]]=$Matches[2]
        } elseif ($line -match '^HYD_LAB ADAPTIVE_EDIT_ACCEPTED PASS scenario=(\d+) old_revision=(\d+) revision=(\d+) ') {
            $sc=$Matches[1]; $r=$Matches[2]; $nr=$Matches[3]
            if ($extended.ContainsKey($sc) -and $extended[$sc] -eq $r -and [long]$nr -gt [long]$r) { $edits[$sc]=$nr }
        } elseif ($line -match '^HYD_LAB ADAPTIVE_RETIRED PASS scenario=(\d+) reason=PLAYER_EDIT .*revision=(\d+) .*no_transfer=true') {
            $sc=$Matches[1]; $nr=$Matches[2]
            if ($edits.ContainsKey($sc) -and $edits[$sc] -eq $nr) { $retired[$sc]=$nr }
        } elseif ($line -match '^HYD_LAB LAUNCH PASS scenario=(\d+) ') {
            $launched[$Matches[1]]=$true
        } elseif ($line -match '^HYD_LAB ADAPTIVE_EDIT_REOBSERVED PASS scenario=(\d+) prior_scenario=(\d+) old_revision=(\d+) revision=(\d+) .*stale_retired=true fresh_scout=true no_authority=true') {
            $sc=$Matches[1]; $priorSc=$Matches[2]; $oldR=$Matches[3]; $newR=$Matches[4]
            if ($retired.ContainsKey($priorSc) -and $launched.ContainsKey($sc) -and [int]$sc -gt [int]$priorSc -and [long]$newR -ge [long]$retired[$priorSc] -and [long]$newR -gt [long]$oldR) { $reobserved=$true }
        } elseif ($line -match '^HYD_LAB ADAPTIVE_SESSION PASS .*extended=true edit_reobserved=true .*no_authority=true' -and $reobserved) {
            $pass=$true
        }
    }
}
$verdict=if (-not $ok) { "HYD ADAPTIVE RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD ADAPTIVE REAL VISUAL PASS (measured section extension and accepted terrain edit with fresh observation)' } elseif ($normal -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB ADAPTIVE_SECTION PASS' -Quiet)) { 'HYD ADAPTIVE REAL SECTION OBSERVED; EDIT OR EXTENSION INCONCLUSIVE' } else { 'HYD ADAPTIVE REAL INCONCLUSIVE' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD GENERAL PHYSICAL NETWORK NOT QUALIFIED (adaptive estimates not coupled; higher outlets and unrestricted dynamic topology pending)' | Tee-Object -FilePath "$out/flow_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 40; exit 1 }
if (-not $pass) { exit 2 }
