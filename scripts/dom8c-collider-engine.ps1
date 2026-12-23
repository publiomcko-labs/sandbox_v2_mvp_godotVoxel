param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [Parameter(Mandatory=$true)][string]$VoxelModule,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\dom8c_basin_route_20261222_231536_153",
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
$tracked = @(git status --porcelain --untracked-files=no)
if ($LASTEXITCODE -ne 0 -or $tracked.Count -ne 0) { throw 'DOM8C COLLIDER ENGINE FAIL tracked project source not clean' }
if (-not (Test-Path (Join-Path $engineRoot 'SConstruct'))) { throw 'VoxelModule must be in the actual Godot source/modules/voxel checkout' }
$head = (git rev-parse HEAD).Trim()
$out = Join-Path $root ("worlds/scout_certifications/dom8c_collider_engine_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
$baseEngineHash = 'D72A0DF0695AD5FEC533D3DE8FAAAFB5661005D951FA7D30E8374393A15F8BA0'
Get-FileHash -LiteralPath $engine -Algorithm SHA256 | Out-File "$out/engine_before.txt"
$engineHead = (git -C $engineRoot rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or -not $engineHead.StartsWith('ed1daf0')) { throw 'Unexpected Godot source revision (expected GEO7 ed1daf0)' }
$engineHead | Set-Content "$out/engine_head.txt"
function ReceiptHash([string]$file) {
    $matches = [regex]::Matches((Get-Content -Raw -LiteralPath $file),'(?i)\b[0-9a-f]{64}\b')
    if ($matches.Count -ne 1) { throw "Invalid hash receipt $file" }
    return $matches[0].Value.ToUpperInvariant()
}
# No old regression/core campaign, no Native rebuild. Authenticate last
# passed DLL against the owner basin-route receipt and unchanged source.
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$priorSource=@(Get-Content -LiteralPath (Join-Path $prior 'source.txt'))
$base='1961d234fad59dd28f798baad5d82ba18dfff49c'
if ($priorSource.Count -lt 1 -or $priorSource[0].Trim() -ne $base -or
    -not (Select-String -LiteralPath (Join-Path $prior 'verdict.txt') -Pattern '^DOM8C BASIN ROUTE CANDIDATE REAL FULL PASS \(16/16 gates\)\s*$' -Quiet)) { throw 'Previous basin-route receipt not authenticated' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Basin-route receipt not ancestral' }
$diff=@(git diff --name-only $base HEAD -- native extension_api.json godot/bin)
if ($LASTEXITCODE -ne 0 -or $diff.Count -ne 0) { throw 'Native DLL inputs changed; no reuse' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
if ((Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $prior 'dll.txt'))) { throw 'Previous DLL hash mismatch' }
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$prior | Set-Content "$out/reuse.txt"
Write-Host 'DOM8C COLLIDER ENGINE NATIVE DLL REUSED (authenticated prior basin-route receipt)'
$apply=Join-Path $root 'engine/geo7/apply_collider.py'
$ErrorActionPreference = 'Continue'
& python $apply $module --check *> "$out/patch_check.log"
$check=$LASTEXITCODE
$ErrorActionPreference = 'Stop'
Get-Content "$out/patch_check.log"
if ($check -ne 0) { throw "DOM8C ENGINE PATCH CHECK FAIL exit=$check" }
if ($ReuseBuildEvidence) {
    $built=(Resolve-Path -LiteralPath $ReuseBuildEvidence).Path
    if ((Get-Content -LiteralPath (Join-Path $built 'source.txt') -First 1).Trim() -ne $head -or
        -not (Select-String -LiteralPath (Join-Path $built 'build_verdict.txt') -Pattern '^DOM8C ENGINE BUILD PASS\s*$' -Quiet) -or
        (Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash -ne (ReceiptHash (Join-Path $built 'engine_after.txt')) -or
        -not (Select-String -LiteralPath "$out/patch_check.log" -Pattern 'state=applied' -Quiet)) { throw 'Engine build reuse not authenticated' }
    Write-Host 'DOM8C ENGINE BUILD REUSED PASS'
} else {
    if ((Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash -ne $baseEngineHash) { throw 'Engine binary differs from inventory; provide authenticated build evidence or restore the inventoried executable' }
    $ErrorActionPreference = 'Continue'
    & python $apply $module --backup "$out/module_before" *> "$out/patch_apply.log"
    $applyCode=$LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    Get-Content "$out/patch_apply.log"
    if ($applyCode -ne 0) { throw "DOM8C ENGINE PATCH APPLY FAIL exit=$applyCode" }
    git -C $module diff --check *> "$out/module_diff_check.txt"
    if ($LASTEXITCODE -ne 0) { Get-Content "$out/module_diff_check.txt"; throw 'Voxel module diff check failed' }
    git -C $module diff --binary HEAD | Out-File "$out/module_diff.txt"
    if ($PrepareOnly) { Write-Host 'DOM8C ENGINE PATCH PREPARED (no build or runtime verdict)'; return }
    if (-not (Get-Command scons -ErrorAction SilentlyContinue) -or -not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Initialize the existing MSVC Developer PowerShell/SCons toolchain' }
    Copy-Item -LiteralPath $engine -Destination (Join-Path $out 'editor_before.exe')
    $SConsArgs | Set-Content "$out/scons_args.txt"
    Write-Host "DOM8C ENGINE INCREMENTAL BUILD ($($SConsArgs -join ' '))"
    Push-Location $engineRoot
    try {
        $ErrorActionPreference = 'Continue'
        & scons @SConsArgs *> "$out/engine_build.log"
        $build=$LASTEXITCODE
    } finally {
        Pop-Location
        $ErrorActionPreference = 'Stop'
    }
    if ($build -ne 0 -or (Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash -eq $baseEngineHash) {
        Get-Content "$out/engine_build.log" -Tail 80
        "DOM8C ENGINE BUILD FAIL exit=$build" | Set-Content "$out/build_verdict.txt"
        exit 1
    }
    'DOM8C ENGINE BUILD PASS' | Set-Content "$out/build_verdict.txt"
    Write-Host 'DOM8C ENGINE BUILD PASS'
}
Get-FileHash -LiteralPath $engine -Algorithm SHA256 | Out-File "$out/engine_after.txt"
$log=Join-Path $out 'runtime.log'
$err=Join-Path $out 'runtime.stderr.log'
$p=Start-Process -FilePath $engine -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_dom8c_collider_engine.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run=-1 } else { $run=$p.ExitCode }
Get-Content $log | Where-Object { $_ -match 'DOM8C_COLLIDER|CLOSE|SAVE' }
$cases=@('ENGINE_API','REAL_TERRAIN','SHAPE_CURRENT','REAL_BODY_ID','SPHERE_BODY_ID','WRONG_REQUEST','BOX_MISSING_REJECTED','EMPTY_CURRENT','BOX_TWO_CURRENT','CONFIG_STALE','DEFERRED_CURRENT','EDIT_STALE','STREAM_STALE','RELEASE_DRAIN','NO_AUTHORITY')
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^DOM8C_COLLIDER_MATRIX PASS\s*$' -Quiet) -and (Select-String -LiteralPath $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
foreach ($case in $cases) {
    if (-not (Select-String -LiteralPath $log -Pattern ('^DOM8C_COLLIDER '+[regex]::Escape($case)+' PASS\s*$') -Quiet)) { $ok=$false }
}
$verdict=if ($ok) { "DOM8C COLLIDER ENGINE CANDIDATE REAL FULL PASS ($($cases.Count)/$($cases.Count) gates)" } else { "DOM8C COLLIDER ENGINE CANDIDATE FAIL exit=$run" }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $ok) { Get-Content $err; exit 1 }
