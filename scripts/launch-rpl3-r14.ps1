param(
    [string]$ArtifactZip='',
    [string]$ArtifactRoot='',
    [switch]$PreflightOnly,
    [switch]$Stress10x
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$repo='publiomcko-labs/sandbox_v2_mvp_godotVoxel'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$manifestPath=Join-Path $root 'docs/V3_4_DFL_RPL3_R14_EVALUATION_PIN.json'
if(!(Test-Path $manifestPath)){throw 'RPL3_R14 verification manifest absent'}
$pin=Get-Content -LiteralPath $manifestPath -Raw|ConvertFrom-Json
if($pin.schema -ne 'sandbox_rpl3_r14_adaptive_pin_v1' -or
   $pin.status -ne 'AUTOMATED_PASS_READY_HUMAN' -or
   $pin.human_acceptance -ne 'NOT_ISSUED' -or
   [long]$pin.r14_1x_replay_run -lt 1 -or
   [long]$pin.r14_10x_replay_run -lt 1 -or
   [long]$pin.r13_regression_1x_run -lt 1 -or
   [long]$pin.r13_regression_10x_run -lt 1){
    throw 'RPL3_R14 1x/10x has not passed automated real-GPU gates; human launcher is blocked'
}
# The mixed-result historical run is not treated as an all-green run.
# Require the individual final gate receipts, including the separate 10x retest.
$required=@('regression_1x','regression_10x','human36_1x','human36_10x','integrated','geographic_1x','geographic_10x','halo_causal','rev21_reconstructed','temporal','capacity','partition')
foreach($key in $required){
    $entry=$pin.g204_gate_receipts.PSObject.Properties[$key]
    if($null -eq $entry){throw "Missing G20.4 gate receipt: $key"}
    $g=$entry.Value
    if($g.status -ne 'PASS' -or [long]$g.run_id -lt 1 -or [long]$g.job_id -lt 1 -or [long]$g.artifact_id -lt 1 -or $g.runtime_sha -ne $pin.native_commit -or $g.native_sha256 -ne $pin.native_sha256){
        throw "G20.4 gate receipt inconsistent: $key"
    }
}
if(!$PreflightOnly -and $pin.human_preflight.status -ne 'PASS'){
    throw 'R14 human launcher preflight has not passed'
}
$expected=[string]$pin.native_commit
$run=[long]$pin.native_run
$hash=[string]$pin.native_sha256
$godotExpected=[string]$pin.godot_sha256
if($expected -notmatch '^[a-f0-9]{40}$' -or $run -lt 1 -or
   $hash -notmatch '^[a-fA-F0-9]{64}$' -or
   $godotExpected -notmatch '^[a-fA-F0-9]{64}$'){
    throw 'RPL3_R14 pin incomplete; no guessed runtime'
}
$branch=(& git -C $root branch --show-current).Trim()
if($LASTEXITCODE -ne 0 -or $branch -ne 'exp/v3-reservoir-parcels'){
    throw 'RPL3_R14 launcher requires exclusive experimental branch'
}
$paths=@('native','godot/scripts','godot/scenes','godot/mods','godot/project.godot','godot/sandbox_native.gdextension','examples/v3/mods','third_party.lock','scripts/bootstrap-windows.ps1')
& git -C $root diff --quiet $expected HEAD -- $paths
if($LASTEXITCODE -ne 0){throw 'RPL3_R14 code differs from approved native run'}
& git -C $root diff --quiet HEAD -- $paths
if($LASTEXITCODE -ne 0){throw 'Uncommitted RPL3_R14 runtime source changes'}
if((Get-Process -Id $PID).SessionId -eq 0){
    throw 'RPL3_R14 human review requires an interactive Windows desktop'
}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){
    throw 'Concurrent Godot process'
}
if($ArtifactZip -and $ArtifactRoot){throw 'Choose only one artifact input'}
$runRoot=Join-Path $root ('reports/generated/rpl3-r14-human-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
$stage=Join-Path $runRoot 'pinned-native'
New-Item -ItemType Directory -Force $stage|Out-Null
if($ArtifactRoot) {
    $stage=(Resolve-Path -LiteralPath $ArtifactRoot).Path
}elseif($ArtifactZip) {
    Expand-Archive -LiteralPath (Resolve-Path $ArtifactZip).Path -DestinationPath $stage
}elseif(Get-Command gh.exe -ErrorAction SilentlyContinue) {
    & gh.exe run download $run --repo $repo --name 'rpl2-windows-native' --dir $stage
    if($LASTEXITCODE -ne 0){throw 'Native artifact download failed'}
}else{
    throw 'Pass -ArtifactZip from pinned workflow or install authenticated GitHub CLI'
}
$manifest=Join-Path $stage 'native-build-manifest.json'
if(!(Test-Path -LiteralPath $manifest)){throw 'Pinned native build manifest missing'}
$m=Get-Content -LiteralPath $manifest -Raw|ConvertFrom-Json
if($m.schema -ne 'rpl2_native_artifact_pin_v1' -or $m.source_sha -ne $expected -or $m.dll_sha256 -ne $hash -or $m.godot_sha256 -ne $godotExpected){
    throw 'Pinned native build manifest identity mismatch'
}
$dll='godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach($file in @($dll,'extension_api.json')){
    $source=Join-Path $stage $file
    if(!(Test-Path $source)){throw "RPL3_R14 pinned artifact missing $file"}
    $dest=Join-Path $root $file
    New-Item -ItemType Directory -Force (Split-Path -Parent $dest)|Out-Null
    Copy-Item $source $dest -Force
}
$actual=(Get-FileHash -LiteralPath (Join-Path $root $dll) -Algorithm SHA256).Hash
if($actual -ne $hash){throw "Native DLL hash mismatch expected=$hash actual=$actual"}
& (Join-Path $root 'scripts/bootstrap-windows.ps1') -RuntimeOnly
if(!$?){throw 'Pinned Godot bootstrap failed'}
$engine=Join-Path $root '.tools/godot.exe'
$editorHash=(Get-FileHash $engine -Algorithm SHA256).Hash
if($editorHash -ne $godotExpected){throw 'Pinned Godot editor hash mismatch'}
$cache=Join-Path $root 'godot/.godot'
New-Item -ItemType Directory -Force $cache|Out-Null
[IO.File]::WriteAllText((Join-Path $cache 'extension_list.cfg'),
    'res://sandbox_native.gdextension'+[Environment]::NewLine,
    (New-Object Text.UTF8Encoding($false)))
$env:G20_HALO_DISABLED='0'
$env:RPL3_STRESS_SCALE=if($Stress10x){'10'}else{'1'}
$env:V3_WORLD_ID=if($Stress10x){'rpl3_r14_human_10x'}else{'rpl3_r14_human_1x'}
if($PreflightOnly) {
    Write-Host "RPL3_R14_HUMAN_PREFLIGHT_PASS scale=$env:RPL3_STRESS_SCALE source=$expected native_run=$run dll=$actual godot=$editorHash"
    return
}
$env:V3_WORLD_ROOT=Join-Path $runRoot 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_SEED='20261119'
$env:V3_GEOLOGY_PROFILE='earth:temperate'
$env:V3_CAVE_PROFILE='karst:natural'
$env:V3_CAVE_SPAWN='90,22,20'
$env:RPL2_DIAGNOSTIC_ROOT=$runRoot
$env:RPL2_RUNTIME_SHA=$expected
$env:RPL2_NATIVE_SHA256=$actual
$env:RPL2_GODOT_SHA256=$editorHash
New-Item -ItemType Directory -Force $env:V3_WORLD_ROOT | Out-Null
$out=Join-Path $runRoot 'stdout.txt'
$err=Join-Path $runRoot 'stderr.txt'
Write-Warning "RPL3_R14 corrective experimental $($env:RPL3_STRESS_SCALE)x. F9 hydraulic/halo telemetry; F10 certified cuts and halo request overlay. Fluid persistence is disabled."
Write-Host "RPL3_R14_HUMAN_START source=$expected native=$actual engine=$editorHash"
$p=Start-Process -FilePath $engine -ArgumentList @('--path',
    ('"'+(Join-Path $root 'godot')+'"'),'--rendering-method',
    'gl_compatibility','res://scenes/v3_rpl2_main.tscn') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$null=$p.Handle
$p.WaitForExit()
$p.WaitForExit()
@{
    source_commit=$expected
    native_run=$run
    native_sha256=$actual
    godot_sha256=$editorHash
    exit_code=$p.ExitCode
    stress_scale=$env:RPL3_STRESS_SCALE
    human_acceptance='PENDING_OBSERVATION'
    persistence='DISABLED'
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'metadata.json') -Encoding UTF8
if((Select-String -LiteralPath @($out,$err) -Pattern 'SCRIPT ERROR:|Parser Error:|V3_RUNTIME_FAIL:' -Quiet) -or $p.ExitCode -ne 0){
    throw "RPL3_R14 game failed; see logs $runRoot"
}
Write-Host "RPL3_R14_HUMAN_LOGS=$runRoot"
