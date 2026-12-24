param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_procedural_preview_20261223_200958_061",
    [string]$ReuseDelivery3Evidence = ".\worlds\scout_certifications\hydraulic_implicit_lab_20261224_172333_092",
    [int]$WorldSeed = 20261119
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$base = '2ee38db32f03e29c904c6f3178100555055a1b86'
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Delivery 1 source not ancestral' }
$allowed = @(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'native/src/clean_hydraulics/implicit_basin_view.hpp',
    'native/src/clean_hydraulics/preview_capacity.hpp',
    'native/src/clean_hydraulics/preview_link.hpp',
    'native/src/clean_hydraulics/preview_cascade.hpp',
    'native/src/hydraulic_preview_binding.hpp',
    'godot/scripts/v3_runtime.gd',
    'native/src/domain_snapshot_probe.cpp',
    'native/src/domain_snapshot_probe.hpp',
    'godot/scripts/hydraulics/domain_incremental_observer.gd',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_implicit_view.gd',
    'tests/clean_hydraulics/test_hydraulic_implicit_view.cpp',
    'tests/clean_hydraulics/test_hydraulic_preview_cascade.cpp',
    'godot/tests/test_hydraulic_implicit_lab.gd',
    'godot/tests/test_hydraulic_implicit_cascade.gd',
    'scripts/hydraulic-implicit-lab.ps1',
    'scripts/hydraulic-scout-lab.ps1'
)
$diff = @(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected changes since implicit delivery 1' }
# Authenticate only the installed engine against the established procedural
# owner receipt. Do not pretend the new DLL or real visual route is qualified.
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$engineBase = '8fd266a9b0ef753c80d5c832f89a06042520fd3f'
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $engineBase) { throw 'Wrong engine receipt source' }
git merge-base --is-ancestor $engineBase HEAD
if ($LASTEXITCODE -ne 0) { throw 'Engine receipt not ancestral' }
foreach ($entry in @(
    @{ File='reuse_verdict.txt'; Pattern='^HYD PROC DELIVERY 3 AND ENGINE EVIDENCE REUSED PASS' },
    @{ File='native_verdict.txt'; Pattern='^HYD PROC NATIVE INCREMENTAL BUILD PASS\s*$' },
    @{ File='runtime.log'; Pattern='^HYD_PROC WORLD_NORMAL PASS .*fixture=0' },
    @{ File='runtime.log'; Pattern='V3_RUNTIME_CLEAN_CLOSE_PASS' },
    @{ File='verdict.txt'; Pattern='^HYD PROC NORMAL WORLD SOURCE REAL PASS' }
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing engine-owner receipt marker $($entry.File)" }
}
if (Select-String -LiteralPath (Join-Path $prior 'runtime.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$hash = [regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior 'engine.txt')),'(?i)\b[0-9a-f]{64}\b')
if ($hash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $hash[0].Value.ToUpperInvariant()) { throw 'Engine hash mismatch' }
# Reuse the owner's completed two-reservoir receipt. Only the new
# cascade and acceleration code may differ from that candidate.
$delivery3=(Resolve-Path -LiteralPath $ReuseDelivery3Evidence).Path
$delivery3Base='a37f4a74356e3e59daf112c66142858344ce1422'
$receiptHead=(Get-Content -LiteralPath (Join-Path $delivery3 'source.txt') -First 1).Trim()
git merge-base --is-ancestor $delivery3Base $receiptHead
if ($LASTEXITCODE -ne 0) { throw 'Wrong delivery 3 receipt source' }
$receiptDiff=@(git diff --name-only $delivery3Base $receiptHead)
if ($LASTEXITCODE -ne 0 -or @($receiptDiff | Where-Object { $_ -ne 'docs/CLEAN_HYDRAULICS_HANDOFF.md' }).Count -ne 0) { throw 'Delivery 3 receipt has code changes' }
git merge-base --is-ancestor $receiptHead HEAD
if ($LASTEXITCODE -ne 0) { throw 'Delivery 3 receipt not ancestral' }
$allowed4=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'native/src/clean_hydraulics/preview_cascade.hpp',
    'native/src/hydraulic_preview_binding.hpp',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/v3_runtime.gd',
    'tests/clean_hydraulics/test_hydraulic_preview_cascade.cpp',
    'godot/tests/test_hydraulic_implicit_cascade.gd',
    'scripts/hydraulic-implicit-lab.ps1'
)
$diff4=@(git diff --name-only $delivery3Base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff4 | Where-Object { $_ -notin $allowed4 }).Count -ne 0) { throw 'Unqualified changes since successful delivery 3' }
foreach ($entry in @(
    @{ File='view_core.log'; Pattern='^HYD IMPLICIT VIEW CORE PASS\s*$' },
    @{ File='view_core.log'; Pattern='^HYD IMPLICIT WATER FLOW CORE PASS\s*$' },
    @{ File='focal.log'; Pattern='^HYD IMPLICIT NATIVE AND OWNER PASS\s*$' },
    @{ File='focal.log'; Pattern='^HYD IMPLICIT GODOT VIEW PASS\s*$' },
    @{ File='focal.log'; Pattern='^HYD IMPLICIT NATIVE WATER FLOW PASS\s*$' },
    @{ File='runtime.log'; Pattern='^HYD_LAB IMPLICIT_FLOW PASS .*conserved=true camera=true no_authority=true\s*$' },
    @{ File='runtime.log'; Pattern='V3_RUNTIME_CLEAN_CLOSE_PASS' },
    @{ File='verdict.txt'; Pattern='^HYD IMPLICIT LAB DELIVERY 3 NORMAL WORLD VISUAL FLOW REAL PASS' }
)) {
    if (-not (Select-String -LiteralPath (Join-Path $delivery3 $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing delivery 3 receipt marker $($entry.File)" }
}
if (Select-String -LiteralPath (Join-Path $delivery3 'runtime.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior delivery 3 runtime errors' }
$hash3=[regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $delivery3 'engine.txt')),'(?i)\b[0-9a-f]{64}\b')
if ($hash3.Count -ne 1 -or $hash3[0].Value.ToUpperInvariant() -ne $hash[0].Value.ToUpperInvariant()) { throw 'Delivery 3 engine receipt mismatch' }
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_implicit_lab_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_engine.txt"
$delivery3 | Set-Content "$out/reuse_delivery3.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
'HYD CASCADE DELIVERY 3 OWNER CORE VIEW AND FLOW EVIDENCE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX /Dsmall=char "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_preview_cascade.cpp" "/Fe:cascade_core.exe" *> cascade_core.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content cascade_core.build.log -Tail 80; throw 'Cascade Core build failed' }
    & .\cascade_core.exe *> cascade_core.log
    $run = $LASTEXITCODE
    Get-Content cascade_core.log
    if ($run -ne 0 -or -not (Select-String -LiteralPath cascade_core.log -Pattern '^HYD CASCADE CORE PASS basins=4 links=3 conserved_ml=16000\s*$' -Quiet)) { throw 'Cascade Core failed' }
    Get-FileHash -LiteralPath cascade_core.exe -Algorithm SHA256 | Out-File cascade_core.exe.sha256.txt
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD IMPLICIT NATIVE FAIL exit=$build" }
$dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD IMPLICIT NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
Remove-Item Env:HYD_IMPLICIT_VIEW_ONLY,Env:HYD_LAB_FOCAL -ErrorAction SilentlyContinue
$focalLog="$out/focal.log"
$focalErr="$out/focal.stderr.log"
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_implicit_cascade.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(90000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD IMPLICIT FOCAL TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD CASCADE NATIVE PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'HYD CASCADE NATIVE FOCAL FAIL' }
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
        Write-Host 'HYD CASCADE INTERACTIVE READY: Scout ate 3x; F9 lance; WASD/EQ + mouse camera livre; C busca clara, agua escura; P encher/pausar/emitir Scout em CADA boca vermelha; +/- 100 L/s; F8 1x/10x/100x; X raio-X; F10 cancelar/voltar. Feche para salvar evidencias.'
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
    elseif ($_ -match '^(HYD_LAB (WORLD_NORMAL PASS|BASIN_PRODUCER|LAUNCH PASS|SCOUT_FAILURE|REST_CANDIDATE PASS|RIM_NOMINATED|IMPLICIT_STOP|DOM_SEARCH_METRICS|IMPLICIT_FINAL|IMPLICIT_BASIN_VIEW|IMPLICIT_SCENARIO|IMPLICIT_FILL_READY|IMPLICIT_WATER_VISIBLE|IMPLICIT_MOUTH_PAUSE|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_ROUTE|IMPLICIT_LINK_READY|IMPLICIT_FLOW PASS|IMPLICIT_CASCADE_FULL|IMPLICIT_CASCADE PASS|IMPLICIT_TAIL_LIMIT|SCOUT_SPEED|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
$lines | Select-Object -Last 60 | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB BASIN_PRODUCER IMPLICIT_SDF_AFFINE\s*$' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$flow=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_FLOW PASS scenario=\d+ .*conserved=true camera=true no_authority=true\s*$' -Quiet
$water=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_WATER_VISIBLE PASS scenario=\d+' -Quiet
$cascade=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_CASCADE PASS scenario=\d+ basins=([3-9]|[1-9]\d+) links=([2-9]|[1-9]\d+) .*transit_ml=0 pending_ml=0 conserved=true camera=true no_authority=true\s*$' -Quiet
$verdict=if (-not $ok) { "HYD CASCADE LAB CANDIDATE FAIL exit=$run" } elseif ($cascade) { 'HYD CASCADE DELIVERY 4 NORMAL WORLD VISUAL CASCADE REAL PASS (3+ basins; provisional serial links)' } elseif ($flow) { 'HYD CASCADE DELIVERY 4 TWO-BASIN FLOW OBSERVED; CASCADE INCONCLUSIVE' } elseif ($water) { 'HYD CASCADE DELIVERY 4 SOURCE WATER OBSERVED; CASCADE INCONCLUSIVE' } else { 'HYD CASCADE DELIVERY 4 INCONCLUSIVE (inspect runtime_summary.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $cascade) { exit 2 }
