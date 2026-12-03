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
# Explicit diagnostic authorization: failed GPU candidate, not an acceptance pin.
$expected='393633fc0523ea9857b6f0f71e7d1936757066be'
$run=[long]46975836169
$hash='4A4BE431AFEA7AB77FDC4B8B14152144A7C681C4289E0CBAD7C3D0C1047383FD'
$godotExpected='4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3'
$branch=(& git -C $root branch --show-current).Trim()
if($LASTEXITCODE -ne 0 -or $branch -ne 'exp/v3-reservoir-parcels'){
    throw 'RPL3_R14 launcher requires exclusive experimental branch'
}
$paths=@('native','godot/scripts','godot/scenes','godot/mods','examples/v3/mods','third_party.lock')
$allowed=@('godot/scripts/rpl3_r14_visual_runtime.gd','godot/scenes/v3_rpl3_r14_visual.tscn')
$changes=@(& git -C $root diff --name-only $expected HEAD -- $paths)
if($LASTEXITCODE -ne 0){throw 'Cannot verify diagnostic source identity'}
foreach($change in $changes){if($change -notin $allowed){throw "Unexpected source delta: $change"}}
& git -C $root diff --quiet HEAD -- $paths
if($LASTEXITCODE -ne 0){throw 'Uncommitted RPL3_R14 runtime source changes'}
if((Get-Process -Id $PID).SessionId -eq 0){
    throw 'RPL3_R14 human review requires an interactive Windows desktop'
}
if(@(Get-Process -Name 'godot*' -ErrorAction SilentlyContinue).Count){
    throw 'Concurrent Godot process'
}
if($ArtifactZip -and $ArtifactRoot){throw 'Choose only one artifact input'}
$runRoot=Join-Path $root ('reports/generated/rpl3-r14-diagnostic-'+[DateTimeOffset]::UtcNow.ToString('yyyyMMdd-HHmmss-fff'))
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
$env:RPL3_STRESS_SCALE=if($Stress10x){'10'}else{'1'}
$env:V3_WORLD_ID=if($Stress10x){'rpl3_r14_diagnostic_10x'}else{'rpl3_r14_diagnostic_1x'}
# Parse the actual diagnostic scene script before opening the failed candidate.
$parseOut=Join-Path $runRoot 'parse-stdout.txt'
$parseErr=Join-Path $runRoot 'parse-stderr.txt'
$editor=Start-Process -FilePath $engine -ArgumentList @('--headless','--editor','--path',('"'+(Join-Path $root 'godot')+'"'),'--quit') -Wait -PassThru -RedirectStandardOutput $parseOut -RedirectStandardError $parseErr
if($editor.ExitCode -ne 0 -or (Select-String -LiteralPath @($parseOut,$parseErr) -Pattern 'SCRIPT ERROR:|Parse Error:|Parser Error:' -Quiet)){throw "Godot import failed; see $runRoot"}
$checkOut=Join-Path $runRoot 'check-stdout.txt'
$checkErr=Join-Path $runRoot 'check-stderr.txt'
$check=Start-Process -FilePath $engine -ArgumentList @('--headless','--path',('"'+(Join-Path $root 'godot')+'"'),'--check-only','--script','res://scripts/rpl3_r14_visual_runtime.gd') -Wait -PassThru -RedirectStandardOutput $checkOut -RedirectStandardError $checkErr
if($check.ExitCode -ne 0 -or (Select-String -LiteralPath @($checkOut,$checkErr) -Pattern 'SCRIPT ERROR:|Parse Error:|Parser Error:' -Quiet)){throw "Diagnostic parser failed; see $runRoot"}
if($PreflightOnly) {
    Write-Host "RPL3_R14_DIAGNOSTIC_PREFLIGHT_PASS scale=$env:RPL3_STRESS_SCALE source=$expected native_run=$run dll=$actual godot=$editorHash"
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
Write-Warning "G19 FAILED GPU gates - diagnostic only $($env:RPL3_STRESS_SCALE)x. F10 cuts, F9 telemetry. Fluid persistence disabled."
Write-Host "RPL3_R14_DIAGNOSTIC_START source=$expected native=$actual engine=$editorHash"
$p=Start-Process -FilePath $engine -ArgumentList @('--path',
    ('"'+(Join-Path $root 'godot')+'"'),'--rendering-method',
    'gl_compatibility','res://scenes/v3_rpl3_r14_visual.tscn') -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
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
    human_acceptance='NOT_ISSUED'
    diagnostic_only=$true
    gpu_gate='FAIL'
    diagnostic_scene='res://scenes/v3_rpl3_r14_visual.tscn'
    persistence='DISABLED'
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $runRoot 'metadata.json') -Encoding UTF8
if((Select-String -LiteralPath @($out,$err) -Pattern 'SCRIPT ERROR:|Parser Error:|V3_RUNTIME_FAIL:' -Quiet) -or $p.ExitCode -ne 0){
    throw "RPL3_R14 game failed; see logs $runRoot"
}
Write-Host "RPL3_R14_DIAGNOSTIC_LOGS=$runRoot"
