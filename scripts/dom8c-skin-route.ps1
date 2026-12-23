param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\dom8c_raw_route_20261223_134741_919"
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/dom8c_skin_route_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = 'b7f6a0f844ea5cfbdf88813d09854aab23789aff'
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior candidate source' }
AssertMarker 'build_verdict.txt' '^DOM8C RAW ENGINE BUILD PASS\s*$'
AssertMarker 'core_verdict.txt' '^DOM8C CERTIFICATE ROUTE CORE FULL PASS \(1/1\)\s*$'
AssertMarker 'raw_engine.log' '^DOM8C RAW ENGINE FOCAL PASS\s*$'
AssertMarker 'verdict.txt' '^DOM8C RAW ROUTE CANDIDATE FAIL exit=0\s*$'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
AssertMarker 'runtime.log' '^P_TRAJECTORY RAW_APPLIED_PREFLIGHT_POSTCHECK PASS\s*$'
AssertMarker 'runtime.log' '^P_TRAJECTORY RAW_NO_APPLIED_PENETRATION PASS\s*$'
AssertMarker 'runtime.log' '^P_TRAJECTORY RAW_CONTROLLER stop=INCONCLUSIVE pre=68 post=68 rejected=25 replans=5'
AssertMarker 'runtime.log' '^P_TRAJECTORY FINAL_DRAIN PASS\s*$'
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine native extension_api.json tests/clean_hydraulics/test_dom8_ordered_certificate.cpp)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Native or engine inputs changed; no reuse' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
$dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine_after.txt')) -or
    (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'dll.txt'))) { throw 'Actual engine or DLL differs from owner receipt' }
if ((Get-FileHash -LiteralPath (Join-Path $prior 'certificate.exe') -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'certificate.exe.sha256.txt'))) { throw 'Prior Core binary differs' }
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$prior | Set-Content "$out/reuse_engine_native.txt"
'DOM8C SKIN PREVIOUS RAW NEGATIVE CONTROLS REUSED PASS' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Write-Host 'DOM8C SKIN ENGINE AND NATIVE DLL REUSED PASS (no build)'
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_dom8_skin_proxy.cpp" /Fe:skin.exe *> skin.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content skin.build.log -Tail 80; throw 'DOM8C SKIN PROXY CORE compile failed' }
    & .\skin.exe *> skin.log
    $run = $LASTEXITCODE
    Get-Content skin.log
    if ($run -ne 0 -or -not (Select-String -LiteralPath skin.log -Pattern '^DOM8C SKIN PROXY CORE PASS\s*$' -Quiet)) { throw 'DOM8C SKIN PROXY CORE failed' }
    Get-FileHash .\skin.exe -Algorithm SHA256 | Out-File skin.exe.sha256.txt
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
'DOM8C SKIN CORE FULL PASS (1/1)' | Set-Content "$out/core_verdict.txt"
Write-Host 'DOM8C SKIN CORE FULL PASS (1/1)'
$focalLog = Join-Path $out 'skin_engine.log'
$focalErr = Join-Path $out 'skin_engine.stderr.log'
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_dom8c_skin_engine.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'DOM8C SKIN PROXY ENGINE FOCAL TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^DOM8C SKIN PROXY ENGINE FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'DOM8C SKIN PROXY ENGINE FOCAL FAIL' }
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_DOM8C_CURVED_REPLAY = Join-Path $out "geometry_replay.json"
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_skin_route.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Remove-Item Env:HYD_DOM8C_CURVED_REPLAY -ErrorAction SilentlyContinue
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','ACTUAL_REST','COLLIDER_ALL_STEPS','STRICT_FREE_PREFIX','CONTACT_NOT_CLEAR','ORDERED_ALL_STEPS','RECOVERY_LEDGER_OWNED','ORDERED_C5_CLASSIFICATION','NATIVE_ROUTE_DEPENDENCIES','FAIL_CLOSED_ROUTE_GEOMETRY','PHYSICAL_PIECE_PARTITION','PHYSICAL_PENETRATION_FAIL_CLOSED','GEOMETRY_REPLAY_CAPTURE','RAW_APPLIED_PREFLIGHT_POSTCHECK','RAW_NO_APPLIED_PENETRATION','SKIN_PROXY_ALL_STEPS','CERTIFICATE_CANCEL_DRAIN','NO_AUTHORITY','FINAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
if (-not (Test-Path -LiteralPath "$out/geometry_replay.json")) { $ok=$false }
else { Get-FileHash -LiteralPath "$out/geometry_replay.json" -Algorithm SHA256 | Out-File "$out/geometry_replay.sha256.txt" }
$verdict = if ($ok) { "DOM8C SKIN ROUTE PIPELINE REAL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C SKIN ROUTE CANDIDATE FAIL exit=$run" }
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
