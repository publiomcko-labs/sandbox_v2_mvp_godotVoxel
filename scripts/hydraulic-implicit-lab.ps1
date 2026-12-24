param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_procedural_preview_20261223_200958_061",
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
    'native/src/hydraulic_preview_binding.hpp',
    'godot/scripts/v3_runtime.gd',
    'native/src/domain_snapshot_probe.cpp',
    'native/src/domain_snapshot_probe.hpp',
    'godot/scripts/hydraulics/domain_incremental_observer.gd',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/hydraulics/hydraulic_implicit_view.gd',
    'tests/clean_hydraulics/test_hydraulic_implicit_view.cpp',
    'godot/tests/test_hydraulic_implicit_lab.gd',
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
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_implicit_lab_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_engine.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
'HYD IMPLICIT DELIVERY 1 CORE ONLINE AND OWNER ENGINE REUSED (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    # Isolate the RPC macro test from unrelated legacy fixture warnings.
    # The inline preview_capacity body is parsed with small defined as char.
    '#include "clean_hydraulics/preview_capacity.hpp"' | Set-Content -LiteralPath preview_macro.cpp -Encoding ascii
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX /Zs /Dsmall=char "/I$root\native\src" preview_macro.cpp *> preview_macro.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content preview_macro.build.log -Tail 80; throw 'Preview capacity Windows macro preflight failed' }
    'HYD IMPLICIT PREVIEW WINDOWS MACRO PASS' | Tee-Object -FilePath preview_macro.log
    & cl.exe /nologo /std:c++20 /EHsc /O2 /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_implicit_view.cpp" "/Fe:implicit_view.exe" *> view_core.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content view_core.build.log -Tail 80; throw 'Implicit visual Core build failed' }
    & .\implicit_view.exe *> view_core.log
    $run = $LASTEXITCODE
    Get-Content view_core.log
    if ($run -ne 0 -or -not (Select-String -LiteralPath view_core.log -Pattern '^HYD IMPLICIT VIEW CORE PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath view_core.log -Pattern '^HYD IMPLICIT WATER FLOW CORE PASS\s*$' -Quiet)) { throw 'Implicit visual Core failed' }
    Get-FileHash -LiteralPath implicit_view.exe -Algorithm SHA256 | Out-File view_core.exe.sha256.txt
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
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_implicit_lab.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(90000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD IMPLICIT FOCAL TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD IMPLICIT NATIVE AND OWNER PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD IMPLICIT GODOT VIEW PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD IMPLICIT NATIVE WATER FLOW PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'HYD IMPLICIT FOCAL FAIL' }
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
        Write-Host 'HYD IMPLICIT INTERACTIVE READY: F9 lance; WASD/EQ + mouse camera livre; C busca clara, agua escura; P encher/pausar/emitir Scout da boca vermelha; +/- 100 L/s; F8 1x/10x/100x; X raio-X; F10 cancelar/voltar. Feche para salvar evidencias.'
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
    elseif ($_ -match '^(HYD_LAB (WORLD_NORMAL PASS|BASIN_PRODUCER|LAUNCH PASS|SCOUT_FAILURE|REST_CANDIDATE PASS|RIM_NOMINATED|IMPLICIT_STOP|DOM_SEARCH_METRICS|IMPLICIT_FINAL|IMPLICIT_SCENARIO|IMPLICIT_FILL_READY|IMPLICIT_WATER_VISIBLE|IMPLICIT_MOUTH_PAUSE|IMPLICIT_OVERFLOW_LAUNCH|IMPLICIT_OVERFLOW_ROUTE|IMPLICIT_LINK_READY|IMPLICIT_FLOW PASS|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)\b') { $_ }
})
$lines | Select-Object -Last 40 | ForEach-Object { if ($_.Length -gt 600) { $_.Substring(0,600)+' ... [runtime.log]' } else { $_ } } | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB BASIN_PRODUCER IMPLICIT_SDF_AFFINE\s*$' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_SCENARIO PASS scenario=\d+ camera=true motion=true dynamics=true rest=true live_shell=true profile=true no_authority=true live_pages=[1-9]\d* relocated=(true|false)\s*$' -Quiet
$flow=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_FLOW PASS scenario=\d+ .*conserved=true camera=true no_authority=true\s*$' -Quiet
$water=Select-String -LiteralPath $log -Pattern '^HYD_LAB IMPLICIT_WATER_VISIBLE PASS scenario=\d+' -Quiet
$verdict=if (-not $ok) { "HYD IMPLICIT LAB CANDIDATE FAIL exit=$run" } elseif ($flow) { 'HYD IMPLICIT LAB DELIVERY 3 NORMAL WORLD VISUAL FLOW REAL PASS (provisional single link; declared rate)' } elseif ($water) { 'HYD IMPLICIT LAB DELIVERY 3 SOURCE WATER OBSERVED; LINK INCONCLUSIVE' } elseif ($pass) { 'HYD IMPLICIT LAB DELIVERY 2 NORMAL WORLD VISUAL REAL PASS; DELIVERY 3 INCONCLUSIVE' } else { 'HYD IMPLICIT LAB DELIVERY 3 INCONCLUSIVE (inspect runtime_summary.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $flow) { exit 2 }
