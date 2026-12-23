param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\dom8c_curved_route_20261223_121827_562",
    [string[]]$SConsArgs = @('platform=windows','target=editor','-j8'),
    [string]$ReuseBuildEvidence
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$godot = (Resolve-Path -LiteralPath $GodotExe).Path
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue)) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source is not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/dom8c_raw_route_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = 'd45c98ace96f6e9f9441523e13ed891886a50900'
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base -or
    -not (Select-String -LiteralPath (Join-Path $prior 'core_verdict.txt') -Pattern '^DOM8C CERTIFICATE ROUTE CORE FULL PASS \(1/1\)\s*$' -Quiet) -or
    -not (Select-String -LiteralPath (Join-Path $prior 'verdict.txt') -Pattern '^DOM8C CURVED ROUTE PIPELINE REAL PASS \(23/23 gates\)\s*$' -Quiet) -or
    -not (Select-String -LiteralPath (Join-Path $prior 'geometry_verdict.txt') -Pattern '^DOM8C FULL ROUTE GEOMETRY INCONCLUSIVE' -Quiet)) { throw 'Previous pipeline receipt not authenticated' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Engine receipt not ancestral' }
$diff = @(git diff --name-only $base HEAD -- engine/geo7/apply_collider.py engine/geo7/collider_engine_patch.json engine/geo7/apply_motion_trace.py engine/geo7/motion_trace_engine_patch.json extension_api.json)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Engine inputs changed; no reuse' }
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
$priorHash = ReceiptHash (Join-Path $prior 'engine.txt')
$engineRoot = Split-Path (Split-Path $godot -Parent) -Parent
$module = Join-Path $engineRoot 'modules\voxel'
if (-not (Test-Path (Join-Path $engineRoot 'SConstruct'))) { throw 'Expected existing Godot source checkout' }
$apply = Join-Path $root 'engine/geo7/apply_raw_motion.py'
$colliderApply = Join-Path $root 'engine/geo7/apply_collider.py'
$ErrorActionPreference = 'Continue'
& python $colliderApply $module --check *> "$out/collider_patch_check.log"
$code = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
Get-Content "$out/collider_patch_check.log"
if ($code -ne 0 -or -not (Select-String -LiteralPath "$out/collider_patch_check.log" -Pattern 'state=applied' -Quiet)) { throw 'Approved collider producer not applied' }
$ErrorActionPreference = 'Continue'
& python $apply $engineRoot --check *> "$out/raw_patch_check.log"
$code = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
Get-Content "$out/raw_patch_check.log"
if ($code -ne 0) { throw 'Raw motion source preflight failed' }
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine_before.txt"
if ($ReuseBuildEvidence) {
    $built = (Resolve-Path -LiteralPath $ReuseBuildEvidence).Path
    if ((Get-Content -LiteralPath (Join-Path $built 'source.txt') -First 1).Trim() -ne $head -or
        -not (Select-String -LiteralPath (Join-Path $built 'build_verdict.txt') -Pattern '^DOM8C RAW ENGINE BUILD PASS\s*$' -Quiet) -or
        (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $built 'engine_after.txt')) -or
        -not (Select-String -LiteralPath "$out/raw_patch_check.log" -Pattern 'state=applied' -Quiet)) { throw 'Raw engine build reuse not authenticated' }
    Write-Host 'DOM8C RAW ENGINE BUILD REUSED PASS'
} else {
    if ((Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $priorHash) { throw 'Editor differs from approved curved receipt; use authenticated build reuse' }
    $ErrorActionPreference = 'Continue'
    & python $apply $engineRoot --backup "$out/engine_source_before" *> "$out/raw_patch_apply.log"
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    Get-Content "$out/raw_patch_apply.log"
    if ($code -ne 0) { throw 'Raw motion patch failed' }
    git -C $engineRoot diff --check -- scene/3d/physics/physics_body_3d.cpp scene/3d/physics/physics_body_3d.h
    if ($LASTEXITCODE -ne 0) { throw 'Raw motion diff check failed' }
    Copy-Item -LiteralPath $godot -Destination (Join-Path $out 'editor_before.exe')
    $SConsArgs | Set-Content "$out/scons_args.txt"
    Write-Host "DOM8C RAW ENGINE INCREMENTAL BUILD ($($SConsArgs -join ' '))"
    Push-Location $engineRoot
    try {
        $ErrorActionPreference = 'Continue'
        & scons @SConsArgs *> "$out/engine_build.log"
        $build = $LASTEXITCODE
    } finally {
        Pop-Location
        $ErrorActionPreference = 'Stop'
    }
    if ($build -ne 0 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -eq $priorHash) {
        Get-Content "$out/engine_build.log" -Tail 80
        throw "DOM8C RAW ENGINE BUILD FAIL exit=$build"
    }
    'DOM8C RAW ENGINE BUILD PASS' | Set-Content "$out/build_verdict.txt"
    Write-Host 'DOM8C RAW ENGINE BUILD PASS'
}
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine_after.txt"
$prior | Set-Content "$out/reuse_engine.txt"
Push-Location $out
try {
    $ErrorActionPreference = 'Continue'
    & cl.exe /nologo /std:c++20 /EHsc /W4 /WX "/I$root\native\src" "$root\tests\clean_hydraulics\test_dom8_ordered_certificate.cpp" /Fe:certificate.exe *> certificate.build.log
    if ($LASTEXITCODE -ne 0) { Get-Content certificate.build.log -Tail 80; throw 'DOM8C CERTIFICATE CORE compile failed' }
    & .\certificate.exe *> certificate.log
    $run = $LASTEXITCODE
    Get-Content certificate.log
    if ($run -ne 0 -or -not (Select-String -LiteralPath certificate.log -Pattern '^DOM8C ORDERED CERTIFICATE CORE PASS\s*$' -Quiet)) { throw 'DOM8C CERTIFICATE CORE failed' }
    Get-FileHash .\certificate.exe -Algorithm SHA256 | Out-File certificate.exe.sha256.txt
} finally {
    Pop-Location
    $ErrorActionPreference = 'Stop'
}
'DOM8C CERTIFICATE ROUTE CORE FULL PASS (1/1)' | Set-Content "$out/core_verdict.txt"
Write-Host 'DOM8C CERTIFICATE ROUTE CORE FULL PASS (1/1)'
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Get-Content "$out/native_build.log" -Tail 80; throw "DOM8C CERTIFICATE NATIVE FAIL exit=$build" }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
Write-Host 'DOM8C CERTIFICATE NATIVE BUILD PASS'
$focalLog = Join-Path $out 'raw_engine.log'
$focalErr = Join-Path $out 'raw_engine.stderr.log'
$f = Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script','res://tests/test_dom8c_raw_engine.gd') -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
if (-not $f.WaitForExit(30000)) { $f.Kill(); $f.WaitForExit(); throw 'DOM8C RAW ENGINE FOCAL TIMEOUT' }
Get-Content $focalLog
if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern '^DOM8C RAW ENGINE FOCAL PASS\s*$' -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $focalErr; throw 'DOM8C RAW ENGINE FOCAL FAIL' }
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$env:HYD_DOM8C_CURVED_REPLAY = Join-Path $out "geometry_replay.json"
$p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_raw_route.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
Remove-Item Env:HYD_DOM8C_CURVED_REPLAY -ErrorAction SilentlyContinue
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','ACTUAL_REST','COLLIDER_ALL_STEPS','STRICT_FREE_PREFIX','CONTACT_NOT_CLEAR','ORDERED_ALL_STEPS','RECOVERY_LEDGER_OWNED','ORDERED_C5_CLASSIFICATION','NATIVE_ROUTE_DEPENDENCIES','FAIL_CLOSED_ROUTE_GEOMETRY','PHYSICAL_PIECE_PARTITION','PHYSICAL_PENETRATION_FAIL_CLOSED','GEOMETRY_REPLAY_CAPTURE','RAW_APPLIED_PREFLIGHT_POSTCHECK','RAW_NO_APPLIED_PENETRATION','CERTIFICATE_CANCEL_DRAIN','NO_AUTHORITY','FINAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -Path $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -Path $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok = $false }
}
if (-not (Test-Path -LiteralPath "$out/geometry_replay.json")) { $ok=$false }
else { Get-FileHash -LiteralPath "$out/geometry_replay.json" -Algorithm SHA256 | Out-File "$out/geometry_replay.sha256.txt" }
$verdict = if ($ok) { "DOM8C RAW ROUTE PIPELINE REAL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C RAW ROUTE CANDIDATE FAIL exit=$run" }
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
