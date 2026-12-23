param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_visual_demo_20261223_182946_066",
    [int]$WorldSeed = 20261119,
    [string]$ReuseProceduralEvidence = ""
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not $ReuseProceduralEvidence -and (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue))) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_procedural_preview_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path

$base = '94bdb726738ae59b8788335824fd5f60e0aaa1bf'
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior delivery 3 source' }
AssertMarker 'verdict.txt' '^HYD VISUAL DEMO REAL PASS \(14/14 gates; provisional only\)\s*$'
AssertMarker 'reuse_verdict.txt' '^HYD VISUAL DELIVERY 2 ENGINE NATIVE REUSED PASS \(no build\)'
AssertMarker 'runtime.log' '^HYD_VISUAL CAPTURE PASS\s*$'
AssertMarker 'runtime.log' '^HYD_VISUAL AFTER_EDIT '
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine extension_api.json godot/scenes godot/project.godot godot/scripts/terrain_sdf.gd godot/scripts/viewer_motion.gd godot/scripts/scout_native_backend.gd godot/scripts/hydraulics/geometry_query.gd godot/scripts/hydraulics/hybrid_scout_job.gd godot/scripts/hydraulics/scout_collider_swept_guard.gd godot/scripts/hydraulics/scout_ordered_motion.gd)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Engine or R5 motion inputs changed; no reuse' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine.txt'))) { throw 'Engine differs from prior visual receipt' }
foreach ($name in @('visual_flow.png','visual_source.png','visual_destination.png')) {
    if ((Get-FileHash -LiteralPath (Join-Path $prior $name) -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior "$name.sha256.txt"))) { throw "Prior screenshot differs: $name" }
}
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
$prior | Set-Content "$out/reuse_delivery3.txt"
'HYD PROC DELIVERY 3 AND ENGINE EVIDENCE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
function InvokeEpochCore {
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first (new native epoch candidate).' }
    Push-Location $out
    try {
        $ErrorActionPreference = 'Continue'
        foreach ($case in @(
            @{ Test='test_hydraulic_procedural_epoch.cpp'; Exe='epoch'; Marker='HYD PROC EPOCH CORE PASS' },
            @{ Test='test_scout_session.cpp'; Exe='session'; Marker='SCOUT_SESSION PASS' }
        )) {
            $exe = $case.Exe
            & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$($case.Test)" "/Fe:$exe.exe" *> "$exe.build.log"
            if ($LASTEXITCODE -ne 0) { Get-Content "$exe.build.log" -Tail 80; throw "HYD PROC EPOCH CORE compile failed $exe" }
            & ".\$exe.exe" *> "$exe.log"
            $run = $LASTEXITCODE
            Get-Content "$exe.log"
            if ($run -ne 0 -or -not (Select-String -LiteralPath "$exe.log" -Pattern ('^'+$case.Marker+'\s*$') -Quiet)) { throw "HYD PROC EPOCH CORE failed $exe" }
            Get-FileHash ".\$exe.exe" -Algorithm SHA256 | Out-File "$exe.exe.sha256.txt"
        }
    } finally {
        Pop-Location
        $ErrorActionPreference = 'Stop'
    }
    'HYD PROC EPOCH CORE FULL PASS (2/2)' | Tee-Object -FilePath "$out/epoch_core_verdict.txt"
}
function InvokeNativeBuild {
    $ErrorActionPreference = 'Continue'
    & scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
    $build = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD PROC NATIVE FAIL exit=$build" }
    Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
    'HYD PROC NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
}
if ($ReuseProceduralEvidence) {
    $proc = (Resolve-Path -LiteralPath $ReuseProceduralEvidence).Path
    $procBase = '664bad10bdf44af166e004d60f739c7d219ca842'
    if ((Get-Content -LiteralPath (Join-Path $proc 'source.txt') -First 1).Trim() -ne $procBase) { throw 'Wrong original procedural source receipt' }
    git merge-base --is-ancestor $procBase HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Procedural receipt not ancestral' }
    # Only the exact epoch-repair scope may differ from the original
    # receipt. Source/Link Core and renderer controls are unchanged.
    $procDiff = @(git diff --name-only $procBase HEAD -- . ':(exclude)docs/CLEAN_HYDRAULICS_HANDOFF.md' ':(exclude)scripts/hydraulic-procedural-preview.ps1')
    if ($LASTEXITCODE -ne 0) { throw 'Cannot verify procedural source delta' }
    $epochFiles = @(
        'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
        'godot/scripts/hydraulics/hydraulic_procedural_play.gd',
        'godot/scripts/hydraulics/spill_assessment_driver.gd',
        'native/src/clean_hydraulics/scout_session.hpp',
        'native/src/v3_world_session.cpp',
        'native/src/v3_world_session.hpp',
        'tests/clean_hydraulics/test_hydraulic_procedural_epoch.cpp'
    )
    if (Compare-Object -ReferenceObject ($epochFiles | Sort-Object) -DifferenceObject ($procDiff | Sort-Object)) { throw 'Unexpected procedural epoch candidate delta; rerun without -ReuseProceduralEvidence' }
    function AssertProceduralMarker([string]$file,[string]$pattern) {
        if (-not (Select-String -LiteralPath (Join-Path $proc $file) -Pattern $pattern -Quiet)) { throw "Procedural receipt missing $file : $pattern" }
    }
    AssertProceduralMarker 'reuse_verdict.txt' '^HYD PROC DELIVERY 3 AND ENGINE EVIDENCE REUSED PASS \(no engine build\)\s*$'
    AssertProceduralMarker 'core_verdict.txt' '^HYD PROC CORE FULL PASS \(2/2; changed link and source-only\)\s*$'
    AssertProceduralMarker 'source.log' '^HYD PROC SOURCE CORE PASS\s*$'
    AssertProceduralMarker 'link.log' '^HYD LINK CORE PASS\s*$'
    AssertProceduralMarker 'controls.log' '^HYD PROC CONTROLS PASS\s*$'
    AssertProceduralMarker 'runtime.log' '^HYD_PROC WORLD_NORMAL PASS .*fixture=0'
    AssertProceduralMarker 'runtime.log' '^HYD_PROC SOURCE_RENDER PASS '
    AssertProceduralMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
    AssertProceduralMarker 'verdict.txt' '^HYD PROC NORMAL WORLD SOURCE REAL PASS \(provisional only; full flow not qualified\)\s*$'
    AssertProceduralMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
    foreach ($name in @('controls.stderr.log','runtime.stderr.log')) {
        if (Select-String -LiteralPath (Join-Path $proc $name) -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw "Procedural error in $name" }
    }
    $dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
    foreach ($item in @(
        @{ Path=$godot; Receipt='engine.txt' },
        @{ Path=$dll; Receipt='dll.txt' },
        @{ Path=(Join-Path $proc 'source.exe'); Receipt='source.exe.sha256.txt' },
        @{ Path=(Join-Path $proc 'link.exe'); Receipt='link.exe.sha256.txt' }
    )) {
        if ((Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $proc $item.Receipt))) { throw "Procedural hash mismatch: $($item.Path)" }
    }
    $proc | Set-Content "$out/reuse_procedural.txt"
    Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/previous_dll.txt"
    'HYD PROC SOURCE AND LINK CORE REUSED PASS (2/2; original owner receipt)' | Tee-Object -FilePath "$out/core_verdict.txt"
    'HYD PROC CONTROLS REUSED PASS (original owner receipt)' | Tee-Object -FilePath "$out/controls_reuse.txt"
    InvokeEpochCore
    InvokeNativeBuild
} else {
    Push-Location $out
    try {
        $ErrorActionPreference = 'Continue'
        $cases = @(
            @{ Test='test_hydraulic_source_preview.cpp'; Exe='source'; Marker='HYD PROC SOURCE CORE PASS' },
            @{ Test='test_hydraulic_preview_link.cpp'; Exe='link'; Marker='HYD LINK CORE PASS' }
        )
        foreach ($case in $cases) {
            $exe = $case.Exe
            & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$($case.Test)" "/Fe:$exe.exe" *> "$exe.build.log"
            if ($LASTEXITCODE -ne 0) { Get-Content "$exe.build.log" -Tail 80; throw "HYD PROC CORE compile failed $exe" }
            & ".\$exe.exe" *> "$exe.log"
            $run = $LASTEXITCODE
            Get-Content "$exe.log"
            if ($run -ne 0 -or -not (Select-String -LiteralPath "$exe.log" -Pattern ('^'+$case.Marker+'\s*$') -Quiet)) { throw "HYD PROC CORE failed $exe" }
            Get-FileHash ".\$exe.exe" -Algorithm SHA256 | Out-File "$exe.exe.sha256.txt"
        }
    } finally {
        Pop-Location
        $ErrorActionPreference = 'Stop'
    }
    'HYD PROC CORE FULL PASS (2/2; changed link and source-only)' | Tee-Object -FilePath "$out/core_verdict.txt"
    InvokeEpochCore
    InvokeNativeBuild

    $focalLog = Join-Path $out 'controls.log'
    $focalErr = Join-Path $out 'controls.stderr.log'
    $f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_procedural_controls.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
    if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD PROC CONTROLS TIMEOUT' }
    Get-Content $focalLog
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD PROC CONTROLS PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'HYD PROC CONTROLS FAIL' }
}
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_PROCEDURAL_WORLD_SEED = [string]$WorldSeed
$run = -1
try {
    $p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_procedural_play.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline = (Get-Date).AddSeconds(60)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_PROC READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and (Select-String -LiteralPath $log -Pattern '^HYD_PROC READY\s*$' -Quiet)) {
        Write-Host 'HYD PROC INTERACTIVE READY: explore; F9 mire no solo e injete 100 L; F10 volte; F7 alterna origem/rota. Feche a janela ao terminar.'
        $p.WaitForExit()
        $run = $p.ExitCode
    } elseif ($p.HasExited) { $run = $p.ExitCode }
    else { $p.Kill(); $p.WaitForExit() }
} finally {
    Remove-Item Env:HYD_PROCEDURAL_WORLD_SEED -ErrorAction SilentlyContinue
}
Get-Content $log | Where-Object { $_ -match 'HYD_PROC|CLOSE|SAVE|A1_TERRAIN_READY' }
$ok = $run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^A1_TERRAIN_READY seed=' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_PROC WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$source = Select-String -LiteralPath $log -Pattern '^HYD_PROC SOURCE_RENDER PASS ' -Quiet
$flow = Select-String -LiteralPath $log -Pattern '^HYD_PROC FLOW_OBSERVED PASS ' -Quiet
$arrival = Select-String -LiteralPath $log -Pattern '^HYD_PROC DESTINATION_ARRIVAL PASS ' -Quiet
$failed = Select-String -LiteralPath $log -Pattern '^HYD_PROC SOURCE_RENDER FAIL ' -Quiet
$verdict = if (-not $ok -or $failed) { "HYD PROC CANDIDATE FAIL exit=$run" } elseif (-not $source) { 'HYD PROC NORMAL WORLD SESSION ONLY (source not exercised)' } elseif ($flow -and $arrival) { 'HYD PROC NORMAL WORLD SOURCE AND LINK REAL PASS (provisional only)' } else { 'HYD PROC NORMAL WORLD SOURCE REAL PASS (provisional only; full flow not qualified)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok -or -not $source -or $failed) { Get-Content $err; exit 1 }
