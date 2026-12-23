param([Parameter(Mandatory=$true)][string]$GodotExe, [string]$ReuseEvidence)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize MSVC Developer PowerShell first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'DOM8C BASIN ROUTE FAIL tracked source is not clean' }
$root = $PWD.Path
$godot = (Resolve-Path $GodotExe).Path
$out = Join-Path $root ("worlds/scout_certifications/dom8c_basin_route_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Get-FileHash $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Write-Host "EVIDENCE=$out"
# Recover only the affected dispatch contract; the earlier chronological
# focal can be reused against its exact owner receipt and unchanged inputs.
$tests = @()
if ($ReuseEvidence) {
    $prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
    $receiptHead = '225119181fc236ac6e1419b75704cd0e490ea225'
    $required = @('source.txt','engine.txt','dll.txt','basin_route.build.log','basin_route.log','basin_route.exe','basin_route.exe.sha256.txt','core_verdict.txt','native_build.log','runtime.log','runtime.stderr.log','verdict.txt')
    foreach ($file in $required) {
        if (-not (Test-Path -LiteralPath (Join-Path $prior $file) -PathType Leaf)) { throw "DOM8C BASIN ROUTE REUSE FAIL missing $file" }
    }
    $source = @(Get-Content -LiteralPath (Join-Path $prior 'source.txt'))
    if ($source.Count -lt 1 -or $source[0].Trim() -ne $receiptHead -or @($source | Select-Object -Skip 1 | Where-Object { $_.Trim() -and $_ -notmatch '^\?\?' }).Count -ne 0) {
        throw 'DOM8C BASIN ROUTE REUSE FAIL source'
    }
    & git merge-base --is-ancestor $receiptHead HEAD
    if ($LASTEXITCODE -ne 0) { throw 'DOM8C BASIN ROUTE REUSE FAIL ancestry' }
    $changes = @(git diff --name-only $receiptHead HEAD)
    if ($LASTEXITCODE -ne 0) { throw 'DOM8C BASIN ROUTE REUSE FAIL comparison' }
    # Neither v3_world_session.cpp nor spill_independent_basin.hpp is an
    # input of the original standalone spill_continuous_trace focal.
    $allowed = @('native/src/clean_hydraulics/spill_independent_basin.hpp','native/src/v3_world_session.cpp','godot/scripts/hydraulics/spill_assessment_driver.gd','godot/tests/test_dom8c_basin_route.gd','tests/clean_hydraulics/test_dom8_spill_basin_dispatch.cpp','scripts/dom8c-basin-route.ps1','docs/CLEAN_HYDRAULICS_HANDOFF.md')
    if (@($changes | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'DOM8C BASIN ROUTE REUSE FAIL changes outside recovery' }
    function Assert-ReceiptHash([string]$receipt,[string]$target) {
        $hashes = [regex]::Matches((Get-Content -Raw -LiteralPath $receipt),'(?i)\b[0-9a-f]{64}\b')
        if ($hashes.Count -ne 1 -or (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $hashes[0].Value) {
            throw "DOM8C BASIN ROUTE REUSE FAIL hash $target"
        }
    }
    Assert-ReceiptHash (Join-Path $prior 'engine.txt') $godot
    Assert-ReceiptHash (Join-Path $prior 'basin_route.exe.sha256.txt') (Join-Path $prior 'basin_route.exe')
    if (-not (Select-String -LiteralPath (Join-Path $prior 'basin_route.log') -Pattern '^DOM8C BASIN ROUTE CORE PASS\s*$' -Quiet) -or
        -not (Select-String -LiteralPath (Join-Path $prior 'core_verdict.txt') -Pattern '^DOM8C BASIN ROUTE CORE FULL PASS \(1/1\)\s*$' -Quiet) -or
        -not (Select-String -LiteralPath (Join-Path $prior 'runtime.log') -SimpleMatch 'P_TRAJECTORY OPEN_SOURCE_NOT_OWNER FAIL' -Quiet) -or
        -not (Select-String -LiteralPath (Join-Path $prior 'runtime.log') -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -or
        -not (Select-String -LiteralPath (Join-Path $prior 'verdict.txt') -Pattern '^DOM8C BASIN ROUTE CANDIDATE FAIL exit=0\s*$' -Quiet)) {
        throw 'DOM8C BASIN ROUTE REUSE FAIL previous verdict'
    }
    foreach ($case in @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE')) {
        if (-not (Select-String -LiteralPath (Join-Path $prior 'runtime.log') -Pattern ('^P_TRAJECTORY '+$case+' PASS\s*$') -Quiet)) { throw "DOM8C BASIN ROUTE REUSE FAIL $case" }
    }
    "original_source=$receiptHead" | Set-Content "$out/reuse.txt"
    "original_evidence=$prior" | Add-Content "$out/reuse.txt"
    foreach ($file in $required) { "$((Get-FileHash -LiteralPath (Join-Path $prior $file) -Algorithm SHA256).Hash)  $file" | Add-Content "$out/reuse.txt" }
    Write-Host 'DOM8C BASIN ROUTE CORE REUSED PASS (1/1; original owner receipt)'
} else {
    $tests += @{Name='basin_route'; File='test_dom8_spill_basin_route.cpp'; Marker='DOM8C BASIN ROUTE CORE PASS'}
}
$tests += @{Name='basin_dispatch'; File='test_dom8_spill_basin_dispatch.cpp'; Marker='DOM8C BASIN DISPATCH CORE PASS'}
Push-Location $out
try {
    foreach ($test in $tests) {
        $name = $test.Name
        $ErrorActionPreference = 'Continue'
        & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$($test.File)" "/Fe:$name.exe" *> "$name.build.log"
        $build = $LASTEXITCODE
        if ($build -ne 0) { Get-Content "$name.build.log" -Tail 80; throw "DOM8C BASIN ROUTE CORE FAIL $name compile=$build" }
        & ".\$name.exe" *> "$name.log"
        $run = $LASTEXITCODE
        Get-Content "$name.log"
        if ($run -ne 0 -or -not (Select-String -Path "$name.log" -Pattern ('^'+[regex]::Escape($test.Marker)+'\s*$') -Quiet)) { throw "DOM8C BASIN ROUTE CORE FAIL $name exit=$run" }
        Get-FileHash ".\$name.exe" -Algorithm SHA256 | Out-File "$name.exe.sha256.txt"
    }
} catch {
    $_.Exception.Message | Set-Content verdict.txt
    throw
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
Write-Host 'DOM8C BASIN ROUTE CORE FULL PASS (2/2)'
'DOM8C BASIN ROUTE CORE FULL PASS (2/2)' | Set-Content "$out/core_verdict.txt"
# New Native bindings: exactly one incremental build after the Core gates.
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; "DOM8C BASIN ROUTE FAIL native=$build" | Set-Content "$out/verdict.txt"; exit 1 }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_basin_route.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','OPEN_SOURCE_NOT_OWNER','SOURCE_DRAIN','ACTUAL_CONTACT_REST','NATIVE_BASIN_ROUTE','INDEPENDENT_REST_AGREEMENT','NO_AUTHORITY','BASIN_LEASE_DRAIN','FINAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
$verdict = if ($ok) { "DOM8C BASIN ROUTE CANDIDATE REAL FULL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C BASIN ROUTE CANDIDATE FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
