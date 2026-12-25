param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_network_synthetic_20261225_074123_518",
    [switch]$Manual
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$base='5cdcd51e0b1b7235172ffff32e66dce37fa30e71'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong diamond owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Diamond receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/terrain_sdf.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_merge_nomination.gd',
    'godot/scripts/hydraulics/hydraulic_network_merge_fixture.gd',
    'godot/tests/test_hydraulic_network_merge_geometry.gd',
    'godot/tests/test_hydraulic_network_merge_nomination.gd',
    'tests/clean_hydraulics/test_hydraulic_network_merge.cpp',
    'scripts/hydraulic-network-merge.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since diamond receipt; rebuild/requalify separately' }
foreach ($entry in @(
    @{File='rest_focal_verdict.txt';Pattern='^HYD NETWORK SYNTHETIC REST AND DYNAMICS FOCALS PASS'},
    @{File='verdict.txt';Pattern='^HYD NETWORK SYNTHETIC VISUAL DIAMOND PASS'},
    @{File='runtime.log';Pattern='^HYD_LAB NETWORK_SYNTHETIC PASS scenario=\d+ basins=4 links=4 .*conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing diamond marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach ($item in @(@{File=$godot;Receipt='engine.txt'},@{File=$dll;Receipt='dll.txt'})) {
    $hash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior $item.Receipt)),'(?i)\b[0-9a-f]{64}\b')
    if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $item.File -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw "Receipt mismatch $($item.Receipt)" }
}
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_network_merge_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD NETWORK DIAMOND NATIVE REST AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
foreach ($case in @(
    @{Name='graph_nomination';Script='test_hydraulic_network_merge_nomination.gd';Marker='^HYD NETWORK MERGE NOMINATION FOCAL PASS ';Args=@()},
    @{Name='native_geometry';Script='test_hydraulic_network_merge_geometry.gd';Marker='^HYD MERGE FIXTURE NATIVE GEOMETRY PASS\s*$';Args=@('--','--native')}
)) {
    $focalLog="$out/$($case.Name).focal.log"
    $focalErr="$out/$($case.Name).focal.stderr.log"
    $arguments=@('--headless','--path','godot','--script',("res://tests/"+$case.Script)) + $case.Args
    $f=Start-Process -FilePath $godot -ArgumentList $arguments -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
    if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw "Focal timeout $($case.Name)" }
    Get-Content -LiteralPath $focalLog
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern $case.Marker -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
        Get-Content -LiteralPath $focalErr -Tail 40
        throw "Graph merge focal failed $($case.Name)"
    }
}
'HYD NETWORK MERGE FOCALS PASS (2/2)' | Tee-Object -FilePath "$out/focal_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_NETWORK_FIXTURE='1'
    HYD_LAB_NETWORK_MERGE_FIXTURE='1'
    HYD_LAB_NETWORK_AUTORUN=$(if ($Manual) {'0'} else {'1'})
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
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Synthetic lab startup timeout' }
    if (-not $p.HasExited) {
        if ($Manual) { Write-Host 'HYD NETWORK MERGE MANUAL: F9 preset, P encher/emitir/fundir, N alternar bocas, Enter fluxo. Mova a camera.' }
        else { Write-Host 'HYD NETWORK MERGE AUTO: espere diamante 4/4, fusao B+D (3/3), fusao C+BD (2/2), enchimento final. Camera livre; feche apos teste concluido.' }
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
$lines=@(Get-Content -LiteralPath $log | ForEach-Object {
    if ($_ -match '^(HYD_LAB SCOUT_RESULT scenario=\d+ status=\S+ steps=\S+)') { $Matches[1] }
    elseif ($_ -match '^(HYD NETWORK FIXTURE GENERATOR|HYD_LAB (WORLD_SYNTHETIC|BASIN_PRODUCER|LAUNCH PASS|SCOUT_REST_PROGRESS|SCOUT_REST_ACCEPTED|SCOUT_CHUNK|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|NETWORK_LINK|NETWORK_FULL|NETWORK_MERGE_DIAMOND|NETWORK_MERGE_REMAP|NETWORK_MERGE_REFILL|NETWORK_MERGE_SYNTHETIC|IMPLICIT_MERGE_NOMINATED|IMPLICIT_MERGE_UPSTREAM_BOUND|IMPLICIT_MERGE_BEGIN|IMPLICIT_MERGE_COMMIT|IMPLICIT_MERGE_PAUSED|SYNTHETIC_BASIN|SYNTHETIC_CAMERA|SYNTHETIC_SPLIT|SYNTHETIC_JOIN|SYNTHETIC_EDGE_MASS|IMPLICIT_FINAL|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|IMPLICIT_OVERFLOW_REJECT|IMPLICIT_OVERFLOW_PAUSED|IMPLICIT_PROFILE_DIAGNOSTIC|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
$lines | Select-Object -Last 100 | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD NETWORK FIXTURE GENERATOR MERGE_DIAMOND\s*$' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC PASS fixture=MERGE_DIAMOND ' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass=$false
if ($ok) {
    foreach ($line in (Get-Content -LiteralPath $log)) {
        if ($line -match '^HYD_LAB NETWORK_MERGE_SYNTHETIC PASS scenario=(\d+) merges=2 basins=2 links=2 source_identity=1 parallel_links=true total_ml=(\d+) input_ml=(\d+) transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$') {
            $scenario=$Matches[1]; $mass=$Matches[2]; $inputMass=$Matches[3]
            $initial=Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_MERGE_DIAMOND PASS scenario=$scenario total_ml=(\d+) input_ml=(\d+) links=4 split=true convergence=true"
            $first=Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_MERGE_REFILL PASS scenario=$scenario merge=1 basins=3 links=3 total_ml=(\d+) input_ml=(\d+) source_identity=1 "
            $second=Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_MERGE_REFILL PASS scenario=$scenario merge=2 basins=2 links=2 total_ml=(\d+) input_ml=(\d+) source_identity=1 "
            $remaps=@(Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_MERGE_REMAP PASS scenario=$scenario .*stable_ids=true stock=true")
            if ($initial -and $first -and $second -and $remaps.Count -eq 2 -and $mass -eq $inputMass) {
                $i=$initial.Matches[0].Groups; $f=$first.Matches[0].Groups; $s=$second.Matches[0].Groups
                $pass=$i[1].Value -eq $i[2].Value -and $f[1].Value -eq $f[2].Value -and $s[1].Value -eq $s[2].Value -and $s[1].Value -eq $mass -and [int64]$i[1].Value -lt [int64]$f[1].Value -and [int64]$f[1].Value -lt [int64]$mass
            }
        }
    }
}
$verdict=if (-not $ok) { "HYD NETWORK MERGE RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD NETWORK MERGE SYNTHETIC VISUAL PASS (two staged merges; conserved; provisional)' } else { 'HYD NETWORK MERGE SYNTHETIC INCONCLUSIVE (inspect runtime_summary.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD NETWORK NORMAL WORLD BRANCH REAL INCONCLUSIVE (not requalified by synthetic fixture)' | Tee-Object -FilePath "$out/normal_world_verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $pass) { exit 2 }
