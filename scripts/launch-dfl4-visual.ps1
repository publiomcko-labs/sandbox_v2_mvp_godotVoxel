param(
    [string]$ArtifactZip='',
    [string]$ArtifactRoot='',
    [switch]$PreflightOnly,
    [switch]$EvaluationCandidate,
    [switch]$FastFlowTest
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$branch=(& git -C $root branch --show-current).Trim()
$onPinnedRunner=($env:GITHUB_ACTIONS -eq 'true' -and
    $env:GITHUB_REF -eq 'refs/heads/v3/fluid-layer')
if($LASTEXITCODE -ne 0 -or
    ($branch -ne 'v3/fluid-layer' -and -not $onPinnedRunner)) {
    throw 'DFL4 human evaluation requires the authorized v3/fluid-layer branch'
}
# Actions checkout is intentionally detached at the exact triggering SHA.
# Accept it only on a trusted branch event; humans still need the real branch.
$contract=Get-Content -LiteralPath (Join-Path $root 'docs/V3_4_DFL_CONTRACT.json') -Raw | ConvertFrom-Json
$stage=@($contract.stages | Where-Object {$_.id -eq 'DFL4'})
if($stage.Count -ne 1) {throw 'DFL4 normative stage missing'}
$scope='APPROVED'
if($FastFlowTest -and -not $EvaluationCandidate) {
    throw 'FastFlowTest is restricted to the preliminary hydraulic evaluation'
}
if($EvaluationCandidate) {
    if($stage[0].status -ne 'IN_PROGRESS' -or
       $stage[0].reopening.revision -ne 'DFL4-R' -or
       $stage[0].reopening.authorization -ne 'OWNER_APPROVED'){
        throw 'DFL4-R technical evaluation unauthorized'
    }
    $manifest=Get-Content -LiteralPath (Join-Path $root 'docs/V3_4_DFL_DFL4R_EVALUATION_PIN.json') -Raw | ConvertFrom-Json
    if($manifest.schema -ne 'dfl4r_technical_evaluation_candidate_1' -or
       $manifest.status -ne 'AUTOMATED_GATES_IN_PROGRESS' -or
       $manifest.human_acceptance -ne 'NOT_ISSUED'){
        throw 'Invalid non-approved technical candidate manifest'
    }
    $candidate=[string]$manifest.native_commit
    $run=[long]$manifest.native_run
    $hash=[string]$manifest.native_sha256
    $godotHashExpected=[string]$manifest.godot_sha256
    $scope='TECHNICAL_CANDIDATE_NOT_APPROVED'
} else {
    if($stage[0].status -ne 'PASS'){
        throw 'DFL4 final launcher requires validated stage; use -EvaluationCandidate to evaluate pending stage'
    }
    $records=@($contract.results | Where-Object {$_.stage -eq 'DFL4'})
    if($records.Count -ne 1 -or $records[0].status -ne 'PASS'){
        throw 'No approved DFL4 validation result'
    }
    $approved=$records[0]
    $candidate=[string]$approved.validated_commit
    $run=[long]$approved.run_ids.native
    $hash=[string]$approved.environment.native_sha256
    $godotHashExpected=[string]$approved.environment.godot_sha256
    if([string]$stage[0].commit -ne $candidate){
        throw 'Approved DFL4 stage/result pin differs'
    }
}
if($candidate -notmatch '^[a-f0-9]{40}$' -or
   $run -lt 1 -or $hash -notmatch '^[A-Fa-f0-9]{64}$' -or
   $godotHashExpected -notmatch '^[A-Fa-f0-9]{64}$'){
    throw 'DFL4 source, native artifact or runtime hash pin invalid'
}
# An immutable approved source may not exist in a shallow checkout.
& git -C $root cat-file -e "$candidate^{commit}" 2>$null
if($LASTEXITCODE -ne 0) {
    & git -C $root fetch --no-tags --no-recurse-submodules origin $candidate
    if($LASTEXITCODE -ne 0) {throw 'Pinned DFL4 source cannot be verified'}
}
$sourcePaths=@('native','third_party.lock','godot/scripts','godot/scenes','godot/mods')
& git -C $root diff --quiet $candidate HEAD -- $sourcePaths
if($LASTEXITCODE -ne 0) {
    throw 'Runtime source differs from approved DFL4 DLL source'
}
& git -C $root diff --quiet HEAD -- $sourcePaths
if($LASTEXITCODE -ne 0) {
    throw 'Uncommitted runtime changes; no non-reproducible human evaluation'
}
if((Get-Process -Id $PID).SessionId -eq 0) {
    throw 'Interactive Windows GPU session is required'
}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count) {
    throw 'Concurrent Godot process'
}
if($ArtifactZip -and $ArtifactRoot) {
    throw 'Only one of -ArtifactZip or -ArtifactRoot is supported'
}
$runRoot=Join-Path $root (
    'reports/generated/dfl4-human-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
$stageDir=Join-Path $runRoot 'approved-native'
New-Item -ItemType Directory -Force $stageDir | Out-Null
if($ArtifactRoot) {
    $stageDir=(Resolve-Path -LiteralPath $ArtifactRoot).Path
} elseif($ArtifactZip) {
    $ArtifactZip=(Resolve-Path -LiteralPath $ArtifactZip).Path
    Expand-Archive -LiteralPath $ArtifactZip -DestinationPath $stageDir
} elseif(Get-Command gh.exe -ErrorAction SilentlyContinue) {
    & gh.exe run download $run --repo 'publiomcko-labs/sandbox_v2_mvp_godotVoxel' --name 'v3-native-integration-evidence' --dir $stageDir
    if($LASTEXITCODE -ne 0) {throw 'Approved DFL4 native artifact is unavailable'}
} else {
    throw 'Install authenticated GitHub CLI or pass -ArtifactZip from approved run'
}
$dll='godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach($relative in @($dll,'extension_api.json')) {
    $source=Join-Path $stageDir $relative
    if(!(Test-Path -LiteralPath $source)) {
        throw "Approved DFL4 artifact missing $relative"
    }
    $dest=Join-Path $root $relative
    New-Item -ItemType Directory -Force (Split-Path -Parent $dest) | Out-Null
    Copy-Item -LiteralPath $source -Destination $dest -Force
}
$actualHash=(Get-FileHash -LiteralPath (Join-Path $root $dll) -Algorithm SHA256).Hash
if($actualHash -ne $hash) {
    throw "DFL4 native DLL SHA256 mismatch; expected=$hash actual=$actualHash"
}
& (Join-Path $root 'scripts/bootstrap-windows.ps1') -RuntimeOnly
if(!$?) {throw 'Pinned Godot bootstrap failed'}
$engine=Join-Path $root '.tools/godot.exe'
$godotHash=(Get-FileHash -LiteralPath $engine -Algorithm SHA256).Hash
if($godotHash -ne $godotHashExpected) {
    throw "DFL4 engine SHA256 mismatch expected=$godotHashExpected actual=$godotHash"
}
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache | Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    'res://sandbox_native.gdextension'+[Environment]::NewLine,
    (New-Object Text.UTF8Encoding($false)))
$launchProject=Join-Path $root 'godot'
$hydraulicStepsPerFrame=1
$testScriptHash=''
if($FastFlowTest) {
    # Diagnostic only: preserve the pinned production project and native DLL.
    # Copy the checked project, run ten ordinary hydraulic steps per frame,
    # retain real elapsed time for the world, camera, and terrain scheduler.
    $scope='TECHNICAL_FAST_FLOW_TEST_NOT_APPROVED'
    $launchProject=Join-Path $runRoot 'fast-flow-project'
    Copy-Item -LiteralPath (Join-Path $root 'godot') -Destination $launchProject -Recurse -Force
    $testScript=Join-Path $launchProject 'scripts/v3_runtime.gd'
    $source=[IO.File]::ReadAllText($testScript).Replace("`r`n","`n")
    $original=@'
        var flow: Dictionary = session.dfl3_step(world, elapsed * 1000)
        last_dfl3_step=flow
        if not bool(flow.get("ok",false)):
            _fatal("DFL3 step: " + session.get_last_error())
            return
'@
    $accelerated=@'
        # TEST ONLY: ten normal hydraulic substeps, no physics coefficient change.
        var flow: Dictionary = {}
        for hydraulic_substep in range(10):
            flow = session.dfl3_step(world, elapsed * 1000)
            if not bool(flow.get("ok",false)):
                _fatal("DFL3 accelerated test step: " + session.get_last_error())
                return
        flow["diagnostic_hydraulic_steps_per_frame"]=10
        last_dfl3_step=flow
'@
    $original=$original.Replace("`r`n","`n")
    $accelerated=$accelerated.Replace("`r`n","`n")
    if(([regex]::Matches($source,[regex]::Escape($original))).Count -ne 1) {
        throw 'FastFlowTest: pinned runtime scheduler anchor not unique'
    }
    $source=$source.Replace($original,$accelerated)
    [IO.File]::WriteAllText($testScript,$source,(New-Object Text.UTF8Encoding($false)))
    $testScriptHash=(Get-FileHash -LiteralPath $testScript -Algorithm SHA256).Hash
    $copiedDll=Join-Path $launchProject 'bin/sandbox_native.windows.template_debug.x86_64.dll'
    if((Get-FileHash -LiteralPath $copiedDll -Algorithm SHA256).Hash -ne $actualHash) {
        throw 'FastFlowTest: staged native DLL hash differs'
    }
    $hydraulicStepsPerFrame=10
    Write-Host "DFL4_FAST_FLOW_TEST_PREPARED steps_per_frame=10 script_sha256=$testScriptHash"
    Write-Warning 'Diagnostic accelerated hydraulic time; real throughput depends on terrain and performance. Not valid for benchmarks or final approval.'
}
if($PreflightOnly) {
    Write-Host "DFL4R_EVALUATION_PREFLIGHT_PASS scope=$scope source=$candidate native_run=$run dll=$hash godot=$godotHash"
    return
}
$env:V3_WORLD_ROOT=Join-Path $runRoot 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='dfl4_human'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:DFL3_MODE='survey_on'
$env:DFL4_DOMAIN_MODE='1'
New-Item -ItemType Directory -Force $env:V3_WORLD_ROOT | Out-Null
$stdout=Join-Path $runRoot 'stdout.txt'
$stderr=Join-Path $runRoot 'stderr.txt'
Write-Host "DFL4_VISUAL_START scope=$scope source=$candidate native_run=$run"
if($EvaluationCandidate){Write-Warning 'R1-R7 not closed. Preview is NOT human approval.'}
Write-Host 'Escave e construa com pincel normal de 1,5 m; teste divisão, reunião, braços e transbordamento.'
Write-Host 'Use F9 para diagnóstico hidráulico e G para controlar alimentação.'
Write-Host 'Líquidos móveis são voláteis até DFL5; não confiar em persistência de água.'
$p=Start-Process -FilePath $engine -ArgumentList @('--path',
    ('"'+$launchProject+'"'),
    '--rendering-method','gl_compatibility',
    'res://scenes/v3_dfl_flow_main.tscn') -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null=$p.Handle
$p.WaitForExit()
$p.WaitForExit()
@{
    evaluation_commit=$candidate
    certification_scope=$scope
    native_run=$run
    hydraulic_steps_per_frame=$hydraulicStepsPerFrame
    fast_flow_test=$FastFlowTest.IsPresent
    fast_flow_test_script_sha256=$testScriptHash
    native_sha256=$actualHash
    godot_sha256=$godotHash
    exit_code=$p.ExitCode
    observation='human visual evaluation; does not auto-approve DFL4'
    persistence='BLOCKED_UNTIL_DFL5'
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'metadata.json') -Encoding UTF8
if(Select-String -LiteralPath @($stdout,$stderr) -Pattern 'SCRIPT ERROR:|SHADER ERROR:|Parser Error:') {
    throw "DFL4 runtime reported script/shader errors; see $runRoot"
}
if($p.ExitCode -ne 0) {
    # DFL4 hydraulic state is intentionally volatile until DFL5. Closing
    # a running fluid world invokes the legacy save path and exits 1.
    # That exact documented stop is not a false launcher failure;
    # unexpected fatal reasons and script/shader errors still throw.
    $expected='DFL3 volatile hydraulic flow cannot be saved before DFL5'
    $combined=(Get-Content -LiteralPath $stdout -Raw) +
        (Get-Content -LiteralPath $stderr -Raw)
    if($combined.Contains($expected) -and
        $combined.Contains('V3_RUNTIME_FAIL: ' + $expected)) {
        Write-Warning 'DFL4 evaluation closed with expected volatile-hydraulic save refusal; no hydraulic checkpoint was written (DFL5 required).'
    } else {
        throw "DFL4 visual process exited with code $($p.ExitCode); see $runRoot"
    }
}
Write-Host "DFL4_VISUAL_REVIEW_LOGS=$runRoot"
