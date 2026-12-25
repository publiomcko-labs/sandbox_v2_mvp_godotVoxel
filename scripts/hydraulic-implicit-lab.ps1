param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseOverflowEvidence = ".\worlds\scout_certifications\hydraulic_implicit_lab_20261225_055846_880",
    [int]$WorldSeed = 20261119
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw "Initialize existing MSVC Developer PowerShell and SCons first." }
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$base = '99cf1d2455dcd74cdc43639fadcaa0321fb984af'
$prior=(Resolve-Path -LiteralPath $ReuseOverflowEvidence).Path
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong overflow owner receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Overflow receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/tests/test_hydraulic_implicit_large_profile.gd',
    'native/src/clean_hydraulics/implicit_basin.hpp',
    'native/src/clean_hydraulics/implicit_basin_view.hpp',
    'native/src/clean_hydraulics/implicit_limits.hpp',
    'native/src/clean_hydraulics/ledger.hpp',
    'native/src/clean_hydraulics/preview_capacity.hpp',
    'native/src/clean_hydraulics/preview_cascade.hpp',
    'native/src/domain_snapshot_probe.cpp',
    'native/src/hydraulic_preview_binding.hpp',
    'tests/clean_hydraulics/test_hydraulic_implicit_large_profile.cpp',
    'scripts/hydraulic-implicit-lab.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since overflow owner receipt' }
foreach ($entry in @(
    @{ File='reuse_verdict.txt'; Pattern='^HYD MERGE RETURN OVERFLOW REAL AND ENGINE REUSED PASS' },
    @{ File='native_verdict.txt'; Pattern='^HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS\s*$' },
    @{ File='focal_verdict.txt'; Pattern='^HYD MERGE RETURN FOCALS PASS' },
    @{ File='core_verdict.txt'; Pattern='^HYD MERGE RETURN CORE FULL PASS' },
    @{ File='runtime.log'; Pattern='^HYD_LAB WORLD_NORMAL PASS .*fixture=0' },
    @{ File='runtime.log'; Pattern='^HYD_LAB IMPLICIT_CASCADE_FULL PASS .*basins=3 links=2 total_ml=1859649668 input_ml=1859649668 transit_ml=0 pending_ml=0 conserved=true\s*$' },
    @{ File='runtime.log'; Pattern='^HYD_LAB IMPLICIT_MOUTH_PAUSE PASS scenario=1 basin=3 stock_ml=1358334287 tick=19222 ' },
    @{ File='runtime.log'; Pattern='V3_RUNTIME_CLEAN_CLOSE_PASS' },
    @{ File='overflow_verdict.txt'; Pattern='^HYD OVERFLOW TWO OUTLETS REAL PASS' },
    @{ File='verdict.txt'; Pattern='^HYD HIERARCHY CASCADE OBSERVED; MERGE INCONCLUSIVE\s*$' }
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing overflow owner receipt marker $($entry.File)" }
}
if (Select-String -LiteralPath (Join-Path $prior 'runtime.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior 'engine.txt')),'(?i)\b[0-9a-f]{64}\b')
$oldDllHash=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior 'dll.txt')),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or $oldDllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Overflow engine or prior DLL receipt mismatch' }
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_implicit_lab_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_overflow.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
'HYD LARGE PROFILE PRIOR CASCADE AND ENGINE REUSED PASS (prior merge inconclusive; no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
# Only affected profile, merge, and ledger contracts.
Push-Location $out
try {
    $ErrorActionPreference='Continue'
    foreach ($case in @('large_profile','quantized_merge','merge','hierarchy')) {
        $buildLog="$case.core.build.log"
        $coreLog="$case.core.log"
        & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /Dsmall=char "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_implicit_$case.cpp" "/Fe:$case.exe" *> $buildLog
        if ($LASTEXITCODE -ne 0) { Get-Content $buildLog -Tail 60; throw "HYD MERGE CORE BUILD FAIL $case" }
        & ".\$case.exe" *> $coreLog
        $coreRun=$LASTEXITCODE
        Get-Content $coreLog
        $markers=@{ large_profile='^HYD LARGE PROFILE CORE PASS '; quantized_merge='^HYD QUANTIZED MERGE CORE PASS '; merge='^HYD MERGE CORE PASS '; hierarchy='^HYD HIERARCHY CORE PASS ' }
        $marker=$markers[$case]
        if ($coreRun -ne 0 -or -not (Select-String -LiteralPath $coreLog -Pattern $marker -Quiet)) { throw "HYD MERGE CORE FAIL $case" }
    }
} finally {
    Pop-Location
    $ErrorActionPreference='Stop'
}
'HYD LARGE PROFILE CORE FULL PASS (4/4; profile and cascade)' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference='Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build=$LASTEXITCODE
$ErrorActionPreference='Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD IMPLICIT NATIVE FAIL exit=$build" }
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
Remove-Item Env:HYD_IMPLICIT_VIEW_ONLY,Env:HYD_LAB_FOCAL -ErrorAction SilentlyContinue
foreach ($case in @(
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
'HYD LARGE PROFILE FOCALS PASS (3/3)' | Tee-Object -FilePath "$out/focal_verdict.txt"

$env:HYD_LAB_BASIN_PRODUCER='implicit'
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
        Write-Host 'HYD LARGE PROFILE INTERACTIVE READY: saida jusante 2.4/3.2/3.5 m/s; ate 6 despachos/frame, atrito -1/3; F9 lance; WASD/EQ + mouse camera livre; C busca clara, agua escura; P encher/pausar/emitir Scout ou buscar uniao no retorno a bacia anterior de mesma cota; P retoma apos CADA fusao ate a proxima bacia/soleira; +/- 100 L/s; F8 1x/10x/100x; X raio-X; F10 cancelar/voltar. Feche para salvar evidencias.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    Remove-Item Env:HYD_LAB_BASIN_PRODUCER,Env:HYD_PROCEDURAL_WORLD_SEED -ErrorAction SilentlyContinue
}
# Bounded, concise terminal output. Full trace/replay remains on disk.
$summary="$out/runtime_summary.log"
$lines=@(Get-Content -LiteralPath $log | ForEach-Object {
    if ($_ -match '^(HYD_LAB SCOUT_RESULT scenario=\d+ status=\S+ steps=\S+)') { $Matches[1] }
    elseif ($_ -match '^(HYD_LAB (WORLD_NORMAL PASS|BASIN_PRODUCER|LAUNCH PASS|SCOUT_FAILURE|REST_CANDIDATE PASS|RIM_NOMINATED|IMPLICIT_STOP|IMPLICIT_PROFILE_DIAGNOSTIC|IMPLICIT_MOUTH_ACTION|IMPLICIT_MOUTH_ACTION_REJECT|DOM_SEARCH_METRICS|IMPLICIT_FINAL|IMPLICIT_BASIN_VIEW|IMPLICIT_SCENARIO|IMPLICIT_FILL_READY|IMPLICIT_WATER_VISIBLE|IMPLICIT_MOUTH_PAUSE|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_DEPARTURE|IMPLICIT_OVERFLOW_REJECT|IMPLICIT_OVERFLOW_PAUSED|IMPLICIT_OVERFLOW_ROUTE|IMPLICIT_LINK_READY|IMPLICIT_FLOW PASS|IMPLICIT_CASCADE_FULL|IMPLICIT_CASCADE PASS|IMPLICIT_TAIL_LIMIT|IMPLICIT_MERGE_NOMINATED|IMPLICIT_MERGE_PAUSED|IMPLICIT_MERGE_BEGIN|IMPLICIT_MERGE_UPSTREAM_BOUND|IMPLICIT_MERGE_HIERARCHY|IMPLICIT_MERGE_COMMIT|IMPLICIT_MERGE_CONTINUED|SCOUT_SPEED|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
@($lines | Where-Object { $_ -match "IMPLICIT_MERGE_(NOMINATED|PAUSED|BEGIN|UPSTREAM_BOUND|HIERARCHY|COMMIT|CONTINUED)" } | Select-Object -Last 12) + @($lines | Select-Object -Last 60) | Select-Object -Unique | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB BASIN_PRODUCER IMPLICIT_SDF_AFFINE\s*$' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$flow=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_FLOW PASS scenario=\d+ .*conserved=true camera=true no_authority=true\s*$' -Quiet
$water=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_WATER_VISIBLE PASS scenario=\d+' -Quiet
$cascade=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_CASCADE PASS scenario=\d+ basins=([3-9]|[1-9]\d+) links=([2-9]|[1-9]\d+) .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$' -Quiet
$committed=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_MERGE_COMMIT PASS scenario=\d+ .*conserved=true no_authority=true\s*$' -Quiet
$continued=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=\d+ .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$' -Quiet
$hierarchy=$false
$first=@{}
foreach ($line in (Get-Content -LiteralPath $log)) {
    if ($line -match '^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=(\d+) .*merge_count=1 source_identity=1 source_group=1 .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true$') {
        $first[$Matches[1]]=$true
    }
    if ($line -match '^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=(\d+) .*merge_count=([2-9]|[1-9]\d+) source_identity=1 source_group=([2-9]|[1-9]\d+) .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true$') {
        if ($first.ContainsKey($Matches[1])) { $hierarchy=$true }
    }
}
# Require two distinct accepted overflow links in one scenario and a
# subsequent full, conserved cascade. A launch or rejected retry is not PASS.
$departures=@{}
$links=@{}
$overflow=$false
foreach ($line in (Get-Content -LiteralPath $log)) {
    if ($line -match '^HYD_LAB IMPLICIT_OVERFLOW_DEPARTURE PASS scenario=(\d+) basin=(\d+) .*outside=true\s*$') {
        $departures["$($Matches[1]):$($Matches[2])"]=$true
    } elseif ($line -match '^HYD_LAB IMPLICIT_LINK_READY PASS scenario=(\d+) link=(\d+) ') {
        $key="$($Matches[1]):$($Matches[2])"
        if ($departures.ContainsKey($key)) { $links[$key]=$true }
    } elseif ($line -match '^HYD_LAB IMPLICIT_CASCADE_FULL PASS scenario=(\d+) basins=([3-9]|[1-9]\d+) links=([2-9]|[1-9]\d+) .*transit_ml=0 pending_ml=0 conserved=true\s*$') {
        if ($links.ContainsKey("$($Matches[1]):1") -and $links.ContainsKey("$($Matches[1]):2")) { $overflow=$true }
    }
}
$overflowVerdict=if ($ok -and $overflow) { 'HYD OVERFLOW TWO OUTLETS REAL PASS (provisional; distinct receivers and conserved full cascade)' } elseif ($ok) { 'HYD OVERFLOW REAL INCONCLUSIVE (inspect departure/retry markers)' } else { 'HYD OVERFLOW RUNTIME FAIL' }
$overflowVerdict | Tee-Object -FilePath "$out/overflow_verdict.txt"
# Independent large-reservoir observation; do not infer real success from Core.
$largeFull=$false
foreach ($line in (Get-Content -LiteralPath $log)) {
    if ($line -match '^HYD_LAB IMPLICIT_MOUTH_PAUSE PASS scenario=\d+ basin=\d+ stock_ml=(\d+) tick=(\d+) pending_ml=0 ' -and [int64]$Matches[1] -gt 4096000000) { $largeFull=$true }
}
$largeVerdict=if ($ok -and $largeFull) { 'HYD LARGE PROFILE REAL FULL BASIN OBSERVED (provisional)' } elseif ($ok) { 'HYD LARGE PROFILE REAL INCONCLUSIVE (large full basin not observed)' } else { 'HYD LARGE PROFILE RUNTIME FAIL' }
$largeVerdict | Tee-Object -FilePath "$out/large_profile_verdict.txt"
$returnNom=@{}
$returnCommit=@{}
$returnMerge=$false
foreach ($line in (Get-Content -LiteralPath $log)) {
    if ($line -match '^HYD_LAB IMPLICIT_MERGE_NOMINATED PASS scenario=(\d+) .*reason=RETURN_TO_LINKED_PREDECESSOR\s*$') {
        $returnNom[$Matches[1]]=$true
    } elseif ($line -match '^HYD_LAB IMPLICIT_MERGE_COMMIT PASS scenario=(\d+) .*conserved=true no_authority=true\s*$') {
        if ($returnNom.ContainsKey($Matches[1])) { $returnCommit[$Matches[1]]=$true }
    } elseif ($line -match '^HYD_LAB IMPLICIT_MERGE_CONTINUED PASS scenario=(\d+) .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$') {
        if ($returnCommit.ContainsKey($Matches[1])) { $returnMerge=$true }
    }
}
$returnVerdict=if ($ok -and $returnMerge) { 'HYD MERGE RETURN REAL PASS (unified basin filled after preserved-stock merge; provisional)' } elseif ($ok -and $returnCommit.Count -gt 0) { 'HYD MERGE RETURN UNION OBSERVED; CONTINUATION INCONCLUSIVE' } elseif ($ok -and $returnNom.Count -gt 0) { 'HYD MERGE RETURN SEARCH OBSERVED; UNION INCONCLUSIVE' } elseif ($ok) { 'HYD MERGE RETURN REAL INCONCLUSIVE (no adjacent equal-head return exercised)' } else { 'HYD MERGE RETURN RUNTIME FAIL' }
$returnVerdict | Tee-Object -FilePath "$out/merge_return_verdict.txt"
$verdict=if (-not $ok) { "HYD HIERARCHY LAB CANDIDATE FAIL exit=$run" } elseif ($hierarchy -and $committed) { 'HYD HIERARCHY NORMAL WORLD STAGED MERGE REAL PASS (source preserved; provisional)' } elseif ($committed -and $continued) { 'HYD HIERARCHY FIRST MERGE AND FILL OBSERVED; SOURCE MERGE INCONCLUSIVE' } elseif ($committed) { 'HYD HIERARCHY MERGE OBSERVED; CONTINUATION INCONCLUSIVE' } elseif ($cascade) { 'HYD HIERARCHY CASCADE OBSERVED; MERGE INCONCLUSIVE' } elseif ($flow -or $water) { 'HYD HIERARCHY WATER OBSERVED; MERGE INCONCLUSIVE' } else { 'HYD HIERARCHY INCONCLUSIVE (inspect runtime_summary.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not ($returnMerge -and $committed -and $hierarchy)) { exit 2 }
