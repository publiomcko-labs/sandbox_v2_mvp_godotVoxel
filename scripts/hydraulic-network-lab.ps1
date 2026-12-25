param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseHierarchyEvidence = ".\worlds\scout_certifications\hydraulic_implicit_lab_20261225_061703_401",
    [int]$WorldSeed = 20261119
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw "Initialize existing MSVC Developer PowerShell and SCons first." }
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$base = 'fbc6f88264d0e8ba7505d1e231e5cb40c057fc85'
$prior=(Resolve-Path -LiteralPath $ReuseHierarchyEvidence).Path
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong hierarchy owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Hierarchy receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/hydraulics/hydraulic_lab_mouth_inventory.gd',
    'godot/scripts/hydraulics/hydraulic_overflow_launch.gd',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/tests/test_hydraulic_implicit_mouth_inventory.gd',
    'godot/tests/test_hydraulic_implicit_network.gd',
    'native/src/clean_hydraulics/implicit_basin_view.hpp',
    'native/src/clean_hydraulics/preview_cascade.hpp',
    'native/src/domain_snapshot_probe.cpp',
    'native/src/domain_snapshot_probe.hpp',
    'native/src/hydraulic_preview_binding.hpp',
    'tests/clean_hydraulics/test_hydraulic_implicit_network.cpp',
    'scripts/hydraulic-network-lab.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since hierarchy owner receipt' }
foreach ($entry in @(
    @{ File='native_verdict.txt'; Pattern='^HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS\s*$' },
    @{ File='core_verdict.txt'; Pattern='^HYD LARGE PROFILE CORE FULL PASS' },
    @{ File='focal_verdict.txt'; Pattern='^HYD LARGE PROFILE FOCALS PASS' },
    @{ File='runtime.log'; Pattern='^HYD_LAB WORLD_NORMAL PASS .*fixture=0' },
    @{ File='runtime.log'; Pattern='^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=1 .*merge_count=4 source_identity=1 source_group=9 total_ml=4990797607 input_ml=4990797607 transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$' },
    @{ File='runtime.log'; Pattern='V3_RUNTIME_CLEAN_CLOSE_PASS' },
    @{ File='large_profile_verdict.txt'; Pattern='^HYD LARGE PROFILE REAL FULL BASIN OBSERVED' },
    @{ File='merge_return_verdict.txt'; Pattern='^HYD MERGE RETURN REAL PASS' },
    @{ File='verdict.txt'; Pattern='^HYD HIERARCHY NORMAL WORLD STAGED MERGE REAL PASS' }
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing hierarchy owner receipt marker $($entry.File)" }
}
if (Select-String -LiteralPath (Join-Path $prior 'runtime.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior 'engine.txt')),'(?i)\b[0-9a-f]{64}\b')
$oldDllHash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior 'dll.txt')),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or $oldDllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Overflow engine or prior DLL receipt mismatch' }
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_network_lab_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_hierarchy.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
'HYD NETWORK PRIOR HIERARCHY REAL AND ENGINE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
# Only affected profile, merge, and ledger contracts.
Push-Location $out
try {
    $ErrorActionPreference='Continue'
    foreach ($case in @('network','large_profile','quantized_merge','merge','hierarchy','view')) {
        $buildLog="$case.core.build.log"
        $coreLog="$case.core.log"
        & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /Dsmall=char "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_implicit_$case.cpp" "/Fe:$case.exe" *> $buildLog
        if ($LASTEXITCODE -ne 0) { Get-Content $buildLog -Tail 60; throw "HYD MERGE CORE BUILD FAIL $case" }
        & ".\$case.exe" *> $coreLog
        $coreRun=$LASTEXITCODE
        Get-Content $coreLog
        $markers=@{ network='^HYD NETWORK CORE PASS '; view='^HYD IMPLICIT VIEW CORE PASS'; large_profile='^HYD LARGE PROFILE CORE PASS '; quantized_merge='^HYD QUANTIZED MERGE CORE PASS '; merge='^HYD MERGE CORE PASS '; hierarchy='^HYD HIERARCHY CORE PASS ' }
        $marker=$markers[$case]
        if ($coreRun -ne 0 -or -not (Select-String -LiteralPath $coreLog -Pattern $marker -Quiet)) { throw "HYD MERGE CORE FAIL $case" }
    }
} finally {
    Pop-Location
    $ErrorActionPreference='Stop'
}
'HYD NETWORK CORE FULL PASS (6/6; affected graph and profile)' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference='Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build=$LASTEXITCODE
$ErrorActionPreference='Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD IMPLICIT NATIVE FAIL exit=$build" }
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
Remove-Item Env:HYD_IMPLICIT_VIEW_ONLY,Env:HYD_LAB_FOCAL -ErrorAction SilentlyContinue
foreach ($case in @(
    @{ Name='mouth_inventory'; Marker='^HYD NETWORK MOUTHS FOCAL PASS ' },
    @{ Name='network'; Marker='^HYD NETWORK NATIVE PASS\s*$' },
    @{ Name='cascade'; Marker='^HYD CASCADE NATIVE PASS\s*$' },
    @{ Name='large_profile'; Marker='^HYD LARGE PROFILE NATIVE PASS ' },
    @{ Name='quantized_merge'; Marker='^HYD QUANTIZED MERGE NATIVE PASS\s*$' },
    @{ Name='hierarchy'; Marker='^HYD HIERARCHY NATIVE PASS\s*$' }
)) {
    $focalLog="$out/$($case.Name).focal.log"
    $focalErr="$out/$($case.Name).focal.stderr.log"
    $f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',"res://tests/test_hydraulic_implicit_$($case.Name).gd") -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
    if (-not $f.WaitForExit(180000)) { $f.Kill(); $f.WaitForExit(); throw "HYD MERGE FOCAL TIMEOUT $($case.Name)" }
    Get-Content $focalLog
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern $case.Marker -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw "HYD MERGE FOCAL FAIL $($case.Name)" }
}
'HYD NETWORK FOCALS PASS (6/6)' | Tee-Object -FilePath "$out/focal_verdict.txt"

$env:HYD_LAB_BASIN_PRODUCER='implicit'
$env:HYD_LAB_NETWORK='1'
$env:HYD_PROCEDURAL_WORLD_SEED=[string]$WorldSeed
$log="$out/runtime.log"
$err="$out/runtime.stderr.log"
$run=-1
try {
    $p=Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline=(Get-Date).AddSeconds(60)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'HYD IMPLICIT STARTUP TIMEOUT' }
    if (-not $p.HasExited) {
        Write-Host 'HYD NETWORK INTERACTIVE READY: F9 lance; P encher/Scout da boca vermelha; N alterna bocas nao exploradas; Enter inicia fluxo apos planejar ramos; C busca clara/agua escura; F8 velocidade; X raio-X; F10 voltar. Mova camera e feche para salvar.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    Remove-Item Env:HYD_LAB_BASIN_PRODUCER,Env:HYD_LAB_NETWORK,Env:HYD_PROCEDURAL_WORLD_SEED -ErrorAction SilentlyContinue
}
# Bounded, concise terminal output. Full trace/replay remains on disk.
$summary="$out/runtime_summary.log"
$lines=@(Get-Content -LiteralPath $log | ForEach-Object {
    if ($_ -match '^(HYD_LAB SCOUT_RESULT scenario=\d+ status=\S+ steps=\S+)') { $Matches[1] }
    elseif ($_ -match '^(HYD_LAB (NETWORK_MOUTHS|NETWORK_LINK|NETWORK_FULL|NETWORK_MODE|WORLD_NORMAL PASS|BASIN_PRODUCER|LAUNCH PASS|SCOUT_FAILURE|REST_CANDIDATE PASS|RIM_NOMINATED|IMPLICIT_STOP|IMPLICIT_PROFILE_DIAGNOSTIC|IMPLICIT_MOUTH_ACTION|IMPLICIT_MOUTH_ACTION_REJECT|DOM_SEARCH_METRICS|IMPLICIT_FINAL|IMPLICIT_BASIN_VIEW|IMPLICIT_SCENARIO|IMPLICIT_FILL_READY|IMPLICIT_WATER_VISIBLE|IMPLICIT_MOUTH_PAUSE|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|IMPLICIT_OVERFLOW_REJECT|IMPLICIT_OVERFLOW_PAUSED|IMPLICIT_OVERFLOW_ROUTE|IMPLICIT_LINK_READY|IMPLICIT_FLOW PASS|IMPLICIT_CASCADE_FULL|IMPLICIT_CASCADE PASS|IMPLICIT_TAIL_LIMIT|IMPLICIT_MERGE_NOMINATED|IMPLICIT_MERGE_PAUSED|IMPLICIT_MERGE_BEGIN|IMPLICIT_MERGE_UPSTREAM_BOUND|IMPLICIT_MERGE_HIERARCHY|IMPLICIT_MERGE_COMMIT|IMPLICIT_MERGE_CONTINUED|SCOUT_SPEED|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
@($lines | Where-Object { $_ -match "NETWORK_(MOUTHS|LINK|FULL)" } | Select-Object -Last 20) + @($lines | Select-Object -Last 60) | Select-Object -Unique | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB BASIN_PRODUCER IMPLICIT_SDF_AFFINE\s*$' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
# The real gate requires two different receivers from the SAME source
# in a single scenario and a later full, conserved visible network.
$multi=@{}
$branches=@{}
$real=$false
foreach ($line in (Get-Content -LiteralPath $log)) {
    if ($line -match '^HYD_LAB NETWORK_LINK PASS scenario=(\d+) from=(\d+) to=(\d+) mouth=(\d+) existing=(true|false)\s*$') {
        $key="$($Matches[1]):$($Matches[2])"
        $target=$Matches[3]
        if (-not $branches.ContainsKey($key)) { $branches[$key]=@{} }
        $branches[$key][$target]=$true
        if ($branches[$key].Count -ge 2) { $multi[$Matches[1]]=$true }
    } elseif ($line -match '^HYD_LAB NETWORK_FULL PASS scenario=(\d+) .*total_ml=(\d+) input_ml=(\d+) transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$') {
        if ($multi.ContainsKey($Matches[1]) -and $Matches[2] -eq $Matches[3]) { $real=$true }
    }
}
$verdict=if (-not $ok) { "HYD NETWORK RUNTIME FAIL exit=$run" } elseif ($real) { 'HYD NETWORK NORMAL WORLD BRANCH REAL PASS (provisional; declared rates)' } else { 'HYD NETWORK REAL INCONCLUSIVE (distinct branches not fully observed)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $real) { exit 2 }
