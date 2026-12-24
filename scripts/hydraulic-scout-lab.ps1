param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_procedural_preview_20261223_200958_061",
    [int]$WorldSeed = 20261119,
    [string]$ReuseLabEvidence = ".\worlds\scout_certifications\hydraulic_scout_lab_20261223_204034_278",
    [string]$ReuseContactEvidence = ".\worlds\scout_certifications\hydraulic_scout_lab_20261223_211301_844",
    [string]$ReuseProfileEvidence = ""
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if ((-not $ReuseProfileEvidence -or -not $ReuseContactEvidence) -and (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue))) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = '8fd266a9b0ef753c80d5c832f89a06042520fd3f'
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base) { throw 'Wrong prior procedural epoch source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Prior receipt is not ancestral' }
$allowed = @(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/hydraulics/hybrid_scout_job.gd',
    'godot/scripts/hydraulics/domain_incremental_observer.gd',
    'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
    'godot/scripts/hydraulics/hydraulic_procedural_request.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/scripts/v3_runtime.gd',
    'godot/scripts/scout_native_backend.gd',
    'godot/tests/test_hydraulic_scout_lab_contact.gd',
    'godot/tests/test_hydraulic_scout_lab_dynamics.gd',
    'tests/clean_hydraulics/test_hydraulic_scout_lab_contact.cpp',
    'native/src/clean_hydraulics/incremental_probe.hpp',
    'native/src/clean_hydraulics/demand.hpp',
    'native/src/clean_hydraulics/adaptive.hpp',
    'native/src/clean_hydraulics/capacity.hpp',
    'native/src/clean_hydraulics/boundary.hpp',
    'native/src/clean_hydraulics/mouth.hpp',
    'godot/scripts/hydraulics/hydraulic_lab_rim.gd',
    'native/src/domain_snapshot_probe.cpp',
    'native/src/domain_snapshot_probe.hpp',
    'scripts/hydraulic-scout-lab.ps1',
    'tests/clean_hydraulics/test_hydraulic_scout_lab_cells.cpp',
    'native/src/clean_hydraulics/preview_capacity.hpp',
    'native/src/clean_hydraulics/surface_basin.hpp',
    'native/src/clean_hydraulics/implicit_basin.hpp',
    'native/src/clean_hydraulics/implicit_basin_geometry.hpp',
    'tests/clean_hydraulics/test_hydraulic_implicit_basin.cpp',
    'scripts/hydraulic-implicit-core.ps1',
    'native/src/clean_hydraulics/implicit_basin_view.hpp',
    'godot/scripts/hydraulics/hydraulic_implicit_view.gd',
    'tests/clean_hydraulics/test_hydraulic_implicit_view.cpp',
    'godot/tests/test_hydraulic_implicit_lab.gd',
    'scripts/hydraulic-implicit-lab.ps1',
    'native/src/clean_hydraulics/spill_level.hpp',
    'native/src/hydraulic_preview_binding.hpp',
    'godot/scripts/hydraulics/hydraulic_preview_visual.gd',
    'tests/clean_hydraulics/test_hydraulic_scout_lab_profile.cpp'
)
$diff = @(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unreviewed input changes; cannot reuse engine or prior receipts.' }
function AssertMarker([string]$file,[string]$pattern) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $file) -Pattern $pattern -Quiet)) { throw "Prior receipt missing $file : $pattern" }
}
AssertMarker 'reuse_verdict.txt' '^HYD PROC DELIVERY 3 AND ENGINE EVIDENCE REUSED PASS'
AssertMarker 'epoch_core_verdict.txt' '^HYD PROC EPOCH CORE FULL PASS \(2/2\)\s*$'
AssertMarker 'native_verdict.txt' '^HYD PROC NATIVE INCREMENTAL BUILD PASS\s*$'
AssertMarker 'runtime.log' '^HYD_PROC WORLD_NORMAL PASS .*fixture=0'
AssertMarker 'runtime.log' '^HYD_PROC EPOCH .*"prepared": true'
AssertMarker 'runtime.log' '^HYD_PROC SOURCE_RENDER PASS '
AssertMarker 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
AssertMarker 'verdict.txt' '^HYD PROC NORMAL WORLD SOURCE REAL PASS'
AssertMarker 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
if (Select-String -LiteralPath (Join-Path $prior 'runtime.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior procedural runtime errors' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'engine.txt'))) { throw 'Engine differs from prior procedural epoch receipt' }
$out = Join-Path $root ("worlds/scout_certifications/hydraulic_scout_lab_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
$prior | Set-Content "$out/reuse_procedural.txt"
'HYD LAB PROCEDURAL EPOCH AND ENGINE REUSED PASS (no engine build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
$script = 'res://scripts/hydraulics/hydraulic_scout_lab.gd'
if ($ReuseContactEvidence) {
    $contact = (Resolve-Path -LiteralPath $ReuseContactEvidence).Path
    $contactBase = '2c770b8770818addf9f36a9e29375e281e1ae350'
    if ((Get-Content -LiteralPath (Join-Path $contact 'source.txt') -First 1).Trim() -ne $contactBase) { throw 'Wrong contact source receipt' }
    git merge-base --is-ancestor $contactBase HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Contact receipt not ancestral' }
    $contactAllowed = @(
        'docs/CLEAN_HYDRAULICS_HANDOFF.md',
        'godot/scripts/scout_native_backend.gd',
        'godot/scripts/hydraulics/hybrid_scout_job.gd',
        'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
        'godot/tests/test_hydraulic_scout_lab_dynamics.gd',
        'scripts/hydraulic-scout-lab.ps1',
        'native/src/clean_hydraulics/incremental_probe.hpp',
        'native/src/clean_hydraulics/demand.hpp',
    'native/src/clean_hydraulics/adaptive.hpp',
    'native/src/clean_hydraulics/capacity.hpp',
    'native/src/clean_hydraulics/boundary.hpp',
    'native/src/clean_hydraulics/mouth.hpp',
        'godot/scripts/hydraulics/hydraulic_lab_rim.gd',
        'native/src/clean_hydraulics/preview_capacity.hpp',
    'native/src/clean_hydraulics/surface_basin.hpp',
    'native/src/clean_hydraulics/implicit_basin.hpp',
    'native/src/clean_hydraulics/implicit_basin_geometry.hpp',
    'tests/clean_hydraulics/test_hydraulic_implicit_basin.cpp',
    'scripts/hydraulic-implicit-core.ps1',
    'native/src/clean_hydraulics/implicit_basin_view.hpp',
    'godot/scripts/hydraulics/hydraulic_implicit_view.gd',
    'tests/clean_hydraulics/test_hydraulic_implicit_view.cpp',
    'godot/tests/test_hydraulic_implicit_lab.gd',
    'scripts/hydraulic-implicit-lab.ps1',
        'native/src/clean_hydraulics/spill_level.hpp',
        'native/src/hydraulic_preview_binding.hpp',
        'native/src/domain_snapshot_probe.cpp',
        'native/src/domain_snapshot_probe.hpp',
        'godot/scripts/hydraulics/domain_incremental_observer.gd',
        'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
        'godot/scripts/hydraulics/hydraulic_procedural_request.gd',
        'godot/scripts/hydraulics/hydraulic_preview_visual.gd',
        'tests/clean_hydraulics/test_hydraulic_scout_lab_profile.cpp'
    )
    $contactDiff = @(git diff --name-only $contactBase HEAD)
    if ($LASTEXITCODE -ne 0 -or @($contactDiff | Where-Object { $_ -notin $contactAllowed }).Count -ne 0) { throw 'Unexpected changes; no prior engine/contact reuse' }
    function AssertContact([string]$file,[string]$pattern) {
        if (-not (Select-String -LiteralPath (Join-Path $contact $file) -Pattern $pattern -Quiet)) { throw "Contact receipt missing $file : $pattern" }
    }
    AssertContact 'reuse_verdict.txt' '^HYD LAB PROCEDURAL EPOCH AND ENGINE REUSED PASS'
    AssertContact 'lab_reuse_verdict.txt' '^HYD LAB ORIGINAL CORE VIEW ENGINE DLL REUSED PASS'
    AssertContact 'contact.log' '^HYD LAB CONTACT CORE PASS '
    AssertContact 'contact_engine.log' '^HYD LAB CONTACT ENGINE FOCAL PASS\s*$'
    AssertContact 'runtime.log' '^HYD_LAB WORLD_NORMAL PASS .*fixture=0'
    AssertContact 'runtime.log' '^HYD_LAB LAUNCH PASS '
    AssertContact 'runtime.log' '^HYD_LAB CAMERA_FREE PASS '
    AssertContact 'runtime.log' '^HYD_LAB SCOUT_MOTION_STATS .*"raw_preclear": 1611, "raw_postclear": 1611'
    AssertContact 'runtime.log' '^HYD_LAB SCOUT_RESULT .*ORDERED_LEDGER_LIMIT'
    AssertContact 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
    AssertContact 'verdict.txt' '^HYD LAB STAGE 1 INCONCLUSIVE'
    AssertContact 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
    foreach ($name in @('runtime.stderr.log','contact_engine.stderr.log')) {
        if (Select-String -LiteralPath (Join-Path $contact $name) -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw "Original contact errors in $name" }
    }
    $dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
    foreach ($item in @(
        @{ Path=$godot; Receipt='engine.txt' },
        @{ Path=(Join-Path $contact 'contact.exe'); Receipt='contact.exe.sha256.txt' }
    )) {
        if ((Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $contact $item.Receipt))) { throw "Contact hash mismatch: $($item.Path)" }
    }
    $contact | Set-Content "$out/reuse_contact.txt"
    'HYD LAB CONTACT CORE AND ENGINE EVIDENCE REUSED PASS (profile DLL requires separate receipt)' | Tee-Object -FilePath "$out/contact_reuse_verdict.txt"
} else {
    if ($ReuseLabEvidence) {
        $lab = (Resolve-Path -LiteralPath $ReuseLabEvidence).Path
        $labBase = '865a1705a4ed49d5e51ad8478670e3e2117bcce4'
        if ((Get-Content -LiteralPath (Join-Path $lab 'source.txt') -First 1).Trim() -ne $labBase) { throw 'Wrong original lab source receipt' }
        git merge-base --is-ancestor $labBase HEAD
        if ($LASTEXITCODE -ne 0) { throw 'Original lab receipt not ancestral' }
        $labAllowed = @(
            'docs/CLEAN_HYDRAULICS_HANDOFF.md',
            'godot/scripts/scout_native_backend.gd',
            'godot/scripts/hydraulics/hybrid_scout_job.gd',
            'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
            'godot/tests/test_hydraulic_scout_lab_contact.gd',
        'godot/tests/test_hydraulic_scout_lab_dynamics.gd',
            'tests/clean_hydraulics/test_hydraulic_scout_lab_contact.cpp',
            'scripts/hydraulic-scout-lab.ps1',
        'native/src/clean_hydraulics/incremental_probe.hpp',
        'native/src/clean_hydraulics/demand.hpp',
    'native/src/clean_hydraulics/adaptive.hpp',
    'native/src/clean_hydraulics/capacity.hpp',
    'native/src/clean_hydraulics/boundary.hpp',
    'native/src/clean_hydraulics/mouth.hpp',
        'godot/scripts/hydraulics/hydraulic_lab_rim.gd',
        'native/src/clean_hydraulics/preview_capacity.hpp',
    'native/src/clean_hydraulics/surface_basin.hpp',
    'native/src/clean_hydraulics/implicit_basin.hpp',
    'native/src/clean_hydraulics/implicit_basin_geometry.hpp',
    'tests/clean_hydraulics/test_hydraulic_implicit_basin.cpp',
    'scripts/hydraulic-implicit-core.ps1',
    'native/src/clean_hydraulics/implicit_basin_view.hpp',
    'godot/scripts/hydraulics/hydraulic_implicit_view.gd',
    'tests/clean_hydraulics/test_hydraulic_implicit_view.cpp',
    'godot/tests/test_hydraulic_implicit_lab.gd',
    'scripts/hydraulic-implicit-lab.ps1',
        'native/src/clean_hydraulics/spill_level.hpp',
        'native/src/hydraulic_preview_binding.hpp',
        'native/src/domain_snapshot_probe.cpp',
        'native/src/domain_snapshot_probe.hpp',
        'godot/scripts/hydraulics/domain_incremental_observer.gd',
        'godot/scripts/hydraulics/hydraulic_preview_pipeline.gd',
        'godot/scripts/hydraulics/hydraulic_procedural_request.gd',
        'godot/scripts/hydraulics/hydraulic_preview_visual.gd',
        'tests/clean_hydraulics/test_hydraulic_scout_lab_profile.cpp'
        )
        $labDiff = @(git diff --name-only $labBase HEAD)
        if ($LASTEXITCODE -ne 0 -or @($labDiff | Where-Object { $_ -notin $labAllowed }).Count -ne 0) { throw 'Unexpected lab recovery changes; no DLL reuse' }
        function AssertLab([string]$file,[string]$pattern) {
            if (-not (Select-String -LiteralPath (Join-Path $lab $file) -Pattern $pattern -Quiet)) { throw "Original lab receipt missing $file : $pattern" }
        }
        AssertLab 'reuse_verdict.txt' '^HYD LAB PROCEDURAL EPOCH AND ENGINE REUSED PASS'
        AssertLab 'core_verdict.txt' '^HYD LAB CORE FULL PASS \(2/2\)\s*$'
        AssertLab 'cells.log' '^HYD LAB CELLS CORE PASS\s*$'
        AssertLab 'retained.log' '^DOM8C RETAINED WITNESS PASS\s*$'
        AssertLab 'native_verdict.txt' '^HYD LAB NATIVE INCREMENTAL BUILD PASS\s*$'
        AssertLab 'view_focal.log' '^HYD LAB VIEW FOCAL PASS\s*$'
        AssertLab 'runtime.log' '^HYD_LAB WORLD_NORMAL PASS .*fixture=0'
        AssertLab 'runtime.log' '^HYD_LAB LAUNCH PASS '
        AssertLab 'runtime.log' '^HYD_LAB MOTION_OBSERVED PASS '
        AssertLab 'runtime.log' '^HYD_LAB CAMERA_FREE PASS '
        AssertLab 'runtime.log' '^HYD_LAB SCOUT_RESULT .*RAW_PHYSICAL_REPLAN_EXHAUSTED'
        AssertLab 'runtime.log' 'V3_RUNTIME_CLEAN_CLOSE_PASS'
        AssertLab 'verdict.txt' '^HYD LAB STAGE 1 INCONCLUSIVE'
        AssertLab 'geometry_verdict.txt' '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE'
        foreach ($name in @('runtime.stderr.log','view_focal.stderr.log')) {
            if (Select-String -LiteralPath (Join-Path $lab $name) -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw "Original lab errors in $name" }
        }
        $dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
        foreach ($item in @(
            @{ Path=$godot; Receipt='engine.txt' },
            @{ Path=$dll; Receipt='dll.txt' },
            @{ Path=(Join-Path $lab 'cells.exe'); Receipt='cells.exe.sha256.txt' },
            @{ Path=(Join-Path $lab 'retained.exe'); Receipt='retained.exe.sha256.txt' }
        )) {
            if ((Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $lab $item.Receipt))) { throw "Original lab hash mismatch: $($item.Path)" }
        }
        $lab | Set-Content "$out/reuse_lab.txt"
        Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
        'HYD LAB ORIGINAL CORE VIEW ENGINE DLL REUSED PASS (no build; original runtime inconclusive)' | Tee-Object -FilePath "$out/lab_reuse_verdict.txt"
    } else {
        Push-Location $out
        try {
            $ErrorActionPreference = 'Continue'
            foreach ($case in @(
                @{ Test='test_hydraulic_scout_lab_cells.cpp'; Exe='cells'; Marker='HYD LAB CELLS CORE PASS' },
                @{ Test='test_dom8_spill_retained.cpp'; Exe='retained'; Marker='DOM8C RETAINED WITNESS PASS' }
            )) {
                $exe = $case.Exe
                & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\$($case.Test)" "/Fe:$exe.exe" *> "$exe.build.log"
                if ($LASTEXITCODE -ne 0) { Get-Content "$exe.build.log" -Tail 80; throw "HYD LAB CORE compile failed $exe" }
                & ".\$exe.exe" *> "$exe.log"
                $run = $LASTEXITCODE
                Get-Content "$exe.log"
                if ($run -ne 0 -or -not (Select-String -LiteralPath "$exe.log" -Pattern ('^'+$case.Marker+'\s*$') -Quiet)) { throw "HYD LAB CORE failed $exe" }
                Get-FileHash ".\$exe.exe" -Algorithm SHA256 | Out-File "$exe.exe.sha256.txt"
            }
        } finally {
            Pop-Location
            $ErrorActionPreference = 'Stop'
        }
        'HYD LAB CORE FULL PASS (2/2)' | Tee-Object -FilePath "$out/core_verdict.txt"
        $ErrorActionPreference = 'Continue'
        & scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
        $build = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
        if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "HYD LAB NATIVE FAIL exit=$build" }
        Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
        'HYD LAB NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/native_verdict.txt"
        $script = 'res://scripts/hydraulics/hydraulic_scout_lab.gd'
        $env:HYD_LAB_FOCAL = '1'
        try {
            $f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',$script) -WorkingDirectory $root -RedirectStandardOutput "$out/view_focal.log" -RedirectStandardError "$out/view_focal.stderr.log" -PassThru
            if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD LAB VIEW FOCAL TIMEOUT' }
            Get-Content "$out/view_focal.log"
            if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath "$out/view_focal.log" -Pattern '^HYD LAB VIEW FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath "$out/view_focal.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content "$out/view_focal.stderr.log"; throw 'HYD LAB VIEW FOCAL FAIL' }
        } finally { Remove-Item Env:HYD_LAB_FOCAL -ErrorAction SilentlyContinue }
    }
    # Only the new field replay and actual proxy control are affected.
    Push-Location $out
    try {
        $ErrorActionPreference = 'Continue'
        & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_scout_lab_contact.cpp" "/Fe:contact.exe" *> contact.build.log
        if ($LASTEXITCODE -ne 0) { Get-Content contact.build.log -Tail 80; throw 'HYD LAB CONTACT CORE compile failed' }
        & .\contact.exe *> contact.log
        $run = $LASTEXITCODE
        Get-Content contact.log
        if ($run -ne 0 -or -not (Select-String -LiteralPath contact.log -Pattern '^HYD LAB CONTACT CORE PASS ' -Quiet)) { throw 'HYD LAB CONTACT CORE failed' }
        Get-FileHash .\contact.exe -Algorithm SHA256 | Out-File contact.exe.sha256.txt
    } finally {
        Pop-Location
        $ErrorActionPreference = 'Stop'
    }
    $contactLog = Join-Path $out 'contact_engine.log'
    $contactErr = Join-Path $out 'contact_engine.stderr.log'
    $f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_scout_lab_contact.gd') -WorkingDirectory $root -RedirectStandardOutput $contactLog -RedirectStandardError $contactErr -PassThru
    if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD LAB CONTACT ENGINE TIMEOUT' }
    Get-Content $contactLog
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $contactLog -Pattern '^HYD LAB CONTACT ENGINE FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath $contactErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $contactErr; throw 'HYD LAB CONTACT ENGINE FAIL' }
}

# Full profile is a new native output; historical 4096-cell contact/engine
# receipts do not qualify the new DLL. Authenticate the original clipped profile
# receipt and prove Native/Core inputs unchanged before reusing.
$dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if ($ReuseProfileEvidence) {
    $profilePrior = (Resolve-Path -LiteralPath $ReuseProfileEvidence).Path
    $profileSource = (Get-Content -LiteralPath (Join-Path $profilePrior 'source.txt') -First 1).Trim()
    if ($profileSource -ne $head) {
        if ($profileSource -notin @('48db0ea7d984c84aac33a8c6e6d5ac7b4ad1e9e2','6c26bf6637d6d5308a1cc8d1b4ea57b4451fb766')) { throw 'Unknown profile receipt source' }
        git merge-base --is-ancestor $profileSource HEAD
        if ($LASTEXITCODE -ne 0) { throw 'Profile receipt is not ancestral' }
        git diff --quiet $profileSource HEAD -- native tests/clean_hydraulics
        if ($LASTEXITCODE -ne 0) { throw 'Native or Core profile inputs changed; cannot reuse DLL or Core' }
    }
    foreach ($item in @(
        @{ Path=$godot; Receipt='engine.txt' },
        @{ Path=$dll; Receipt='dll.txt' },
        @{ Path=(Join-Path $profilePrior 'profile.exe'); Receipt='profile.exe.sha256.txt' }
    )) {
        if ((Get-FileHash -LiteralPath $item.Path -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $profilePrior $item.Receipt))) { throw "Profile hash mismatch: $($item.Path)" }
    }
    foreach ($gate in @(
        @{ File='profile.log'; Regex='^HYD LAB ADAPTIVE FRONTIER CORE PASS\s*$' },
        @{ File='profile.log'; Regex='^HYD LAB SURFACE 12\.5CM CORE PASS columns=\d+ rows=\d+ perimeter_rows=\d+ sdf_reads=\d+ capacity_ml=\d+\s*$' },
        @{ File='profile.log'; Regex='^HYD LAB COMPACT MACRO CORE PASS\s*$' },
        @{ File='profile.log'; Regex='^HYD LAB PROFILE CORE PASS leaves=5120 capacity_ml=1250000\s*$' },
        @{ File='profile.log'; Regex='^HYD LAB CLIPPED DOM CORE PASS capacity_ml=750000\s*$' },
        @{ File='profile.log'; Regex='^HYD LAB WIDE CAPTURE CORE PASS samples=8680 roots=34 capacity_ml=34000000\s*$' },
        @{ File='profile.log'; Regex='^HYD LAB LARGE DOM CORE PASS leaves=69632 capacity_ml=17000000 peak_records=\d+\s*$' },
        @{ File='profile_native_verdict.txt'; Regex='^HYD LAB PROFILE NATIVE INCREMENTAL BUILD PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB VIEW FOCAL PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB NATIVE SURFACE 12\.5CM PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB NATIVE COMPACT MACRO PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB COMPACT VIEW PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB NATIVE LIVE FULL PASS leaves=5120 budget=256\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB FILL CONTROLS PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB RIM CONTROLS PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB NATIVE CLIP PASS\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB LARGE VIEW PASS cells=69632\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB NATIVE WIDE CAPTURE PASS captures=3 roots=34 capacity_ml=34000000\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB NATIVE LARGE DOM PASS leaves=69632 capacity_ml=17000000\s*$' },
        @{ File='profile_view.log'; Regex='^HYD LAB NATIVE MOUTHS AND FILL PASS\s*$' }
    )) {
        if (-not (Select-String -LiteralPath (Join-Path $profilePrior $gate.File) -Pattern $gate.Regex -Quiet)) { throw "Missing profile gate $($gate.File)" }
    }
    if (Select-String -LiteralPath (Join-Path $profilePrior 'profile_view.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error' -Quiet) { throw 'Profile view receipt errors' }
    $profilePrior | Set-Content "$out/reuse_profile.txt"
    Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
    foreach ($file in @('profile.exe','profile.exe.sha256.txt','profile.log','profile_native_verdict.txt')) {
        Copy-Item -LiteralPath (Join-Path $profilePrior $file) -Destination (Join-Path $out $file)
    }
    'HYD LAB PROFILE CORE NATIVE REUSED PASS (authenticated SHA256; no build; rerun changed view)' | Tee-Object -FilePath "$out/profile_reuse_verdict.txt"
} else {
    # The fixed-level clipped visual DOM changes Core. Reuse is only
    # allowed by exact source comparison and the new gate markers.
        Push-Location $out
        try {
            $ErrorActionPreference = 'Continue'
            & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_hydraulic_scout_lab_profile.cpp" "/Fe:profile.exe" *> profile.build.log
            if ($LASTEXITCODE -ne 0) { Get-Content profile.build.log -Tail 80; throw 'HYD LAB PROFILE CORE compile failed' }
            & .\profile.exe *> profile.log
            $run = $LASTEXITCODE
            Get-Content profile.log
            if ($run -ne 0 -or -not (Select-String -LiteralPath profile.log -Pattern '^HYD LAB SURFACE 12\.5CM CORE PASS ' -Quiet) -or -not (Select-String -LiteralPath profile.log -Pattern '^HYD LAB COMPACT MACRO CORE PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath profile.log -Pattern '^HYD LAB ADAPTIVE FRONTIER CORE PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath profile.log -Pattern '^HYD LAB WIDE CAPTURE CORE PASS samples=8680 roots=34 capacity_ml=34000000\s*$' -Quiet) -or -not (Select-String -LiteralPath profile.log -Pattern '^HYD LAB LARGE DOM CORE PASS leaves=69632 capacity_ml=17000000 peak_records=\d+\s*$' -Quiet) -or -not (Select-String -LiteralPath profile.log -Pattern '^HYD LAB PROFILE CORE PASS leaves=5120 capacity_ml=1250000\s*$' -Quiet) -or -not (Select-String -LiteralPath profile.log -Pattern '^HYD LAB CLIPPED DOM CORE PASS capacity_ml=750000\s*$' -Quiet)) { throw 'HYD LAB PROFILE CORE failed' }
            Get-FileHash .\profile.exe -Algorithm SHA256 | Out-File profile.exe.sha256.txt
        } finally {
            Pop-Location
            $ErrorActionPreference = 'Stop'
        }
    if ($ReuseContactEvidence -or $ReuseLabEvidence) {
        $ErrorActionPreference = 'Continue'
        & scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/profile_native_build.log"
        $build = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
        if ($build -ne 0) { Get-Content "$out/profile_native_build.log" -Tail 80; throw "HYD LAB PROFILE NATIVE FAIL exit=$build" }
    }
    Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
    'HYD LAB PROFILE NATIVE INCREMENTAL BUILD PASS' | Tee-Object -FilePath "$out/profile_native_verdict.txt"
}

# GDScript survey and motion-chunk controls changed; rerun even if the DLL and Core are reused.
    $env:HYD_LAB_FOCAL = '1'
    $env:HYD_LAB_NATIVE_LIVE_FOCAL = '1'
    try {
        $f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',$script) -WorkingDirectory $root -RedirectStandardOutput "$out/profile_view.log" -RedirectStandardError "$out/profile_view.stderr.log" -PassThru
        if (-not $f.WaitForExit(90000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD LAB PROFILE VIEW TIMEOUT' }
        Get-Content "$out/profile_view.log"
        if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB NATIVE SURFACE 12\.5CM PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB COMPACT VIEW PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB NATIVE COMPACT MACRO PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB NATIVE WIDE CAPTURE PASS captures=3 roots=34 capacity_ml=34000000\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB LARGE VIEW PASS cells=69632\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB NATIVE LARGE DOM PASS leaves=69632 capacity_ml=17000000\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB VIEW FOCAL PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB NATIVE LIVE FULL PASS leaves=5120 budget=256\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB FILL CONTROLS PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB NATIVE MOUTHS AND FILL PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB RIM CONTROLS PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB NATIVE CLIP PASS\s*$' -Quiet) -or -not (Select-String -LiteralPath "$out/profile_view.log" -Pattern '^HYD LAB CHUNK CONTROLS PASS\s*$' -Quiet) -or (Select-String -LiteralPath "$out/profile_view.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content "$out/profile_view.stderr.log"; throw 'HYD LAB PROFILE VIEW FAIL' }
    } finally { Remove-Item Env:HYD_LAB_FOCAL,Env:HYD_LAB_NATIVE_LIVE_FOCAL -ErrorAction SilentlyContinue }

# Reuse the unchanged signed-slope GDScript focal from its exact base if
# an owner receipt exists and engine hash matches. Otherwise run the focal.
$dynamicsBase = '63e63ecd84f81f5cfad989f4bdd2f7c764e7ad82'
$dynamicsPrior = $null
git diff --quiet $dynamicsBase HEAD -- godot/scripts/scout_native_backend.gd godot/tests/test_hydraulic_scout_lab_dynamics.gd
if ($LASTEXITCODE -eq 0) {
    foreach ($candidate in @(Get-ChildItem -LiteralPath "$root/worlds/scout_certifications" -Directory -Filter 'hydraulic_scout_lab_*' | Sort-Object Name -Descending)) {
        if (-not (Test-Path (Join-Path $candidate.FullName 'dynamics.log')) -or -not (Test-Path (Join-Path $candidate.FullName 'source.txt')) -or -not (Test-Path (Join-Path $candidate.FullName 'dynamics.stderr.log')) -or -not (Test-Path (Join-Path $candidate.FullName 'engine.txt'))) { continue }
        if ((Get-Content -LiteralPath (Join-Path $candidate.FullName 'source.txt') -First 1).Trim() -ne $dynamicsBase) { continue }
        if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $candidate.FullName 'engine.txt'))) { continue }
        if (-not (Select-String -LiteralPath (Join-Path $candidate.FullName 'dynamics.log') -Pattern '^HYD LAB DYNAMICS FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath (Join-Path $candidate.FullName 'dynamics.stderr.log') -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { continue }
        $dynamicsPrior = $candidate.FullName
        break
    }
}
if ($dynamicsPrior) {
    $dynamicsPrior | Set-Content "$out/reuse_dynamics.txt"
    'HYD LAB DYNAMICS FOCAL REUSED PASS' | Tee-Object -FilePath "$out/dynamics_reuse_verdict.txt"
} else {
$dynamicsLog = Join-Path $out 'dynamics.log'
$dynamicsErr = Join-Path $out 'dynamics.stderr.log'
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_hydraulic_scout_lab_dynamics.gd') -WorkingDirectory $root -RedirectStandardOutput $dynamicsLog -RedirectStandardError $dynamicsErr -PassThru
if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'HYD LAB DYNAMICS TIMEOUT' }
Get-Content $dynamicsLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $dynamicsLog -Pattern '^HYD LAB DYNAMICS FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath $dynamicsErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $dynamicsErr; throw 'HYD LAB DYNAMICS FOCAL FAIL' }
}

$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_PROCEDURAL_WORLD_SEED = [string]$WorldSeed
$run = -1
try {
    $p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script',$script) -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline = (Get-Date).AddSeconds(60)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) {
        Write-Host 'HYD LAB INTERACTIVE READY: explore; F9 lance da camera; WASD/EQ + mouse durante todas as fases; X raio-X; F10 cancelar/voltar. Mova a camera durante voo ou DOM; soleira automatica, DOM superficial 12.5 cm (HYD_LAB_VOLUME_DOM=1 para busca anterior); P encher/pausar, +/- dose de 100 L/s, C cubos. Esc para clicar nos botoes. Feche para salvar evidencias.'
        # One replaceable progress line, refreshed at most every five seconds.
        # The Godot window and the full redirected evidence remain untouched.
        try {
            while (-not $p.WaitForExit(5000)) {
                try {
                    $latest = Get-Content -LiteralPath $log -Tail 40 -ErrorAction SilentlyContinue |
                        Where-Object { $_ -match '^HYD_LAB (DOM_CELLS|DOM_PHASE|LAUNCH PASS|REST_CANDIDATE|INCONCLUSIVE)\b' } |
                        Select-Object -Last 1
                    if ($latest) {
                        Write-Progress -Id 81 -Activity 'Hydraulic Scout Lab' -Status $latest -ErrorAction SilentlyContinue
                    }
                } catch {
                    # Display-only: never interrupt the interactive process.
                }
            }
            $run = $p.ExitCode
        } finally { Write-Progress -Id 81 -Activity 'Hydraulic Scout Lab' -Completed -ErrorAction SilentlyContinue }
    } elseif ($p.HasExited) { $run = $p.ExitCode }
    else { $p.Kill(); $p.WaitForExit() }
} finally { Remove-Item Env:HYD_PROCEDURAL_WORLD_SEED -ErrorAction SilentlyContinue }

# Console output is only an index into the complete owner receipt. The
# acceptance gates below still read runtime.log and runtime.stderr.log.
function Get-HydLabSummary([string]$Path) {
    $reports = [ordered]@{}
    $current = ''
    foreach ($line in [IO.File]::ReadLines($Path)) {
        if ($line -match '^HYD_LAB LAUNCH PASS scenario=(\d+)\b') { $current = $Matches[1] }
        if ($line -match '^HYD_LAB .*?\bscenario=(\d+)\b') {
            $scenario = $Matches[1]
        } elseif ($line -match '^HYD_LAB (RIM_NOMINATED|RIM_JOIN|SURFACE_DESCENT_NOMINATION)\b') {
            $scenario = $current
        } else {
            if ($line -match '^(HYD_LAB WORLD_NORMAL PASS|V3_RUNTIME_CLEAN_CLOSE_PASS|A4_SAVE_PASS)\b') { $line }
            continue
        }
        if (-not $scenario) { continue }
        if (-not $reports.Contains($scenario)) { $reports[$scenario] = [ordered]@{} }
        $report = $reports[$scenario]
        if ($line -match '^HYD_LAB (LAUNCH|REST_CANDIDATE|DISSIPATION|DOM_PROGRESS|DOM_SEARCH_METRICS|DOM_PROFILE_DIAGNOSTIC|DOM_FINAL|FILL_READY|INCONCLUSIVE|SCENARIO|SURFACE_SCENARIO)\b') {
            $report[$Matches[1]] = $line
        } elseif ($line -match '^HYD_LAB SCOUT_(RESULT|FAILURE) scenario=\d+ status=(\S+) steps=(\S+)') {
            $kind = $Matches[1]; $status = $Matches[2]; $steps = $Matches[3]
            $compact = "HYD_LAB SCOUT_$kind scenario=$scenario status=$status steps=$steps"
            $index = $line.LastIndexOf(' failure=')
            if ($index -ge 0) {
                $failure = $line.Substring($index)
                foreach ($key in @('stage','status','step','attempts','physical')) {
                    $m = [regex]::Match($failure, '"' + $key + '":\s*("[^"]*"|-?\d+)')
                    if ($m.Success) { $compact += " $key=$($m.Groups[1].Value)" }
                }
            }
            foreach ($key in @('chunks','proof_status','blocked','last')) {
                $m = [regex]::Match($line, '\b' + $key + '=(\([^)]*\)|\S+)')
                if ($m.Success) { $compact += " $key=$($m.Groups[1].Value)" }
            }
            # Prefer the explicit failure line; never print the giant replay proof.
            if ($kind -eq 'FAILURE' -or -not $report.Contains('SCOUT')) { $report['SCOUT'] = $compact }
        } elseif ($line -match '^HYD_LAB DOM_CELLS\b') {
            # Last actual rendered snapshot, not thousands of intermediate counts.
            $report['DOM_CELLS'] = $line
        } elseif ($line -match '^HYD_LAB (RIM_NOMINATED|RIM_JOIN|SURFACE_DESCENT_NOMINATION)\b') {
            $report[$Matches[1]] = $line
        } elseif ($line -match '^HYD_LAB RIM_DIAGNOSTIC\b') {
            $compact = "HYD_LAB RIM_DIAGNOSTIC scenario=$scenario"
            foreach ($key in @('reason','radius','crest','ceiling_ticks','resource_reason','seen_count','seen_limit','admitted_count','pending_count','resolved_count','outside_count','peak_bytes','sdf_reads','samples','sample_limit')) {
                $m = [regex]::Match($line, '"' + $key + '":\s*("[^"]*"|\([^)]*\)|-?\d+)')
                if ($m.Success) { $compact += " $key=$($m.Groups[1].Value)" }
            }
            $report['RIM_DIAGNOSTIC'] = $compact
        } elseif ($line -match '^HYD_LAB (MOUTHS_OBSERVED|MOUTH_REACHED|MOUTH_PAUSE|SURFACE_MOUTH_PAUSE|FILL_RETIRED|FILL_LIMIT_NO_MOUTH)\b') {
            $key = $Matches[1]
            $compact = "HYD_LAB $key scenario=$scenario"
            if ($line -match '^(?:HYD_LAB \S+) (PASS|INCONCLUSIVE)\b') { $compact += " result=$($Matches[1])" }
            if ($line -match '\blimit_ml=(\d+)') { $compact += " limit_ml=$($Matches[1])" }
            foreach ($field in @('position','activation_ticks','source_ml','source_capacity_ml','total_ml','transit_ml','conserved')) {
                $m = [regex]::Match($line, '"' + $field + '":\s*("[^"]*"|\([^)]*\)|-?\d+|true|false)')
                if ($m.Success) { $compact += " $field=$($m.Groups[1].Value)" }
            }
            $report[$key] = $compact
        }
    }
    foreach ($scenario in $reports.Keys) {
        "----- HYD LAB SCENARIO $scenario -----"
        foreach ($value in $reports[$scenario].Values) {
            # Safeguard unexpected verbose dictionaries; the original stays on disk.
            if ($value.Length -gt 600) { $value.Substring(0,600) + ' ... [runtime.log]' } else { $value }
        }
    }
}

$summary = Join-Path $out 'runtime_summary.log'
Get-HydLabSummary -Path $log | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok = $run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^A1_TERRAIN_READY seed=' -Quiet) -and (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$pass = Select-String -LiteralPath $log -Pattern '^HYD_LAB SCENARIO PASS scenario=\d+ camera=true motion=true dynamics=true rest=true live_cells=true profile=true no_authority=true\s*$' -Quiet
$verdict = if (-not $ok) { "HYD LAB CANDIDATE FAIL exit=$run" } elseif ($pass) { 'HYD LAB STAGE 1 NORMAL WORLD SCOUT AND DOM VISUAL REAL PASS (provisional only)' } else { 'HYD LAB STAGE 1 INCONCLUSIVE (no complete visual scenario; inspect runtime.log)' }
$verdict | Tee-Object -FilePath "$out/verdict.txt"
$mouthPass = Select-String -LiteralPath $log -Pattern '^HYD_LAB MOUTH_PAUSE PASS scenario=\d+ tile=\{ "status": "OBSERVED_LOCAL_RIM"' -Quiet
$stage2 = if (-not $ok) { "HYD LAB STAGE 2 CANDIDATE FAIL exit=$run" } elseif ($pass -and $mouthPass) { 'HYD LAB STAGE 2 NORMAL WORLD FILL AND MOUTH PAUSE REAL PASS (provisional only)' } else { 'HYD LAB STAGE 2 INCONCLUSIVE (no complete observed local rim pause; inspect runtime.log)' }
$stage2 | Tee-Object -FilePath "$out/stage2_verdict.txt"
$surfacePass = Select-String -LiteralPath $log -Pattern '^HYD_LAB SURFACE_SCENARIO PASS scenario=\d+ ' -Quiet
$surfacePause = Select-String -LiteralPath $log -Pattern '^HYD_LAB SURFACE_MOUTH_PAUSE PASS scenario=\d+ ' -Quiet
$surfaceVerdict = if ($ok -and $surfacePass -and $surfacePause) { 'HYD LAB SURFACE CONTINUATION VISUAL FILL PASS (provisional only; physical rest at source not qualified)' } else { 'HYD LAB SURFACE CONTINUATION NOT QUALIFIED' }
$surfaceVerdict | Tee-Object -FilePath "$out/surface_verdict.txt"

'DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE (prior R5 closure still blocked; not requalified)' | Tee-Object -FilePath "$out/geometry_verdict.txt"
if (-not $ok) { Get-Content -LiteralPath $err -Tail 30; exit 1 }
if (-not $pass -or -not $mouthPass) { exit 2 }

