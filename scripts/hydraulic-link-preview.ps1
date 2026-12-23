param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_preview_integration_20261223_174505_924"
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_link_preview_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path

$base = 'dd981f631d5be87b317a90ef8fe21934612f354e'
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior delivery 1 source' }
AssertMarker 'verdict.txt' '^HYD PREVIEW DOM SCOUT INTEGRATION REAL PASS \(15/15 gates; provisional only\)\s*$'
AssertMarker 'reuse_verdict.txt' '^HYD PREVIEW R5 ENGINE NATIVE AND MOTION EVIDENCE REUSED PASS'
AssertMarker 'runtime.log' '^HYD_PREVIEW RECEIPT_CAPTURE PASS\s*$'
AssertMarker 'runtime.log' '^HYD_PREVIEW EDIT_INVALIDATES_PREVIEW PASS\s*$'
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine extension_api.json godot/scripts/scout_native_backend.gd godot/scripts/hydraulics/geometry_query.gd godot/scripts/hydraulics/hybrid_scout_job.gd godot/scripts/hydraulics/scout_collider_swept_guard.gd godot/scripts/hydraulics/scout_ordered_motion.gd)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Engine or R5 motion inputs changed; no reuse' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine.txt')) -or
    (Get-FileHash -LiteralPath (Join-Path $prior 'preview_receipt.bin') -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'preview_receipt.sha256.txt'))) { throw 'Engine or delivery 1 observation differs from receipt' }
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
$prior | Set-Content "$out/reuse_delivery1.txt"
'HYD LINK DELIVERY 1 AND ENGINE EVIDENCE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_preview_link.cpp" /Fe:link.exe *> link.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content link.build.log -Tail 80; throw 'HYD LINK CORE compile failed' }
    & .\link.exe *> link.log
    $run = $LASTEXITCODE
    Get-Content link.log
    if ($run -ne 0 -or -not (Select-String -LiteralPath link.log -Pattern '^HYD LINK CORE PASS\s*$' -Quiet)) { throw 'HYD LINK CORE failed' }
    Get-FileHash .\link.exe -Algorithm SHA256 | Out-File link.exe.sha256.txt
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
'HYD LINK CORE FULL PASS (1/1)' | Tee-Object -FilePath "$out/core_verdict.txt"
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD LINK NATIVE FAIL exit=$build" }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
Write-Host 'HYD LINK NATIVE INCREMENTAL BUILD PASS'
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_LINK_RECEIPT = Join-Path $out "link_receipt.bin"
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_hydraulic_link_preview.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(420000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Remove-Item Env:HYD_LINK_RECEIPT -ErrorAction SilentlyContinue
Get-Content $log | Where-Object { $_ -match 'HYD_LINK|CLOSE|SAVE' }
$cases = @('A1','DEFAULT_DISABLED','LINK_DEFAULT_DISABLED','SINGLE_OWNER','REAL_JOIN','OBSERVED_PROFILES','ACTUAL_APERTURE_AND_LENGTH','ISOLATED_SINGLE_LINK','FILL_AND_IDEMPOTENCE','OVERFLOW_RATE_AND_PACKET','DELAYED_ARRIVAL','CONSERVATION_AND_SATURATION','EXPLICIT_RETIRE','RECEIPT_CAPTURE','EDIT_FREEZES_IN_FLIGHT','NO_AUTHORITY','FINAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^HYD_LINK_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^HYD_LINK '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
if (-not (Test-Path -LiteralPath "$out/link_receipt.bin")) { $ok = $false }
else { Get-FileHash -LiteralPath "$out/link_receipt.bin" -Algorithm SHA256 | Out-File "$out/link_receipt.sha256.txt" }
$verdict = if ($ok) { "HYD LINK PREVIEW REAL PASS ($($cases.Count)/$($cases.Count) gates; isolated experimental only)" } else { "HYD LINK PREVIEW CANDIDATE FAIL exit=$run" }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content $err; exit 1 }
