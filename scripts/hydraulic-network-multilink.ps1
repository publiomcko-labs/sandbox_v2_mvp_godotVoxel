param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_network_merge_20261226_083514_987",
    [switch]$Manual
)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$base='40a1a3cfed61366bcd48c15e6a93bf652450d910'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head=(git rev-parse HEAD).Trim()
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong two-merge owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Two-merge receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'native/src/clean_hydraulics/preview_cascade.hpp',
    'native/src/hydraulic_preview_binding.hpp',
    'godot/scripts/terrain_sdf.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_merge_nomination.gd',
    'godot/scripts/hydraulics/hydraulic_network_multilink_fixture.gd',
    'godot/tests/test_hydraulic_network_multilink_geometry.gd',
    'godot/tests/test_hydraulic_network_merge_nomination.gd',
    'tests/clean_hydraulics/test_hydraulic_network_multilink.cpp',
    'scripts/hydraulic-network-multilink.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since diamond receipt; rebuild/requalify separately' }
foreach ($entry in @(
    @{File='focal_verdict.txt';Pattern='^HYD NETWORK MERGE FOCALS PASS'},
    @{File='verdict.txt';Pattern='^HYD NETWORK MERGE SYNTHETIC VISUAL PASS'},
    @{File='runtime.log';Pattern='^HYD_LAB NETWORK_MERGE_SYNTHETIC PASS scenario=\d+ merges=2 basins=2 links=2 source_identity=1 parallel_links=true .*conserved=true camera=true no_authority=true'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing two-merge marker $($entry.File)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/engine.txt"),'(?i)\b[0-9a-f]{64}\b')
$oldDllHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/dll.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or $oldDllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Prior engine/DLL receipt mismatch' }
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_network_multilink_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
'HYD NETWORK TWO MERGES AND ENGINE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference='Continue'
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /Dsmall=char "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_network_multilink.cpp" /Fe:multilink.exe *> core.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content core.build.log -Tail 60; throw 'HYD MULTILINK CORE BUILD FAIL' }
    & .\multilink.exe *> core.log
    $coreRun=$LASTEXITCODE
    Get-Content core.log
    if ($coreRun -ne 0 -or -not (Select-String -LiteralPath core.log -Pattern '^HYD NETWORK MULTILINK CORE PASS retired=2 merges=3 ' -Quiet)) { throw 'HYD MULTILINK CORE FAIL' }
} finally {
    Pop-Location
    $ErrorActionPreference='Stop'
}
'HYD MULTILINK CORE FULL PASS (1/1)' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference='Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build=$LASTEXITCODE
$ErrorActionPreference='Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD IMPLICIT NATIVE FAIL exit=$build" }
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
foreach ($case in @(
    @{Name='graph_nomination';Script='test_hydraulic_network_merge_nomination.gd';Marker='^HYD NETWORK MULTILINK NOMINATION PASS ';Args=@()},
    @{Name='native_geometry';Script='test_hydraulic_network_multilink_geometry.gd';Marker='^HYD MULTILINK FIXTURE NATIVE GEOMETRY PASS\s*$';Args=@('--','--native')}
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
'HYD NETWORK MULTILINK FOCALS PASS (2/2)' | Tee-Object -FilePath "$out/focal_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_NETWORK_FIXTURE='1'
    HYD_LAB_NETWORK_MERGE_FIXTURE='1'
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='1'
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
        else { Write-Host 'HYD NETWORK MULTILINK AUTO: 4/4, 3/3, 2/2, fusao A+BCD (1/0), nova bacia E (2/1). Camera livre; feche apos teste concluido.' }
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
$lines=@(Get-Content -LiteralPath $log | ForEach-Object {
    if ($_ -match '^(HYD_LAB SCOUT_RESULT scenario=\d+ status=\S+ steps=\S+)') { $Matches[1] }
    elseif ($_ -match '^(HYD NETWORK FIXTURE GENERATOR|HYD_LAB (WORLD_SYNTHETIC|BASIN_PRODUCER|LAUNCH PASS|SCOUT_REST_PROGRESS|SCOUT_REST_ACCEPTED|SCOUT_CHUNK|REST_CANDIDATE|RIM_NOMINATED|NETWORK_MOUTHS|NETWORK_LINK|NETWORK_FULL|NETWORK_MERGE_DIAMOND|NETWORK_MERGE_REMAP|NETWORK_MERGE_REFILL|NETWORK_MERGE_SYNTHETIC|NETWORK_MULTILINK_REFILL|NETWORK_MULTILINK_SYNTHETIC|IMPLICIT_MERGE_NOMINATED|IMPLICIT_MERGE_UPSTREAM_BOUND|IMPLICIT_MERGE_BEGIN|IMPLICIT_MERGE_COMMIT|IMPLICIT_MERGE_PAUSED|SYNTHETIC_BASIN|SYNTHETIC_CAMERA|SYNTHETIC_SPLIT|SYNTHETIC_JOIN|SYNTHETIC_EDGE_MASS|IMPLICIT_FINAL|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|IMPLICIT_OVERFLOW_REJECT|IMPLICIT_OVERFLOW_PAUSED|IMPLICIT_PROFILE_DIAGNOSTIC|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
$lines | Select-Object -Last 100 | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD NETWORK FIXTURE GENERATOR MULTILINK_DIAMOND\s*$' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC PASS fixture=MULTILINK_DIAMOND ' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass=$false
if ($ok) {
    foreach ($line in (Get-Content -LiteralPath $log)) {
        if ($line -match '^HYD_LAB NETWORK_MULTILINK_SYNTHETIC PASS scenario=(\d+) merges=3 retired=2 basins=2 links=1 source_identity=1 source_group=(\d+) total_ml=(\d+) input_ml=(\d+) transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$') {
            $scenario=$Matches[1]; $group=$Matches[2]; $mass=[int64]$Matches[3]; $inputMass=[int64]$Matches[4]
            $second=Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_MERGE_REFILL PASS scenario=$scenario merge=2 basins=2 links=2 total_ml=(\d+) input_ml=(\d+) source_identity=1 "
            $refill=Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_MULTILINK_REFILL PASS scenario=$scenario merges=3 retired=2 source_identity=1 source_group=$group total_ml=(\d+) input_ml=(\d+) conserved=true"
            $remap=Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_MERGE_REMAP PASS scenario=$scenario retained=0 internal_removed=2 joined_index=1 stable_ids=true stock=true"
            $newLink=Select-String -LiteralPath $log -Pattern "^HYD_LAB NETWORK_LINK PASS scenario=$scenario from=1 to=2 .*existing=false"
            $eBasin=Select-String -LiteralPath $log -Pattern '^HYD_LAB SYNTHETIC_BASIN E index=2 capacity_ml=\d+'
            if ($second -and $refill -and $remap -and $newLink -and $eBasin -and $mass -eq $inputMass) {
                $s=@($second)[0].Matches[0].Groups; $r=@($refill)[0].Matches[0].Groups
                $pass=$s[1].Value -eq $s[2].Value -and $r[1].Value -eq $r[2].Value -and [int64]$s[1].Value -lt [int64]$r[1].Value -and [int64]$r[1].Value -lt $mass
            }
        }
    }
}
$verdict=if (-not $ok) { "HYD NETWORK MULTILINK RUNTIME FAIL exit=$run" } elseif ($pass) { 'HYD NETWORK MULTILINK SYNTHETIC VISUAL PASS (three merges; two retired links; new outlet; conserved; provisional)' } else { 'HYD NETWORK MULTILINK SYNTHETIC INCONCLUSIVE (inspect runtime_summary.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'HYD NETWORK NORMAL WORLD BRANCH REAL INCONCLUSIVE (not requalified by synthetic fixture)' | Tee-Object -FilePath "$out/normal_world_verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $pass) { exit 2 }
