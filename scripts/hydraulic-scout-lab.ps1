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
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = '8fd266a9b0ef753c80d5c832f89a06042520fd3f'
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior procedural epoch source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Prior receipt is not ancestral' }
$allowed = @(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/hydraulics/hybrid_scout_job.gd',
    'godot/scripts/hydraulics/domain_incremental_observer.gd',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/scripts/hydraulics/hydraulic_procedural_request.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/v3_runtime.gd',
    'native/src/clean_hydraulics/incremental_probe.hpp',
    'native/src/domain_snapshot_probe.cpp',
    'native/src/domain_snapshot_probe.hpp',
    'scripts/hydraulic-scout-lab.ps1',
    'tests/clean_hydraulics/test_hydraulic_scout_lab_cells.cpp'
)
$diff = @(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unreviewed input changes; cannot reuse engine or prior receipts.' }
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
AssertMarker 'reuse_verdict.txt' '^HYD PROC DELIVERY 3 AND ENGINE EVIDENCE REUSED PASS'
AssertMarker 'epoch_core_verdict.txt' '^HYD PROC EPOCH CORE FULL PASS \(2/2\)\s*$'
AssertMarker 'native_verdict.txt' '^HYD PROC NATIVE INCREMENTAL BUILD PASS\s*$'
AssertMarker 'runtime.log' '^HYD_PROC WORLD_NORMAL PASS .*fixture=0'
AssertMarker 'runtime.log' '^HYD_PROC EPOCH .*"prepared": true'
AssertMarker 'runtime.log' '^HYD_PROC SOURCE_RENDER PASS '
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
AssertMarker 'verdict.txt' '^HYD PROC NORMAL WORLD SOURCE REAL PASS'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
if (Select-String -LiteralPath (Join-Path $prior 'runtime.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior procedural runtime errors' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine.txt'))) { throw 'Engine differs from prior procedural epoch receipt' }
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_scout_lab_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
$prior | Set-Content "$out/reuse_procedural.txt"
'HYD LAB PROCEDURAL EPOCH AND ENGINE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    foreach ($case in @(
        @{ Test='test_hydraulic_scout_lab_cells.cpp'; Exe='cells'; Marker='HYD LAB CELLS CORE PASS' },
        @{ Test='test_dom8_spill_retained.cpp'; Exe='retained'; Marker='DOM8C RETAINED WITNESS PASS' }
    )) {
        $exe = $case.Exe
        & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$($case.Test)" "/Fe:$exe.exe" *> "$exe.build.log"
        if ($LASTEXITCODE -ne 0) { Get-Content "$exe.build.log" -Tail 80; throw "HYD LAB CORE compile failed $exe" }
        & ".\$exe.exe" *> "$exe.log"
        $run = $LASTEXITCODE
        Get-Content "$exe.log"
        if ($run -ne 0 -or -not (Select-String -LiteralPath "$exe.log" -Pattern ('^'+$case.Marker+'\s*$') -Quiet)) { throw "HYD LAB CORE failed $exe" }
        Get-FileHash ".\$exe.exe" -Algorithm SHA256 | Out-File "$exe.exe.sha256.txt"
    }
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
'HYD LAB CORE FULL PASS (2/2)' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD LAB NATIVE FAIL exit=$build" }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD LAB NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
$script = 'res://scripts/hydraulics/hydraulic_scout_lab.gd'
$env:HYD_LAB_FOCAL = '1'
try {
    $f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',$script) -WorkingDirectory $root -RedirectStandardOutput "$out/view_focal.log" -RedirectStandardError "$out/view_focal.stderr.log" -PassThru
    if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD LAB VIEW FOCAL TIMEOUT' }
    Get-Content "$out/view_focal.log"
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath "$out/view_focal.log" -Pattern '^HYD LAB VIEW FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath "$out/view_focal.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content "$out/view_focal.stderr.log"; throw 'HYD LAB VIEW FOCAL FAIL' }
} finally { Remove-Item Env:HYD_LAB_FOCAL -ErrorAction SilentlyContinue }
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_PROCEDURAL_WORLD_SEED = [string]$WorldSeed
$run = -1
try {
    $p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script',$script) -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline = (Get-Date).AddSeconds(60)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) {
        Write-Host 'HYD LAB INTERACTIVE READY: explore; F9 lance da camera; WASD/EQ + mouse durante todas as fases; X raio-X; F10 cancelar/voltar. Mova a camera durante voo ou DOM. Feche para salvar evidencias.'
        $p.WaitForExit()
        $run = $p.ExitCode
    } elseif ($p.HasExited) { $run = $p.ExitCode }
    else { $p.Kill(); $p.WaitForExit() }
} finally { Remove-Item Env:HYD_PROCEDURAL_WORLD_SEED -ErrorAction SilentlyContinue }
Get-Content $log | Where-Object { $_ -match 'HYD_LAB|CLOSE|SAVE|A1_TERRAIN_READY' }
$ok = $run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^A1_TERRAIN_READY seed=' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass = Select-String -LiteralPath $log -Pattern '^HYD_LAB SCENARIO PASS scenario=\d+ camera=true motion=true rest=true live_cells=true profile=true no_authority=true\s*$' -Quiet
$verdict = if (-not $ok) { "HYD LAB CANDIDATE FAIL exit=$run" } elseif ($pass) { 'HYD LAB STAGE 1 NORMAL WORLD SCOUT AND DOM VISUAL REAL PASS (provisional only)' } else { 'HYD LAB STAGE 1 INCONCLUSIVE (no complete visual scenario; inspect runtime.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content $err; exit 1 }
if (-not $pass) { exit 2 }
