param([Parameter(Mandatory=$true)][string]$GodotExe)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize MSVC Developer PowerShell first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'DOM8C CLOSURE FAIL tracked source is not clean' }
$root = $PWD.Path
$godot = (Resolve-Path $GodotExe).Path
$out = Join-Path $root ("worlds/scout_certifications/dom8c_closure_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Get-FileHash $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Write-Host "EVIDENCE=$out"
# Only the two affected trace/closure focals. Do not rerun the previously
# approved retained-witness, DOM8B or original 20/20 real scenario.
$tests = @(
    @{Name='continuous'; File='test_dom8_spill_continuous.cpp'; Marker='DOM8C CONTINUOUS TRACE PASS'},
    @{Name='closure'; File='test_dom8_spill_closure.cpp'; Marker='DOM8C CLOSURE CORE PASS'}
)
Push-Location $out
try {
    foreach ($test in $tests) {
        $name = $test.Name
        $ErrorActionPreference = 'Continue'
        & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$($test.File)" "/Fe:$name.exe" *> "$name.build.log"
        $build = $LASTEXITCODE
        if ($build -ne 0) { Get-Content "$name.build.log" -Tail 80; throw "DOM8C CLOSURE CORE FAIL $name compile=$build" }
        & ".\$name.exe" *> "$name.log"
        $run = $LASTEXITCODE
        Get-Content "$name.log"
        if ($run -ne 0 -or -not (Select-String -Path "$name.log" -Pattern ('^'+[regex]::Escape($test.Marker)+'\s*$') -Quiet)) { throw "DOM8C CLOSURE CORE FAIL $name exit=$run" }
        Get-FileHash ".\$name.exe" -Algorithm SHA256 | Out-File "$name.exe.sha256.txt"
    }
} catch {
    $_.Exception.Message | Set-Content verdict.txt
    throw
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
Write-Host 'DOM8C CLOSURE CORE FULL PASS (2/2)'
'DOM8C CLOSURE CORE FULL PASS (2/2)' | Set-Content "$out/core_verdict.txt"
# New Native bindings: exactly one incremental build after the Core gates.
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; "DOM8C CLOSURE FAIL native=$build" | Set-Content "$out/verdict.txt"; exit 1 }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_closure.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','COMPONENT_ORDER','LEASE_DRAIN','EARLIER_UNKNOWN','DECLARATION_STALE','CONTINUOUS_REAL','TRACE_RETIRE','OPEN_NOT_EXCLUDED','NATURAL_STORAGE','PROGRESSIVE_BOUND','NO_STOCK_OR_PUBLICATION','EDIT_DURING_PROOF','CLOSURE_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
$verdict = if ($ok) { "DOM8C CLOSURE CANDIDATE REAL FULL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C CLOSURE CANDIDATE FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
