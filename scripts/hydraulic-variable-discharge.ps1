param(
    [Parameter(Mandatory=$true)][string]$GodotExe,
    [string]$ReuseEvidence = ".\worlds\scout_certifications\hydraulic_variable_discharge_20261227_160829_158",
    [int]$Seed = 20261119,
    [switch]$SlowScout,
    [switch]$ReplayLast
)
$ErrorActionPreference='Stop'
if ($ReplayLast -and $Seed -ne 20261119) { throw 'ReplayLast requires seed 20261119' }
Set-Location (Join-Path $PSScriptRoot '..')
$root=$PWD.Path
$godot=(Resolve-Path -LiteralPath $GodotExe).Path
$prior=(Resolve-Path -LiteralPath $ReuseEvidence).Path
$base='3e84256e12448590af5fdcbe081cf7393e1137ef'
if (@(git status --porcelain --untracked-files=no).Count -ne 0 -or $LASTEXITCODE -ne 0) { throw 'Tracked source is not clean' }
$head=(git rev-parse HEAD).Trim()
if ((Get-Content -LiteralPath "$prior/source.txt" -First 1).Trim() -ne $base) { throw 'Wrong prior variable-discharge receipt source' }
git merge-base --is-ancestor $base HEAD
if ($LASTEXITCODE -ne 0) { throw 'Prior variable-discharge receipt not ancestral' }
$allowed=@(
    'docs/CLEAN_HYDRAULICS_HANDOFF.md',
    'godot/scripts/scout_native_backend.gd',
    'godot/scripts/hydraulics/hydraulic_scout_bounded_rest.gd',
    'godot/scripts/hydraulics/hydraulic_scout_camera.gd',
    'godot/scripts/hydraulics/hydraulic_scout_lab.gd',
    'godot/tests/test_hydraulic_scout_spatial_rest.gd',
    'godot/tests/test_hydraulic_scout_camera.gd',
    'scripts/hydraulic-variable-discharge.ps1',
    'godot/scripts/hydraulics/hydraulic_variable_discharge.gd',
    'godot/scripts/hydraulics/hydraulic_auto_network.gd',
    'godot/scripts/hydraulics/hydraulic_auto_interface.gd',
    'godot/scripts/hydraulics/hydraulic_auto_session.gd',
    'godot/scripts/hydraulics/hydraulic_scout_pacing.gd',
    'godot/scripts/hydraulics/hybrid_scout_job.gd',
    'godot/scripts/v3_runtime.gd',
    'godot/tests/test_hydraulic_auto_network.gd',
    'godot/tests/test_hydraulic_auto_session.gd',
    'scripts/hydraulic-network-auto.ps1'
)
$diff=@(git diff --name-only $base HEAD)
if ($LASTEXITCODE -ne 0 -or @($diff | Where-Object { $_ -notin $allowed }).Count -ne 0) { throw 'Unexpected source changes since prior variable receipt' }
foreach ($entry in @(
    @{File='reuse_verdict.txt';Pattern='^HYD VARIABLE R2 BASE FILL AND PRIOR ENGINE REUSED PASS'},
    @{File='core_verdict.txt';Pattern='^HYD VARIABLE CORE PASS'},
    @{File='core.log';Pattern='^HYD VARIABLE NATIVE CUT RECEIPT CORE PASS .*duplicate_rejected=true'},
    @{File='native_verdict.txt';Pattern='^HYD VARIABLE NATIVE INCREMENTAL BUILD PASS'},
    @{File='native_focal_verdict.txt';Pattern='^HYD VARIABLE NATIVE FOCAL PASS'},
    @{File='variable.focal.log';Pattern='^HYD VARIABLE NATIVE CUT RATING PASS'},
    @{File='variable.focal.log';Pattern='^HYD VARIABLE BALANCE FOCAL PASS .*conserved=true'},
    @{File='focal_verdict.txt';Pattern='^HYD VARIABLE RECOVERY FOCAL PASS'},
    @{File='recovery.focal.log';Pattern='^HYD VARIABLE CUT RECONCILIATION FOCAL PASS .*no_double_count=true'},
    @{File='runtime.log';Pattern='^HYD_LAB VARIABLE_REPLAY last_reported_launch=true'},
    @{File='runtime.log';Pattern='^HYD_LAB LAUNCH PASS'},
    @{File='runtime.log';Pattern='^V3_RUNTIME_CLEAN_CLOSE_PASS'}
)) {
    if (-not (Select-String -LiteralPath (Join-Path $prior $entry.File) -Pattern $entry.Pattern -Quiet)) { throw "Missing prior marker $($entry.File): $($entry.Pattern)" }
}
if (Select-String -LiteralPath "$prior/runtime.stderr.log" -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet) { throw 'Prior runtime errors' }
$engineHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/engine.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($engineHash.Count -ne 1 -or (Get-FileHash -LiteralPath $godot -Algorithm SHA256).Hash -ne $engineHash[0].Value.ToUpperInvariant()) { throw 'Prior engine receipt mismatch' }
$dll=Join-Path $root 'godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
$dllHash=[regex]::Matches((Get-Content -Raw -LiteralPath "$prior/dll.txt"),'(?i)\b[0-9a-f]{64}\b')
if ($dllHash.Count -ne 1 -or (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne $dllHash[0].Value.ToUpperInvariant()) { throw 'Prior R3 DLL receipt mismatch; restore matching tested DLL before reuse' }
Set-Location $root
$out=Join-Path $root ("worlds/scout_certifications/hydraulic_variable_discharge_"+(Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
Write-Host "EVIDENCE=$out"
$head | Set-Content "$out/source.txt"
$prior | Set-Content "$out/reuse_fixture.txt"
Get-FileHash -LiteralPath $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
Get-FileHash -LiteralPath $dll -Algorithm SHA256 | Out-File "$out/dll.txt"
'HYD VARIABLE R3 CORE NATIVE RATING AND ENGINE REUSED PASS (no build)' | Tee-Object -FilePath "$out/reuse_verdict.txt"
foreach ($case in @(
    @{Name='scout_rest';Script='test_hydraulic_scout_spatial_rest.gd';Marker='^HYD SCOUT SPATIAL REST FOCAL PASS$'},
    @{Name='replay_camera';Script='test_hydraulic_scout_camera.gd';Marker='^HYD SCOUT REPLAY CAMERA PASS .*launch_unchanged=true'}
)) {
    $focalLog=Join-Path $out ($case.Name+'.focal.log')
    $focalErr=Join-Path $out ($case.Name+'.focal.stderr.log')
    $f=Start-Process -FilePath $godot -ArgumentList @('--headless','--path','godot','--script',('res://tests/'+$case.Script)) -WorkingDirectory $root -RedirectStandardOutput $focalLog -RedirectStandardError $focalErr -PassThru
    if (-not $f.WaitForExit(60000)) { $f.Kill(); $f.WaitForExit(); throw "Scout focal timeout: $($case.Name)" }
    if ($case.Name -eq 'scout_rest') {
        Get-Content -LiteralPath $focalLog | Where-Object { $_ -match '^HYD SCOUT (SPATIAL REST FOCAL|REST CASE speed_chatter|REST CASE speed_intermittent)' -or $_ -match ' FAIL' }
    } else { Get-Content -LiteralPath $focalLog }
    if ($f.ExitCode -ne 0 -or -not (Select-String -LiteralPath $focalLog -Pattern $case.Marker -Quiet) -or (Select-String -LiteralPath $focalErr -Pattern 'SCRIPT ERROR|Parse Error' -Quiet)) {
        Get-Content -LiteralPath $focalLog -Tail 40
        Get-Content -LiteralPath $focalErr -Tail 60
        throw "Scout focal failed: $($case.Name)"
    }
}
'HYD VARIABLE R4 SCOUT REST AND CAMERA FOCALS PASS' | Tee-Object -FilePath "$out/focal_verdict.txt"
$flags=@{
    HYD_LAB_BASIN_PRODUCER='implicit'
    HYD_LAB_NETWORK='1'
    HYD_LAB_ADAPTIVE_MOUTH='0'
    HYD_LAB_LOCAL_MOUTH='0'
    HYD_LAB_STORAGE_REVISION='1'
    HYD_LAB_VARIABLE_DISCHARGE='1'
    HYD_LAB_AUTO_NETWORK='0'
    HYD_LAB_VARIABLE_REPLAY_LAST=$(if ($ReplayLast) { '1' } else { '0' })
    HYD_SCOUT_PACING=$(if ($SlowScout) { 'slow' } else { 'normal' })
    HYD_LAB_PHYSICAL_RATING='0'
    HYD_LAB_PHYSICAL_SURCHARGE='0'
    HYD_LAB_PHYSICAL_NETWORK='0'
    HYD_LAB_PHYSICAL_HEAD_SWEEP='0'
    HYD_LAB_EXPANDED_SHORELINE='0'
    HYD_LAB_BACKWATER='0'
    HYD_LAB_DYNAMIC_NETWORK='0'
    HYD_LAB_NETWORK_FIXTURE='0'
    HYD_LAB_NETWORK_MERGE_FIXTURE='0'
    HYD_LAB_NETWORK_MULTILINK_FIXTURE='0'
    HYD_LAB_NETWORK_AUTORUN='0'
    HYD_LAB_FOCAL='0'
    HYD_IMPLICIT_VIEW_ONLY='0'
    HYD_PROCEDURAL_WORLD_SEED="$Seed"
}
$old=@{}
foreach ($name in $flags.Keys) {
    $old[$name]=[Environment]::GetEnvironmentVariable($name,'Process')
    [Environment]::SetEnvironmentVariable($name,$flags[$name],'Process')
}
$log="$out/runtime.log"
$err="$out/runtime.stderr.log"
$run=-1
try {
    $p=Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--resolution','1280x800','--path','godot','--script','res://scripts/hydraulics/hydraulic_scout_lab.gd') -WorkingDirectory $root -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    $deadline=(Get-Date).AddSeconds(90)
    while (-not $p.HasExited -and (Get-Date) -lt $deadline -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { Start-Sleep -Milliseconds 500 }
    if (-not $p.HasExited -and -not (Select-String -LiteralPath $log -Pattern '^HYD_LAB READY\s*$' -Quiet)) { $p.Kill(); $p.WaitForExit(); throw 'Adaptive mouth lab startup timeout' }
    if (-not $p.HasExited) {
        Write-Host 'HYD VARIABLE REAL: F9 em bacia natural (ReplayLast repete o lance; camera sem roll). Repouso: janela curta ou oscilacao confinada por 4 s simulados. P liga fonte 1000 L/s mesmo durante a medicao das bocas; F8 10x, +/- altera entrada. A bacia deve encher ate o teto observado mesmo se a boca ficar inconclusiva. Observe subida, aumento de vazao e filete azul; deixe estabilizar. P desliga e observe queda. N seleciona boca, J/K escava/eleva a mesma boca, aguarde nova curva; P liga novamente se desejado. R remede a boca sem Scout quando a bacia original continuar valida; se a curva acima da soleira falhar, o enchimento para no teto observado e a descarga fica suspensa. Feche para salvar.'
        $p.WaitForExit()
    }
    $run=$p.ExitCode
} finally {
    foreach ($name in $flags.Keys) { [Environment]::SetEnvironmentVariable($name,$old[$name],'Process') }
}
$summary="$out/runtime_summary.log"
Get-Content -LiteralPath $log | Where-Object { $_ -match '^(HYD_LAB (WORLD_|LAUNCH PASS|SCOUT_REST_|SCOUT_FAILURE|SCOUT_SPEED|SCOUT_RESULT|DISSIPATION|REST_CANDIDATE|IMPLICIT_FINAL|ADAPTIVE_INVENTORY|VARIABLE_|INCONCLUSIVE)|V3_RUNTIME_CLEAN_CLOSE_PASS)' } | Select-Object -Last 180 | Tee-Object -FilePath $summary
Write-Host "SUMMARY=$summary"
Write-Host "FULL_LOG=$log"
Write-Host "STDERR=$err"
$ok=$run -eq 0 -and (Select-String -LiteralPath $log -Pattern '^V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -LiteralPath $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
$normal=(Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_NORMAL PASS .*fixture=0' -Quiet) -and (-not (Select-String -LiteralPath $log -Pattern '^HYD_LAB WORLD_SYNTHETIC' -Quiet))
$session=Get-Content -LiteralPath $log | Where-Object { $_ -match '^HYD_LAB VARIABLE_SESSION ' } | Select-Object -Last 1
$verdict=if (-not $ok) {'HYD VARIABLE REAL RUNTIME FAIL'} elseif ($normal -and $session -match '^HYD_LAB VARIABLE_SESSION PASS .*conserved=true .*no_authority=true') {'HYD VARIABLE DISCHARGE REAL VISUAL PASS (bounded source, free export only)'} else {'HYD VARIABLE REAL INCONCLUSIVE (inspect geometry, flow, edit and equilibrium markers)'}
$baseFill=Select-String -LiteralPath $log -Pattern '^HYD_LAB VARIABLE_BASE_FILL PASS .*conserved=true' -Quiet
$baseCap=Select-String -LiteralPath $log -Pattern '^HYD_LAB VARIABLE_BASE_CAP PASS .*conserved=true' -Quiet
if ($ok -and $normal -and $baseFill) { Write-Host "HYD VARIABLE BASE FILL REAL OBSERVED cap_reached=$baseCap (separate from discharge qualification)" }
$verdict | Tee-Object -FilePath "$out/runtime_verdict.txt"
'HYD GENERAL PHYSICAL NETWORK NOT QUALIFIED (receiver delivery, topology and independent pool ownership pending)'
if (-not $ok) { Get-Content -LiteralPath $err -Tail 60 }
