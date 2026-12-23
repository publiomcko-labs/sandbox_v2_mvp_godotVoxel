param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\dom8c_recovery_rest_route_20261223_165305_278"
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_preview_integration_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = 'e762ebff671189ac8f14ed638d5f090c4a28f3a4'
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior R5 candidate source' }
AssertMarker 'verdict.txt' '^DOM8C RECOVERY REST ROUTE PIPELINE REAL PASS \(28/28 gates\)\s*$'
AssertMarker 'reuse_verdict.txt' '^DOM8C RECOVERY REST SKIN EVIDENCE REUSED PASS\s*$'
AssertMarker 'recovery_rest_controls.log' '^DOM8C RECOVERY REST CONTROLS PASS\s*$'
AssertMarker 'recovery_rest_engine.log' '^DOM8C RECOVERY REST ENGINE FOCAL PASS\s*$'
AssertMarker 'runtime.log' '^P_TRAJECTORY RAW_NO_APPLIED_PENETRATION PASS\s*$'
AssertMarker 'runtime.log' '^P_TRAJECTORY OWNED_RECOVERY_REST PASS\s*$'
AssertMarker 'runtime.log' '^P_TRAJECTORY FINAL_DRAIN PASS\s*$'
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine native extension_api.json godot/scripts/scout_native_backend.gd godot/scripts/hydraulics/geometry_query.gd godot/scripts/hydraulics/hybrid_scout_job.gd godot/scripts/hydraulics/scout_collider_swept_guard.gd godot/scripts/hydraulics/scout_ordered_motion.gd)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Engine, Native or R5 motion inputs changed; no reuse' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
$dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine.txt')) -or
    (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'dll.txt'))) { throw 'Actual engine or DLL differs from owner receipt' }
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$prior | Set-Content "$out/reuse_engine_native.txt"
'HYD PREVIEW R5 ENGINE NATIVE AND MOTION EVIDENCE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$focalLog = Join-Path $out 'controls.log'
$focalErr = Join-Path $out 'controls.stderr.log'
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_preview_controls.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD PREVIEW CONTROLS TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^HYD PREVIEW DECISION CONTROLS PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'HYD PREVIEW CONTROLS FAIL' }
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_PREVIEW_RECEIPT = Join-Path $out "preview_receipt.bin"
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_hydraulic_preview.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(420000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Remove-Item Env:HYD_PREVIEW_RECEIPT -ErrorAction SilentlyContinue
Get-Content $log | Where-Object { $_ -match 'HYD_PREVIEW|CLOSE|SAVE' }
$cases = @('A1','DEFAULT_DISABLED','SINGLE_OWNER','CANCEL_DRAIN','SOURCE_DOM','OPEN_SOURCE_NOT_OWNER','REAL_MOUTH','ACTUAL_ROUTE','CHRONOLOGICAL_UNCERTAINTY','DESTINATION_CAPACITY','JOINED_DECISION','NO_AUTHORITY','JOINED_DRAIN','RECEIPT_CAPTURE','EDIT_INVALIDATES_PREVIEW')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^HYD_PREVIEW_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^HYD_PREVIEW '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
if (-not (Test-Path -LiteralPath "$out/preview_receipt.bin")) { $ok = $false }
else { Get-FileHash -LiteralPath "$out/preview_receipt.bin" -Algorithm SHA256 | Out-File "$out/preview_receipt.sha256.txt" }
$verdict = if ($ok) { "HYD PREVIEW DOM SCOUT INTEGRATION REAL PASS ($($cases.Count)/$($cases.Count) gates; provisional only)" } else { "HYD PREVIEW DOM SCOUT INTEGRATION CANDIDATE FAIL exit=$run" }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content $err; exit 1 }
