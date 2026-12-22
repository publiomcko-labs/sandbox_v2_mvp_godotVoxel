param([Parameter(Mandatory=$true)][string]$GodotExe)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$out = Join-Path $PWD ("worlds/scout_certifications/dom8c_real_integration_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Write-Host "EVIDENCE=$out"
$godot = (Resolve-Path $GodotExe).Path
Get-FileHash $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
$root = $PWD.Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize MSVC Developer PowerShell first.' }
# Compile only the new retained-witness focal before spending a Native build.
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_dom8_spill_retained.cpp" /Fe:dom8c_retained.exe *> core_build.log
    $coreBuild = $LASTEXITCODE
    if ($coreBuild -ne 0) { Get-Content core_build.log -Tail 80; throw "DOM8C CORE FAIL compile=$coreBuild" }
    & .\dom8c_retained.exe *> core.log
    $coreRun = $LASTEXITCODE
    Get-Content core.log
    if ($coreRun -ne 0 -or -not (Select-String -Path core.log -SimpleMatch 'DOM8C RETAINED WITNESS PASS' -Quiet)) { throw "DOM8C CORE FAIL exit=$coreRun" }
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
Write-Host "DOM8C CORE FULL PASS (1/1)"
# New Native bindings require an incremental build; do not reuse the pre-DOM8C DLL.
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; Write-Host "P_TRAJECTORY_MATRIX FAIL native=$build"; exit 1 }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_real_integration.gd') -WorkingDirectory $PWD.Path -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|H3_DOM_|CLOSE|SAVE' }
$ok = $run -eq 0 -and (Select-String -Path $log -SimpleMatch 'P_TRAJECTORY_MATRIX PASS' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','EMPTY_EPOCH_GATE','CURSOR_CANCEL','CURSOR_ORPHAN','CURSOR_TIMEOUT','EMPTY_STOCK','STORAGE_CONTROL','STORAGE_STOP_CONSUME','STOCK_AND_NO_SOURCE','REAL_EDIT','STALE_REJECTED','STALE_STOCK','DRAIN')) {
    $ok = $ok -and (Select-String -Path $log -Pattern ("^P_TRAJECTORY " + [regex]::Escape($case) + " PASS\s*$") -Quiet)
}
$verdict = if ($ok) { 'P_TRAJECTORY_MATRIX PASS candidate' } else { "P_TRAJECTORY_MATRIX FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if ($ok) { Write-Host "DOM8C REAL INTEGRATION FULL PASS (20/20 gates)" }
if (-not $ok) { Get-Content $err; exit 1 }
