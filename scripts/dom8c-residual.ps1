param([Parameter(Mandatory=$true)][string]$GodotExe)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize MSVC Developer PowerShell first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'DOM8C RESIDUAL FAIL tracked source is not clean' }
$root = $PWD.Path
$godot = (Resolve-Path $GodotExe).Path
$out = Join-Path $root ("worlds/scout_certifications/dom8c_residual_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Get-FileHash $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Write-Host "EVIDENCE=$out"
# Affected boundary/mouth/retained/continuous/level contracts plus the
# finite-rim, irregular cut and pinned catalogue focals.
$tests = @(
    @{Name='boundary'; File='test_boundary.cpp'; Marker='DOM4A PASS'},
    @{Name='mouth'; File='test_mouth.cpp'; Marker='DOM4B PASS'},
    @{Name='level'; File='test_dom8_spill_level.cpp'; Marker='DOM8C LEVEL PASS'},
    @{Name='retained'; File='test_dom8_spill_retained.cpp'; Marker='DOM8C RETAINED WITNESS PASS'},
    @{Name='continuous'; File='test_dom8_spill_continuous.cpp'; Marker='DOM8C CONTINUOUS TRACE PASS'},
    @{Name='closure'; File='test_dom8_spill_closure.cpp'; Marker='DOM8C CLOSURE CORE PASS'},
    @{Name='cut'; File='test_dom8_spill_cut.cpp'; Marker='DOM8C IRREGULAR LOWER CUT PASS'},
    @{Name='catalogue'; File='test_dom8_spill_catalogue.cpp'; Marker='DOM8C PINNED CATALOGUE PASS'}
)
Push-Location $out
try {
    foreach ($test in $tests) {
        $name = $test.Name
        $ErrorActionPreference = 'Continue'
        $extra = @()
        if ($name -eq 'catalogue') { $extra = @("/I$root\third_party\nlohmann-json\single_include",'bcrypt.lib') }
        & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$($test.File)" "/Fe:$name.exe" @extra *> "$name.build.log"
        $build = $LASTEXITCODE
        if ($build -ne 0) { Get-Content "$name.build.log" -Tail 80; throw "DOM8C RESIDUAL CORE FAIL $name compile=$build" }
        & ".\$name.exe" *> "$name.log"
        $run = $LASTEXITCODE
        Get-Content "$name.log"
        if ($run -ne 0 -or -not (Select-String -Path "$name.log" -Pattern ('^'+[regex]::Escape($test.Marker)+'\s*$') -Quiet)) { throw "DOM8C RESIDUAL CORE FAIL $name exit=$run" }
        Get-FileHash ".\$name.exe" -Algorithm SHA256 | Out-File "$name.exe.sha256.txt"
    }
} catch {
    $_.Exception.Message | Set-Content verdict.txt
    throw
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
Write-Host 'DOM8C RESIDUAL CORE FULL PASS (8/8)'
'DOM8C RESIDUAL CORE FULL PASS (8/8)' | Set-Content "$out/core_verdict.txt"
# New Native bindings: exactly one incremental build after the Core gates.
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; "DOM8C RESIDUAL FAIL native=$build" | Set-Content "$out/verdict.txt"; exit 1 }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_residual.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','PINNED_CATALOGUE','PINNED_SEARCH','CATALOGUE_INJECTION_REJECTED','OPEN_CUT_NOT_EXCLUDED','CONTRADICTORY_BYTE_REJECTED','BYTE_DRAIN','GENERATION_ONLY_STALE','REAL_UNAVAILABLE','NO_STOCK_OR_EDIT','RESIDUAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
$verdict = if ($ok) { "DOM8C RESIDUAL CANDIDATE REAL FULL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C RESIDUAL CANDIDATE FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
