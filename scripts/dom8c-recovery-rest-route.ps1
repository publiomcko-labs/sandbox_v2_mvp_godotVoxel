param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\dom8c_skin_route_20261223_164027_333"
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/dom8c_recovery_rest_route_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = '5e6de164173b29d733c4e6950c9fe3ac08ae126c'
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior candidate source' }
AssertMarker 'reuse_verdict.txt' '^DOM8C SKIN PREVIOUS RAW NEGATIVE CONTROLS REUSED PASS\s*$'
AssertMarker 'core_verdict.txt' '^DOM8C SKIN CORE FULL PASS \(1/1\)\s*$'
AssertMarker 'skin_engine.log' '^DOM8C SKIN PROXY ENGINE FOCAL PASS\s*$'
AssertMarker 'verdict.txt' '^DOM8C SKIN ROUTE CANDIDATE FAIL exit=0\s*$'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
AssertMarker 'runtime.log' '^P_TRAJECTORY RAW_NO_APPLIED_PENETRATION PASS\s*$'
AssertMarker 'runtime.log' '^P_TRAJECTORY SKIN_PROXY_ALL_STEPS PASS\s*$'
AssertMarker 'runtime.log' '^P_TRAJECTORY DOM8C_PHYSICAL_ROUTE kind_order=recovery,cast,applied count=\(5332, 1430, 1430\) blocked=\(0, 0, 0\) free=\(5332, 1430, 1430\)'
AssertMarker 'runtime.log' 'ORDERED_LEDGER_LIMIT'
AssertMarker 'runtime.log' '^P_TRAJECTORY FINAL_DRAIN PASS\s*$'
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine native extension_api.json tests/clean_hydraulics/test_dom8_ordered_certificate.cpp tests/clean_hydraulics/test_dom8_skin_proxy.cpp)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Native or engine inputs changed; no reuse' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
$dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine.txt')) -or
    (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'dll.txt'))) { throw 'Actual engine or DLL differs from owner receipt' }
if ((Get-FileHash -LiteralPath (Join-Path $prior 'skin.exe') -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'skin.exe.sha256.txt'))) { throw 'Prior Core binary differs' }
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$prior | Set-Content "$out/reuse_engine_native.txt"
'DOM8C RECOVERY REST SKIN EVIDENCE REUSED PASS' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Write-Host 'DOM8C RECOVERY REST ENGINE, NATIVE DLL, CORE REUSED PASS (no build)'
$focalLog = Join-Path $out 'recovery_rest_controls.log'
$focalErr = Join-Path $out 'recovery_rest_controls.stderr.log'
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_dom8c_recovery_rest_controls.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'DOM8C RECOVERY REST CONTROLS TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^DOM8C RECOVERY REST CONTROLS PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'DOM8C RECOVERY REST CONTROLS FAIL' }
$focalLog = Join-Path $out 'recovery_rest_engine.log'
$focalErr = Join-Path $out 'recovery_rest_engine.stderr.log'
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_dom8c_recovery_rest_engine.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'DOM8C RECOVERY REST ENGINE FOCAL TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^DOM8C RECOVERY REST ENGINE FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'DOM8C RECOVERY REST ENGINE FOCAL FAIL' }
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_DOM8C_CURVED_REPLAY = Join-Path $out "geometry_replay.json"
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_recovery_rest_route.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Remove-Item Env:HYD_DOM8C_CURVED_REPLAY -ErrorAction SilentlyContinue
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','ACTUAL_REST','COLLIDER_ALL_STEPS','STRICT_FREE_PREFIX','CONTACT_NOT_CLEAR','ORDERED_ALL_STEPS','RECOVERY_LEDGER_OWNED','ORDERED_C5_CLASSIFICATION','NATIVE_ROUTE_DEPENDENCIES','FAIL_CLOSED_ROUTE_GEOMETRY','PHYSICAL_PIECE_PARTITION','PHYSICAL_PENETRATION_FAIL_CLOSED','GEOMETRY_REPLAY_CAPTURE','RAW_APPLIED_PREFLIGHT_POSTCHECK','RAW_NO_APPLIED_PENETRATION','SKIN_PROXY_ALL_STEPS','OWNED_RECOVERY_REST','PRE_CANCEL_DRAIN','CERTIFICATE_CANCEL_DRAIN','NO_AUTHORITY','FINAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
if (-not (Test-Path -LiteralPath "$out/geometry_replay.json")) { $ok=$false }
else { Get-FileHash -LiteralPath "$out/geometry_replay.json" -Algorithm SHA256 | Out-File "$out/geometry_replay.sha256.txt" }
$verdict = if ($ok) { "DOM8C RECOVERY REST ROUTE PIPELINE REAL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C RECOVERY REST ROUTE CANDIDATE FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err }

# A pipeline receipt does not certify unresolved physical movement.
if ($ok -and (Select-String -LiteralPath $log -Pattern '^P_TRAJECTORY FULL_ROUTE_GEOMETRY PASS\s*$' -Quiet)) {
    'DOM8C FULL ROUTE GEOMETRY PASS (observational only)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
} else {
    'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (closure still blocked)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
}

if (-not $ok) { exit 1 }
