param(
    [string]$ArtifactZip='',
    [string]$ArtifactRoot='',
    [switch]$PreflightOnly
)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$repo='publiomcko-labs/sandbox_v2_mvp_godotVoxel'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$branch=(& git -C $root branch --show-current).Trim()
if($LASTEXITCODE -ne 0 -or $branch -ne 'exp/v3-reservoir-parcels-10x'){
    throw 'Use the isolated RPL2 10x diagnostic branch'
}
# Immutable diagnostic build; later launcher/documentation fixes may reuse it.
$expected='361d7fb1447842722c8bc13817f14025d60a3865'
$run=[long]46745080212
$paths=@('native','godot/scripts','godot/scenes','godot/mods','third_party.lock','scripts/bootstrap-windows.ps1')
& git -C $root diff --quiet $expected HEAD -- $paths
if($LASTEXITCODE -ne 0){throw 'Runtime source differs from pinned 10x build'}
& git -C $root diff --quiet HEAD -- $paths
if($LASTEXITCODE -ne 0){throw 'Uncommitted runtime source changes'}
if(!(Get-Command gh.exe -ErrorAction SilentlyContinue)){
    throw 'Authenticated GitHub CLI is required for diagnostic build verification'
}
# Query a single immutable run, avoiding the empty/nested JSON array returned
# by run list on Windows PowerShell 5.1 while builds are still pending.
$json=& gh.exe api "repos/$repo/actions/runs/$run"
if($LASTEXITCODE -ne 0){throw 'Cannot verify pinned diagnostic workflow'}
$info=($json -join [Environment]::NewLine)|ConvertFrom-Json
if($null -eq $info -or $null -eq $info.PSObject.Properties['head_sha'] -or
   $null -eq $info.PSObject.Properties['status'] -or
   $null -eq $info.PSObject.Properties['conclusion']){
    throw 'Unexpected GitHub API response for pinned diagnostic run'
}
if($info.head_sha -ne $expected -or $info.head_branch -ne $branch){
    throw 'Pinned diagnostic workflow source mismatch'
}
if($info.status -ne 'completed'){
    throw "Diagnostic build is still $($info.status): https://github.com/$repo/actions/runs/$run"
}
if($info.conclusion -ne 'success'){
    throw "Diagnostic build did not pass ($($info.conclusion)): https://github.com/$repo/actions/runs/$run"
}
$godotExpected='4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3'
if((Get-Process -Id $PID).SessionId -eq 0){
    throw 'RPL2 human review requires an interactive Windows desktop'
}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){
    throw 'Concurrent Godot process'
}
if($ArtifactZip -and $ArtifactRoot){throw 'Choose only one artifact input'}
$runRoot=Join-Path $root ('reports/generated/rpl2-10x-human-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
$stage=Join-Path $runRoot 'pinned-native'
New-Item -ItemType Directory -Force $stage|Out-Null
if($ArtifactRoot) {
    $stage=(Resolve-Path -LiteralPath $ArtifactRoot).Path
}elseif($ArtifactZip) {
    Expand-Archive -LiteralPath (Resolve-Path $ArtifactZip).Path -DestinationPath $stage
}elseif(Get-Command gh.exe -ErrorAction SilentlyContinue) {
    & gh.exe run download $run --repo $repo --name 'rpl2-10x-windows-native' --dir $stage
    if($LASTEXITCODE -ne 0){throw 'Native artifact download failed'}
}else{
    throw 'Pass -ArtifactZip from pinned workflow or install authenticated GitHub CLI'
}
$pin=Get-Content -LiteralPath (Join-Path $stage 'native-build-manifest.json') -Raw | ConvertFrom-Json
if($pin.schema -ne 'rpl2_native_artifact_pin_v1' -or $pin.source_sha -ne $expected -or $pin.godot_sha256 -ne $godotExpected -or $pin.dll_sha256 -notmatch '^[a-fA-F0-9]{64}$'){
    throw 'Diagnostic artifact manifest mismatch'
}
$hash=[string]$pin.dll_sha256
$dll='godot/bin/sandbox_native.windows.template_debug.x86_64.dll'
foreach($file in @($dll,'extension_api.json')){
    $source=Join-Path $stage $file
    if(!(Test-Path $source)){throw "RPL2 pinned artifact missing $file"}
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
if($PreflightOnly) {
    Write-Host "RPL2_10X_PREFLIGHT_PASS source=$expected native_run=$run dll=$actual godot=$editorHash"
    return
}
$env:V3_WORLD_ROOT=Join-Path $runRoot 'worlds'
$env:V3_MOD_ROOT=Join-Path $root 'examples/v3/mods'
$env:V3_WORLD_ID='rpl2_human'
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
Write-Warning 'Diagnostic RPL2: target 200L per parcel, requested discharge 10x. Geometry and source limits still apply. Not qualified for final approval. Press F9.'
Write-Host "RPL2_10X_START source=$expected native=$actual engine=$editorHash"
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
    human_acceptance='PENDING_OBSERVATION'
    persistence='DISABLED'
    diagnostic_parcel_volume_multiplier=10
    diagnostic_target_parcel_litres=200
    diagnostic_discharge_multiplier=10
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'metadata.json') -Encoding UTF8
if((Select-String -LiteralPath @($out,$err) -Pattern 'SCRIPT ERROR:|Parser Error:|V3_RUNTIME_FAIL:' -Quiet) -or $p.ExitCode -ne 0){
    throw "RPL2 game failed; see logs $runRoot"
}
Write-Host "RPL2_HUMAN_LOGS=$runRoot"
