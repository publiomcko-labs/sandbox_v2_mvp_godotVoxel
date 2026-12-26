param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_backwater_20261226_135314_937"
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='616606987570c3e4b77e216184b4e824abfa4971'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong backwater owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Backwater receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/terrain_sdf.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_dynamic_fixture.gd',
    'godot/scripts/hydraulics/hydraulic_dynamic_control.gd',
    'godot/scripts/hydraulics/hydraulic_dynamic_geometry.gd',
    'godot/tests/test_hydraulic_dynamic_network.gd',
    'tests/clean_hydraulics/test_hydraulic_dynamic_geometry.cpp',
    'scripts/hydraulic-dynamic-network.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since backwater receipt' }
foreach ($entry in @(
    @{File='native_verdict.txt';Pattern='^HYD BACKWATER NATIVE FOCAL PASS'},
    @{File='backwater.focal.log';Pattern='^HYD BACKWATER FOCAL PASS native=true .*conserved=true'},
    @{File='verdict.txt';Pattern='^HYD BACKWATER SYNTHETIC VISUAL PASS'},
    @{File='runtime.log';Pattern='^HYD_LAB BACKWATER_SUBMERGED PASS .*limited=false'},
    @{File='runtime.log';Pattern='^HYD_LAB BACKWATER_SYNTHETIC PASS .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing backwater marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/engine.txt"),'(?i)\b[0-9a-f]{64}\b')
$oldDllHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/dll.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or $oldDllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Prior engine/DLL receipt mismatch' }

if ((Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne $oldDllHash[0].Value.ToUpperInvariant()) { throw 'Prior native DLL hash mismatch; reuse the accepted backwater binary' }
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_dynamic_network_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD DYNAMIC PRIOR BACKWATER NATIVE AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$focalLog="$out/dynamic.focal.log"
$focalErr="$out/dynamic.focal.stderr.log"
$f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_dynamic_network.gd','--','--native') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw 'Dynamic network focal timeout' }
Get-Content -LiteralPath $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD DYNAMIC FOCAL PASS native=true .*conserved=true' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
    Get-Content -LiteralPath $focalErr -Tail 40
    throw 'Dynamic network native focal failed'
}

foreach ($receiver in @(1,2,3)) {
    if (-not (Select-String -LiteralPath $focalLog -Pattern "^HYD DYNAMIC NATIVE GEOMETRY PASS target=$receiver " -Quiet)) { throw "Missing reciprocal native geometry receiver $receiver" }
}
'HYD DYNAMIC NATIVE FOCAL PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_PHYSICAL_RATING='1'
    HYD_LAB_PHYSICAL_SURCHARGE='1'
    HYD_LAB_PHYSICAL_NETWORK='1'
    HYD_LAB_PHYSICAL_HEAD_SWEEP='1'
    HYD_LAB_EXPANDED_SHORELINE='1'
    HYD_LAB_BACKWATER='1'
    HYD_LAB_DYNAMIC_NETWORK='1'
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
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Dynamic network lab startup timeout' }
    if (-not $p.HasExited) {
        Write-Host 'HYD DYNAMIC AUTO: aguarde A-B/C, B transbordar e Scout D, quatro bacias equalizarem, fusao e nova entrada de 2000 L pela fonte original. F8 velocidade. Feche apos teste concluido.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|NETWORK_LINK|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|PHYSICAL_NETWORK|DYNAMIC|SHORELINE|SURCHARGE|MOUTH_RATING|IMPLICIT_FINAL|SYNTHETIC_BASIN|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 80 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))

$pass=$ok
foreach ($entry in @(
    '^HYD_LAB WORLD_SYNTHETIC PASS fixture=DYNAMIC_NETWORK ',
    '^HYD_LAB DYNAMIC_RECEIVER PASS .*target=1 .*actual_scout_steps=[1-9][0-9]* .*frontier=true overlap=false',
    '^HYD_LAB DYNAMIC_RECEIVER PASS .*target=2 .*actual_scout_steps=[1-9][0-9]* .*frontier=false overlap=false',
    '^HYD_LAB DYNAMIC_FRONTIER_OBSERVED PASS .*measured=true active=false',
    '^HYD_LAB DYNAMIC_READY PASS .*controls=3 links=2 frontier=1 source_identity=1 ',
    '^HYD_LAB DYNAMIC_FRONTIER_WET PASS ',
    '^HYD_LAB DYNAMIC_SCOUT_TRIGGER PASS .*from=1 target=3 ',
    '^HYD_LAB DYNAMIC_RECEIVER PASS .*target=3 .*actual_scout_steps=[1-9][0-9]* .*frontier=false overlap=false',
    '^HYD_LAB DYNAMIC_APPEND PASS .*controls=4 links=3 .*source_identity=1 tick_unchanged=true conserved=true',
    '^HYD_LAB DYNAMIC_FLOW_D PASS ',
    '^HYD_LAB DYNAMIC_SOURCE_OFF PASS .*continued_ml=[1-9][0-9]*',
    '^HYD_LAB DYNAMIC_MERGE PASS .*retired_links=3 source_identity=1 source_group=5 .*conserved=true',
    '^HYD_LAB DYNAMIC_SYNTHETIC PASS .*controls=4 accounts=1 links=0 source_identity=1 source_group=5 refill_ml=2000000 .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true'
)) {
    $pass=$pass -and (Select-String -LiteralPath $log -Pattern $entry -Quiet)
}
# Enforce the witness order, not just a collection of unrelated markers.
$sequence=@('DYNAMIC_FRONTIER_OBSERVED PASS','DYNAMIC_READY PASS','DYNAMIC_FRONTIER_WET PASS','DYNAMIC_SCOUT_TRIGGER PASS','DYNAMIC_APPEND PASS','DYNAMIC_FLOW_D PASS','DYNAMIC_SOURCE_OFF PASS','DYNAMIC_MERGE PASS','DYNAMIC_SYNTHETIC PASS')
$last=0
foreach ($marker in $sequence) {
    $found=Select-String -LiteralPath $log -SimpleMatch -Pattern "HYD_LAB $marker" | Select-Object -First 1
    if ($null -eq $found -or $found.LineNumber -le $last) { $pass=$false; break }
    $last=$found.LineNumber
}
$verdict=if (-not $ok) { "HYD DYNAMIC RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD DYNAMIC SYNTHETIC VISUAL PASS (observed receiver overflow; atomic graph extension; conserved hydrostatic merge and original-source refill)' } else { 'HYD DYNAMIC SYNTHETIC INCONCLUSIVE' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD GENERAL PHYSICAL NETWORK NOT QUALIFIED (arbitrary cuts, unequal saddles, external post-merge outlets, long-route backwater, split/edit pending)' | Tee-Object -FilePath "$out/flow_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $pass) { exit 2 }
