param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_link_preview_20261223_181205_204",
    [switch]$Smoke
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_visual_demo_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = '0d24d6f4c9d45fdd9fe297a6470fdfc3964f6a36'
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior delivery 2 source' }
AssertMarker 'verdict.txt' '^HYD LINK PREVIEW REAL PASS \(17/17 gates; isolated experimental only\)\s*$'
AssertMarker 'core_verdict.txt' '^HYD LINK CORE FULL PASS \(1/1\)\s*$'
AssertMarker 'runtime.log' '^HYD_LINK RECEIPT_CAPTURE PASS\s*$'
AssertMarker 'runtime.log' '^HYD_LINK EDIT_FREEZES_IN_FLIGHT PASS\s*$'
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine extension_api.json native godot/scenes godot/project.godot godot/scripts/v3_runtime.gd godot/scripts/scout_native_backend.gd godot/scripts/hydraulics/geometry_query.gd godot/scripts/hydraulics/hybrid_scout_job.gd godot/scripts/hydraulics/scout_collider_swept_guard.gd godot/scripts/hydraulics/scout_ordered_motion.gd godot/scripts/hydraulics/hydraulic_preview_pipeline.gd godot/scripts/hydraulics/spill_assessment_driver.gd godot/scripts/hydraulics/spill_proposal_cursor.gd)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Engine, Native or approved runtime inputs changed; no reuse' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
$dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine.txt')) -or
    (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'dll.txt')) -or
    (Get-FileHash -LiteralPath (Join-Path $prior 'link_receipt.bin') -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'link_receipt.sha256.txt'))) { throw 'Engine, DLL or delivery 2 observation differs from receipt' }
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$prior | Set-Content "$out/reuse_delivery2.txt"
'HYD VISUAL DELIVERY 2 ENGINE NATIVE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$focalLog = Join-Path $out 'controls.log'
$focalErr = Join-Path $out 'controls.stderr.log'
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_visual_controls.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD VISUAL CONTROLS TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD VISUAL CONTROLS PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'HYD VISUAL CONTROLS FAIL' }
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_VISUAL_EVIDENCE = $out
$env:HYD_VISUAL_SMOKE = if ($Smoke) { '1' } else { '0' }
$run = -1
try {
    $p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_visual_demo.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline = (Get-Date).AddSeconds(420)
    if (-not $Smoke) {
        while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_VISUAL_INTERACTIVE_READY:' -Quiet)) {
            Start-Sleep -Milliseconds 500
        }
        if (-not $p.HasExited -and (Select-String -LiteralPath $log -Pattern '^HYD_VISUAL_INTERACTIVE_READY:' -Quiet)) {
            Write-Host 'HYD VISUAL INTERACTIVE READY: use a janela do Godot; clique Encher e transbordar. Feche a janela ao terminar.'
            Get-Content $log | Where-Object { $_ -match '^HYD_VISUAL (SCREENSHOT|SATURATION_VIEW|CAMERA_NO_STREAM_CHANGE)|^HYD_VISUAL_MATRIX' }
            # Owner controls the interactive observation duration.
            $p.WaitForExit()
            $run = $p.ExitCode
        } elseif ($p.HasExited) { $run = $p.ExitCode }
        else { $p.Kill(); $p.WaitForExit() }
    } else {
        if ($p.WaitForExit(420000)) { $run = $p.ExitCode } else { $p.Kill(); $p.WaitForExit() }
    }
} finally {
    Remove-Item Env:HYD_VISUAL_EVIDENCE -ErrorAction SilentlyContinue
    Remove-Item Env:HYD_VISUAL_SMOKE -ErrorAction SilentlyContinue
}
Get-Content $log | Where-Object { $_ -match 'HYD_VISUAL|CLOSE|SAVE' }
$cases = @('A1','REAL_OBSERVATION','VISUAL_BIND','DRY_START','MOUTH_AND_ROUTE','SOURCE_LEVEL_GEOMETRY','TRAVEL_MARKERS','RECEIVER_LEVEL_GEOMETRY','SATURATION_VIEW','CAMERA_NO_STREAM_CHANGE','CAPTURE','NO_AUTHORITY','JOINED_DRAIN','RESET_AND_SUPPLY_CONTROL')
if ($Smoke) { $cases += 'STALE_HIDES_VISUAL' }
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^HYD_VISUAL_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
if (-not $Smoke -and -not (Select-String -Path $log -Pattern '^HYD_VISUAL_INTERACTIVE_READY:' -Quiet)) { $ok = $false }
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^HYD_VISUAL '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
foreach ($file in @('visual_flow.png','visual_source.png','visual_destination.png')) {
    $path = Join-Path $out $file
    if (-not (Test-Path -LiteralPath $path) -or (Get-Item -LiteralPath $path).Length -lt 100) { $ok = $false }
    else { Get-FileHash -LiteralPath $path -Algorithm SHA256 | Out-File "$path.sha256.txt" }
}
$verdict = if ($ok) { "HYD VISUAL DEMO REAL PASS ($($cases.Count)/$($cases.Count) gates; provisional only)" } else { "HYD VISUAL DEMO CANDIDATE FAIL exit=$run" }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content $err; exit 1 }
