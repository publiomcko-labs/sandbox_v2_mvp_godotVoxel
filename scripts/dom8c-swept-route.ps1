param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEngineEvidence = ".\worlds\scout_certifications\dom8c_collider_engine_20261223_084307_721"
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/dom8c_swept_route_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEngineEvidence).Path
$base = 'e1ffd0b9fad59309766a9ecbb3374d3c8984d418'
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base -or
    -not (Select-String -LiteralPath (Join-Path $prior 'build_verdict.txt') -Pattern '^DOM8C ENGINE BUILD PASS\s*$' -Quiet) -or
    -not (Select-String -LiteralPath (Join-Path $prior 'verdict.txt') -Pattern '^DOM8C COLLIDER ENGINE CANDIDATE REAL FULL PASS \(15/15 gates\)\s*$' -Quiet)) { throw 'Previous engine receipt not authenticated' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Engine receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine/geo7 extension_api.json)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Engine inputs changed; no reuse' }
$receipt = [regex]::Matches((Get-Content -Raw -LiteralPath (Join-Path $prior 'engine_after.txt')),'(?i)\b[0-9a-f]{64}\b')
if ($receipt.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $receipt[0].Value.ToUpperInvariant()) { throw 'Engine binary differs from owner receipt' }
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
$prior | Set-Content "$out/reuse_engine.txt"
Write-Host 'DOM8C SWEPT ENGINE REUSED PASS (authenticated prior 15/15; no engine build)'
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_dom8_scout_swept_observation.cpp" /Fe:swept.exe *> swept.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content swept.build.log -Tail 80; throw 'DOM8C SWEPT CORE compile failed' }
    & .\swept.exe *> swept.log
    $run = $LASTEXITCODE
    Get-Content swept.log
    if ($run -ne 0 -or -not (Select-String -LiteralPath swept.log -Pattern '^DOM8C SWEPT OBSERVATION CORE PASS\s*$' -Quiet)) { throw 'DOM8C SWEPT CORE failed' }
    Get-FileHash .\swept.exe -Algorithm SHA256 | Out-File swept.exe.sha256.txt
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
'DOM8C SWEPT ROUTE CORE FULL PASS (1/1)' | Set-Content "$out/core_verdict.txt"
Write-Host 'DOM8C SWEPT ROUTE CORE FULL PASS (1/1)'
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "DOM8C SWEPT NATIVE FAIL exit=$build" }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
Write-Host 'DOM8C SWEPT NATIVE BUILD PASS'
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_swept_route.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','ACTUAL_REST','COLLIDER_ALL_STEPS','STRICT_FREE_PREFIX','CONTACT_NOT_CLEAR','NO_AUTHORITY','FINAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
$verdict = if ($ok) { "DOM8C SWEPT ROUTE CANDIDATE REAL FULL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C SWEPT ROUTE CANDIDATE FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
