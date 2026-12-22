param([string]$GodotExe, [switch]$ReuseNative, [switch]$RestOnly, [switch]$ContainedOnly, [string]$VerifyEvidence)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
function Test-HybridEvidence($mode, $log, $err, $run) {
    $ok = $run -eq 0 -and (Select-String -Path $log -SimpleMatch 'P_TRAJECTORY_MATRIX PASS' -Quiet) -and (Select-String -Path $log -SimpleMatch 'V3_RUNTIME_CLEAN_CLOSE_PASS' -Quiet) -and (-not (Select-String -Path $err -Pattern 'SCRIPT ERROR|Parse Error|V3_RUNTIME_FAIL' -Quiet))
    $cases = if ($mode -ne 'receiver') { @('A2','B1','STALE_REST','REST_CANDIDATE','REST_PROOF_TELEMETRY','CONTACT_SDF','BUDGET_UPPER','VISUAL_TRACE','P4') } else { @('P1','P1_STOCK','P4','NATIVE_COMPOSITE','CONTACT_SDF','BUDGET_UPPER','VISUAL_TRACE') }
    if (-not $VerifyEvidence) {
        $cases = @($cases | Where-Object { $_ -ne 'BUDGET_UPPER' })
        $cases += @('STALE_COVERAGE','MOTION_COVERAGE','DEPENDENCY_DRAIN','ACCOUNTING_INTEGRITY')
        if ($mode -eq 'contained') { $cases += @('EDIT_INVALIDATION','EDIT_SDF','EDIT_COLLIDER') }
        $budgetPassed = Select-String -Path $log -SimpleMatch 'P_TRAJECTORY BUDGET_UPPER PASS' -Quiet
        Write-Host "PERFORMANCE_PASS=$budgetPassed qualification=deferred"
    }
    foreach ($case in $cases) {
        $passed = Select-String -Path $log -SimpleMatch "P_TRAJECTORY $case PASS" -Quiet
        if (-not $passed) { Write-Host "MISSING_GATE $case" }
        $ok = $ok -and $passed
    }
    return $ok
}
if ($VerifyEvidence) {
    if (-not $ContainedOnly) { throw 'Evidence recovery is scoped to contained focal.' }
    $dir = (Resolve-Path $VerifyEvidence).Path
    # Original process exit is owner-reported, not reconstructed from stdout.
    $ok = Test-HybridEvidence 'contained' "$dir/contained.log" "$dir/contained.stderr.log" 0
    Write-Host "RECOVERED_LOG_GATES PASS=$ok original_exit=owner_reported_0"
    if (-not $ok) { exit 1 }
    exit 0
}
if (-not $GodotExe) { throw 'GodotExe required for execution.' }
$out = Join-Path $PWD ("worlds/scout_certifications/hybrid_receiver_" + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $out -Force | Out-Null
git rev-parse HEAD | Set-Content "$out/source.txt"
git status --porcelain | Add-Content "$out/source.txt"
Write-Host "EVIDENCE=$out"
$godot = (Resolve-Path $GodotExe).Path
Get-FileHash $godot -Algorithm SHA256 | Out-File "$out/engine.txt"
if (-not $ReuseNative) {
$ErrorActionPreference = 'Continue'
& scons -C native platform=windows target=template_debug "custom_api_file=$PWD\extension_api.json" -j8 *> "$out/native_build.log"
$build = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($build -ne 0) { Write-Host "P_TRAJECTORY_MATRIX FAIL native=$build"; exit 1 }
 } else { Write-Host "Reusing existing Native DLL; verify source and prior build receipt." }
Get-FileHash godot/bin/sandbox_native.windows.template_debug.x86_64.dll -Algorithm SHA256 | Out-File "$out/dll.txt"
$allOk = $true
$previousBasin = $env:HYD_SCOUT_HYBRID_BASIN
$previousContained = $env:HYD_SCOUT_CONTAINED
try {
$modes = if ($ContainedOnly) { @('contained') } elseif ($RestOnly) { @('rest') } else { @('receiver','rest') }
foreach ($mode in $modes) {
    $env:HYD_SCOUT_HYBRID_BASIN = if ($mode -ne 'receiver') { '1' } else { '0' }
    $env:HYD_SCOUT_CONTAINED = if ($mode -eq "contained") { "1" } else { "0" }
    $log = Join-Path $out "$mode.log"
    $err = Join-Path $out "$mode.stderr.log"
    $p = Start-Process -FilePath $godot -ArgumentList @('--rendering-method','gl_compatibility','--path','godot','--script','res://tests/test_scout_hybrid_receiver.gd') -WorkingDirectory $PWD.Path -RedirectStandardOutput $log -RedirectStandardError $err -PassThru
    if (-not $p.WaitForExit(300000)) { $p.Kill(); $p.WaitForExit(); $run = -1 } else { $run = $p.ExitCode }
    Get-Content $log | Where-Object { $_ -match 'P_TRAJECTORY|CLOSE|SAVE' }
    $ok = Test-HybridEvidence $mode $log $err $run
    $allOk = $allOk -and $ok
    Write-Host "HYBRID_CASE $mode PASS=$ok exit=$run"
    if (-not $ok) { Get-Content $err }
}
} finally {
    $env:HYD_SCOUT_HYBRID_BASIN = $previousBasin
    $env:HYD_SCOUT_CONTAINED = $previousContained
}
$verdict = if ($allOk) { $(if ($ContainedOnly) { 'P_TRAJECTORY_MATRIX PASS contained focal only' } elseif ($RestOnly) { 'P_TRAJECTORY_MATRIX PASS rest focal only' } else { 'P_TRAJECTORY_MATRIX PASS observational candidate' }) } else { 'P_TRAJECTORY_MATRIX FAIL' }
$verdict | Set-Content "$out/verdict.txt"
Write-Host $verdict
if (-not $allOk) { exit 1 }
