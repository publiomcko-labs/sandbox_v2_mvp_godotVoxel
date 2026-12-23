param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [Parameter(Mandatory=$true)][string]$VoxelModule,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\dom8c_swept_route_20261223_094250_573",
    [string[]]$SConsArgs = @('platform=windows','target=editor','-j8'),
    [switch]$PrepareOnly,
    [string]$ReuseBuildEvidence
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$root = $PWD.Path
$engine = (Resolve-Path -LiteralPath $GodotExe).Path
$module = (Resolve-Path -LiteralPath $VoxelModule).Path
$engineRoot = (Resolve-Path (Join-Path $module '..\..')).Path
if (-not (Test-Path (Join-Path $engineRoot 'SConstruct'))) { throw 'Expected actual Godot source/modules/voxel checkout' }
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'Tracked project source not clean' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/dom8c_ordered_route_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
function ReceiptHash([string]$file) {
    $m = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($m.Count -ne 1) { throw "Invalid receipt hash $file" }
    return $m[0].Value.ToUpperInvariant()
}
$prior = (Resolve-Path -LiteralPath $ReuseEvidence).Path
$base = '469958208bb11015fc55b0929a00eb2c0437d00f'
if ((Get-Content -LiteralPath (Join-Path $prior 'source.txt') -First 1).Trim() -ne $base -or
    -not (Select-String -LiteralPath (Join-Path $prior 'verdict.txt') -Pattern '^DOM8C SWEPT ROUTE CANDIDATE REAL FULL PASS \(14/14 gates\)\s*$' -Quiet) -or
    -not (Select-String -LiteralPath (Join-Path $prior 'enclosure.log') -Pattern '^DOM8C SWEPT ENCLOSURE FOCAL PASS\s*$' -Quiet)) { throw 'Previous swept route receipt not authenticated' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Previous source not ancestral' }
$diff = @(git diff --name-only $base HEAD -- native extension_api.json godot/bin engine/geo7/apply_collider.py engine/geo7/collider_engine_patch.json)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Prior Native/voxel inputs changed; no reuse' }
$dll = Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if ((Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'dll.txt'))) { throw 'Native DLL differs from approved swept receipt' }
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$prior | Set-Content "$out/reuse_swept.txt"
Write-Host 'DOM8C ORDERED NATIVE DLL REUSED (authenticated prior 14/14; no Native build)'
$engineHead = (git -C $engineRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or $engineHead -ne 'ed1daf0bf001b61586d9930840f2f1394092c079') { throw 'Unexpected engine source revision' }
$engineHead | Set-Content "$out/engine_head.txt"
$colliderApply = Join-Path $root 'engine/geo7/apply_collider.py'
$apply = Join-Path $root 'engine/geo7/apply_motion_trace.py'
$ErrorActionPreference = 'Continue'
& python $colliderApply $module --check *> "$out/collider_patch_check.log"
$code = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
Get-Content "$out/collider_patch_check.log"
if ($code -ne 0 -or -not (Select-String -LiteralPath "$out/collider_patch_check.log" -Pattern 'state=applied' -Quiet)) { throw 'Approved collider producer source is not applied' }
$ErrorActionPreference = 'Continue'
& python $apply $engineRoot --check *> "$out/motion_patch_check.log"
$code = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
Get-Content "$out/motion_patch_check.log"
if ($code -ne 0) { throw 'Motion patch preflight failed' }
$priorHash = ReceiptHash (Join-Path $prior 'engine.txt')
Get-FileHash -LiteralPath $engine -Algorithm SHA256 | Out-File "$out/engine_before.txt"
if ($ReuseBuildEvidence) {
    $built = (Resolve-Path -LiteralPath $ReuseBuildEvidence).Path
    if ((Get-Content -LiteralPath (Join-Path $built 'source.txt') -First 1).Trim() -ne $head -or
        -not (Select-String -LiteralPath (Join-Path $built 'build_verdict.txt') -Pattern '^DOM8C ORDERED ENGINE BUILD PASS\s*$' -Quiet) -or
        (Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $built 'engine_after.txt')) -or
        -not (Select-String -LiteralPath "$out/motion_patch_check.log" -Pattern 'state=applied' -Quiet)) { throw 'Ordered engine build reuse not authenticated' }
    Write-Host 'DOM8C ORDERED ENGINE BUILD REUSED PASS'
} else {
    if ((Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash -ne $priorHash) { throw 'Editor differs from approved swept engine; use authenticated build reuse' }
    if (-not $PrepareOnly -and (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not (Get-Command scons -ErrorAction SilentlyContinue))) { throw 'Initialize existing MSVC Developer PowerShell and SCons first.' }
    $ErrorActionPreference = 'Continue'
    & python $apply $engineRoot --backup "$out/engine_source_before" *> "$out/motion_patch_apply.log"
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    Get-Content "$out/motion_patch_apply.log"
    if ($code -ne 0) { throw 'Motion patch application failed' }
    $motionPaths = @('scene/3d/physics/physics_body_3d.cpp','scene/3d/physics/physics_body_3d.h','scene/3d/physics/geo7_motion_trace.h','modules/godot_physics_3d/godot_space_3d.cpp')
    git -C $engineRoot diff --check -- @motionPaths *> "$out/motion_diff_check.txt"
    if ($LASTEXITCODE -ne 0) { Get-Content "$out/motion_diff_check.txt"; throw 'Motion source diff check failed' }
    git -C $engineRoot diff --binary HEAD -- @motionPaths | Out-File "$out/motion_diff.txt"
    if ($PrepareOnly) { Write-Host 'DOM8C ORDERED PATCH PREPARED (not a build or runtime verdict)'; return }
    Copy-Item -LiteralPath $engine -Destination (Join-Path $out 'editor_before.exe')
    $SConsArgs | Set-Content "$out/scons_args.txt"
    Write-Host "DOM8C ORDERED ENGINE INCREMENTAL BUILD ($($SConsArgs -join ' '))"
    Push-Location $engineRoot
    try {
        $ErrorActionPreference = 'Continue'
        & scons @SConsArgs *> "$out/engine_build.log"
        $build = $LASTEXITCODE
    } finally {
        Pop-Location
        $ErrorActionPreference = 'Stop'
    }
    if ($build -ne 0 -or (Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash -eq $priorHash) {
        Get-Content "$out/engine_build.log" -Tail 80
        "DOM8C ORDERED ENGINE BUILD FAIL exit=$build" | Set-Content "$out/build_verdict.txt"
        exit 1
    }
    'DOM8C ORDERED ENGINE BUILD PASS' | Set-Content "$out/build_verdict.txt"
    Write-Host 'DOM8C ORDERED ENGINE BUILD PASS'
}
Get-FileHash -LiteralPath $engine -Algorithm SHA256 | Out-File "$out/engine_after.txt"
# Focals are supplementary, not a replacement of prior real route criteria.
foreach ($focal in @(@{Name='receipt';Marker='DOM8C ORDERED RECEIPT FOCAL PASS'},@{Name='engine';Marker='DOM8C ORDERED ENGINE FOCAL PASS'})) {
    $log = Join-Path $out ($focal.Name + '.log')
    $err = Join-Path $out ($focal.Name + '.stderr.log')
    $p = Start-Process -FilePath $engine -ArgumentList @('--headless','--path','godot','--script',("res://tests/test_dom8c_ordered_"+$focal.Name+".gd")) -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    if (-not $p.WaitForExit(30000)) { $p.Kill(); $p.WaitForExit(); throw "DOM8C ORDERED FOCAL TIMEOUT $($focal.Name)" }
    Get-Content $log
    if ($p.ExitCode -ne 0 -or -not (Select-String -LiteralPath $log -Pattern ('^'+[regex]::Escape($focal.Marker)+'\s*$') -Quiet) -or (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) { Get-Content $err; throw "DOM8C ORDERED FOCAL FAIL $($focal.Name)" }
}
$log = Join-Path $out 'runtime.log'
$err = Join-Path $out 'runtime.stderr.log'
$p = Start-Process -FilePath $engine -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_ordered_route.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run=-1 } else { $run=$p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
$cases = @('A1','BEGIN','GROWTH_RETAINED','LEVEL_READY','CHAIN_EXPANDED','UNPROVED_TARGET','NO_PUBLICATION','REAL_TILE','ACTUAL_REST','COLLIDER_ALL_STEPS','STRICT_FREE_PREFIX','CONTACT_NOT_CLEAR','ORDERED_ALL_STEPS','RECOVERY_LEDGER_OWNED','ORDERED_C5_CLASSIFICATION','NO_AUTHORITY','FINAL_DRAIN')
$ok = $run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^P_TRAJECTORY_MATRIX PASS\s*$' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -LiteralPath $log -Pattern ('^P_TRAJECTORY '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok=$false }
}
$verdict = if ($ok) { "DOM8C ORDERED ROUTE CANDIDATE REAL FULL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C ORDERED ROUTE CANDIDATE FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
