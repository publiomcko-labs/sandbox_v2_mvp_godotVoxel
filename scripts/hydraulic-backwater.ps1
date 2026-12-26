param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_expanded_shoreline_20261226_105835_150"
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='1edf2250176f2b437f8eb8f47e83c8c00caebefb'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong expanded shoreline owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Expanded shoreline receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/terrain_sdf.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_backwater_fixture.gd',
    'godot/scripts/hydraulics/hydraulic_backwater_rating.gd',
    'godot/scripts/hydraulics/hydraulic_backwater_geometry.gd',
    'godot/scripts/hydraulics/hydraulic_backwater_control.gd',
    'godot/tests/test_hydraulic_backwater.gd',
    'scripts/hydraulic-backwater.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since expanded shoreline receipt' }
foreach ($entry in @(
    @{File='core_verdict.txt';Pattern='^HYD SHORELINE CORE FULL PASS'},
    @{File='native_verdict.txt';Pattern='^HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS'},
    @{File='shoreline.focal.log';Pattern='^HYD SHORELINE FOCAL PASS rise=4 fall=3 .*native=true conserved=true'},
    @{File='verdict.txt';Pattern='^HYD SHORELINE SYNTHETIC VISUAL PASS'},
    @{File='runtime.log';Pattern='^HYD_LAB SHORELINE_SYNTHETIC PASS .*rise=4 fall=3 transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^HYD_LAB PHYSICAL_NETWORK_SYNTHETIC PASS .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing expanded shoreline marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/engine.txt"),'(?i)\b[0-9a-f]{64}\b')
$oldDllHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/dll.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or $oldDllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Prior engine/DLL receipt mismatch' }

if ((Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne $oldDllHash[0].Value.ToUpperInvariant()) { throw 'Prior native DLL hash mismatch; reuse the accepted shoreline binary' }
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_backwater_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD BACKWATER PRIOR SHORELINE CORE NATIVE AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$focalLog="$out/backwater.focal.log"
$focalErr="$out/backwater.focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_backwater.gd','--','--native') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw 'Backwater focal timeout' }
Get-Content -LiteralPath $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD BACKWATER FOCAL PASS native=true .*conserved=true' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
    Get-Content -LiteralPath $focalErr -Tail 40
    throw 'Backwater native focal failed'
}

foreach ($receiver in @(1,2)) {
    if (-not (Select-String -LiteralPath $focalLog -Pattern "^HYD BACKWATER NATIVE GEOMETRY PASS receiver=$receiver " -Quiet)) { throw "Missing reciprocal native geometry receiver $receiver" }
}
'HYD BACKWATER NATIVE FOCAL PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_PHYSICAL_RATING='1'
    HYD_LAB_PHYSICAL_SURCHARGE='1'
    HYD_LAB_PHYSICAL_NETWORK='1'
    HYD_LAB_PHYSICAL_HEAD_SWEEP='1'
    HYD_LAB_EXPANDED_SHORELINE='1'
    HYD_LAB_BACKWATER='1'
    HYD_LAB_NETWORK_FIXTURE='1'
    HYD_LAB_NETWORK_MERGE_FIXTURE='1'
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'
    HYD_LAB_NETWORK_AUTORUN='1'
    HYD_LAB_FOCAL='0'
    HYD_IMPLICIT_VIEW_ONLY='0'
    HYD_PROCEDURAL_WORLD_SEED='20261119'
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
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Backwater lab startup timeout' }
    if (-not $p.HasExited) {
        Write-Host 'HYD BACKWATER AUTO: aguarde dois Scouts, subida da origem, subida dos receptores acima das bocas e equalizacao apos a fonte desligar. Rosa = boca submersa. F8 velocidade. Feche apos teste concluido.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|NETWORK_LINK|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|PHYSICAL_NETWORK|BACKWATER|SHORELINE|SURCHARGE|MOUTH_RATING|IMPLICIT_FINAL|SYNTHETIC_BASIN|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 80 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))

$pass=$ok
foreach ($entry in @(
    '^HYD_LAB WORLD_SYNTHETIC PASS fixture=BACKWATER ',
    '^HYD_LAB SHORELINE_PROFILE PASS ',
    '^HYD_LAB BACKWATER_RECEIVER PASS .*target=1 .*actual_scout_steps=[1-9][0-9]* .*overlap=false',
    '^HYD_LAB BACKWATER_RECEIVER PASS .*target=2 .*actual_scout_steps=[1-9][0-9]* .*overlap=false',
    '^HYD_LAB BACKWATER_READY PASS .*controls=3 interfaces=2 ',
    '^HYD_LAB BACKWATER_FREE PASS ',
    '^HYD_LAB BACKWATER_SOURCE_OFF PASS ',
    '^HYD_LAB BACKWATER_SUBMERGED PASS .*limited=false',
    '^HYD_LAB BACKWATER_SYNTHETIC PASS .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true'
)) {
    $pass=$pass -and (Select-String -LiteralPath $log -Pattern $entry -Quiet)
}
$verdict=if (-not $ok) { "HYD BACKWATER RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD BACKWATER SYNTHETIC VISUAL PASS (bounded adjacent control volumes; free/submerged response; conserved equalization)' } else { 'HYD BACKWATER SYNTHETIC INCONCLUSIVE' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD GENERAL PHYSICAL NETWORK NOT QUALIFIED (receiver overflow, long-route backwater, evolving topology pending)' | Tee-Object -FilePath "$out/flow_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $pass) { exit 2 }
